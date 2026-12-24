"""Verify an isolated I-compatible test run against the archived 0.8-I plans and results."""
from pathlib import Path
from collections import Counter
import hashlib, json, shutil, sys, os
assert __debug__
private = Path(sys.argv[1]).resolve()
here = Path(__file__).resolve().parent
baseline = here.parent / "i" / "results"
target = here / "results"
assert private.name == "i" and private != baseline.parent

def get(file):
    return json.loads(file.read_text())

plans = get(private / "build/plans.json")
prior = get(baseline / "plans.json")
answers = get(here.parent / "i" / "neo-answers.json")
assert len(plans) == 165 and set(plans) == set(prior) == set(answers)
for k, z in plans.items():
    assert z["frontend"] == "pgadj-age-c" and z["parsed_now"] != z["cache_hit"]
    for key in ("sql", "columns", "parameters", "operators"):
        assert z[key] == prior[k][key], (k, key)
assert Counter(k.split("-")[0] for k,z in plans.items() if z["parsed_now"]) == Counter({q:1 for q in get(target/"trees.json")})
assert get(private/"results/storage.json") == get(baseline/"storage.json")
hot = get(private/"build/hot.json")
assert (hot["warm"], hot["formal"], len(hot["samples"])) == (3,7,10)
for batch in hot["samples"]:
    assert len(batch)==165 and {f"{q}-{i}" for q,i,_,_ in batch}==set(answers)
    for q,i,ns,h in batch:
        data=json.dumps(answers[f"{q}-{i}"],sort_keys=True,separators=(",",":"),ensure_ascii=False)
        assert ns > 0 and hashlib.sha256(data.encode()).hexdigest() == h
if "--preflight" not in sys.argv:
    assert "Bad checksums:  0" in (private/"results/checksums.txt").read_text()
    for f in ("build/plans.json","build/hot.json","results/checksums.txt","results/gate.json","results/storage.json"):
        shutil.copyfile(private/f,target/Path(f).name)
print("Validated 165 plans, 495 warm-up and 1,155 timed answers")
