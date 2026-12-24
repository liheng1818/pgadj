#include <iostream>
#include <cstdio>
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
 unordered_map<string,Map> ids;int k;string a,b,name;
 vector<Source> files;
 while(cin>>k>>a>>b>>name)files.push_back({k,a,b,name});
 uint32_t vid=0,edges=0;
 char *buf=nullptr;size_t len=0;
 for(auto &f:files){
  string cmd="zstd -dc input/"+f.name+".csv.zst";
  FILE* fp=popen(cmd.c_str(),"r");
  if(!fp||getline(&buf,&len,fp)<=0)return 2;
  auto &src=ids[f.a];auto &dst=ids[f.b];
  int n=0;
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
   if(*end=='|')printf("%u\t%u\t%u\t%d\t%s",u,v,++edges,f.k,end+1);
   else if(*end=='\n'||*end=='\r')printf("%u\t%u\t%u\t%d\t\\N\n",u,v,++edges,f.k);
   else return 5;
  }
  if(pclose(fp)!=0)return 6;
  cerr<<f.name<<" "<<n<<" "<<vid<<" "<<edges<<endl;
 }
}
