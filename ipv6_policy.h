#pragma once
#include <stdint.h>
#include <string.h>
namespace HBv6Policy {
inline bool linkLocal(const uint8_t *a){return a[0]==0xfe&&(a[1]&0xc0)==0x80;}
inline bool localOrGlobal(const uint8_t *a){return (a[0]&0xfe)==0xfc||(a[0]&0xe0)==0x20;}
// Conservative residential policy: link-local or a matching local /64.
// Does not replace firewall/RA configuration on the router.
inline bool peerAllowed(const uint8_t *peer,const uint8_t *own){
  if(!memcmp(peer,own,16))return false;
  if(linkLocal(peer))return linkLocal(own);
  return localOrGlobal(peer)&&localOrGlobal(own)&&!memcmp(peer,own,8);
}
}
