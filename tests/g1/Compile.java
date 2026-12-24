import javax.tools.ToolProvider;
class Compile {
 public static void main(String[] args) {
  System.exit(ToolProvider.getSystemJavaCompiler().run(null,null,null,"-proc:none","-classpath",System.getProperty("java.class.path"),"-d","build","srcjava/bench/Walk.java"));
 }
}
