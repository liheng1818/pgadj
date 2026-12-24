set -eu
cp ../g1/probe.inc build/
python3 - <<'PY'
from pathlib import Path
src=Path('../g1/mkprobe.py').read_text()
src=src.replace("Path('probe.inc')","Path('build/probe.inc')")
src=src.replace('    g.scan=table_index_fetch_begin(r.vertex);','''    if(g.project_e) require_property(&r);
    g.scan=table_index_fetch_begin(r.vertex);''')
src=src.replace('if(g.fetch_e) g1_edge(it,a,&g);','''if(g.project_e){
                        edge_value(it,a,&map);
                        if(it->prop_null) GUARD_ERROR("unexpected null KNOWS timestamp");
                        g.esum+=it->value;
                    }else if(g.fetch_e) g1_edge(it,a,&g);''')
assert 'g.esum+=it->value;' in src
exec(compile(src,'g2_probe','exec'))
PY
sed -e '/^python3 mkprobe.py/d' -e 's/-fPIC/-fPIC -Wl,-Bsymbolic/' ../g1/compile.sh | bash -eu
# These two probes deliberately export some identically named C functions
# with different private ABIs. No internal call may resolve to the other DSO.
for lib in build/g1base.so build/pgadj.so; do
    objdump -R "$lib" > "$lib.relocations"
    if grep -E ' (stream_init|stream_batch|lookup_route|g1_vertex|adj_unpack_group)(@|$)' "$lib.relocations"; then
        echo "unbound internal call in $lib" >&2
        exit 1
    fi
done
