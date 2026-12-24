"""Reap the detached Neo4j JVM even in Linux containers without a reaping PID 1."""
import ctypes,os,sys
if ctypes.CDLL(None,use_errno=True).prctl(36,1,0,0,0) != 0:
 raise OSError(ctypes.get_errno(),'PR_SET_CHILD_SUBREAPER')
child=os.fork()
if not child:
 os.environ['PGADJ_NEO_CHILD']='1'
 os.execvp('bash',['bash','neo.sh',*sys.argv[1:]])
while True:
 pid,code=os.wait()
 if pid==child:sys.exit(os.waitstatus_to_exitcode(code))
