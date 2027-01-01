#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace HB {
inline uint16_t u16(const uint8_t *p) {return (uint16_t(p[0])<<8)|p[1];}
inline uint32_t u32(const uint8_t *p) {return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];}
inline void w16(uint8_t *p,uint16_t v){p[0]=v>>8;p[1]=v;}
inline void w32(uint8_t *p,uint32_t v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
inline bool domainChar(uint8_t c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_';}
inline bool parseQuestion(const uint8_t *b,int len,char *out,size_t cap,uint16_t *qt,uint16_t *qc,int *end){
 if(!b||len<17||u16(b+4)!=1||!out||!cap)return false;
 int i=12;size_t o=0;
 for(;;){
  if(i>=len)return false;
  uint8_t n=b[i++];if(!n)break;
  if(n>63||i+n>len||o+n+1>=cap)return false;
  if(o)out[o++]='.';
  for(int k=0;k<n;++k){uint8_t c=b[i++];if(!domainChar(c))return false;out[o++]=(c>='A'&&c<='Z')?c+32:c;}
  if(o>253)return false;
 }
 if(i+4>len)return false;
 out[o]=0;*qt=u16(b+i);*qc=u16(b+i+2);*end=i+4;return true;
}
inline bool queryHeader(const uint8_t*b,int n){
 return n>=17 && (b[2]&0xfe)==0 && u16(b+4)==1 && u16(b+6)==0 && u16(b+8)==0 && (b[3]&0xcf)==0;
}
inline bool matching(const uint8_t*b,int n,uint16_t id,const char* name,uint16_t type,uint16_t cls){
 char actual[256];uint16_t t,c;int end;
 return n>=17&&u16(b)==id&&(b[2]&0x80)&&!(b[2]&0x78)&&
 parseQuestion(b,n,actual,sizeof actual,&t,&c,&end)&&strcmp(name,actual)==0&&type==t&&cls==c;
}
// Walk encoded owner names; no decompression needed for RR lengths.
inline bool skipName(const uint8_t*b,int n,int& i){
 int bytes=0;
 while(i<n){
  uint8_t c=b[i++];if(!c)return true;
  if((c&0xc0)==0xc0){
   if(i>=n)return false;
   int ptr=((c&63)<<8)|b[i];int owner=i-1;i++;
   return ptr>=12&&ptr<owner;
  }
  if(c>63||i+c>n||(bytes+=c+1)>254)return false;
  i+=c;
 }
 return false;
}
// Cache only complete, positive, ordinary IN answer-only responses.
// Validate all RR boundaries and age every answer TTL on replay.
inline bool cacheTtls(uint8_t*b,int n,bool age,uint32_t elapsed,uint32_t& minimum){
 if(n<17||!(b[2]&0x80)||(b[2]&0x7a)||(b[3]&0x7f)||u16(b+4)!=1||
 !u16(b+6)||u16(b+8)||u16(b+10))return false;
 char name[256];uint16_t t,c;int i;
 if(!parseQuestion(b,n,name,sizeof name,&t,&c,&i)||c!=1)return false;
 minimum=300;
 for(unsigned k=0;k<u16(b+6);++k){
  if(!skipName(b,n,i)||i+10>n)return false;
  uint16_t type=u16(b+i),cls=u16(b+i+2),size=u16(b+i+8);
  uint32_t ttl=u32(b+i+4);
  if(cls!=1||type==41||type==250||ttl==0||ttl<=elapsed||size>n-i-10)return false;
  if(ttl<minimum)minimum=ttl;
  if(age)w32(b+i+4,ttl-elapsed);
  i+=10+size;
 }
 return i==n;
}
// Accept one standard OPT record or no additional records; cap EDNS UDP payload.
inline bool udpBudget(uint8_t *b,int n,int qEnd,uint16_t& limit){
 limit=512;
 if(u16(b+10)==0)return qEnd==n;
 if(u16(b+10)!=1||qEnd+11>n||b[qEnd]!=0||u16(b+qEnd+1)!=41)return false;
 if(u16(b+qEnd+9)!=n-qEnd-11)return false;
 uint16_t advertised=u16(b+qEnd+3);
 limit=advertised<512?512:(advertised>1232?1232:advertised);
 w16(b+qEnd+3,limit);return true;
}
inline bool cacheableQuery(const uint8_t*b,int n,int end){
 return queryHeader(b,n)&&b[2]==1&&b[3]==0&&u16(b+10)==0&&end==n;
}
inline void responseHeader(uint8_t*b,uint8_t rcode,bool tc=false,uint16_t answers=0){
 b[2]=0x80|(b[2]&1)|(tc?2:0);b[3]=0x80|(rcode&15);
 w16(b+4,1);w16(b+6,answers);w16(b+8,0);w16(b+10,0);
}
// The Firefox canary must be negative, not an A record with 0.0.0.0.
// Other blocked domains keep the normal sinkhole/NODATA behavior.
inline int blockedResponse(uint8_t *b,int qEnd,int capacity,const char *name,uint16_t qtype,uint32_t ttl){
 if(!b||!name||qEnd<17||qEnd>capacity)return 0;
 if(strcmp(name,"use-application-dns.net")==0){responseHeader(b,3);return qEnd;}
 if(qtype==1){
  if(capacity-qEnd<16)return 0;
  responseHeader(b,0,false,1);
  const uint8_t ans[]={0xc0,0x0c,0,1,0,1,0,0,0,0,0,4,0,0,0,0};
  memcpy(b+qEnd,ans,sizeof ans);w32(b+qEnd+6,ttl);return qEnd+16;
 }
 responseHeader(b,0);return qEnd;
}
}
