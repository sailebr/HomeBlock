#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
namespace HB3 {
inline bool domain(char *s) {
  size_t n=strlen(s); if(n<3||n>253)return false;
  size_t label=0; bool dot=false;
  for(size_t i=0;i<n;i++){
    char c=s[i];if(c>='A'&&c<='Z')c=s[i]=c+32;
    if(c=='.'){if(!label||s[i-1]=='-')return false;label=0;dot=true;}
    else {if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-')||(!label&&c=='-')||++label>63)return false;}
  }
  return dot&&label&&s[n-1]!='-';
}
inline bool parseLine(char *line,char out[254]) {
  char *p=line;while(*p==' '||*p=='\t')p++;
  char *e=strchr(p,'#');if(e)*e=0;
  e=p+strlen(p);while(e>p&&(e[-1]==' '||e[-1]=='\t'||e[-1]=='\r'||e[-1]=='\n'))*--e=0;
  if(!*p)return false;
  char *space=strpbrk(p," \t");
  if(space){*space++=0;if(strcmp(p,"0.0.0.0")&&strcmp(p,"127.0.0.1")&&strcmp(p,"::"))return false;
    while(*space==' '||*space=='\t')space++;
    p=space;space=strpbrk(p," \t");if(space)*space=0;
  }
  if(strlen(p)>253)return false;
  strcpy(out,p);if(!domain(out))return false;
  return strcmp(out,"localhost.localdomain")&&strcmp(out,"local")&&strcmp(out,"broadcasthost")&&strcmp(out,"ip6-localhost");
}
inline bool suffix(const char *name,const char *pattern){size_t a=strlen(name),b=strlen(pattern);return b&&a>=b&&!strcmp(name+a-b,pattern)&&(a==b||name[a-b-1]=='.');}
inline bool hexDigest(const char *s,uint8_t out[32]) {
  if(strlen(s)!=64)return false;
  for(int i=0;i<32;i++){unsigned v=0;for(int j=0;j<2;j++){char c=s[i*2+j];unsigned x=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:99;if(x>15)return false;v=v*16+x;}out[i]=v;}return true;
}
}
