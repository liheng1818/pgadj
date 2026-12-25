"""Collect the three fresh server runs, or recheck the committed raw measurements."""
import csv
import gzip
import hashlib
import json
from pathlib import Path
import random
from statistics import geometric_mean, mean, median
import sys

assert __debug__
here = Path(__file__).resolve().parent
tests = here.parents[1]
dest = here / "results"
engines = ["pg09","l5","block"]
groups = {"IS":7,"IC":14,"G":12,"U":8,"D":8}
keys = [f"{k}{i+1}" for k,n in groups.items() for i in range(n)]
read, write = keys[:33], keys[33:]
expected = json.loads((tests/"i/neo-answers.json").read_text())
steps = "U1 U4 U5 U6 U7 U7r U2 U3 U8 D2 D3 D5 D8 D7 U7 U7r D6 U6 U7 U7r D4 U4 U6 U7 U7r D1".split()
old = json.loads((tests/"l5/results/neo-ldbc.json").read_text())
def digest(x):
    return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),ensure_ascii=False).encode()).hexdigest()

def dumpzip(file, obj):
    file.write_bytes(gzip.compress(json.dumps(obj,separators=(",",":")).encode(),mtime=0))

def collect(e,source):
    root=Path(source)
    # Keep the independently checked preflight row counts, not its cold timings.
    preflight=(root/f"{e}-probe.log").read_text().splitlines()
    assert [x.split()[1] for x in preflight if x.startswith("PASS ")]==read
    evidence={"preflight_rows":{x.split()[1]:json.loads(x.split(" ",2)[2].rsplit(" ",1)[0])
                                for x in preflight if x.startswith("PASS ")}}
    if e!="block":
        assert "Bad checksums:  0" in (root/"checksums.txt").read_text()
        evidence["library_sha256"]=(root/"library.sha256").read_text().strip()
        for key in ["storage","properties"]:
            evidence[key]=json.loads((root/f"{key}.json").read_text())
        evidence["checksums"]=(root/"checksums.txt").read_text().splitlines()
    else:
        txt=(root/"neo-check.log").read_text()
        assert "PASS 3181724 vertices, 17256038 edges" in txt
        evidence["database_checks"]=txt.splitlines()
        evidence["config"]=[line for line in (root/"block.conf").read_text().splitlines()
                            if not line.startswith("server.directories.")]
    for name in ([e,"legacy09"] if e=="pg09" else [e]):
        r=json.loads((root/f"{name}-reads.json").read_text())
        dumpzip(dest/f"{name}-reads.json.gz",r)
        plans=json.loads(gzip.decompress((root/f"{name}-plans.json.gz").read_bytes()))
        dumpzip(dest/f"{name}-plans.json.gz",plans)
    dumpzip(dest/f"{e}-writes.json.gz",json.loads((root/f"{e}-writes.json").read_text()))
    (dest/f"{e}.json").write_text(json.dumps(evidence,indent=2)+"\n")

def load(engine,kind):
    return json.loads(gzip.decompress((dest/f"{engine}-{kind}.json.gz").read_bytes()))

def check_reads(e):
    r=load(e,"reads")
    checks=json.loads((dest/(("pg09" if e=="legacy09" else e)+".json")).read_text())
    assert r["engine"]==e and r["affinity"]==[0,1]
    assert r["warm"]==3 and r["formal"]==7 and len(r["rounds"])==10
    assert r["queries"]=={k:hashlib.sha256((tests/f"h/queries/{k}.cypher").read_bytes()).hexdigest() for k in read}
    if e=="block":
        assert r["store"].startswith("block-")
        indexes={i["name"]:(i["labelsOrTypes"],i["properties"]) for i in r["indexes"] if i["state"]=="ONLINE"}
        assert indexes["member_date"]==(["HAS_MEMBER"],["joinDate"])
        assert indexes["msg_by_time"]==(["Message"],["creationDate","id"])
        assert set(load(e,"plans"))==set(read)
    else:
        assert r["single_argument_expand"]==(sorted(read[21:26]) if e=="l5" else [])
        if e=="l5":
            assert r["executed_G9"]==(tests/"h/queries/G9.cypher").read_text().replace(
                "EXISTS { MATCH (u)-[:KNOWS]-(v) }","EXISTS((u)-[:KNOWS]-(v))")
        else:
            assert "executed_G9" not in r
        assert r["settings"]["fsync"]=="on" and r["settings"]["shared_buffers"]=="1GB"
        plans=load(e,"plans")
        assert len(plans)==165
        for k in read:
            for i in range(5):
                plan=plans[f"{k}-{i}"]
                if e=="l5" and k in read[21:26]:
                    assert '"Custom Plan Provider": "GraphExpand"' in json.dumps(plan)
                else:
                    assert plan["Custom Plan Provider"]=="GraphExpandPipeline"
                    assert plan["Actual Rows"]==plan["Results"]
                    if k in read[21:26]:
                        assert "DistinctEndpointBFS" in plan["Operators"]
    samples={k:[[] for _ in range(5)] for k in read}
    for j,rows in enumerate(r["rounds"]):
        order=[(k,i) for k in read for i in range(5)]
        random.Random(82700+j).shuffle(order)
        assert [(row[0],row[1]) for row in rows]==order
        for k,i,ns,h,n in rows:
            assert h==digest(expected[f"{k}-{i}"]) and ns>0 and n>=0
            assert n==checks["preflight_rows"][k][i]
            if j>=3:
                samples[k][i].append(ns/1e6)
    return samples

