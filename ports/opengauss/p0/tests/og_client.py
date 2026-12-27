"""libpq helpers for P4 correctness tests."""
import ctypes as c
import json

from test_db import DB


class DatabaseError(RuntimeError):
    def __init__(self, state, message):
        self.state = state
        super().__init__(message)


class OpenGaussClient(DB):
    def __init__(self):
        super().__init__('pgadj_regression')
        lib = self.lib
        ptr, string, integer = c.c_void_p, c.c_char_p, c.c_int
        for name, restype, args in (
                ('PQexecParams', ptr, [ptr, string, integer, ptr, c.POINTER(string), ptr, ptr, integer]),
                ('PQresultErrorField', string, [ptr, integer]),
                ('PQgetisnull', integer, [ptr, integer, integer])):
            fn = getattr(lib, name)
            fn.argtypes, fn.restype = args, restype

    def fetch_params(self, query, params):
        sql = b"SELECT * FROM pgadj.cypher('lb',$1::text,$2::jsonb) AS t(v bigint)"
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
