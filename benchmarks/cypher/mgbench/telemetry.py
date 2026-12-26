"""Linux process accounting for the fresh instances started by run.sh."""
from pathlib import Path
import os
import time

import psycopg2

CLOCK=os.sysconf('SC_CLK_TCK')


def processes(root):
    seen=set()
    pending=[root]
    while pending:
        pid=pending.pop()
        if pid in seen:
            continue
        seen.add(pid)
        path=Path('/proc',pid)
        try:
            values=(path/'stat').read_text().rsplit(')',1)[1].split()
            usage=dict(line.split(': ') for line in (path/'io').read_text().splitlines())
            # Peak of sampled aggregate RSS. Shared pages may be counted repeatedly.
            yield pid,(int(values[11])+int(values[12]))/CLOCK,int(values[21])*os.sysconf('SC_PAGE_SIZE'),int(
                usage['read_bytes']),int(usage['write_bytes'])
            pending.extend((path/'task'/pid/'children').read_text().split())
        except (FileNotFoundError,PermissionError,ProcessLookupError,KeyError):
            continue


class Meter:
    def __init__(self,vendor):
        self.pid=Path('pg/postmaster.pid' if vendor=='pgadj' else 'neo/run/neo4j.pid').read_text().splitlines()[0]
        self.db=None
        if vendor=='pgadj':
            self.db=psycopg2.connect()
            self.db.autocommit=True
            self.cur=self.db.cursor()
            self.initial=self.wal()
        self.first={}
        self.last={}
        self.peak=0
        self.timeline=[]
        self.started=time.perf_counter()
        self.sample(0)

    def wal(self):
        self.cur.execute("SELECT pg_wal_lsn_diff(pg_current_wal_insert_lsn(),'0/0')")
        return int(self.cur.fetchone()[0])

    def sample(self,count):
        rows=list(processes(self.pid))
        for pid,cpu,rss,r,w in rows:
            self.first.setdefault(pid,(cpu,r,w))
            self.last[pid]=(cpu,r,w)
        rss=sum(t[2] for t in rows)
        self.peak=max(self.peak,rss)
        self.timeline.append(dict(seconds=time.perf_counter()-self.started,completed=count,
                                  rss_bytes=rss,processes=len(rows)))

    def finish(self,count):
        self.sample(count)
        if not self.last:
            return {'available':False}
        delta=[sum(max(0,row[i]-self.first[p][i]) for p,row in self.last.items()) for i in range(3)]
        return dict(available=True,cpu_seconds=delta[0],rss_peak_sampled=self.peak,
                    read_bytes=delta[1],write_bytes=delta[2],samples=self.timeline,
                    wal_bytes=self.wal()-self.initial if self.db else None)

    def close(self):
        if self.db:
            self.db.close()
