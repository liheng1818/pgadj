"""Nested stream/reset under sparse VM misses and with all VM hits disabled."""
from run import *
for name in ('IC6','IC9'):
    prep(name)
for vm in ('on','off'):
    c.execute("set pgadj.enable_vm="+vm)
    for i in range(5):
        for k in ('IC6','IC9'):
            plan=ex(k,i,True)['Plan']
            assert plan['Custom Plan Provider']=='GraphExpandPipeline'
            for j in range(4):
                assert ex(k,i)[4]==plan['Results']
    print('PASS IC6/IC9 VM',vm,'40 checked answers')
db.close()
