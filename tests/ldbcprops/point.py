"""Equivalent SQL for exactly one vertex per VID. No planner switches or index hints."""
import pgquery
def point(a):
    t=pgquery.templates()[a]
    def single(field,alias,keys='*',cond=''):
        return f"cross join lateral (select {keys} from vertex where vid={field}{cond} limit 1) {alias}"
    def replace(k,v):
        nonlocal t
        assert k in t,k
        t=t.replace(k,v)
    if a=='IS1':replace('join vertex c on c.vid=x.neighbor and c.label_id=3',single('x.neighbor','c','id',' and label_id=3'))
    if a in ['V','VE','IS3']:replace('join vertex f on f.vid=x.neighbor',single('x.neighbor','f','id,firstname,lastname'))
    if a=='BN':replace('join vertex f on f.vid=b.neighbor',single('b.neighbor','f','firstname,lastname'))
    if a in ['IC11','W','WE']:
        replace('join vertex o on o.vid=x.neighbor and o.label_id=6',single('x.neighbor','o','vid',' and label_id=6'))
    if a=='IC11':
        replace('2,\'BOTH\',1))',"""2,'BOTH',1)), hits as materialized (
            select j.* from jobs j join friends x on x.neighbor=j.employee where j.started<$3)""")
        replace('from jobs j join friends x on x.neighbor=j.employee\n        join vertex f on f.vid=j.employee join vertex o on o.vid=j.company\n        where j.started<$3', 'from hits j '+single('j.employee','f','id,firstname,lastname')+' '+single('j.company','o','name'))
    if a=='IC1':
        replace('join vertex city on city.vid=x.neighbor',single('x.neighbor','city','name'))
        replace('join vertex o on o.vid=t.neighbor',single('t.neighbor','o','name'))
        replace('join vertex c on c.vid=l.neighbor',single('l.neighbor','c','name'))
    return t
