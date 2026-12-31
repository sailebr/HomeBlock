#pragma once
#include <LittleFS.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <time.h>
#include <atomic>
#include "policy_core.h"
#include "tls_roots.h"

namespace HBList {
constexpr uint32_t MAX_DOMAINS=60000, POOL_BYTES=2200000, FILE_LIMIT=1300000;
constexpr char SOURCE[]="https://raw.githubusercontent.com/AdAway/adaway.github.io/master/hosts.txt";
struct Index {
  char *pool=nullptr;
  const char **items=nullptr;
  uint32_t count=0, used=0;
  bool allocate(){
    pool=(char*)heap_caps_malloc(POOL_BYTES,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    items=(const char**)heap_caps_malloc(MAX_DOMAINS*sizeof(char*),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    return pool&&items;
  }
  ~Index(){free(pool);free(items);}
  bool add(const char *d){size_t n=strlen(d)+1;if(count>=MAX_DOMAINS||used+n>POOL_BYTES)return false;memcpy(pool+used,d,n);items[count++]=pool+used;used+=n;return true;}
  static int compare(const void *a,const void *b){return strcmp(*(const char *const*)a,*(const char *const*)b);}
  void sort(){qsort(items,count,sizeof(char*),compare);uint32_t w=0;for(uint32_t i=0;i<count;i++)if(!w||strcmp(items[i],items[w-1]))items[w++]=items[i];count=w;}
  bool contains(const char *d)const{for(const char *p=d;p&&*p;){if(bsearch(&p,items,count,sizeof(char*),compare))return true;p=strchr(p,'.');if(p)p++;}return false;}
};
static SemaphoreHandle_t lock=nullptr;
static Index *active=nullptr;
static bool mounted=false;
static std::atomic<bool> busy{false}, changed{false};
static uint32_t lastAttempt=0;
static char status[96]="Nenhuma lista externa";
static void state(const char *s){if(lock)xSemaphoreTake(lock,portMAX_DELAY);strlcpy(status,s,sizeof status);if(lock)xSemaphoreGive(lock);}
static String message(){char s[96];if(lock)xSemaphoreTake(lock,portMAX_DELAY);strlcpy(s,status,sizeof s);if(lock)xSemaphoreGive(lock);return String(s);}
static uint32_t count(){if(!lock)return 0;xSemaphoreTake(lock,portMAX_DELAY);uint32_t n=active?active->count:0;xSemaphoreGive(lock);return n;}
static bool contains(const char *s){if(!lock)return false;xSemaphoreTake(lock,portMAX_DELAY);bool yes=active&&active->contains(s);xSemaphoreGive(lock);return yes;}
static void activate(Index *next){xSemaphoreTake(lock,portMAX_DELAY);Index *old=active;active=next;changed=true;xSemaphoreGive(lock);delete old;}
static Index *load(const char *path){
  File f=LittleFS.open(path,"r");if(!f||f.size()>FILE_LIMIT)return nullptr;
  Index *idx=new(std::nothrow) Index;if(!idx||!idx->allocate()){delete idx;return nullptr;}
  char line[512],dom[254];size_t n=0;bool longLine=false,ok=true;
  uint8_t chunk[1024];
  while(f.available()&&ok){
    size_t got=f.read(chunk,sizeof chunk);if(!got||got>sizeof chunk){ok=false;break;}
    for(size_t i=0;i<got;i++){int c=chunk[i];
    if(c=='\n'){line[n]=0;if(!longLine&&HB3::parseLine(line,dom)&&!idx->add(dom)){ok=false;break;}n=0;longLine=false;}
    else if(n<sizeof(line)-1)line[n++]=char(c);else longLine=true;
    }
    delay(1);
  }
  if(ok&&n&&!longLine){line[n]=0;if(HB3::parseLine(line,dom)&&!idx->add(dom))ok=false;}
  f.close();if(!ok||!idx->count){delete idx;return nullptr;}idx->sort();return idx;
}
static void begin(){
  lock=xSemaphoreCreateMutex();mounted=LittleFS.begin(false,"/littlefs",10,"spiffs");
  if(!lock||!mounted){state("LittleFS indisponivel; mantenha lista embutida");return;}
  if(!LittleFS.exists("/blocklist.txt")&&LittleFS.exists("/blocklist.old"))LittleFS.rename("/blocklist.old","/blocklist.txt");
  Index *next=load("/blocklist.txt");if(!next&&LittleFS.exists("/blocklist.old")){
    next=load("/blocklist.old");if(next){LittleFS.remove("/blocklist.txt");LittleFS.rename("/blocklist.old","/blocklist.txt");}
  }
  if(next){activate(next);state("Lista externa carregada");}
  LittleFS.remove("/blocklist.tmp");
}
// Format only through an explicit serial maintenance action, never automatically.
class LimitedFile : public Stream {
  File &f;size_t bytes=0;
public:
  explicit LimitedFile(File &file):f(file){}
  size_t write(uint8_t b)override{return write(&b,1);}
  size_t write(const uint8_t *p,size_t n)override{if(n>FILE_LIMIT-bytes)return 0;size_t w=f.write(p,n);bytes+=w;return w;}
  int available()override{return 0;} int read()override{return -1;}int peek()override{return -1;}void flush()override{f.flush();}
};
static bool installTemp(){
  Index *idx=load("/blocklist.tmp");if(!idx)return false;
  // Preserve the prior list until replacement is durable.
  LittleFS.remove("/blocklist.old");
  bool had=LittleFS.exists("/blocklist.txt");
  if(had&&!LittleFS.rename("/blocklist.txt","/blocklist.old")){delete idx;return false;}
  if(!LittleFS.rename("/blocklist.tmp","/blocklist.txt")){
    if(had)LittleFS.rename("/blocklist.old","/blocklist.txt");delete idx;return false;
  }
  activate(idx);LittleFS.remove("/blocklist.old");return true;
}
static void worker(void *){
  state("Baixando lista HTTPS");
  WiFiClientSecure tls;tls.setCACert(HB_ROOTS);tls.setHandshakeTimeout(8);
  HTTPClient http;http.setConnectTimeout(8000);http.setTimeout(8000);http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  bool ok=false;
  if(time(nullptr)>1700000000&&http.begin(tls,SOURCE)){
    int code=http.GET(),size=http.getSize();
    if(code==HTTP_CODE_OK&&(size<0||uint32_t(size)<=FILE_LIMIT)){
      File f=LittleFS.open("/blocklist.tmp","w");
      if(f){LimitedFile sink(f);int got=http.writeToStream(&sink);f.close();if(got>0&&(size<0||got==size))ok=installTemp();}
    }
    http.end();
  }
  if(!ok)LittleFS.remove("/blocklist.tmp");
  state(ok?"Lista atualizada":"Falha na atualizacao; lista anterior mantida");busy=false;vTaskDelete(nullptr);
}
static bool request(){
  if(!mounted||!lock||busy||!psramFound()||WiFi.status()!=WL_CONNECTED||time(nullptr)<1700000000)return false;
  busy=true;lastAttempt=millis();
  if(xTaskCreatePinnedToCore(worker,"hb-list",8192,nullptr,1,nullptr,0)!=pdPASS){busy=false;return false;}return true;
}
}
