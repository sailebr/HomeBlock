#include "../policy_core.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <string>
static bool parse(const char *s,const char *expect){
 char b[512],out[254];snprintf(b,sizeof b,"%s",s);bool ok=HB3::parseLine(b,out);
 return expect?ok&&!strcmp(out,expect):!ok;
}
int main(){
 assert(parse("0.0.0.0 Ads.Example.COM # remark","ads.example.com"));
 assert(parse("127.0.0.1\ttracker.example.org\r","tracker.example.org"));
 assert(parse("  ads.example.net  ","ads.example.net"));
 assert(parse("# ignored",nullptr));assert(parse("127.0.0.1 localhost",nullptr));
 assert(parse("1.2.3.4 ads.example.net",nullptr));assert(parse("||example.net^",nullptr));
 assert(parse("x..example.org",nullptr));assert(parse("-x.example.org",nullptr));
 assert(parse("x-.example.org",nullptr));assert(parse("x.example.org.",nullptr));
 assert(HB3::suffix("sub.example.net","example.net"));
 assert(HB3::suffix("example.net","example.net"));
 assert(!HB3::suffix("notexample.net","example.net"));
 uint8_t b[32];assert(HB3::hexDigest(std::string(64,'f').c_str(),b));
 for(auto x:b)assert(x==255);
 assert(!HB3::hexDigest("bad",b));assert(!HB3::hexDigest(std::string(64,'z').c_str(),b));
 std::mt19937 rng(42);for(int i=0;i<20000;i++){
   char src[512],dest[254];size_t n=rng()%511;
   for(size_t j=0;j<n;j++)src[j]=char(1+rng()%126);
   src[n]=0;if(HB3::parseLine(src,dest)){assert(strlen(dest)<=253);assert(HB3::domain(dest));}
 }
 puts("Policy/hosts/OTA digest: 20000 random inputs passed");
}
