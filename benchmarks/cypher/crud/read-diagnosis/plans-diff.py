from pathlib import Path
import json
for op in ('ER','RL'):
 ref=json.loads(Path(f'own-a-{op}.json').read_text())
 for file in sorted(Path('.').glob(f'*-?-{op}.json')):
    other=json.loads(file.read_text())
    diffs=[(k,ref['Plan'].get(k),other['Plan'].get(k)) for k in set(ref['Plan'])|set(other['Plan']) if ref['Plan'].get(k)!=other['Plan'].get(k)]
    print(file.name,len(ref['Plan']),'fields',diffs if diffs else 'MATCH')
