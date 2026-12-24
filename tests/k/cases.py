"""Deterministic disjoint write inputs on top of an SF1 database."""
import json,random,subprocess,hashlib,os
from pathlib import Path
N=9
WARM=2
D={
    'EU3':2,'EU4':24,'EU5':160,'EU6':256,
    'ED1':2,'ED2':24,'ED3':160,'ED4':150,'ED5':12,'ED6':1025,
    'VD1':0,'VD2':2,'VD3':16,'VD4':80,'VD5':160,'VD6':1025}
B={'EU6':64,'ED4':60,'ED5':10,'ED6':512}
P=[('birthday','birthday'),('ip','locationIP'),('ts','creationDate'),
   ('fn','firstName'),('ln','lastName'),('content','content')]
KEYS=[g+str(i) for g in ['VU','EU','ED','VD'] for i in range(1,7)]
def build():
    def lines(table,count):
        f=Path(os.environ.get('SF1_DIR','neo/input'))/(table+'.csv.zst')
        with subprocess.Popen(['zstd','-dc',str(f)],stdout=subprocess.PIPE,stderr=subprocess.DEVNULL) as z:
            z.stdout.readline()
            rows=[z.stdout.readline().decode().strip().split('|') for _ in range(count)]
            z.stdout.close()
            return rows
    person=lines('Person',N*5)
    comments=lines('Comment',N)
    knows=lines('Person_knows_Person',N)
    likes=lines('Person_likes_Post',N)
    m=json.loads(Path('neo/manifest.json').read_text())
    offset=0
    for item in Path('neo/layout').read_text().splitlines():
        k,a,b,name=item.split()
        if name=='Person_likes_Post':break
        if int(k):offset+=m[name]['rows']
    out=[]
    v=3181724;e=17256038
    for j in range(N):
        order=KEYS.copy()
        random.Random(732+j).shuffle(order)
        for name in order:
            x=dict(key=name,round=j,count=1)
            i=int(name[2:])-1
            if name.startswith('VU'):
                row=person[j*5+i] if i<5 else comments[j]
                x.update(vid=j*5+i+1 if i<5 else m['Person']['rows']+m['Post']['rows']+j+1,
                         id=int(row[0]),label='Person' if i<5 else 'Comment',pg=P[i][0],neo=P[i][1],
                         value=[int(row[4])+1 if i<5 else 0,'2001:db8::'+str(j),1600000000000+j,
                          'Q'*len(row[1].encode()),'L'*512,hashlib.shake_256(str(j).encode()).hexdigest(6144)][i])
            elif name in ('EU1','EU2'):
                a,b,t=(likes if i==0 else knows)[j]
                x.update(eid=(offset if i==0 else 0)+j+1,src=int(a),dst=int(b),label='Post' if i==0 else 'Person',
                         rel='LIKES' if i==0 else 'KNOWS',pg='memo' if i==0 else 'ts',neo='memo' if i==0 else 'creationDate',
                         value=('sample'+str(j)) if i==0 else int(t)+1)
            else:
                degree=D[name]
                x.update(vid=v+1,eid=e+1,degree=degree,count=B.get(name,1),pg='ts',neo='creationDate',value=1710000000000+j)
                v+=degree+1;e+=degree
            out.append(x)
    return out
def key(cases):
    return hashlib.sha256(json.dumps(cases,sort_keys=True).encode()).hexdigest()
def fixture(cases):
    vs=[];es=[]
    for x in cases:
        if 'degree' in x:
            a=x['vid']
            vs.extend(range(a,a+x['degree']+1))
            es.extend((a,a+j+1,x['eid']+j) for j in range(x['degree']))
    return vs,es
if __name__=='__main__':
    a=build()
    print(key(a),list(map(len,fixture(a))),max(fixture(a)[0]))
    print([x['eid'] for x in a if x['key']=='EU1'])
