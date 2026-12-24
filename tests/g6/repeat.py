"""Independent recheck, never pooled with the original 48 rounds."""
from analyze import *
def recheck():
    rows=[]
    work=read(Path('../g1/results/work.json'))
    for g in range(2):
        y=read(R/f'repeat{g}.json');x=read(R/f'topo{g}.json')
        assert len(y['rounds'])==172 and y['graph']==g
        assert y['begin']['memory.events']==y['end']['memory.events']
        assert y['queries']==[q for q,e in zip(x['queries'],work) if e['query'] in ('G1','G3')]
        mat=np.zeros((160,10,2))
        for z in y['rounds']:
            assert len(z['obs'])==len({(i,j) for i,j,t in z['obs']})==20
            if z['phase']=='main':
                for i,j,t in z['obs']:mat[z['rep'],i,j]=t/1e6
        assert mat.min()>0
        for ix,name in enumerate(['G1','G3']):
            arr=mat[:,5*ix:5*ix+5]
            a,b=stat(arr);bt=boots(arr);lo,hi=ci(100*(bt[:,1]/bt[:,0]-1))
            rows.append(dict(graph=['KNOWS','MIX'][g],query=name,g5=a,g6=b,change_pct=100*(b/a-1),lo=lo,hi=hi))
    tab('repeat',rows)
    return rows
if __name__=='__main__':print(recheck())
