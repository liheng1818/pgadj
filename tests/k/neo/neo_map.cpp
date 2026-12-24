#include <iostream>
#include <filesystem>
#include <regex>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <cstdlib>
#include <unordered_map>
#include <vector>
#include <endian.h>
using namespace std;
using Map=unordered_map<uint64_t,uint32_t>;
struct Source{int k;string a,b,name;};
int main(){
 ios::sync_with_stdio(false);
 namespace fs=std::filesystem;
 const char *raw=getenv("NEO_CSV");
 if(!raw || !fs::is_directory(raw))return 11;
 const string dir=fs::canonical(raw).generic_string();
 if(!regex_match(dir,regex("/dev/shm/neo65[.][a-zA-Z0-9]{6}/csv")))return 11;
 unordered_map<string,Map> ids;int k;string a,b,name;
 vector<Source> files;
 while(cin>>k>>a>>b>>name){if(!regex_match(name,regex("[a-zA-Z0-9_]+")))return 12;files.push_back({k,a,b,name});}
 uint32_t vid=0,edges=0;
 char *buf=nullptr;size_t len=0;
 for(auto &f:files){
  string cmd="zstd -dc input/"+f.name+".csv.zst";
  FILE* fp=popen(cmd.c_str(),"r");
  if(!fp||getline(&buf,&len,fp)<=0)return 2;
  auto &src=ids[f.a];auto &dst=ids[f.b];
  int n=0;
  FILE* out=nullptr;
  if(f.k) {
   string dest=dir+"/"+f.name+".csv";
   out=popen(("gzip -1c >"+dest+".part").c_str(),"w");
   if(!out)return 8;
   char *prop=strchr(buf,'|'); prop=prop?strchr(prop+1,'|'):nullptr;
   fprintf(out,":START_ID|:END_ID%s",prop?prop:"\n");
  }
  while(getline(&buf,&len,fp)>0){
   n++;
   char *end;
   uint64_t x=strtoull(buf,&end,10);
   if(*end!='|')return 3;
   if(!f.k){
    if(!src.emplace(x,++vid).second)return 4;
    continue;
   }
   uint64_t y=strtoull(end+1,&end,10);
   auto u=src.at(x),v=dst.at(y);
   if(*end!='|' && *end!='\n')return 5;
   fprintf(out,"%u|%u%s",u-1,v-1,end);edges++;
  }
  if(out){
   if(pclose(out)!=0)return 9;
   string dest=dir+"/"+f.name+".csv";
   if(rename((dest+".part").c_str(),(dest+".gz").c_str()))return 10;
  }
  if(pclose(fp)!=0)return 6;
  cerr<<f.name<<" "<<n<<" "<<vid<<" "<<edges<<endl;
 }
}
