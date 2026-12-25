import json,hashlib,subprocess
from pathlib import Path
def sha(f):return hashlib.sha256(Path(f).read_bytes()).hexdigest()
d=json.load(open('../l4/results/versions.json'))
d.pop('L3_so')
d['baseline_git']=subprocess.check_output(['git','rev-parse','3024c08'],text=True).strip()
d['L5_so']=sha('../../build/pgadj.so')
d['L5_load_so']=sha('build/usr/lib/postgresql/18/lib/pgadj.so')
paths=subprocess.check_output(['git','ls-files','src','sql','include','Makefile','tests/build.sh'],cwd='../..',text=True).splitlines()
d['source']={f:sha('../../'+f) for f in sorted(set(paths))}
Path('results/versions.json').write_text(json.dumps(d,indent=2)+'\n')
