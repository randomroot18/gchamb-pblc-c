#include "../Shunya/portal.h"
#include "../Shunya/wifi_state.h"
#include <cassert>
#include <iostream>
#include <string>
using namespace portal;
static bool form(const std::string& s){Credentials c;return parse(s.data(),s.size(),c);}
int main(){
 Credentials c;std::string s="ssid=A%26B+%22lab%22&password=1234%2B678";assert(parse(s.data(),s.size(),c));assert(!strcmp(c.ssid,"A&B \"lab\"")&&!strcmp(c.password,"1234+678"));
 assert(form("ssid=Hidden&password="));assert(!form("ssid=&password="));assert(!form("ssid=lab"));assert(!form("ssid=lab&password=123"));assert(!form("ssid=lab&password=&ssid=again"));assert(!form("ssid=%00lab&password="));assert(!form("ssid=%GG&password="));assert(!form("ssid=lab&password=&extra=x"));assert(!form("ssid="+std::string(33,'x')+"&password="));assert(!form("ssid=lab&password="+std::string(64,'x')));assert(form("ssid="+std::string(32,'x')+"&password="+std::string(63,'x')));
 using namespace provisioning;Flow f;uint32_t now=0xfffffff0;f.connect(now);assert(f.onboarding&&f.phase==Phase::CONNECT_GRACE&&!f.due(now+1999,2000)&&f.due(now+2000,2000));f.enter(Phase::FAILED,now+30000);assert(!f.returnDue(now+54999)&&f.returnDue(now+55000));f.setup(now);assert(!f.onboarding&&f.phase==Phase::SETUP_GRACE);
 std::cout<<"PASS: bounded form decoding, duplicate/missing/invalid fields, hidden/open networks, deferred timing and rollover\n";
}
