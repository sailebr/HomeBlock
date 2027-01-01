#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <esp_netif.h>
#include <lwip/sockets.h>
#include <lwip/inet.h>
#include <lwip/opt.h>
#include <fcntl.h>
#include <errno.h>
#include "ipv6_policy.h"

// All sockets and callbacks are owned by loop(), never by Wi-Fi event tasks.
namespace HBv6 {
static int udp=-1, listener=-1, client=-1;
static sockaddr_in6 peer{};
static bool inQuery=false, stream=false;
static uint32_t started=0, retry=0;
static size_t received=0, needed=2;
static uint8_t frame[4098], packet[1233];
static esp_ip6_addr_t addresses[LWIP_IPV6_NUM_ADDRESSES];
static int addressCount=0;
static uint32_t udpQueries=0,tcpQueries=0,rejected=0;
static void closeFd(int &fd){if(fd>=0){close(fd);fd=-1;}}
static void stop(){closeFd(client);closeFd(listener);closeFd(udp);inQuery=false;stream=false;addressCount=0;retry=0;}
static bool active(){return inQuery;}
static bool tcp(){return inQuery&&stream;}
static void refreshAddresses(){
  auto *netif=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  addressCount=netif?esp_netif_get_all_ip6(netif,addresses):0;
  if(addressCount<0)addressCount=0;
}
static bool allowed(const sockaddr_in6 &p){
  const uint8_t *a=reinterpret_cast<const uint8_t*>(&p.sin6_addr);
  for(int i=0;i<addressCount;i++)
    if(HBv6Policy::peerAllowed(a,reinterpret_cast<const uint8_t*>(addresses[i].addr)))return true;
  return false;
}
static String peerText(){
  char s[INET6_ADDRSTRLEN]={};
  inet_ntop(AF_INET6,&peer.sin6_addr,s,sizeof s);
  return String(s);
}
static String addressJson(){
  String j="[";
  for(int i=0;i<addressCount;i++){
    char s[INET6_ADDRSTRLEN]={};
    if(inet_ntop(AF_INET6,addresses[i].addr,s,sizeof s)){
      if(j.length()>1)j+=",";
      j+="\"";j+=s;j+="\"";
    }
  }
  return j+"]";
}
static int openSocket(int type){
  int fd=socket(AF_INET6,type,0);
  if(fd<0)return -1;
  int one=1;
  sockaddr_in6 local{};local.sin6_family=AF_INET6;local.sin6_port=htons(53);
  if(setsockopt(fd,IPPROTO_IPV6,IPV6_V6ONLY,&one,sizeof one)<0||
     fcntl(fd,F_SETFL,O_NONBLOCK)<0||
     bind(fd,reinterpret_cast<sockaddr*>(&local),sizeof local)<0||
     (type==SOCK_STREAM&&listen(fd,2)<0)){close(fd);return -1;}
  return fd;
}
static void begin(){stop();WiFi.enableIpV6();}
static bool writeAll(const uint8_t *p,size_t n){
  uint32_t t=millis();
  while(n&&millis()-t<200){
    int got=send(client,p,n,0);
    if(got>0){p+=got;n-=got;}
    else if(got<0&&(errno==EAGAIN||errno==EWOULDBLOCK))delay(1);
    else return false;
  }
  return n==0;
}
static bool reply(const uint8_t *p,int n){
  if(!inQuery||n<12||n>4096)return false;
  if(stream){
    uint8_t h[]={uint8_t(n>>8),uint8_t(n)};
    return writeAll(h,2)&&writeAll(p,n);
  }
  return sendto(udp,p,n,0,reinterpret_cast<sockaddr*>(&peer),sizeof peer)==n;
}
static void tick(void (*handle)(uint8_t*,int)){
  if(WiFi.status()!=WL_CONNECTED){stop();return;}
  if(!retry||millis()-retry>=5000){
    retry=millis()?millis():1;refreshAddresses();
    if(!addressCount){WiFi.enableIpV6();closeFd(udp);closeFd(listener);closeFd(client);}
    else {if(udp<0)udp=openSocket(SOCK_DGRAM);if(listener<0)listener=openSocket(SOCK_STREAM);}
  }
  if(!addressCount)return;
  if(udp>=0){
    sockaddr_in6 source{};socklen_t sl=sizeof source;
    int n=recvfrom(udp,packet,sizeof packet,0,reinterpret_cast<sockaddr*>(&source),&sl);
    if(n>0){
      refreshAddresses();
      if(!allowed(source))rejected++;
      else if(n<=1232){peer=source;inQuery=true;stream=false;udpQueries++;handle(packet,n);inQuery=false;}
    }
  }
  if(listener>=0&&client<0){
    sockaddr_in6 source{};socklen_t sl=sizeof source;
    int fd=accept(listener,reinterpret_cast<sockaddr*>(&source),&sl);
    if(fd>=0){
      refreshAddresses();
      if(!allowed(source)||fcntl(fd,F_SETFL,O_NONBLOCK)<0){rejected++;close(fd);}
      else {client=fd;started=millis();received=0;needed=2;}
    }
  }
  if(client<0)return;
  if(millis()-started>=1200){closeFd(client);return;}
  int n=recv(client,frame+received,needed-received,0);
  if(n==0||(n<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK)){closeFd(client);return;}
  if(n<0)return;
  received+=n;
  if(received!=needed)return;
  if(needed==2){
    needed=2+(size_t(frame[0])<<8)+frame[1];
    if(needed<19||needed>sizeof frame)closeFd(client);
    return;
  }
  sockaddr_in6 source{};socklen_t sl=sizeof source;
  refreshAddresses();
  if(getpeername(client,reinterpret_cast<sockaddr*>(&source),&sl)==0&&allowed(source)){
    peer=source;inQuery=true;stream=true;tcpQueries++;handle(frame+2,needed-2);inQuery=false;stream=false;
  }else rejected++;
  closeFd(client);
}
}
