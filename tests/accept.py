"""Destructive tests are scoped to a newly initdb'd private cluster in build/."""
from pathlib import Path
import json, os, subprocess, threading, time
import psycopg2

root=Path.cwd().resolve()
host=Path(os.environ['PGHOST']).resolve()
data=Path(os.environ['PGDATA']).resolve()
assert __debug__ and host.parent==root/'build' and host.name.startswith('a-') and data==host/'data'
ctl=host/'usr/lib/postgresql/18/bin/pg_ctl'
log=host/'log'
assert ctl.is_file() and os.environ['PGDATABASE']=='postgres'
out=root/'results'
out.mkdir(exist_ok=True)
events={}
def note(key,**fields):
    events.setdefault(key,[]).append(fields)
    (root/'build/progress.json').write_text(json.dumps(events,indent=2,ensure_ascii=False))
    print(key, str(fields)[:310],flush=True)

def connect():
    c=psycopg2.connect('',connect_timeout=8)
    c.autocommit=True
    with c.cursor() as cur:
        cur.execute("select current_setting('data_directory'),current_setting('listen_addresses'), current_setting('server_version_num')::int")
        p,s,v=cur.fetchone()
        assert Path(p)==data and not s and 180000<=v<190000
        cur.execute("set statement_timeout='30s';set lock_timeout='5s'")
    return c
db=connect()
def rows(sql,args=None,con=None):
    with (con or db).cursor() as c:
        c.execute(sql,args)
        return c.fetchall() if c.description else []
def val(sql,args=None,con=None):
    r=rows(sql,args,con)
    assert len(r)==1 and len(r[0])==1,(sql,r)
    return r[0][0]
def reject(key,sql,codes,con=None):
    try:rows(sql,con=con)
    except psycopg2.Error as e:
        if e.pgcode not in codes: raise
        note(key,command=sql,sqlstate=e.pgcode,reason=e.diag.message_primary)
    else:raise AssertionError('unexpected success '+sql)
def recheck():
    assert rows("select vid,label_id,prop from vertex order by 1")==[(1,1,'x'),(2,1,'y')]
    assert rows("select * from edge")==[(1,1,2,1)]
def status(con=None):
    return val("select pgadj.graph_status('social')",con=con)
def members():
    return val('select to_jsonb(r) from pgadj.registry r')
def objects():
    return rows("""select c.oid::int,c.relname,a.amname,c.relfilenode::int,pg_relation_filepath(c.oid),pg_relation_size(c.oid)
       from pg_class c join pg_am a on c.relam=a.oid where a.amname in ('pgadj_bind','pgadj_store') order by c.oid""")
def cluster(mode):
    global db
    if not db.closed:db.close()
    assert host.parent==root/'build' and data==host/'data'
    subprocess.run([ctl,'-w','-D',data,'stop','-m',mode],check=True,stdout=subprocess.DEVNULL,timeout=50)
    if mode=='fast':
        check=subprocess.check_output([ctl.with_name('pg_checksums'),'--check','-D',data],text=True,timeout=90)
        assert 'Bad checksums:' in check and int(check.split('Bad checksums:')[1].split()[0])==0
        note('A12',on_disk=check.strip().splitlines(),stores='three segmented relations still present')
    offset=log.stat().st_size
    subprocess.run([ctl,'-w','-D',data,'start','-l',log],check=True,stdout=subprocess.DEVNULL,timeout=60)
    db=connect()
    if mode=='immediate':
        s=log.read_text()[offset:]
        assert 'redo starts at' in s and 'redo done at' in s,s[-2000:]
        return [l.split('LOG:')[-1].strip() for l in s.splitlines() if 'redo starts at' in l or 'redo done at' in l]
def inventory():
    r=members(); obj=objects()
    assert len(obj)==5 and len({x[3] for x in obj})==5
    assert {x[0] for x in obj}=={int(r[k]) for k in ('node','rxd','dense','vi','ei')}
    assert sum(x[2]=='pgadj_store' for x in obj)==3
    return obj
