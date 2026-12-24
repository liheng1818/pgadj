def templates():
    q={}
    root="(select vid from vertex where label_id=1 and id=$1)"
    q['IS1']="""select n.firstName,n.lastName,n.birthday,n.locationIP,n.browserUsed,c.id,n.gender,n.creationDate
    from vertex n cross join lateral pgadj.walk('social',n.vid,'OUT',3) x
    join vertex c on c.vid=x.neighbor and c.label_id=3
    where n.label_id=1 and n.id=$1"""
    q['IS3']=f"""select f.id,f.firstName,f.lastName,x.edge_value
    from pgadj.walk_property('social',{root},'BOTH',1) x
    join vertex f on f.vid=x.neighbor order by x.edge_value desc,f.id"""
    def rel(k):
        return f"""coalesce((select jsonb_agg(jsonb_build_array(o.name,t.edge_value,c.name))
            from pgadj.walk_property('social',f.vid,'OUT',{k}) t
            join vertex o on o.vid=t.neighbor
            cross join lateral pgadj.walk('social',t.neighbor,'OUT',6) l
            join vertex c on c.vid=l.neighbor),'[]'::jsonb)"""
    q['IC1']=f"""with top as materialized (
        select p.*,b.distance from pgadj.bfs('social',{root},3,'BOTH',1) b
        join vertex p on p.vid=b.neighbor and p.label_id=1
        where p.firstName=$2 order by b.distance,p.lastname,p.id limit 20)
    select f.id,f.lastname,f.distance,f.birthday,f.creationdate,f.gender,f.browserused,f.locationip,
        string_to_array(f.email,';'),string_to_array(f.speaks,';'),city.name,{rel(5)},{rel(4)}
    from top f cross join lateral pgadj.walk('social',f.vid,'OUT',3) x
    join vertex city on city.vid=x.neighbor order by f.distance,f.lastname,f.id limit 20"""
    def employers(country,props):
        fn='walk_property' if props else 'walk'
        return f"""companies as materialized (
            select x.neighbor as company from vertex c
            cross join lateral pgadj.walk('social',c.vid,'IN',6) x
            join vertex o on o.vid=x.neighbor and o.label_id=6
            where c.label_id=4 and c.name={country}),
        jobs as materialized (
            select c.company,w.neighbor as employee,{ 'w.edge_value' if props else '0' } as started
            from companies c cross join lateral pgadj.{fn}('social',c.company,'IN',4) w)"""
    q['IC11']=f"""with {employers('$2',True)}, friends as materialized (
        select neighbor from pgadj.bfs('social',{root},2,'BOTH',1))
        select f.id,f.firstname,f.lastname,o.name,j.started
        from jobs j join friends x on x.neighbor=j.employee
        join vertex f on f.vid=j.employee join vertex o on o.vid=j.company
        where j.started<$3 order by j.started,f.id,o.name desc limit 10"""
    for a in ['T','V','E','VE']:
        fn='walk_property' if 'E' in a else 'walk'
        proj='coalesce(sum(length(f.firstName)+length(f.lastName)),0)' if 'V' in a else '0'
        edge='coalesce(sum(x.edge_value),0)::bigint' if 'E' in a else '0'
        join='join vertex f on f.vid=x.neighbor' if 'V' in a else ''
        q[a]=f"select count(*),{proj},{edge} from pgadj.{fn}('social',{root},'BOTH',1) x {join}"
    for a,v in [('B','0'),('BH','coalesce(sum(b.vertex_value),0)::bigint'),('BN','coalesce(sum(length(f.firstName)+length(f.lastName)),0)')]:
        fn='bfs_vertex' if a=='BH' else 'bfs'
        join='join vertex f on f.vid=b.neighbor' if a=='BN' else ''
        q[a]=f"select count(*),{v} from pgadj.{fn}('social',{root},2,'BOTH',1) b {join}"
    for a,v in [('W','0'),('WE','coalesce(sum(started),0)::bigint')]:
        q[a]=f"with {employers('$1',a=='WE')} select count(*),{v} from jobs"
    return q
def vals(a,x):
    return tuple(x[k] for k in {'IC1':['personId','firstName'],'IC11':['personId','countryName','workFromYear'],'W':['countryName'],'WE':['countryName']}.get(a,['personId']))
