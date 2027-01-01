#include "../ipv6_policy.h"
#include <arpa/inet.h>
#include <cassert>
#include <cstdio>
bool check(const char *peer,const char *own){
  uint8_t a[16],b[16];assert(inet_pton(AF_INET6,peer,a)==1);assert(inet_pton(AF_INET6,own,b)==1);
  return HBv6Policy::peerAllowed(a,b);
}
int main(){
  assert(check("fe80::2","fe80::1"));
  assert(!check("fe80::1","fe80::1"));
  assert(!check("fe80::2","2001:db8::1"));
  assert(check("fd01:2:3:4::2","fd01:2:3:4::1"));
  assert(check("2001:db8:1:2::2","2001:db8:1:2::1"));
  assert(!check("2001:db8:1:3::2","2001:db8:1:2::1"));
  assert(!check("::","fe80::1"));
  assert(!check("::1","fe80::1"));
  assert(!check("ff02::1","fe80::1"));
  assert(!check("::ffff:192.168.1.2","fe80::1"));
  assert(!check("fd01:2:3:5::2","fd01:2:3:4::1"));
  puts("11 verificacoes IPv6 OK");
}