def a01():
    settings=dict(rows("select name,setting from pg_settings where name in ('server_version','block_size','segment_size','data_checksums','fsync','full_page_writes','synchronous_commit','autovacuum')"))
    assert settings['block_size']=='8192' and all(settings[k]=='on' for k in ('data_checksums','fsync','full_page_writes','synchronous_commit','autovacuum'))
    rows(Path('tests/fixture.sql').read_text())
    s=val("select pgadj.create_graph_index('social','vertex','edge')")
    obj=inventory()
    assert all(x[5]==8192 for x in obj)
    assert s['node_bytes']==80 and s['edge_bytes']==16 and s['layout']=='C32' and not s['coverage']
    assert s['build_vertex_roots']==2 and s['build_edge_roots']==1 and status()==s
    reg=members()
    assert rows('select indexrelid::int,indrelid::int from pg_index,pgadj.registry where indexrelid in (vi,ei) order by 1')==[(int(reg[i]),int(reg[h])) for i,h in [('vi','v'),('ei','e')]]
    n=val("""select count(*) from pg_depend,pgadj.registry where classid='pg_class'::regclass and refclassid=classid
       and objid in (node,rxd,dense) and refobjid in (vi,ei) and deptype='n'""")
    assert n==6
    recheck()
    note('A01',settings=settings,objects=obj,bindings=reg['file_ids'][:4],status=s,dependencies=n)
def a06():
    old=status()
    names=['pgadj.'+r[1] for r in inventory() if r[2]=='pgadj_store']
    rows('create role unpriv; grant select on vertex,edge to unpriv; set role unpriv')
    recheck()
    for n in names: reject('A06','select * from '+n,{'42501'})
    rows('reset role; grant usage on schema pgadj to unpriv; set role unpriv')
    reject('A06',"select pgadj.graph_status('social')",{'42501'})
    for n in names: reject('A06','select * from '+n,{'42501'})
    rows('reset role')
    for n in names:
        for op in ('select * from '+n,'insert into '+n+' values(42)','create index on '+n+'(marker)'):
            reject('A06',op,{'0A000'})
        rows('analyze '+n)
        rows('vacuum '+n)
        rows('alter table '+n+' set (autovacuum_vacuum_insert_threshold=0,autovacuum_vacuum_insert_scale_factor=0,autovacuum_analyze_threshold=0,autovacuum_analyze_scale_factor=0)')
        rows("select pgadj.test_notify(%s::regclass)",(n,))
    rows('select pg_stat_force_next_flush()')
    until=time.monotonic()+23
    while True:
        stats=rows("""select relname,vacuum_count,analyze_count,autovacuum_count,autoanalyze_count
            from pg_stat_all_tables,pgadj.registry where relid in (node,rxd,dense) order by 1""")
        if len(stats)==3 and all(min(x[1:])>=1 for x in stats):break
        if time.monotonic()>until:raise AssertionError(('worker timeout',stats,log.read_text()[-1000:]))
        time.sleep(.45)
    assert status()==old
    evidence=[l.split('LOG:')[-1].strip() for l in log.read_text().splitlines() if 'pgadj maintenance' in l]
    assert len({p for p in evidence if 'auto=1' in p})>=6,evidence
    note('A06',columns=['store','manual_vacuum','manual_analyze','autovacuum','autoanalyze'],stats=stats,worker=evidence,stimulus='test-only PG stats notification, actual autovacuum workers')
def a05():
    rows("prepare checkold as select pgadj.graph_status('social')")
    good=val('execute checkold')
    for table in ('vertex','edge'):
        for stmt in ['insert into '+table+' default values','update '+table+' set '+('prop=prop' if table=='vertex' else 'type_id=type_id'),'delete from '+table,'truncate '+table+' cascade','alter table '+table+' disable trigger all','drop trigger pgadj_frozen on '+table]:
            reject('A05',stmt,{'55000'})
    rows("set session_replication_role='replica'")
    reject('A05','update vertex set prop=prop',{'55000'})
    rows("reset session_replication_role")
    for fault in ['generation=generation+100','node=0','rxd=dense','file_ids[1]=0']:
        rows('begin')
        rows('update pgadj.registry set '+fault)
        reject('A05','execute checkold',{'55000'})
        rows('rollback')
        assert val('execute checkold')==good
        note('A05',simulated=fault,restored=True)
    recheck()
def a04():
    s=status()
    r=members()
    for stmt in ('reindex index pgadj_v_'+str(s['generation']),'reindex index pgadj_e_'+str(s['generation']),
      'reindex table vertex','truncate edge','cluster vertex using vertex_pkey','vacuum full edge',
      'drop table vertex cascade','drop table edge cascade','drop table pgadj.node_'+str(s['generation'])+' cascade',
      'alter table vertex add column extra int','alter table edge rename type_id to kind'):
        reject('A04',stmt,{'55000'})
        assert status()==s
        recheck()
    for n in ['node','rxd','dense']:
        name=val('select '+n+'::regclass::text from pgadj.registry')
        reject('A12','truncate '+name,{'55000'})
        reject('A12','alter table '+name+' disable trigger pgadj_no_truncate',{'55000'})
        assert status()==s
    nxt=val("select pgadj.rebuild_graph('social')")
    assert nxt['generation']!=s['generation'] and nxt['id']==s['id'] and val('execute checkold')==nxt
    assert not set(r['file_ids'][2:]).intersection(members()['file_ids'][2:])
    note('A04',old=s,new=nxt,old_prepared_plan_reopened=True)
