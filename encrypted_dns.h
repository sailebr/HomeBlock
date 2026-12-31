#pragma once
#include <WiFiClientSecure.h>
#include <time.h>
#include "tls_roots.h"
#include "dns_protocol.h"
namespace HBTls {
static WiFiClientSecure client;
static int connectedProvider=-1;
static uint32_t lastFailure[2]={0,0};static bool cooling[2]={false,false};
static bool available(int p){if(cooling[p]&&millis()-lastFailure[p]>=10000UL)cooling[p]=false;return !cooling[p];}
static void failed(int p){lastFailure[p]=millis();cooling[p]=true;}
static void close(){client.stop();connectedProvider=-1;}
static bool read(uint8_t *p,size_t n){
  uint32_t start=millis();size_t done=0;
  while(done<n&&millis()-start<3500UL){if(client.available()){int got=client.read(p+done,n-done);if(got>0)done+=got;}else if(!client.connected())break;else delay(1);}
  return done==n;
}
// Direct IP bootstrap + explicit hostname for SNI and certificate verification.
static int query(int provider,uint8_t *buf,int n,uint8_t *reply,int capacity){
  if(time(nullptr)<1700000000)return 0;
  if(connectedProvider!=provider||!client.connected()){
    close();client.setCACert(HB_ROOTS);client.setHandshakeTimeout(5);client.setTimeout(3);
    IPAddress ip=provider==0?IPAddress(1,1,1,1):IPAddress(8,8,8,8);
    const char *host=provider==0?"one.one.one.one":"dns.google";
    if(!client.connect(ip,853,host,HB_ROOTS,nullptr,nullptr)){close();return 0;}connectedProvider=provider;
  }
  uint8_t prefix[2];HB::w16(prefix,n);
  if(client.write(prefix,2)!=2||client.write(buf,n)!=size_t(n)||!read(prefix,2)){close();return 0;}
  int len=HB::u16(prefix);if(len<17||len>capacity||!read(reply,len)){close();return 0;}return len;
}
}
