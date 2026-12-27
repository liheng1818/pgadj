"""Shared libpq session for physical storage regression tests."""
import ctypes as c
import os
from pathlib import Path


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def client_lib():
    # Use the openGauss client, including its authentication protocol.
    lib = c.CDLL(str(Path(os.environ['GAUSSHOME']) / 'lib/libpq.so'))
    ptr, string, num = c.c_void_p, c.c_char_p, c.c_int
    for name, restype, args in [
        ('PQconnectdbParams', ptr, [c.POINTER(string), c.POINTER(string), num]), ('PQstatus', num, [ptr]),
        ('PQerrorMessage', string, [ptr]), ('PQexec', ptr, [ptr, string]),
        ('PQresultStatus', num, [ptr]), ('PQntuples', num, [ptr]),
        ('PQnfields', num, [ptr]), ('PQgetvalue', string, [ptr, num, num]),
        ('PQclear', None, [ptr]), ('PQfinish', None, [ptr])
    ]:
        func = getattr(lib, name)
        func.argtypes, func.restype = args, restype
    return lib


class DB:
    def __init__(self, app='pgadj_p0_monitor'):
        self.lib = client_lib()
        # Some openGauss clients do not read PGPASSWORD automatically.
        params = {b'connect_timeout': b'10'}
        if os.getenv('PGPASSWORD'):
            params[b'password'] = os.environ['PGPASSWORD'].encode()
        strings = c.c_char_p * (len(params) + 1)
        self.conn = self.lib.PQconnectdbParams(strings(*params), strings(*params.values()), 0)
        require(self.conn, 'libpq could not allocate connection')
        if self.lib.PQstatus(self.conn) != 0:
            error = self.error()
            self.close()
            raise RuntimeError(error)
        self.query("SET application_name='" + app + "'")
        self.query('SET statement_timeout=60000')

    def error(self):
        return self.lib.PQerrorMessage(self.conn).decode(errors='replace').strip()

    def query(self, sql):
        lib = self.lib
        result = lib.PQexec(self.conn, sql.encode())
        try:
            if not result or lib.PQresultStatus(result) not in (1, 2):
                raise RuntimeError(self.error() + ' in ' + sql[:180])
            cols = range(lib.PQnfields(result))
            return [tuple(lib.PQgetvalue(result, i, j).decode() for j in cols)
                    for i in range(lib.PQntuples(result))]
        finally:
            if result:
                lib.PQclear(result)

    def one(self, sql):
        rows = self.query(sql)
        require(len(rows) == 1 and len(rows[0]) == 1, 'expected one value for ' + sql)
        return rows[0][0]

    def close(self):
        if self.conn:
            self.lib.PQfinish(self.conn)
            self.conn = None

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()
