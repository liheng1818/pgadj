from model import V,E
import json,subprocess
from pathlib import Path
labels=['','KNOWS','HAS_CREATOR','REPLY_OF','IS_LOCATED_IN','CONTAINER_OF','HAS_MODERATOR','HAS_MEMBER','LIKES','HAS_TAG','HAS_INTEREST','STUDY_AT','WORK_AT','IS_PART_OF','IS_LOCATED_IN','HAS_TYPE','IS_SUBCLASS_OF']
import os
files=Path(os.environ['NEO_CSV'])
files.mkdir(exist_ok=True)
args=[]
data=json.load(open('manifest.json'))
vid=0
for n in [*V,*E]:
 f=files/(n+'.csv.gz')
 label=n+(':Message' if n in ['Comment','Post'] else '') if n in V else labels[E[n]]
 args.append(('--nodes=' if n in V else '--relationships=')+label+'='+str(f.resolve()))
 if n in V:
  v=vid;vid+=data[n]['rows']
 else:continue
 if f.with_suffix('.dense').exists() and f.exists():continue
 tmp=f.with_suffix('.part')
 with tmp.open('wb') as dest,subprocess.Popen(['zstd','-dc','input/'+n+'.csv.zst'],stdout=subprocess.PIPE) as z,subprocess.Popen(['gzip','-1c'],stdin=subprocess.PIPE,stdout=dest) as g:
  header=z.stdout.readline().replace(b'DATE_EPOCHMS',b'LONG').replace(b':INT\n',b':int\n')
  if n in V:
   g.stdin.write(b':ID|id:long|'+header.split(b'|',1)[1])
   for line in z.stdout:
    if n in ('Organisation','Place'):
     i=1 if n=='Organisation' else 3
     parts=line.rstrip(b'\n').split(b'|');parts[i]=parts[i].capitalize()
     line=b'|'.join(parts)+b'\n'
    g.stdin.write(str(v).encode()+b'|'+line);v+=1
   assert v==vid
  else:raise RuntimeError('use neo_map for edges')
  g.stdin.close()
  assert z.wait()==g.wait()==0
 tmp.replace(f);f.with_suffix('.dense').touch()
 print(n,f.stat().st_size)
Path('neo_args').write_text('\n'.join(args)+'\n')
