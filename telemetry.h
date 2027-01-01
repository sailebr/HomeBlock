#pragma once
#include <LittleFS.h>
#include <esp_system.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <time.h>
namespace HBTelemetry {
struct Device { char ip[46]={}; uint32_t total=0,blocked=0,failed=0,last=0; };
static Device devices[64];
static uint32_t overflow=0, failures=0, maxLatency=0, reconnects=0, lastSample=0, samples=0;
static uint32_t started=0,minHeap=UINT32_MAX,minPsram=UINT32_MAX;
static uint64_t uptime(){return uint64_t(esp_timer_get_time())/1000000ULL;}
static void record(const String &ip,bool blocked,bool failed,uint32_t latency){
  if(failed)failures++;if(latency>maxLatency)maxLatency=latency;
  Device *d=nullptr;for(auto &v:devices){if(ip.equals(v.ip)){d=&v;break;}if(!d&&!v.ip[0])d=&v;}
  if(!d){overflow++;return;}ip.toCharArray(d->ip,sizeof d->ip);d->total++;d->blocked+=blocked;d->failed+=failed;d->last=millis();
}
static String clients(){
  String j="[";for(auto &d:devices)if(d.ip[0]){if(j.length()>1)j+=",";j+="{\"ip\":\""+String(d.ip)+"\",\"total\":"+String(d.total)+",\"blocked\":"+String(d.blocked)+",\"failed\":"+String(d.failed)+"}";}return j+"]";
}
static void tick(bool mounted,uint32_t total,uint32_t blocked){
  uint32_t h=ESP.getFreeHeap(),p=ESP.getFreePsram();if(h<minHeap)minHeap=h;if(p<minPsram)minPsram=p;
  if(lastSample&&millis()-lastSample<300000UL)return;lastSample=millis()?millis():1;
  if(!mounted)return;
  File f=LittleFS.open("/health.csv","r");size_t size=f?f.size():0;f.close();
  if(size>=100000){LittleFS.remove("/health.prev.csv");LittleFS.rename("/health.csv","/health.prev.csv");size=0;}
  f=LittleFS.open("/health.csv","a");if(!f)return;
  if(!size)f.println("epoch,uptime_s,reset_reason,wifi,rssi,heap,psram,total,blocked,failures,max_latency_ms,reconnects");
  f.printf("%lld,%llu,%d,%d,%d,%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",(long long)time(nullptr),(unsigned long long)uptime(),int(esp_reset_reason()),WiFi.status()==WL_CONNECTED,WiFi.RSSI(),(unsigned long)h,(unsigned long)p,(unsigned long)total,(unsigned long)blocked,(unsigned long)failures,(unsigned long)maxLatency,(unsigned long)reconnects);
  f.close();samples++;
}
static String health(){
  char s[400];snprintf(s,sizeof s,"{\"uptimeSeconds\":%llu,\"heap\":%lu,\"minHeap\":%lu,\"psram\":%lu,\"minPsram\":%lu,\"psramTotal\":%lu,\"failures\":%lu,\"latencyMax\":%lu,\"reconnects\":%lu,\"samples\":%lu,\"overflow\":%lu,\"resetReason\":%d}",(unsigned long long)uptime(),(unsigned long)ESP.getFreeHeap(),(unsigned long)minHeap,(unsigned long)ESP.getFreePsram(),(unsigned long)minPsram,(unsigned long)ESP.getPsramSize(),(unsigned long)failures,(unsigned long)maxLatency,(unsigned long)reconnects,(unsigned long)samples,(unsigned long)overflow,int(esp_reset_reason()));return String(s);
}
}
