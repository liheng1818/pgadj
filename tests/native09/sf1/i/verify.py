"""Recheck SF1 fingerprints, results, operator selection and the separate U4 replays."""
import csv
import gzip
import json
import sys
from pathlib import Path
from statistics import mean,median
import controls

assert __debug__
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent))
import report as gate
base=gate.dest
out=here/"results"
old=here.parent/"h/results"
repeat=["G1","H1","I1","I2","H2","G2"]
blocks=["I1","H1","H2","I2"]
focus=["IC1","IC11","IC12"]

def load(p):
    return json.loads(gzip.decompress(p.read_bytes()) if p.suffix==".gz" else p.read_bytes())

def ingest(root):
    out.mkdir(exist_ok=True)
    gate.dest=out
    gate.collect("pg09",root)
    for b in blocks[1:]:
        for name in ("reads","plans"):
            src=root/b/("pg09-"+name+".json")
            gate.dumpzip(out/f"{b}-{name}.json.gz",load(src if name=="reads" else src.with_suffix(".json.gz")))
    gate.dumpzip(out/"paired.json.gz",load(root/"paired-i.json"))
    payload={b:load(root/f"u4-{b}.json") for b in blocks}
    payload["H_library"]=(root/"h-library.sha256").read_text().strip()
    gate.dumpzip(out/"diagnostic.json.gz",payload)
    replay={b:load(root/f"autocommit-{b}.json") for b in repeat}
    replay["G_library"]=(root/"g-library.sha256").read_text().strip()
    gate.dumpzip(out/"autocommit.json.gz",replay)

def validate_read(engine):
    r=gate.load(engine,"reads")
    assert r["inputs"]==ref["inputs"] and r["queries"]==ref["queries"]
    if engine!="block": assert r["settings"]==ref["settings"]
    return gate.check_reads(engine)

def recheck(b):
    r=load(out/f"{b}-reads.json.gz")
    p=load(out/f"{b}-plans.json.gz")
    for key in ("inputs","queries","settings","affinity","driver","formal","warm","engine"):
        assert r[key]==ref[key]
    assert len(r["rounds"])==10 and len(p)==165
    samples={k:[[] for i in range(5)] for k in gate.read}
    for j,rows in enumerate(r["rounds"]):
        assert [x[:2]+x[3:] for x in rows]==[x[:2]+x[3:] for x in ref["rounds"][j]]
        for k,i,t,_,n in rows:
            assert t>0 and p[f"{k}-{i}"]["Results"]==n
            assert p[f"{k}-{i}"]["Custom Plan Provider"]=="GraphExpandPipeline"
            if j>=3: samples[k][i].append(t/1e6)
    check_plans(p,b.startswith("I"))
    return samples

def check_plans(plans,new):
    for i in range(5):
        for k,op in [("IC1","DistanceSetBFS"),("IC11","EdgePropertyFilter"),("IC12","ReverseMembership"),
                     ("IC12","EndpointGuard"),("IC2","LateTopKProperties")]:
            assert (op in plans[f"{k}-{i}"]["Operators"])==new,(k,i,op)
        if new:
            for k in ("G1","G2","G3","G4","G5"):
                p=plans[f"{k}-{i}"]
                assert p["Rows materialized"]==1 and p["Endpoints counted directly"]==gate.expected[f"{k}-{i}"]
            assert plans[f"IC12-{i}"]["Endpoint guard rejects"]>0
            assert plans[f"IC11-{i}"]["Edge filter rejects"]>0
    if new:
        assert any(plans[f"IC1-{i}"]["Distance layer cutoffs"] for i in range(5))
        assert any(plans[f"IC2-{i}"]["TopK properties deferred"]>plans[f"IC2-{i}"]["TopK properties resolved"] for i in range(5))

def control_scores():
    p=load(out/"paired.json.gz")
    order=[[j,m,k,i] for j in range(10) for k,i,m in controls.order(j)]
    assert [row[:4] for row in p["rows"]]==order and len(p["plans"])==45
    timings={}
    for j,m,k,i,t,h,n in p["rows"]:
        assert h==gate.digest(gate.expected[f"{k}-{i}"]) and t>0
        plan=p["plans"][f"{k}-{i}-{m}"]
        assert n==plan["Results"]==meta["preflight_rows"][k][i]
        op={"IC1":"DistanceSetBFS","IC11":"EdgePropertyFilter","IC2":"LateTopKProperties","IC12":"EndpointGuard"}[k]
        assert (op in plan["Operators"])==(m=="on")
        if k=="IC12": assert ("ReverseMembership" in plan["Operators"])==(m!="off")
        if j>=3: timings.setdefault((k,m,i),[]).append(t/1e6)
    assert all(len(v)==7 for v in timings.values())
    return {k:{m:mean(median(timings[k,m,i]) for i in range(5)) for m in modes}
            for k,modes in controls.modes.items()}

def commit_check():
    data=load(out/"autocommit.json.gz")
    assert len(data["G_library"])==64 and data["G_library"]!=meta["library_sha256"]
    scores={}
    records=[]
    for b in repeat:
        a=data[b]
        assert [r[:3]+r[4:] for r in a]==[r[:3]+r[4:] for r in gate.old]
        assert all(r[3]>0 for r in a)
        for j in range(10):
            cycle=a[26*j:26*(j+1)]
            v=[r[3]/1e6 for r in cycle if r[0]=="U4"]
            assert len(v)==2
            records.append([b,j,*v,sum(r[3] for r in cycle)/1e6])
    for name in repeat+["G","H","I"]:
        selected=[r for r in records if r[0].startswith(name) and r[1]>=3]
        scores[name]=[median(samples) for samples in list(zip(*selected))[2:]]
    save_csv("autocommit",["run","cycle","first_U4_ms","second_U4_ms","cycle_ms"],records)
    return scores

