set -eu
CP=".:$(find "$LB/lib" "$NEO_DIST/lib" -name '*.jar'|paste -sd: -)"
java -XX:TieredStopAtLevel=1 -XX:ActiveProcessorCount=2 -m jdk.compiler/com.sun.tools.javac.Main -proc:none -cp "$CP" -d . Db.java Crud.java
taskset -c 3 java -XX:TieredStopAtLevel=1 -XX:ActiveProcessorCount=1 -Xmx768m -cp "$CP" -Dwarm="${WARM_MS:-1000}" -Dsample="${SAMPLE_MS:-3500}" -DskipProbe="${SKIP_PROBE:-false}" -DonlyProbe="${ONLY_PROBE:-false}" -Dfile="${OUTPUT:-results.csv}" Crud "$@"
