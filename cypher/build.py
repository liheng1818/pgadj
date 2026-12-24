"""Generate the optional companion extension without runtime filesystem imports."""

from pathlib import Path
import sys

src = Path(__file__).parent
sql = (src / "catalog.sql").read_text()
library = "\n".join(
    (src / (part + ".py")).read_text() for part in ("parser", "bind", "batch", "planner", "runtime")
)
library += "\n" + (src / "snb.py").read_text() + "\n"
compile(library, "pgadj_cypher", "exec")


def entry(name, arguments, types, returns, call):
    return f"""
CREATE FUNCTION pgadj.{name}({arguments}) RETURNS {returns}
LANGUAGE plpython3u STRICT VOLATILE PARALLEL UNSAFE SECURITY INVOKER
SET search_path=pg_catalog,pg_temp SET standard_conforming_strings=on SET timezone='UTC' SET plan_cache_mode=auto
AS $pgadj_cy$
if 'module' not in SD:
    namespace={{'__name__':'pgadj_cypher'}}
    exec({library!r},namespace)
    SD['module']=namespace
try:
    return SD['module']{call}
except (ValueError,KeyError,RecursionError,IndexError,TypeError) as exc:
    plpy.error('pgadj Cypher: '+str(exc),sqlstate='22023')
$pgadj_cy$;
REVOKE ALL ON FUNCTION pgadj.{name}({types}) FROM PUBLIC;
"""


sql += entry("bind_cypher", "g text, config jsonb", "text,jsonb", "jsonb", "['bind'](plpy,g,config)")
args = "g text, query text, params jsonb DEFAULT '{}'::jsonb"
sql += entry("cypher", args, "text,text,jsonb", "SETOF jsonb", "['dispatch'](plpy,SD,g,query,params,'run')")
sql += entry(
    "cypher_rows", args, "text,text,jsonb", "SETOF record", "['dispatch'](plpy,SD,g,query,params,'typed')"
)
sql += entry(
    "cypher_plan",
    args + ", run_query boolean DEFAULT false",
    "text,text,jsonb,boolean",
    "jsonb",
    "['dispatch'](plpy,SD,g,query,params,'analyze' if run_query else 'plan')",
)
Path(sys.argv[1]).write_text(sql)
