"""P4-0 fixture helpers. All graph operations take business keys, never a saved TID."""
import csv
import json
from pathlib import Path

from lifecycle import graph, require
from og_client import OpenGaussClient

with (Path(__file__).resolve().parents[4] / 'benchmarks/cypher/crud/cases.tsv').open() as f:
    CASES = dict(csv.reader(f, delimiter='\t'))
TABLES = ('edge', 'x1', 'xd', 'dense', 'person')


def report(**obj):
    print(json.dumps(obj, sort_keys=True), flush=True)


def profile(db):
    version = db.one('SELECT version()')
    require('opengauss' in version.lower() and '7.0.0' in version, version)
    cols = db.query("SELECT attname FROM pg_attribute WHERE attrelid='pgadj_p0.edge'::regclass "
                    "AND attnum>0 AND NOT attisdropped ORDER BY attnum")
    mode = 'A' if ('eid',) in cols else 'B'
    if mode == 'B':
        require(not db.query("SELECT 1 FROM pg_index WHERE indrelid='pgadj_p0.edge'::regclass"),
                'B should have no edge indexes')
        require(db.one("SELECT count(*) FROM pg_class c JOIN pg_namespace n ON n.oid=c.relnamespace "
                       "WHERE n.nspname='pgadj_p0' AND c.relname='cypher_eid'") == '0', 'B has sequence')
    return mode


class Session(OpenGaussClient):
    def op(self, name, **params):
        return [v[0] for v in self.fetch_params(CASES[name], params)]

    def expect(self, name, s, t, result, v=0):
        actual = self.op(name, s=s, t=t, v=v)
        require(sorted(actual) == sorted(result), f'{name} {s}->{t}: {actual} != {result}')

    def nodes(self, n):
        # Keep setup out of the timed queries.
        for start in range(1, n+1, 100):
            end = min(start+99, n)
            count = self.one("SELECT count(pgadj_p0.create_person(i,'V')) "
                             f"FROM generate_series({start},{end}) i")
            require(int(count) == end-start+1, 'incomplete vertex setup')

    def verify(self, expected=None):
        self.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
        try:
            graph(self)
            if expected is not None:
                result = self.query('SELECT s.kid,t.kid,e.ts FROM pgadj_p0.edge e '
                                    'JOIN pgadj_p0.person s ON s.x1ref=e.src '
                                    'JOIN pgadj_p0.person t ON t.x1ref=e.dst WHERE e.rel_type=7')
                require(sorted(tuple(map(int,r)) for r in result) == sorted(expected), 'edge model differs')
        finally:
            self.query('ROLLBACK')

    def clear_fixture(self):
        # Only for data created by the caller in a dedicated, initially empty DB.
        self.query('TRUNCATE ' + ','.join('pgadj_p0.' + t for t in TABLES))

    def check_empty(self):
        for table in TABLES:
            require(self.one('SELECT count(*) FROM pgadj_p0.' + table) == '0',
                    'requires a fresh, private test DB: ' + table)
