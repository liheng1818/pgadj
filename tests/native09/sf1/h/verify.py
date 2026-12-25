"""Verify the unified 0.9-H replay and compare with the pinned SF1 measurements."""
import csv
import gzip
import json
from pathlib import Path
import random
from statistics import mean, median, geometric_mean
import sys

assert __debug__
here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent))
import report as gate

baseline = gate.dest
out = here / "results"
kinds = ["scalar", "batch", "fusion", "both", "unsorted", "cursor"]
focus = gate.read[21:26]
pairs = [(k,i) for k in focus for i in range(5)]
reference = gate.load("pg09","reads")

def ingest(root, *pilots):
    out.mkdir(exist_ok=True)
    gate.dest = out
    for name in ("h3","h5","h6"):
        (out/(name+"-reads.json.gz")).unlink(missing_ok=True)
    gate.collect("pg09", root)
    gate.dumpzip(out/"paired.json.gz", json.loads((root/"paired.json").read_text()))
    for name,pilot in zip(['h3','h5','h6'],pilots):
        # Preserve the intermediate read-only passes, including regressions.
        obj = json.loads((pilot/"pg09-reads.json").read_text())
        obj["library_sha256"] = (pilot/"library.sha256").read_text().strip()
        gate.dumpzip(out/(name+"-reads.json.gz"), obj)

def read_pass(engine):
    raw = gate.load(engine,"reads")
    assert raw["inputs"] == reference["inputs"] and raw["queries"] == reference["queries"]
    if engine!="block":
        assert raw["settings"] == reference["settings"]
    result = gate.check_reads(engine)
    if engine != "legacy09":
        writes, cycles = gate.check_writes(engine)
        result.update(writes)
    else:
        cycles = []
    assert all(len(samples)==7 for ks in result.values() for samples in ks)
    cases = {k:list(map(median,v)) for k,v in result.items()}
    return cases,cycles

def audit_pilot(name):
    raw = gate.load(name,"reads")
    for key in ("inputs","queries","driver","settings","affinity","warm","formal"):
        assert raw[key]==reference[key]
    assert len(raw["rounds"])==10
    for rows, control in zip(raw["rounds"],reference["rounds"]):
        assert [x[:2]+x[3:] for x in rows]==[x[:2]+x[3:] for x in control]
    return {k:[median(t/1e6 for rows in raw["rounds"][3:] for q,j,t,*_ in rows
                      if (q,j)==(k,i)) for i in range(5)] for k in gate.read}

def check_paired():
    data=json.loads(gzip.decompress((out/"paired.json.gz").read_bytes()))
    timings={mode:{pair:[] for pair in pairs} for mode in kinds}
    order=[]
    for j in range(10):
        rng=random.Random(89171+j)
        ids=pairs.copy()
        rng.shuffle(ids)
        for k,i in ids:
            names=kinds.copy()
            rng.shuffle(names)
            order.extend([[j,k,i,mode] for mode in names])
    assert [row[:4] for row in data["samples"]]==order
    for j,k,i,mode,ns,val in data["samples"]:
        assert val==gate.expected[f"{k}-{i}"] and ns>0
        if j>=3:
            timings[mode][k,i].append(ns/1e6)
    assert len(data["plans"])==150
    for k,i in pairs:
        for mode in kinds:
            p=data["plans"][f"{mode}-{k}-{i}"]
            if mode=="cursor":
                assert '"Custom Plan Provider": "GraphExpand"' in json.dumps(p)
                continue
            assert p["Custom Plan Provider"]=="GraphExpandPipeline"
            assert "DistinctEndpointBFS" in p["Operators"]
            assert ("StreamDistinctAggregate" in p["Operators"])==(mode in ("both","fusion","unsorted"))
            if mode in ("scalar","fusion"):
                assert p["Adjacency batches"]==0
            elif p["Edges examined"]:
                assert p["Adjacency batches"]>0
            if mode in ("batch","scalar"):
                assert p["Rows materialized"]==gate.expected[f"{k}-{i}"]+1
                assert p["Endpoints counted directly"]==0
            else:
                assert p["Rows materialized"]==1
                assert p["Endpoints counted directly"]==gate.expected[f"{k}-{i}"]
            if mode=="unsorted":
                assert p["Route blocks"]==0
            if mode=="both":
                verify_plan(p,k,i)
            assert p["Edges examined"]==data["plans"][f"both-{k}-{i}"]["Edges examined"]
    return {mode:{k:[median(timings[mode][k,i]) for i in range(5)] for k in focus}
            for mode in kinds}

