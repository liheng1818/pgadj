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
