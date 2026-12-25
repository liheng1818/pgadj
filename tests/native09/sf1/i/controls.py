"""Independent warm crossover. Switch settings outside client timing."""
import json
import random

switches = ("distance_fusion","traversal_filters","reverse_membership","late_topk","endpoint_guard")
modes = {"IC2":("off","on"),"IC1":("off","on"),"IC11":("off","on"),"IC12":("off","reverse","on")}

def order(j):
    rng=random.Random(94031+j)
    pairs=[(k,i) for k in modes for i in range(5)]
    rng.shuffle(pairs)
    for k,i in pairs:
        tests=list(modes[k])
        rng.shuffle(tests)
        for mode in tests:
            yield k,i,mode

def run(c,checked,execute,out):
    rows=[]
    plans={}
    for j in range(11):
        for k,i,mode in order(j):
            settings=["set pgadj.enable_"+s+"="+
                    ("on" if mode=="on" or (mode=="reverse" and s=="reverse_membership") else "off")
                    for s in switches]
            c.execute(";".join(settings))
            if j==10:
                plans[f"{k}-{i}-{mode}"]=execute(k,i,True)
            else:
                rows.append([j,mode,*checked(k,i)])
        print("round",j+1,len(rows),flush=True)
    (out/"paired-i.json").write_text(json.dumps(dict(rows=rows,plans=plans)))
