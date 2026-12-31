#pragma once
// Included after base network configuration, list and cache helpers.
static const int MAX_ALLOW=150;
static String allowArr[MAX_ALLOW];
static int allowCount=0;
static bool useDot=true, autoLists=false;
static bool validUpstream(const String &s){
  IPAddress ip;return ip.fromString(s)&&uint32_t(ip)&&ip!=WiFi.localIP()&&ip[0]<224&&ip[0]!=127&&ip[0]!=0;
}
struct HBPolicy {
  String dns1,dns2;bool dot=true,automatic=false;
  String blocked[MAX_CUSTOM],allowed[MAX_ALLOW];int blocks=0,allows=0;
};
static bool normalize(String &s){s.trim();if(s.length()>253)return false;char b[254];strcpy(b,s.c_str());if(!HB3::domain(b))return false;s=b;return true;}
static String exportPolicy(){
  String s;size_t cap=64+cfgDns1.length()+cfgDns2.length();
  for(int i=0;i<customCount;i++)cap+=7+customArr[i].length();
  for(int i=0;i<allowCount;i++)cap+=7+allowArr[i].length();
  if(!s.reserve(cap))return "";
  s="HB3\ndot="+String(useDot?1:0)+"\nauto="+String(autoLists?1:0)+"\ndns1="+cfgDns1+"\ndns2="+cfgDns2+"\n";
  for(int i=0;i<customCount;i++)s+="block="+customArr[i]+"\n";
  for(int i=0;i<allowCount;i++)s+="allow="+allowArr[i]+"\n";
  return s;
}
static bool parsePolicy(const String &s,HBPolicy &p){
  if(s.length()>82000||!s.startsWith("HB3\n"))return false;
  int seen=0,start=4;
  while(start<(int)s.length()){
    int end=s.indexOf('\n',start);if(end<0)end=s.length();
    String line=s.substring(start,end);start=end+1;line.trim();if(!line.length())continue;
    int sep=line.indexOf('=');if(sep<1)return false;String key=line.substring(0,sep),value=line.substring(sep+1);
    if(key=="dot"||key=="auto"){
      int bit=key=="dot"?1:2;if((seen&bit)||(value!="0"&&value!="1"))return false;seen|=bit;
      if(bit==1)p.dot=value=="1";else p.automatic=value=="1";
    }else if(key=="dns1"||key=="dns2"){
      int bit=key=="dns1"?4:8;if((seen&bit)||!validUpstream(value))return false;seen|=bit;if(bit==4)p.dns1=value;else p.dns2=value;
    }else if(key=="block"||key=="allow"){
      bool block=key=="block";if(!normalize(value))return false;
      String *a=block?p.blocked:p.allowed;int &n=block?p.blocks:p.allows;
      bool exists=false;for(int i=0;i<n;i++)if(a[i]==value)exists=true;if(exists)continue;
      if(n>=(block?MAX_CUSTOM:MAX_ALLOW))return false;a[n++]=value;
    }else return false;
  }
  return seen==15;
}
static void applyPolicy(const HBPolicy &p){
  cfgDns1=p.dns1;cfgDns2=p.dns2;useDot=p.dot;autoLists=p.automatic;
  customCount=p.blocks;allowCount=p.allows;
  for(int i=0;i<MAX_CUSTOM;i++)customArr[i]=i<customCount?p.blocked[i]:"";
  for(int i=0;i<MAX_ALLOW;i++)allowArr[i]=i<allowCount?p.allowed[i]:"";
  clearCache();HBTls::close();
}
static bool persistPolicy(const String &data){
  if(!HBList::mounted||!data.startsWith("HB3\n")||data.length()>82000)return false;
  File f=LittleFS.open("/policy.tmp","w");if(!f)return false;size_t n=f.print(data);f.flush();f.close();
  if(n!=data.length()){LittleFS.remove("/policy.tmp");return false;}
  LittleFS.remove("/policy.old");
  bool had=LittleFS.exists("/policy.txt");if(had&&!LittleFS.rename("/policy.txt","/policy.old"))return false;
  if(!LittleFS.rename("/policy.tmp","/policy.txt")){if(had)LittleFS.rename("/policy.old","/policy.txt");return false;}
  LittleFS.remove("/policy.old");return true;
}
static bool loadPolicyFile(const char *path){
  File f=LittleFS.open(path,"r");if(!f||f.size()>82000)return false;
  String data=f.readString();f.close();HBPolicy *p=new(std::nothrow) HBPolicy;
  bool ok=p&&parsePolicy(data,*p);if(ok)applyPolicy(*p);delete p;return ok;
}
static void loadPolicy(){
  if(!HBList::mounted)return;
  if(loadPolicyFile("/policy.txt"))return;
  if(loadPolicyFile("/policy.old")){LittleFS.remove("/policy.txt");LittleFS.rename("/policy.old","/policy.txt");return;}
  if(!LittleFS.exists("/policy.txt"))persistPolicy(exportPolicy());
}
static bool allowedDomain(const char *s){for(int i=0;i<allowCount;i++)if(HB3::suffix(s,allowArr[i].c_str()))return true;return false;}
