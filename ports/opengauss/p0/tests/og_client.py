"""GraphCrud transport for the patched mgbench Python worker."""
import ctypes as c
import json
import os
import time

from bench import DB, require


class DatabaseError(RuntimeError):
    def __init__(self, state, message):
        self.state = state
        super().__init__(message)


class OpenGaussClient(DB):
    def __init__(self, host=None, port=None):
        if port is not None:
            require(int(os.environ['PGPORT']) == int(port), 'PGPORT differs from benchmark')
        super().__init__('pgadj_graphcrud')
        lib = self.lib
        ptr, string, integer = c.c_void_p, c.c_char_p, c.c_int
        for name, restype, args in (
                ('PQexecParams', ptr, [ptr, string, integer, ptr, c.POINTER(string), ptr, ptr, integer]),
                ('PQresultErrorField', string, [ptr, integer]),
                ('PQgetisnull', integer, [ptr, integer, integer])):
            fn = getattr(lib, name)
            fn.argtypes, fn.restype = args, restype

    def fetch(self, query, params):
        from paired import CASES
        return self.fetch_params(query, params, query == CASES['RL'])

    def fetch_params(self, query, params, top20=False):
        # Also usable by standalone CRUD probes without a built mgbench.
        cols = b'dst bigint, ts bigint' if top20 else b'v bigint'
        sql = b"SELECT * FROM pgadj.cypher('lb',$1::text,$2::jsonb) AS t(" + cols + b")"
        args = (c.c_char_p * 2)(query.encode(), json.dumps(params).encode())
        lib = self.lib
        res = lib.PQexecParams(self.conn, sql, 2, None, args, None, None, 0)
        try:
            if not res or lib.PQresultStatus(res) != 2:
                code = lib.PQresultErrorField(res, ord('C')) if res else None
                raise DatabaseError(code, self.error())
            return [tuple(None if lib.PQgetisnull(res, i, j) else int(lib.PQgetvalue(res, i, j))
                          for j in range(lib.PQnfields(res))) for i in range(lib.PQntuples(res))]
        finally:
            if res:
                lib.PQclear(res)

    def execute(self, query, params, max_attempts):
        from paired import check
        start = time.perf_counter()
        for attempt in range(max_attempts):
            try:
                check(query, params, self.fetch(query, params))
                return (time.perf_counter()-start)*1000, attempt
            except DatabaseError as e:
                if e.state not in (b'40001', b'40P01') or attempt+1 == max_attempts:
                    raise
                time.sleep(.001*(attempt+1))