def a02():
    old=status()
    paths={j:val("select pg_relation_filepath(%s) from pgadj.registry"%j) for j in ['node','rxd','dense']}
    def check_one(j,role,write):
        sig=val("select pgadj.test_boundary("+j+",graph_id,generation,%s,%s) from pgadj.registry",(role,write))
        assert sig==3000000*role+3*131072
        return sig
    def meta(j):
        return val("select pg_relation_size("+j+") from pgadj.registry")
    for role,j in enumerate(paths,1):
        before=[meta(k) for k in paths]
        sig=check_one(j,role,True)
        after=[meta(k) for k in paths]
        before[role-1]=131074*8192
        assert before==after and status()==old
        for i,k in enumerate(paths,1):
            if i<=role:check_one(k,i,False)
        stats=[(data/(paths[j]+suf)).stat() for suf in ('','.1')]
        assert [x.st_size for x in stats]==[2**30,16384]
        note('A02',store=j,path=paths[j],sizes=after,marker_sum=sig,allocation=[x.st_blocks*512 for x in stats],blocks=[131071,131072,131073],sparse=True)
    rows('checkpoint')
    cluster('fast')
    for i,k in enumerate(paths,1):check_one(k,i,False)
    assert status()==old
    note('A02',restart='all nine markers re-read after checkpoint and server restart')
    val("select pgadj.rebuild_graph('social')")
    rows('checkpoint')
    assert all(not (data/(p+'.1')).exists() for p in paths.values())
    note('A02',reclaimed=True)
def a07():
    """A reader's relation locks keep the recorded generation alive."""
    reader=connect()
    writer=connect()
    rows("prepare reader_status as select pgadj.graph_status('social')",con=reader)
    rows("begin isolation level repeatable read",con=reader)
    old=val('execute reader_status',con=reader)
    rows("set lock_timeout='300ms'",con=writer)
    reject('A07',"select pgadj.rebuild_graph('social')",{'55P03'},writer)
    assert old==val('execute reader_status',con=reader)
    rows('commit',con=reader)
    nxt=val("select pgadj.rebuild_graph('social')",con=writer)
    assert old['generation']!=nxt['generation'] and val('execute reader_status',con=reader)==nxt
    note('A07',held_generation=old['generation'],after_commit=nxt['generation'],writer='blocked then succeeded')
    reader.close();writer.close()

def a08():
    old=status()
    reject('A08',"select pgadj.create_graph_index('duplicate','vertex','edge')",{'P0001'})
    reject('A08',"create index rogue on vertex using pgadj_bind(vid,label_id)",{'55000'})
    rows('begin; savepoint a')
    for n in ['node','rxd','dense']:
        name=val('select '+n+'::regclass::text from pgadj.registry')
        reject('A12','truncate '+name,{'55000'})
        reject('A12','alter table '+name+' disable trigger pgadj_no_truncate',{'55000'})
        assert status()==s
    nxt=val("select pgadj.rebuild_graph('social')")
    rows('rollback to a')
    assert old==status()
    rows('commit')
    rows('vacuum vertex');rows('vacuum edge')
    recheck()
    assert old==status() and old['generation']!=nxt['generation']
    note('A08',subtransaction='rebuild rolled back',heap_vacuum='unchanged',old=old['generation'])

def _file_rows():
    # Detect possible files left without PG catalog entries. Never unlink them.
    d=data/'base'/str(val("select oid::int from pg_database where datname=current_database()"))
    return {p.name:p.stat().st_size for p in d.iterdir() if p.name.isdigit()}
