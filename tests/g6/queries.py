"""No query names, expected results or known VIDs are compiled into pgadj."""
import pgquery,point
root="(select vid from vertex where label_id=1 and id=$1)"
def baseline(key):
    if key=='BN':return f"""select count(*),coalesce(sum(length(f.value1)+length(f.value2)),0)
        from pgadj.bfs_text('social',{root},2,'BOTH',1,'firstname','lastname','batch') f"""
    return point.point(key)
def old(key):return baseline(key).replace('pgadj.', 'pgadj.prior_')
def suites():
    out={}
    for a in ('IC1','IS3','IS1','IC11','BN','BH'):
        out[a]={'g5':old(a)}
        for m in ('auto','direct','batch'):
            out[a][m]=query(a,m)
    out['BH']['wide']=query('BH','auto',stage='wide')
    out['IC1']['all_layers']=query('IC1','auto',False)
    return out
def query(a,mode='auto',candidates=True,stage=None):
    if a=='IS1':
        return f"""select n.firstName,n.lastName,n.birthday,n.locationIP,n.browserUsed,c.vertex_value,n.gender,n.creationDate
           from vertex n cross join lateral pgadj.expand_project('social',array[n.vid],'OUT',array[3],false,'id',null,null,'{mode}') c
           where n.label_id=1 and n.id=$1"""
    if a=='IS3':
        return f"""select x.vertex_value,x.value1,x.value2,x.edge_value
           from pgadj.expand_project('social',array[{root}],'BOTH',array[1],true,'id','firstname','lastname','{mode}') x
           order by x.edge_value desc,x.vertex_value"""
    if a=='BN':
        return f"""select count(*),coalesce(sum(length(f.value1)+length(f.value2)),0)
           from pgadj.bfs_text('social',{root},2,'BOTH',1,'firstname','lastname','{mode}') f"""
    if a=='BH' and stage!='wide':
        return f"""select count(*),coalesce(sum(f.vertex_value),0)::bigint
           from pgadj.bfs_vertex('social',{root},2,'BOTH',1,'creationdate',null,'{mode}') f"""
    if a=='BH':
        return f"""select count(*),coalesce(sum(f.vertex_value),0)::bigint
           from pgadj.bfs_project('social',{root},2,'BOTH',1,'creationdate',null,null,'{mode}') f"""
    if a=='IC11':
        q=f"""with companies as materialized (
              select x.neighbor as company, x.value1 as company_name from vertex c
              cross join lateral pgadj.expand_project('social',array[c.vid],'IN',array[6],false,null,'name',null,'{mode}') x
              where c.label_id=4 and c.name=$2)"""
        if stage=='companies':return q+" select * from companies"
        q+=f""", jobs as materialized (
              select w.source_vid as company,w.neighbor as employee,w.edge_value as started,
                     w.vertex_value as id,w.value1 as firstname,w.value2 as lastname
              from pgadj.expand_project('social',array(select company from companies),'IN',array[4],true,
                                        'id','firstname','lastname','{mode}') w
              where w.edge_value<$3)"""
        if stage=='jobs':return q+" select * from jobs"
        return q+f""", friends as materialized (select neighbor from pgadj.bfs_candidates('social',{root},2,'BOTH',1,
               array(select employee from jobs),2147483647))
              select j.id,j.firstname,j.lastname,o.company_name,j.started
              from jobs j join friends x on x.neighbor=j.employee join companies o on o.company=j.company
              order by j.started,j.id,o.company_name desc limit 10"""
    assert a=='IC1'
    fn=f"pgadj.bfs_candidates('social',{root},3,'BOTH',1,array(select vid from eligible),20)" if candidates else f"pgadj.bfs('social',{root},3,'BOTH',1)"
    q="with eligible as materialized (select * from vertex where label_id=1 and firstname=$2)"
    if stage=='bfs':return q+' select * from '+fn
    q+=f""", top as materialized (
        select p.*,b.distance from {fn} b join eligible p on p.vid=b.neighbor
        order by b.distance,p.lastname,p.id limit 20)"""
    if stage=='top':return q+' select * from top'
    q+=f""", links as materialized (
        select * from pgadj.expand_project('social',array(select vid from top),'OUT',array[3,5,4],
                                          true,null,'name',null,'{mode}'))"""
    if stage=='links':return q+' select * from links'
    q+=f""", locations as materialized (
        select * from pgadj.expand_project('social',array(select distinct neighbor from links where type_id in (4,5)),
                             'OUT',array[6],false,null,'name',null,'{mode}'))"""
    if stage=='locations':return q+' select * from locations'
    return q+""", organizations as (
        select t.source_vid,
           jsonb_agg(jsonb_build_array(t.value1,t.edge_value,c.value1)) filter(where t.type_id=5) as universities,
           jsonb_agg(jsonb_build_array(t.value1,t.edge_value,c.value1)) filter(where t.type_id=4) as employers
        from links t join locations c on c.source_vid=t.neighbor
        where t.type_id in (4,5) group by t.source_vid)
    select f.id,f.lastname,f.distance,f.birthday,f.creationdate,f.gender,f.browserused,f.locationip,
        string_to_array(f.email,';'),string_to_array(f.speaks,';'),city.value1,
        coalesce(o.universities,'[]'::jsonb),coalesce(o.employers,'[]'::jsonb)
    from top f join links city on city.source_vid=f.vid and city.type_id=3
    left join organizations o on o.source_vid=f.vid order by f.distance,f.lastname,f.id limit 20"""