def diagnose():
    d=load(out/"diagnostic.json.gz")
    assert len(d["H_library"])==64 and d["H_library"]!=meta["library_sha256"]
    assert d["H_library"]!=load(out/"autocommit.json.gz")["G_library"]
    rows=[]
    for b in blocks:
        run=d[b]
        assert [r[:3]+r[4:] for r in run["rows"]]==[r[:3]+r[4:] for r in gate.old]
        assert len(run["profiles"])==20
        for idx,(j,pos,ns,commit,r) in enumerate(run["profiles"]):
            p=r["Plan"]
            assert (idx//2,idx%2+1)==(j,pos) and ns>0 and commit>0
            assert p["Actual Rows"]==0 and p["WAL Records"]>0
            assert p["Heap write batches"]==3 and p["Vertex index seeks"]==3
            assert p["Graph decisions"]=="Eager write barriers"
            rows.append([b,j,pos,ns/1e6,commit/1e6,r["Execution Time"],p["WAL Records"],p["WAL Bytes"],
                         p["WAL FPI"],p["Shared Hit Blocks"],p["Shared Read Blocks"],p.get("Heap write batches")])
    fields=["run","cycle","occurrence","explain_client_ms","commit_ms","executor_ms","wal_records","wal_bytes","fpi",
            "shared_hits","shared_reads","heap_batches"]
    save_csv("u4",fields,rows)
    groups={}
    for b in ["H","I"]+blocks:
        groups[b]={}
        for pos in [1,2]:
            group=[r for r in rows if r[0].startswith(b) and r[1]>=3 and r[2]==pos]
            groups[b][pos]={f:median(r[j] for r in group) for j,f in enumerate(fields) if j>=3 and group[0][j] is not None}
    return groups

def save_csv(name,header,rows):
    with (out/(name+".csv")).open("w",newline="") as f:
        w=csv.writer(f,lineterminator="\n")
        w.writerow(header)
        w.writerows(rows)

def medians(samples):
    assert all(len(case)==7 for s in samples.values() for case in s)
    return {k:list(map(median,s)) for k,s in samples.items()}

def score(v,k):
    return mean(cases[v][k])

def compare(a,b,keys):
    x,y=[mean(score(v,k) for k in keys) for v in [a,b]]
    return dict(mean_ms=x,other_ms=y,delta=100*(x/y-1),
                wins=sum(score(a,k)<score(b,k) for k in keys),
                params=sum(x<y for k in keys for x,y in zip(cases[a][k],cases[b][k])))

if __name__=="__main__":
    assert len(sys.argv) in (1,2)
    if len(sys.argv)==2: ingest(Path(sys.argv[1]))
    gate.dest=old
    ref=gate.load("pg09","reads")
    meta=load(out/"pg09.json")
    prev=load(old/"pg09.json")
    assert meta["storage"]==prev["storage"] and "Bad checksums:  0" in meta["checksums"]
    assert meta["library_sha256"]!=prev["library_sha256"]
    assert all(x["ddl"]==prev["properties"][key]["ddl"] for key,x in meta["properties"].items())
    cases,cycles,u4={},{},{}
    for v,engine,folder in [("Block","block",base),("H","pg09",old),("I","pg09",out)]:
        gate.dest=folder
        s=validate_read(engine)
        w,cycles[v]=gate.check_writes(engine)
        cases[v]=medians({**s,**w})
        rows=gate.load(engine,"writes")
        u4[v]=[median(x[3]/1e6 for x in rows[78+j::26]) for j in (1,21)]
    cases["legacy"]=medians(validate_read("legacy09"))
    plans=gate.load("pg09","plans")
    check_plans(plans,True)
    cases["I1"]={k:cases["I"][k] for k in gate.read}
    for b in blocks[1:]: cases[b]=medians(recheck(b))
    for b in ("I","H"):
        cases[b+"avg"]={k:[mean(pair) for pair in zip(cases[b+"1"][k],cases[b+"2"][k])] for k in gate.read}
    rows=[]
    for k in gate.keys:
        h,neo=[compare("I",v,[k]) for v in ("H","Block")]
        rows.append([k,*[round(score(v,k),6) for v in ["I","H","Block"]],
                    round(h["delta"],3),round(neo["delta"],3),h["params"],neo["params"],len(cases["I"][k])])
    save_csv("per-query",["query","I_ms","H_ms","Block_ms","vs_H_pct","vs_Block_pct","wins_vs_H","wins_vs_Block","inputs"],rows)
    save_csv("recheck",["query","I1_ms","H1_ms","H2_ms","I2_ms","I_avg_ms","H_avg_ms","vs_H_pct"],
       [[k,*[round(score(b,k),6) for b in blocks+["Iavg","Havg"]],round(compare("Iavg","Havg",[k])["delta"],3)] for k in gate.read])
    groups={"focus":focus,"G1-5":gate.read[21:26],"graph12":gate.read[21:],"read21":gate.read[:21],
            "read33":gate.read,"write16":gate.write}
    stats={name:{v:compare("I",v,keys) for v in ["H","Block"]} for name,keys in groups.items()}
    for name,keys in groups.items():
        if name!="write16": stats[name]["recheck"]=compare("Iavg","Havg",keys)
    stats.update(autocommit=commit_check(),controls=control_scores(),U4=u4,diag=diagnose(),cycles={k:median(v) for k,v in cycles.items()})
    for name,obj in [("summary",stats),("cases",cases)]:
        (out/f"{name}.json").write_text(json.dumps(obj,indent=2)+"\n")
    print("PASS 49 templates, 4 mixed runs, legacy read control, 450 switch samples, 80 U4 profiles and 1,560 autocommit checks")