def check_writes(e):
    rows=load(e,"writes")
    assert len(rows)==len(old)==260
    samples={k:[[]] for k in write}
    cycles=[]
    for j in range(10):
        part=rows[j*26:(j+1)*26]
        assert [x[0] for x in part]==steps
        seen=set()
        for x in part:
            k,vc,ec,ns,h,v,cycle=x
            assert cycle==j and ns>0
            op="update" if k[0]=="U" else "delete"
            path=tests/f"l3/queries/interactive-{op}-{k[1]}.cypher"
            assert h==hashlib.sha256(path.read_bytes()).hexdigest()
            if k not in seen and j>=3 and k in samples:
                samples[k][0].append(ns/1e6)
            seen.add(k)
        if j>=3:
            cycles.append(sum(x[3] for x in part)/1e6)
    assert [x[:3]+x[4:] for x in rows]==[x[:3]+x[4:] for x in old]
    return samples,cycles

if __name__=="__main__":
    if len(sys.argv)>1:
        assert len(sys.argv)==4, "results directories in order pg09, l5, block"
        dest.mkdir(exist_ok=True)
        for engine,path in zip(engines,sys.argv[1:]):
            collect(engine,path)
    values={}
    cycles={}
    assert len({load(e,"reads")["inputs"] for e in engines+["legacy09"]})==1
    assert load("pg09","reads")["settings"]==load("l5","reads")["settings"]==load("legacy09","reads")["settings"]
    pg,oldpg=[json.loads((dest/f"{e}.json").read_text()) for e in ["pg09","l5"]]
    assert pg["storage"]==oldpg["storage"]
    assert pg["library_sha256"]!=oldpg["library_sha256"]
    for meta in [pg,oldpg]:
        assert "Bad checksums:  0" in meta["checksums"]
        assert all(meta["properties"][k]["ddl"]==pg["properties"][k]["ddl"] for k in ["member_date","msg_by_time"])
    for e in engines+["legacy09"]:
        raw=check_reads(e)
        if e!="legacy09":
            w,cycles[e]=check_writes(e)
            raw.update(w)
        assert all(len(s)==7 for groups_ in raw.values() for s in groups_)
        values[e]={k:[median(s) for s in v] for k,v in raw.items()}
    with (dest/"per-query.csv").open("w",newline="") as f:
        table=csv.writer(f,lineterminator="\n")
        table.writerow(["query","pgadj09_ms","L5_ms","Block_ms","vs_L5_pct","vs_Block_pct",
                        "faster_cases_vs_L5","faster_cases_vs_Block","case_count","legacy09_ms"])
        for k in keys:
            a,b,c=[mean(values[e][k]) for e in engines]
            wins=[sum(x<y for x,y in zip(values["pg09"][k],values[e][k])) for e in engines[1:]]
            table.writerow([k,round(a,6),round(b,6),round(c,6),round(100*(a/b-1),3),round(100*(a/c-1),3),
                            *wins,len(values["pg09"][k]),round(mean(values["legacy09"][k]),6) if k in read else ""])
    summary={}
    subsets={g:[k for k in keys if k.startswith(g)] for g in groups}
    subsets.update(read21=read[:21],read33=read,write16=write,reach=read[21:26],otherG=read[26:])
    for label,subset in subsets.items():
        bucket=summary[label]={}
        for e in engines+([] if subset[0] in write else ["legacy09"]):
            times=[mean(values[e][k]) for k in subset]
            bucket[e]=dict(mean_ms=mean(times),sum_ms=sum(times))
            if e!="pg09":
                ratios=[mean(values["pg09"][k])/mean(values[e][k]) for k in subset]
                bucket[e]["geomean_pg09_over_baseline"]=geometric_mean(ratios)
                bucket[e]["faster_pg09"]=sum(mean(values["pg09"][k])<mean(values[e][k]) for k in subset)
    summary["cycles26"]={e:dict(median_ms=median(cycles[e]),totals_ms=cycles[e]) for e in engines}
    # Each shuffled round times every one of the 165 cases once. Keep the
    # full sum, independent of the per-case median method used in the CSV.
    summary["rounds165"]={}
    for e in engines+["legacy09"]:
        sums=[sum(x[2] for x in rows)/1e6 for rows in load(e,"reads")["rounds"][3:]]
        summary["rounds165"][e]=dict(median_ms=median(sums),totals_ms=sums)
    a,b=[load(e,"plans") for e in ["pg09","legacy09"]]
    summary["same_pg09_plans"]=sum(a[k]==b[k] for k in a)
    (dest/"summary.json").write_text(json.dumps(summary,indent=2)+"\n")
    (dest/"cases.json").write_text(json.dumps(values,indent=2)+"\n")
    print("PASS 4 x 1,650 checked reads, 3 x 260 writes, 495 PG plans, 33 Block plans, 49 scores")