def a03():
    create="select pgadj.create_graph_index('social','vertex','edge')"
    rebuild="select pgadj.rebuild_graph('social')"
    drop="select pgadj.drop_graph_index('social')"
    old=status()
    for action in [rebuild,drop]:
        rows('begin')
        rows(action)
        rows('rollback')
        assert old==status()
        recheck()
        note('A03',rollback=action,state='same generation')
    rows(drop)
    assert not objects()
    recheck()
    rows("begin")
    val(create)
    paths=[data/o[4] for o in inventory()]
    rows("rollback");rows("checkpoint")
    assert not objects() and not any(p.exists() for p in paths)
    note('A03',rollback='create',removed=len(paths))
    rows("""create function public.pause_before_publish() returns trigger language plpgsql as $body$
        begin if current_setting('stagea.pause',true)='yes' then perform pg_sleep(60); end if;
        return new; end $body$;
        create trigger pause_publish before insert on pgadj.registry for each row
        execute function public.pause_before_publish();""")
    for action,stage in [(create,'partial'),(create,'create'),(rebuild,'replace'),(drop,'drop')]:
        rows('checkpoint')
        before=_file_rows()
        old=status() if stage not in ('partial','create') else None
        dying=connect()
        rows("set statement_timeout='90s'; set stagea.pause='yes';begin",con=dying)
        if stage=='partial':
            rows("set pgadj.pause_node='on';create table unrelated_uncommitted(n int);insert into unrelated_uncommitted values(1)",con=dying)
            unrelated=val("select pg_relation_filenode('unrelated_uncommitted')::text",con=dying)
        pid=dying.get_backend_pid()
        errors=[]
        def issue():
            try:rows(action,con=dying)
            except psycopg2.Error as e:errors.append(type(e).__name__)
        t=threading.Thread(target=issue,daemon=True);t.start()
        deadline=time.monotonic()+8
        while True:
            state=rows("select state,wait_event from pg_stat_activity where pid=%s",(pid,))[0]
            if (stage=='drop' and state[0]=='idle in transaction') or (stage!='drop' and state[1]=='PgSleep'):break
            if time.monotonic()>deadline or errors:raise AssertionError((state,errors,log.read_text()[-1400:]))
            time.sleep(.05)
        # Flush the DDL's WAL prefix using a separate, committed transaction.
        rows("select pg_logical_emit_message(true,'pgadj_a','flush')")
        newfiles=set(_file_rows())-set(before)
        redo=cluster('immediate')
        t.join(3);dying.close()
        recheck()
        rows('checkpoint')
        if old:
            assert status()==old
            inventory()
        else:
            assert not objects() and not rows('select * from pgadj.registry')
        disk=_file_rows()
        residue={s:disk[s] for s in newfiles if s in disk}
        note('A03',crash=stage,wait_event=state,redo=redo,restored=old and old['generation'],
             unpublished_files=len(newfiles),remaining_after_checkpoint=residue)
        if stage!='drop':
            candidates=rows("select * from pgadj.recover_unpublished()")
            note('A09',stage=stage,dry_run=candidates)
            want=3 if stage=='partial' else 5
            if stage=='partial':
                assert unrelated in residue and unrelated not in {str(x[1]) for x in candidates}
                del residue[unrelated]
            assert len(candidates)==want and {str(x[1]) for x in candidates}==set(residue)
            assert all(not r[3] for r in candidates)
            rows("begin")
            scheduled=rows("select * from pgadj.recover_unpublished(true)")
            rows("rollback")
            assert len(scheduled)==want and all(r[3] for r in scheduled)
            assert rows("select * from pgadj.recover_unpublished()")==candidates
            assert rows("select * from pgadj.recover_unpublished(true)")==scheduled
            rows("checkpoint")
            assert not (set(_file_rows()) & set(residue))
            assert not rows("select * from pgadj.recover_unpublished(true)")
            note('A09',stage=stage,rollback_preserves=True,reclaimed=len(candidates),repeat=0)
            if stage=='partial':
                assert unrelated in _file_rows()
                note('A10',other_heap_left_untouched=True,partial_build_files=want)
            if old:assert status()==old
        if stage=='create':old=val(create)
    old=status()
    committed=val(rebuild)
    assert committed['generation']!=old['generation']
    redo=cluster('immediate')
    assert status()==committed
    inventory();recheck()
    note('A03',crash='after coordinated commit',redo=redo,recovered=status())
    other=connect()
    reject('A10','select * from pgadj.recover_unpublished(true)',{'55000'})
    other.close()
    rows('set role unpriv')
    reject('A10','select * from pgadj.recover_unpublished(true)',{'42501'})
    rows('reset role')
    assert not rows('select * from pgadj.recover_unpublished()')
    assert status()==committed
    rows("drop trigger pause_publish on pgadj.registry; drop function public.pause_before_publish()")
    rows(drop)
    recheck()
    assert not objects()
    rows("update vertex set prop='ok' where vid=1; delete from edge")
    assert val("select prop from vertex where vid=1")=='ok'
    note('A03',drop='all five objects gone; both heaps writable')
if __name__=='__main__':
    a01();a06();a05();a04();a02();a07();a08();a03()
    assert set(events)=={f'A{i:02}' for i in range(1,11)}|{'A12'}
    rows("drop extension pgadj cascade")
    assert val("select count(*) from vertex")==2
    assert val("select count(*) from pg_am where amname in ('pgadj_bind','pgadj_store')")==0
    note('A08',extension_cleanup='complete')
    (root/'build/passed.json').write_text(json.dumps(events,indent=2,ensure_ascii=False))
    db.close()
