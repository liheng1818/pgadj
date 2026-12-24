"""Reuse the G6 final SQL verbatim. Only substitute the DSO or final hop policy."""
import importlib.util
sp=importlib.util.spec_from_file_location('g6_queries','../g6/queries.py')
g6=importlib.util.module_from_spec(sp);sp.loader.exec_module(g6)
def query(a,mode='g7',stage=None):
    q=g6.query(a,stage=stage)
    if mode=='g7':return q
    if mode=='g6':return q.replace('pgadj.','pgadj.prior_')
    assert mode in ('forward','meet','auto') and a in ('IC1','IC11')
    old='array(select vid from eligible),20)' if a=='IC1' else 'array(select employee from jobs),2147483647)'
    assert q.count(old)==1
    return q.replace(old,old[:-1]+",'"+mode+"')")
def suites():
    return {a:{k:query(a,k) for k in (['g6','g7','forward','meet','auto'] if a in ('IC1','IC11') else ['g6','g7'])}
        for a in ['IC1','IS3','IS1','IC11','BN','BH']}
