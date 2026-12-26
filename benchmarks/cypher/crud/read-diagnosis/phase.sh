set -eu
phase=$1
CP=".:$(find "$LB/lib" "$NEO_DIST/lib" -name '*.jar'|paste -sd: -)"
if ! [ -f Paired.class ];then
java -XX:TieredStopAtLevel=1 -XX:ActiveProcessorCount=2 -m jdk.compiler/com.sun.tools.javac.Main -proc:none -cp "$CP" -d . Db.java Crud.java Paired.java
fi
taskset -c 3 java -XX:TieredStopAtLevel=1 -XX:ActiveProcessorCount=1 -Xmx768m -cp "$CP" Paired "$phase" "$2"
