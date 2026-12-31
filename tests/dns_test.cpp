#include "../dns_protocol.h"
#include <cassert>
#include <vector>
#include <random>
#include <iostream>
using namespace HB;
std::vector<uint8_t> query(){
 return {0x12,0x34,1,0,0,1,0,0,0,0,0,0,3,'W','w','W',7,'e','x','a','m','p','l','e',3,'c','o','m',0,0,1,0,1};
}
void rr(std::vector<uint8_t>& p,uint32_t ttl){
 size_t at=p.size();p.insert(p.end(),{0xc0,12,0,1,0,1,0,0,0,0,0,4,1,2,3,4});w32(p.data()+at+6,ttl);
}
int main(){
 auto q=query();char name[256];uint16_t t,c,limit;int end;uint32_t ttl;
 assert(queryHeader(q.data(),q.size()));
 assert(parseQuestion(q.data(),q.size(),name,sizeof name,&t,&c,&end));
 assert(!strcmp(name,"www.example.com")&&t==1&&c==1&&end==(int)q.size());
 assert(cacheableQuery(q.data(),q.size(),end));
 assert(udpBudget(q.data(),q.size(),end,limit)&&limit==512);
 auto edns=q;edns[11]=1;edns.insert(edns.end(),{0,0,41,0x10,0,0,0,0,0,0,0});
 assert(udpBudget(edns.data(),edns.size(),end,limit)&&limit==1232&&u16(edns.data()+end+3)==1232);
 edns.back()=1;assert(!udpBudget(edns.data(),edns.size(),end,limit));
 for(size_t i=0;i<q.size();i++)assert(!parseQuestion(q.data(),i,name,sizeof name,&t,&c,&end));
 auto multi=q;multi[5]=2;assert(!queryHeader(multi.data(),multi.size()));
 auto malformed=q;malformed[13]=0;assert(!parseQuestion(malformed.data(),malformed.size(),name,sizeof name,&t,&c,&end));
 int qe=q.size();auto response=q;responseHeader(response.data(),0,false,2);rr(response,100);rr(response,20);
 assert(matching(response.data(),response.size(),0x1234,"www.example.com",1,1));
 assert(!matching(response.data(),response.size(),0x1235,"www.example.com",1,1));
 assert(!matching(response.data(),response.size(),0x1234,"www.example.org",1,1));
 assert(!matching(response.data(),response.size(),0x1234,"www.example.com",28,1));
 assert(cacheTtls(response.data(),response.size(),false,0,ttl)&&ttl==20);
 auto aged=response;assert(cacheTtls(aged.data(),aged.size(),true,5,ttl));
 assert(u32(aged.data()+qe+6)==95&&u32(aged.data()+qe+22)==15);
 assert(!cacheTtls(response.data(),response.size(),false,20,ttl));
 auto truncated=response;truncated.pop_back();assert(!cacheTtls(truncated.data(),truncated.size(),false,0,ttl));
 auto negative=q;responseHeader(negative.data(),3);assert(!cacheTtls(negative.data(),negative.size(),false,0,ttl));
 auto tc=response;tc[2]|=2;assert(!cacheTtls(tc.data(),tc.size(),false,0,ttl));
 auto zero=response;w32(zero.data()+qe+6,0);assert(!cacheTtls(zero.data(),zero.size(),false,0,ttl));
 responseHeader(q.data(),2);assert((q[3]&15)==2&&u16(q.data()+10)==0);
 std::mt19937 rng(419);for(int i=0;i<20000;i++){
  std::vector<uint8_t> x(rng()%500);for(auto& v:x)v=rng();
  if(queryHeader(x.data(),x.size())&&parseQuestion(x.data(),x.size(),name,sizeof name,&t,&c,&end))udpBudget(x.data(),x.size(),end,limit);
  cacheTtls(x.data(),x.size(),false,0,ttl);
 }
 std::cout<<"PASS: DNS parser, EDNS, origem logica, cache TTL, SERVFAIL, 20000 entradas aleatorias\n";
}
