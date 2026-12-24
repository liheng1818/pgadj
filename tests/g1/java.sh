set -eu
source ./env.sh
java -XX:ActiveProcessorCount=2 -cp "$NEO4J_HOME/lib/*" Compile.java
(cd build && python3 -m zipfile -c walk.jar bench)