def verify_plan(p,k,i):
    assert "UniqueCardinality" in p["Operators"] and p["Rows materialized"]==1
    assert p["Endpoints counted directly"]==gate.expected[f"{k}-{i}"]
    if p["Edges examined"]:
        assert p["Adjacency batches"]>0
    if k=="G4" and i==0:
        assert p["Edges examined"]==361101 and p["Packed keys"]==361101
        assert p["Route blocks"]<p["Route keys"] and p["Bitmap ordered frontiers"]>0

def score(table,k):
    return mean(table[k])

def compare(now,other,ks):
    a,b=([score(t,k) for k in ks] for t in (now,other))
    return dict(mean_ms=mean(a), baseline_ms=mean(b), delta_pct=100*(mean(a)/mean(b)-1),
                ratio_geomean=geometric_mean(x/y for x,y in zip(a,b)),
                templates_faster=sum(x<y for x,y in zip(a,b)),
                parameters_faster=sum(x<y for k in ks for x,y in zip(now[k],other[k])))

if __name__=="__main__":
    if len(sys.argv)>1:
        assert len(sys.argv) in (2,3,4,5)
        ingest(*map(Path,sys.argv[1:]))
    gate.dest=baseline
    previous=gate.load("pg09","plans")
    cases,cycles={},{}
    for label,engine in (("G","pg09"),("L5","l5"),("Block","block")):
        cases[label],cycles[label]=read_pass(engine)
    gate.dest=out
    cases["H"],cycles["H"]=read_pass("pg09")
    cases["legacyH"],_=read_pass("legacy09")
    for name in ["h3","h5","h6"]:
        if (out/(name+"-reads.json.gz")).exists():
            cases[name.upper()]=audit_pilot(name)
    meta=json.loads((out/"pg09.json").read_text())
    old=json.loads((baseline/"pg09.json").read_text())
    assert meta["storage"]==old["storage"] and "Bad checksums:  0" in meta["checksums"]
    assert meta["library_sha256"]!=old["library_sha256"]
    assert all(x["ddl"]==old["properties"][key]["ddl"] for key,x in meta["properties"].items())
    plans=gate.load("pg09","plans")
    for k,i in pairs:
        key=f"{k}-{i}"
        verify_plan(plans[key],k,i)
        assert plans[key]["Edges examined"]==previous[key]["Edges examined"]
        assert previous[key]["Rows materialized"]==gate.expected[key]+1
    controls=check_paired()
    now=cases["H"]
    comparisons=["G","L5","Block"]
    with (out/"per-query.csv").open("w",newline="") as f:
        w=csv.writer(f,lineterminator="\n")
        w.writerow(["query","H_ms","G_ms","L5_ms","Block_ms","vs_G_pct","vs_L5_pct","vs_Block_pct",
                    "wins_vs_G","wins_vs_L5","wins_vs_Block","cases"])
        for k in gate.keys:
            row=[compare(now,cases[e],[k]) for e in comparisons]
            w.writerow([k,round(score(now,k),6),*[round(x["baseline_ms"],6) for x in row],
                        *[round(x["delta_pct"],3) for x in row],
                        *[x["parameters_faster"] for x in row],len(now[k])])
    with (out/"paired.csv").open("w",newline="") as f:
        w=csv.writer(f,lineterminator="\n")
        w.writerow(["query","case",*[k+"_ms" for k in kinds]])
        for k,i in pairs:
            w.writerow([k,i,*[round(controls[m][k][i],6) for m in kinds]])
    subsets={"G1-5":focus,"G6-12":gate.read[26:],"G12":gate.read[21:],"read21":gate.read[:21],
             "read33":gate.read,"U8":gate.write[:8],"D8":gate.write[8:],"write16":gate.write}
    summary={label:{e:compare(now,values,ks) for e,values in cases.items()
                    if e!="H" and ks[0] in values} for label,ks in subsets.items()}
    summary["cycles26"]={e:dict(median_ms=median(t),totals_ms=t) for e,t in cycles.items()}
    summary["controls"]={k:{e:score(t,k) for e,t in controls.items()} for k in focus}
    for name,values in (("summary",summary),("cases",cases)):
        (out/(name+".json")).write_text(json.dumps(values,indent=2)+"\n")
    print("PASS 49 scores, 330 PG plans, 1,500 paired samples and 150 control plans")
