// Shunya 1.0.6 controller tests: independent heater thermostat, humidifier
// without heater interlock, lower-sensor modes, mist deadlock fix, safety.
#include "../Shunya/status_view.h"
#include <cassert>
#include <cstdio>
#include <iostream>
#include <random>
#include <algorithm>
#include <climits>
#include <cstring>
using namespace chamber;
static void feed(Controller& c,uint32_t n,float t,float b,float rht,float rhb){c.top.ingest(true,t,rht,n);c.bottom.ingest(true,b,rhb,n);}
static void ready(Controller& c,uint32_t n,float t,float b,float rht,float rhb){for(int i=0;i<3;++i)feed(c,n,t,b,rht,rhb);}
static void step(Controller& c,uint32_t n,float t,float b,float rht,float rhb){feed(c,n,t,b,rht,rhb);c.tick(n);}
static Controller fresh(uint8_t use=BOTTOM_RH_IGNORED){Controller c;c.cfg.mist_period_min=0;c.cfg.fae_period_min=0;c.ext.bottom_use=use;return c;}
// Safety invariants that hold in every mode.
static void invariant(const Controller& c,uint32_t n){
  if(c.out.heat){assert(c.heatReady(n)&&!c.hot&&!c.ota&&!c.shutdown&&!c.bootGuard(n)&&!c.mistSettling(n));assert(!c.out.mist&&!c.out.exhaust);
    assert(c.top.t<c.cfg.temperature_target+c.cfg.top_margin);assert(c.cfg.heater==Mode::AUTO);}
  assert(!(c.out.hum&&(c.out.mist||c.out.exhaust)));assert(!(c.out.mist&&c.out.exhaust));
  if(c.out.hum||c.out.mist){assert(c.high(n)<c.cfg.high_rh);}
  if(c.out.mist)assert(!c.waterLocked(n));
  if(c.hot||c.ota||c.shutdown||!c.any(n)||c.bootGuard(n))assert(!c.out.heat&&!c.out.hum&&!c.out.mist&&!c.out.exhaust);
}
int main(){
 // 1. Control temperature: top-led, bottom at its weight; modes change roles.
 {Controller c=fresh();ready(c,0,28,20,80,98);assert(std::fabs(c.controlT(0)-(28*.75f+20*.25f))<1e-4);
  assert(c.bottomT(0)&&!c.bottomRH(0));assert(c.high(0)==80&&c.low(0)==80);
  c.ext.bottom_use=BOTTOM_FULL;assert(c.high(0)==98&&c.low(0)==80);
  c.ext.bottom_use=BOTTOM_IGNORED;assert(c.controlT(0)==28&&!c.bottomT(0)&&c.high(0)==80);
  c.ext.bottom_use=BOTTOM_RH_IGNORED;c.ext.bottom_weight_pct=0;assert(c.controlT(0)==28);}
 // 2. Thermostat deadband with anti-chatter; no preheat purge with a wet bottom.
 {Controller c=fresh();c.cfg.temperature_target=28;ready(c,0,27,26,84,99);c.tick(0);assert(!c.out.heat&&c.state==State::BOOT_SAFE);
  step(c,120000,27.8f,26,84,99);  // control 27.35 <= 27.7 -> on
  assert(c.out.heat&&c.state==State::HEATING&&!c.out.exhaust);
  step(c,121000,28.6f,27,84,99);  // control 28.2 >= 28.2 but min-on 30 s holds
  assert(c.out.heat);
  step(c,150000,28.6f,27,84,99);assert(!c.out.heat&&c.state==State::IDLE);
  step(c,151000,27.5f,26,84,99);assert(c.heatPending&&!c.out.heat);   // min-off 30 s
  step(c,180000,27.5f,26,84,99);assert(c.out.heat);
  step(c,190000,28.0f,27.6f,84,99);assert(c.out.heat);                // inside deadband: keep heating
  step(c,220000,30.0f,26,84,99);assert(!c.out.heat&&!strcmp(statusView(c,220000).blocked_by[0],"top at ceiling"));}
 // 3. Humidifier runs WITH the heater (interlock removed), demand from the top only.
 {Controller c=fresh();c.cfg.temperature_target=28;c.cfg.humidity_target=85;ready(c,0,25,22,70,99);
  step(c,120000,25,22,70,99);assert(c.out.heat&&c.out.hum);invariant(c,120000);
  // 1.0.5 humStarved/heat lock is gone: hum runs full 600 s then pauses 60 s, heater untouched.
  for(uint32_t n=121000;n<=720000;n+=1000){step(c,n,25,22,70,99);invariant(c,n);assert(c.out.heat||c.heatResting||!c.heatPending);}
  assert(!c.out.hum&&c.humPaused);}
 // 4. Report-14 pattern: bottom pinned at 98-99%, top 80%. RH_IGNORED -> no purges, no hum cutoff.
 {Controller c=fresh();c.cfg.fae_period_min=0;ready(c,0,24,21,80,99);int exh=0;
  for(uint32_t n=120000;n<=3600000;n+=1000){step(c,n,24,21,80,99);exh+=c.out.exhaust;invariant(c,n);}
  assert(exh==0&&c.out.heat);
  // Same readings with FULL (1.0.5 RH roles): high RH purges reappear.
  c=fresh(BOTTOM_FULL);ready(c,0,24,21,80,99);exh=0;
  for(uint32_t n=120000;n<=3600000;n+=1000){step(c,n,24,21,80,99);exh+=c.out.exhaust;invariant(c,n);}
  assert(exh>0);}
 // 5. 1.0.5 deadlock (heater-blocked-mist-starvation.md): RH 95.5/96, mist AUTO, chamber cooling.
 //    1.0.6 skips the mist that cannot run and keeps heating.
 for(uint8_t use:{BOTTOM_FULL,BOTTOM_RH_IGNORED}){
  Controller c=fresh(use);c.cfg.mist_period_min=180;c.cfg.temperature_target=25;ready(c,0,25.5f,24.5f,95.5f,96);
  uint32_t heatMs=0,wantMs=0;
  for(uint32_t n=0;n<=9u*3600000u;n+=1000){float f=n/(9.f*3600000);float t=25.5f-3.8f*f,b=24.5f-3.4f*f;step(c,n,t,b,95.5f,96);invariant(c,n);
   if(c.heatPending)wantMs+=1000;if(c.out.heat)heatMs+=1000;}
  assert(c.mistSkipped&&!c.mistPending);
  assert(heatMs>wantMs*0.9);  // heater served >90% of the demanded time (rest: run-limit rests)
 }
 // 6. Run limit: 20 min continuous, then 60 s rest, then resumes.
 {Controller c=fresh();c.cfg.temperature_target=30;ready(c,0,20,18,70,90);c.cfg.humidifier=Mode::OFF;
  uint32_t on=0;for(uint32_t n=120000;n<=120000+MAX_HEAT_MS+HEAT_REST_MS+2000;n+=1000){step(c,n,20,18,70,90);if(c.out.heat)on=n;
   if(n==120000+MAX_HEAT_MS+1000){assert(!c.out.heat&&c.heatResting&&c.state==State::POST_HEAT_COOLDOWN);}}
  assert(c.out.heat);}
 // 7. Mist overdue while heat is continuously wanted: heater yields once, mist runs, heat resumes.
 {Controller c=fresh();c.cfg.temperature_target=30;c.cfg.mist_period_min=30;c.cfg.humidifier=Mode::OFF;ready(c,0,20,18,70,90);
  bool misted=false,resumed=false;for(uint32_t n=120000;n<=6000000;n+=1000){step(c,n,20,18,70,90);invariant(c,n);if(c.out.mist)misted=true;if(misted&&c.out.heat)resumed=true;}
  assert(misted&&resumed);}
 // 8. Exhaust (FAE) only while the heater is off; then the heater waits (bounded).
 {Controller c=fresh();c.cfg.fae_period_min=10;c.cfg.temperature_target=26;ready(c,0,26.5f,25,80,95);int both=0;bool fae=false;
  for(uint32_t n=120000;n<=3000000;n+=1000){float t=(n/600000)%2?25.2f:26.6f;step(c,n,t,t-1,80,95);invariant(c,n);if(c.out.exhaust)fae=true;both+=c.out.exhaust&&c.out.heat;}
  assert(fae&&!both);}
 // 9. Sensor roles: top lost -> no heat; bottom lost -> heat continues on top.
 {Controller c=fresh();c.cfg.temperature_target=28;ready(c,0,25,22,70,99);step(c,120000,25,22,70,99);assert(c.out.heat);
  for(int i=0;i<3;++i)c.bottom.ingest(false,0,0,121000);c.top.ingest(true,25,70,121000);c.tick(121000);assert(c.out.heat&&std::fabs(c.controlT(121000)-25)<1e-4);
  for(int i=0;i<3;++i)c.top.ingest(false,0,0,122000);c.tick(122000);assert(!c.out.heat&&c.state==State::FAULT);}
 {Controller c=fresh(BOTTOM_IGNORED);ready(c,0,25,22,70,99);for(int i=0;i<3;++i)c.top.ingest(false,0,0,120000);c.tick(120000);assert(c.state==State::FAULT&&!c.out.heat);}
 // 10. Hot latch from either sensor (even an ignored one); recovery after 120 s.
 {Controller c=fresh(BOTTOM_IGNORED);ready(c,0,25,22,70,99);step(c,120000,25,22,70,99);step(c,121000,25,38,70,99);assert(c.hot&&!c.out.heat&&c.state==State::FAULT);
  step(c,122000,25,30,70,99);step(c,241999,25,30,70,99);assert(c.hot);step(c,242000,25,30,70,99);assert(!c.hot);}
 // 11. OTA hold: outputs off, reboot waits for post-heat cooldown.
 {Controller c=fresh();ready(c,0,22,20,70,90);step(c,120000,22,20,70,90);assert(c.out.heat);c.ota=true;step(c,121000,22,20,70,90);
  assert(c.state==State::OTA_SAFE&&!c.out.heat&&!c.out.hum&&!c.safeToReboot(121000));step(c,241000,22,20,70,90);assert(c.safeToReboot(241000));}
 // 12. Rollover-safe timers.
 {Controller c(0xffff0000u);c.cfg.mist_period_min=0;c.cfg.fae_period_min=0;uint32_t n=0xffff0000u+120000u;ready(c,n,22,20,70,90);c.tick(n);assert(c.out.heat);}
 // 13. Reasons say when the bottom is disregarded.
 {Controller c=fresh();ready(c,0,22,20,70,90);step(c,120000,22,20,70,90);assert(strstr(c.reason,"Heater ON")&&strstr(c.reason,"[bottom RH ignored]"));
  c.ext.bottom_use=BOTTOM_FULL;step(c,121000,22,20,70,90);assert(!strchr(c.reason,'['));}
 // 14. Status view is read-only.
 {Controller c=fresh();ready(c,0,22,20,70,90);step(c,120000,22,20,70,90);Controller frozen=c;statusView(c,123456);assert(!memcmp(&c,&frozen,sizeof(c)));}
 // 16. Review fix: a sensor that tripped the latch must itself show recovery; offline is not recovery.
 {Controller c=fresh();c.cfg.temperature_target=30;ready(c,0,25,25,70,90);step(c,120000,25,25,70,90);assert(c.out.heat);
  step(c,121000,25,39,70,90);assert(c.hot&&c.hotBottom&&!c.hotTop&&!c.out.heat);
  uint32_t n=122000;for(;n<=600000;n+=1000){c.top.ingest(true,25,70,n);c.bottom.ingest(false,NAN,NAN,n);c.tick(n);assert(c.hot&&!c.out.heat);}
  for(;n<=730000;n+=1000)step(c,n,25,30,70,90);assert(!c.hot&&!c.hotBottom);step(c,n,25,30,70,90);assert(c.out.heat);
  // A restored latch (after reboot) needs both sensors, as in 1.0.5.
  Controller r=fresh();r.cfg.temperature_target=30;r.hot=r.hotTop=r.hotBottom=true;ready(r,0,25,25,70,90);
  for(uint32_t m=120000;m<=600000;m+=1000){r.top.ingest(true,25,70,m);r.bottom.ingest(false,NAN,NAN,m);r.tick(m);assert(r.hot&&!r.out.heat);}}
 // 17. Review fix: an out-of-range RH never hides an over-temperature reading; bottom temperature still counts.
 {Controller c=fresh();c.cfg.temperature_target=30;ready(c,0,25,25,70,90);step(c,120000,25,25,70,90);assert(c.out.heat);
  c.top.ingest(true,25,70,121000);c.bottom.ingest(true,39,99,121000,0,3);c.tick(121000);assert(c.hot&&!c.out.heat);
  Controller w=fresh();ready(w,0,26,20,70,103);assert(!w.bottom.usable(0)&&w.bottom.tUsable(0)&&w.bottomT(0));
  assert(std::fabs(w.controlT(0)-(26*.75f+20*.25f))<1e-4);}
 // 18. Review fix: no humidifier blips while an exhaust waits for a running heater.
 {Controller c=fresh();c.cfg.temperature_target=35;c.cfg.fae_period_min=1;ready(c,0,22,20,70,90);
  bool was=false;uint32_t onAt=0,shortest=UINT32_MAX;
  for(uint32_t n=120000;n<=1300000;n+=50){step(c,n,22,20,70,90);invariant(c,n);
   if(c.out.hum&&!was)onAt=n;if(!c.out.hum&&was)shortest=std::min(shortest,n-onAt);was=c.out.hum;}
  assert(shortest>=1000);}
 // 19. Review fix: the 60 s rest follows every run-limit stop, even if demand clears on that tick.
 {Controller c=fresh();c.cfg.temperature_target=30;ready(c,0,25,25,70,90);step(c,120000,25,25,70,90);assert(c.out.heat);
  for(uint32_t n=121000;n<1320000;n+=1000)step(c,n,25,25,70,90);assert(c.out.heat);
  step(c,1320000,31,30,70,90);assert(!c.out.heat&&c.heatResting);
  for(uint32_t n=1321000;n<1380000;n+=1000){step(c,n,25,25,70,90);assert(!c.out.heat);}
  step(c,1380000,25,25,70,90);assert(c.out.heat);}
 // 20. Review fix: a planned reboot waits for the post-mist settle.
 {Controller c=fresh();c.cfg.temperature_target=27;c.cfg.post_mist_sec=900;ready(c,0,28,27,70,90);step(c,120000,28,27,70,90);
  c.requestMist();step(c,121000,28,27,70,90);assert(c.out.mist);c.shutdown=true;step(c,122000,28,27,70,90);assert(!c.out.mist&&!c.safeToReboot(122000));
  step(c,1000000,28,27,70,90);assert(!c.safeToReboot(1000000));step(c,1023000,28,27,70,90);assert(c.safeToReboot(1023000));}
 // 15. Randomised safety: 600,000 steps over all modes, glitches, manual requests, OTA toggles.
 std::mt19937 rng(10600);uint32_t n=0xff000000;Controller c(n);
 for(int i=0;i<600000;++i){n+=50;if(i%50000==0){c.ext.bottom_use=rng()%3;c.ext.bottom_weight_pct=rng()%51;c.cfg.heater=rng()%4?Mode::AUTO:Mode::OFF;}
  float t=18+(rng()%2300)/100.f,b=18+(rng()%2300)/100.f;c.top.ingest(rng()%200!=0,t,30+(rng()%7100)/100.f,n);c.bottom.ingest(rng()%200!=0,b,30+(rng()%7100)/100.f,n);
  if(rng()%2000==0)c.requestMist();if(rng()%3000==0)c.requestHum(n);if(rng()%5000==0)c.requestExhaust();if(rng()%10000==0)c.ota=!c.ota;c.tick(n);invariant(c,n);}
 std::cout<<"PASS 1.0.6 control: weighted thermostat, hum with heat, bottom modes, mist deadlock fix, run limit, exhaust/mist bounds, sensor roles, safety, review fixes (latch source, temp-only validity, hum blips, rest, reboot settle), 600,000 random steps\n";
}
