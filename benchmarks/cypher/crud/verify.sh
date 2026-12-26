set -eu
date -u
CP=".:$(find "$LB/lib" "$NEO_DIST/lib" -name '*.jar'|paste -sd: -)"
java -XX:TieredStopAtLevel=1 -XX:ActiveProcessorCount=2 -m jdk.compiler/com.sun.tools.javac.Main -proc:none -cp "$CP" -d . Db.java Verify.java
java -Xmx512m -XX:ActiveProcessorCount=2 -cp "$CP" Verify old new neo >verify.log 2>&1 &
model=$!
python3 -u adjacency.py old new >adjacency.log 2>&1 &
adj=$!
rc=0
wait "$model" || rc=1
wait "$adj" || rc=1
cat verify.log adjacency.log
date -u
exit "$rc"
