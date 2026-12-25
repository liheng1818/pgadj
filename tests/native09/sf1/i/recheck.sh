# Sourced by run_pg.sh after the usual bench. Use the same PGDATA, input
# and prepared Cypher across clean backend restarts. Keep the first run.
control_reads(){
  local id
  sha256sum "$hlib" | cut -d' ' -f1 >results/h-library.sha256
  for id in H1 H2 I2; do
    if [[ $id == H* ]]; then
      K_RECHECK_LIB="$hlib" cluster restart
      cmp "$hlib" build/usr/lib/postgresql/18/lib/pgadj.so
    else
      cluster restart
      cmp "$K_RECHECK_LIB" build/usr/lib/postgresql/18/lib/pgadj.so
    fi
    PGADJ_READ_RECHECK="$id" cluster "$harness/reads.py" pg09 bench |tee "results/$id.log"
  done
  cluster "$harness/reads.py" pg09 paired_i |tee results/paired-i.log
}
control_writes(){
  local id
  for id in I1 H1 H2 I2; do
    if [[ $id == H* ]]; then
      K_RECHECK_LIB="$hlib" cluster restart
      cmp "$hlib" build/usr/lib/postgresql/18/lib/pgadj.so
    else
      cluster restart
      cmp "$K_RECHECK_LIB" build/usr/lib/postgresql/18/lib/pgadj.so
    fi
    PGADJ_U4_DIAG="$id" cluster "$root/tests/l5/bench_write.py" pg09 10 sf1 |tee "results/u4-$id.log"
  done
}
# Original U4 regression was G -> H. Recheck that boundary using ordinary
# autocommit in a balanced sequence, with no EXPLAIN or explicit BEGIN.
control_commits(){
  local id lib
  sha256sum "$glib" | cut -d' ' -f1 >results/g-library.sha256
  for id in G1 H1 I1 I2 H2 G2; do
    case "$id" in
      G*) lib="$glib" ;;
      H*) lib="$hlib" ;;
      I*) lib="$K_RECHECK_LIB" ;;
    esac
    K_RECHECK_LIB="$lib" cluster restart
    cmp "$lib" build/usr/lib/postgresql/18/lib/pgadj.so
    PGADJ_WRITE_RECHECK="$id" cluster "$root/tests/l5/bench_write.py" pg09 10 sf1 |tee "results/autocommit-$id.log"
    test -f "results/autocommit-$id.json"
  done
}
