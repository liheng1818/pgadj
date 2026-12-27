import random

VALUE = random.Random(4070).randbytes(3072).hex()


def positions(db):
    return {(s,t):pos for s,t,pos in db.query('SELECT src,dst,ctid FROM pgadj_p0.edge')}
