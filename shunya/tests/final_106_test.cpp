// 1.0.6 final correction round: acquisition retry with invalid RH, ntfy gate,
// TFT mode validation, OTA guard failure paths.
#include "../Shunya/acquire.h"
#include "../Shunya/gates.h"
#include "../Shunya/ota_guard.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
using namespace chamber;
// ---- fake SHT4x driven through the real acquire() retry mechanism ----
struct FakeSht{bool online=true;float t=25,rh=101;int inits=0,reads=0;};
static FakeSht top,bot;
static void sample(Controller& c,bool& tb,uint32_t& tt,bool& bb,uint32_t& bt,uint32_t n){
  acquire([&]{++top.inits;return top.online;},[&](float& t,float& h){++top.reads;if(!top.online)return false;t=top.t;h=top.rh;return true;},c.top,tb,tt,n,0,0);
  acquire([&]{++bot.inits;return bot.online;},[&](float& t,float& h){++bot.reads;if(!bot.online)return false;t=bot.t;h=bot.rh;return true;},c.bottom,bb,bt,n,0,0);
}
// ---- fake ESP-IDF for the OTA guard ----
static int markRc=0,rollbackRc=-1;static bool holdOk=true,holdState=false;static int rollbacks=0,marks=0;static std::vector<std::string> logs;
static OtaGuardOps ops={
  []{++marks;return markRc;},
  []{++rollbacks;return rollbackRc;},
  [](bool on){if(!holdOk)return false;holdState=on;return true;},
  [](const char* m){logs.push_back(m);},
  [](int e){return e?"ESP_FAIL":"ESP_OK";}
};
static void resetIdf(){markRc=0;rollbackRc=-1;holdOk=true;holdState=false;rollbacks=marks=0;logs.clear();}
int main(){
 // 1a. Persistent invalid RH (wet bottom, 101 %) + one transient 39 °C reading: the
 //     sensor keeps being read every second and the hot latch trips.
 {Controller c;c.cfg.mist_period_min=0;c.cfg.fae_period_min=0;c.ext.bottom_use=BOTTOM_RH_IGNORED;c.cfg.temperature_target=30;
  top=FakeSht{};top.rh=70;bot=FakeSht{};bot.rh=101;bool tb=false,bb=false;uint32_t tt=0,bt=0;uint32_t n=SENSOR_RETRY_MS;
  for(int i=0;i<150;++i,n+=SENSOR_MS){sample(c,tb,tt,bb,bt,n);c.tick(n);}
  assert(bb&&bot.inits==1&&bot.reads==150);          // never dropped for invalid RH
  assert(!c.bottom.usable(n)&&c.bottom.tUsable(n-SENSOR_MS)&&!c.hot);
  bot.t=39;sample(c,tb,tt,bb,bt,n);c.tick(n);assert(c.hot&&c.hotBottom&&!c.out.heat);
  bot.t=25;n+=SENSOR_MS;sample(c,tb,tt,bb,bt,n);c.tick(n);assert(c.hot);}
 // 1b. Bus failures still restart the sensor: three misses, then a re-init after SENSOR_RETRY_MS.
 {Controller c;top=FakeSht{};top.rh=70;bot=FakeSht{};bot.rh=80;bool tb=false,bb=false;uint32_t tt=0,bt=0;uint32_t n=SENSOR_RETRY_MS;
  for(int i=0;i<5;++i,n+=SENSOR_MS)sample(c,tb,tt,bb,bt,n);assert(bb&&bot.inits==1);
  bot.online=false;for(int i=0;i<3;++i,n+=SENSOR_MS)sample(c,tb,tt,bb,bt,n);assert(!bb&&!c.bottom.healthy&&!c.bottom.tHealthy);
  bot.online=true;int inits=bot.inits;uint32_t lost=n;
  while(!bb){sample(c,tb,tt,bb,bt,n);n+=SENSOR_MS;}(void)lost;assert(bot.inits==inits+1);}
 // 2. ntfy: silent with no sensor during the grace period, fault reported after it.
 {Controller c;assert(!ntfyFault(c,30000)&&!ntfyMayReport(true,c,ntfyFault(c,30000)));
  assert(ntfyFault(c,61000)&&ntfyMayReport(true,c,ntfyFault(c,61000)));assert(!ntfyMayReport(false,c,true));
  c.top.ever=true;assert(ntfyMayReport(true,c,false));}
#ifdef SHUNYA_SIM
 static_assert(NTFY_TOPIC[0]==0,"SIM build must not have an ntfy topic");
#else
 assert(NTFY_TOPIC[0]!=0);
#endif
 // 3. TFT mode validation.
 assert(!tftModeOk(0x00)&&!tftModeOk(0xFF)&&!tftModeOk(0x08)&&tftModeOk(0x9C)&&tftModeOk(0x1C));
 // 4a. Normal confirmation.
 {resetIdf();OtaGuard g;g.pending=true;g.service(ops,130000,true,true,false,false,true,120000,1800000);assert(!g.pending&&marks==1);}
 // 4b. Deadline -> hold -> rollback fails -> mark valid fails: verification stays pending, hold is released.
 {resetIdf();OtaGuard g;g.pending=true;
  g.service(ops,1800000,true,false,false,false,true,120000,1800000);assert(g.rollingBack&&holdState);
  markRc=-1;g.service(ops,1801000,true,false,false,true,true,120000,1800000);
  assert(rollbacks==1&&g.rollbackFailed&&g.pending&&!holdState&&!g.releaseHold);
  for(int i=0;i<5;++i)g.service(ops,1802000+i*1000,true,false,false,false,true,120000,1800000);
  assert(g.pending&&rollbacks==1&&!holdState);          // no second rollback, no new hold
  markRc=0;g.service(ops,1810000,true,false,false,false,true,120000,1800000);assert(!g.pending);}
 // 4c. Rollback fails and OTA_OFF fails: the hold is retried until it is released.
 {resetIdf();OtaGuard g;g.pending=true;g.service(ops,1800000,true,false,false,false,true,120000,1800000);
  holdOk=false;g.service(ops,1801000,true,false,false,true,true,120000,1800000);assert(holdState&&g.releaseHold&&!g.pending);
  g.service(ops,1802000,true,false,false,true,true,120000,1800000);assert(holdState&&g.releaseHold);
  holdOk=true;g.service(ops,1803000,true,false,false,true,true,120000,1800000);assert(!holdState&&!g.releaseHold);}
 // 4d. A failed confirm is retried and never clears pending; a failed OTA_ON does not start a rollback.
 {resetIdf();OtaGuard g;g.pending=true;markRc=-1;for(int i=0;i<40;++i)g.service(ops,130000+i*1000,true,true,false,false,true,120000,1800000);
  assert(g.pending&&marks==40);holdOk=false;g.service(ops,1800000,true,true,false,false,true,120000,1800000);assert(!g.rollingBack&&!holdState);
  holdOk=true;g.service(ops,1801000,true,true,false,false,true,120000,1800000);assert(g.rollingBack&&holdState);}
 // 4e. No rollback while an install is approved, and none before the cooldown is safe.
 {resetIdf();OtaGuard g;g.pending=true;g.service(ops,1800000,true,false,true,false,true,120000,1800000);assert(!g.rollingBack);
  g.service(ops,1801000,true,false,false,false,true,120000,1800000);g.service(ops,1802000,true,false,false,true,false,120000,1800000);assert(rollbacks==0);}
 std::cout<<"PASS 1.0.6 final: acquisition keeps temperature with invalid RH (39 C latched), bus re-init, ntfy no-sensor fault after grace, TFT 0x00/0xFF rejected, OTA guard failure paths\n";
}
