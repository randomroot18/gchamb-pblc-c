#pragma once
#include "config.h"
#include <cmath>
#include <cstring>
#include <algorithm>
namespace chamber {
inline uint32_t elapsed(uint32_t now,uint32_t then){return now-then;}
enum class Mode:uint8_t {AUTO,OFF};
enum class State:uint8_t {BOOT_SAFE,IDLE,HEATING,POST_HEAT_COOLDOWN,PREHEAT_PURGE,PREHEAT_SETTLE,HUMIDIFYING,MISTING,POST_MIST_SETTLE,HIGH_RH_PURGE,FAE,FAULT,OTA_SAFE};
inline const char* stateName(State s){static const char* names[]={"BOOT_SAFE","IDLE","HEATING","POST_HEAT_COOLDOWN","PREHEAT_PURGE","PREHEAT_SETTLE","HUMIDIFYING","MISTING","POST_MIST_SETTLE","HIGH_RH_PURGE","FAE","FAULT","OTA_SAFE"};return names[(unsigned)s];}
enum class HumidityReducer:uint8_t {DRIEST,WETTEST};
struct ConfigV1 {
#define SHUNYA_F(n,d,lo,hi) float n=d;
#define SHUNYA_U(n,d,lo,hi) uint32_t n=d;
#define SHUNYA_M(n,d,lo,hi) Mode n=static_cast<Mode>(d);
  CLIMATE_FLOAT_V1(SHUNYA_F)
  CLIMATE_UINT_V1(SHUNYA_U)
  CLIMATE_RH_V1(SHUNYA_F)
  CLIMATE_PURGE_V1(SHUNYA_U)
  CLIMATE_MODES(SHUNYA_M)
#undef SHUNYA_F
#undef SHUNYA_U
#undef SHUNYA_M
};
// Exact persisted layouts retained for installed firmware compatibility.
struct Config: ConfigV1 {
#define SHUNYA_F(n,d,lo,hi) float n=d;
  CLIMATE_OFFSETS(SHUNYA_F)
#undef SHUNYA_F
  HumidityReducer humidity_reducer=HumidityReducer::DRIEST;
};
static_assert(sizeof(ConfigV1)==68,"Unexpected schema-1 layout");
static_assert(sizeof(Config)==88,"Unexpected climate layout");
inline bool validConfig(const Config& c){
#define SHUNYA_CHECK(n,d,lo,hi) if(!std::isfinite(static_cast<double>(c.n))||static_cast<double>(c.n)<lo||static_cast<double>(c.n)>hi)return false;
 CLIMATE_FLOAT_V1(SHUNYA_CHECK) CLIMATE_UINT_V1(SHUNYA_CHECK) CLIMATE_RH_V1(SHUNYA_CHECK) CLIMATE_PURGE_V1(SHUNYA_CHECK) CLIMATE_OFFSETS(SHUNYA_CHECK)
 CLIMATE_MODES(SHUNYA_CHECK) CLIMATE_REDUCER(SHUNYA_CHECK)
#undef SHUNYA_CHECK
 return c.preheat_rh<c.high_rh;
}
struct Sensor {
  float t=NAN,rh=NAN; bool healthy=false,fresh=false,ever=false;
  uint8_t good=0,bad=0; uint32_t lastGood=0,lastAttempt=0;
  // 1.0.6: temperature is qualified on its own, so an out-of-range RH (wet
  // membrane, RH offset) can never hide a valid over-temperature reading.
  float tv=NAN; bool tHealthy=false,tFresh=false; uint8_t tGood=0,tBad=0; uint32_t tLastGood=0;
  void ingest(bool ok,float temp,float humidity,uint32_t now,float tOffset=0,float rhOffset=0){
    lastAttempt=now;
    temp+=tOffset;humidity+=rhOffset; // Calibrate BEFORE plausibility checks and reducers; never clamp invalid RH.
    tFresh=ok&&std::isfinite(temp)&&temp>=MIN_SENSOR_C&&temp<=MAX_SENSOR_C;
    fresh=tFresh&&std::isfinite(humidity)&&humidity>=0&&humidity<=100;
    if(tFresh){tv=temp;tLastGood=now;tBad=0;if(tGood<3)++tGood;if(tGood>=3)tHealthy=true;}
    else{tGood=0;if(tBad<3)++tBad;if(tBad>=3){tHealthy=false;tv=NAN;}}
    if(fresh){t=temp;rh=humidity;lastGood=now;bad=0;if(good<3)++good;if(good>=3){healthy=true;ever=true;}}
    else{good=0;if(bad<3)++bad;if(bad>=3){healthy=false;t=rh=NAN;}}
  }
  bool tUsable(uint32_t now) const{return tHealthy&&elapsed(now,lastAttempt)<=SENSOR_STALE_MS;}
  bool tRecent(uint32_t now) const{return tFresh&&elapsed(now,tLastGood)<=SENSOR_STALE_MS;}
  // Non-heater control may bridge one/two glitches with the last good sample.
  // Three failed attempts remove it; a stalled acquisition stream still expires.
  bool usable(uint32_t now) const{return healthy&&elapsed(now,lastAttempt)<=SENSOR_STALE_MS;}
};
struct Outputs {bool heat=false,hum=false,mist=false,exhaust=false;};
// 1.0.6 extension settings, stored in their own NVS namespace (sh-ext) so the
// 1.0.5 climate/system blobs keep their exact layout.
struct ExtConfig {uint8_t bottom_use=DEFAULT_BOTTOM_USE,bottom_weight_pct=DEFAULT_BOTTOM_WEIGHT_PCT,reserved[2]={0,0};};
static_assert(sizeof(ExtConfig)==4,"Unexpected ext layout");
inline bool validExt(const ExtConfig& e){return e.bottom_use<=BOTTOM_IGNORED&&e.bottom_weight_pct<=MAX_BOTTOM_WEIGHT_PCT;}
inline const char* bottomUseName(uint8_t u){return u==BOTTOM_FULL?"use":u==BOTTOM_IGNORED?"ignored":"rh_ignored";}
// Reasons are static strings (snapshots copy the pointer). Each has a variant
// per lower-sensor mode so the ntfy line says when the bottom is disregarded.
#define SHUNYA_REASONS(X) \
 X(BOOT,"Boot cooldown; validating sensors") X(HOT,"HIGH TEMPERATURE - heater locked out") \
 X(OTA,"Update approved; outputs OFF") X(SHUTDOWN,"Restart requested; outputs OFF") \
 X(NOSENSOR,"No usable sensor - outputs OFF; retrying") \
 X(HEAT_ON,"Heater ON - holding target") X(HEAT_REST,"Heater resting after 20 min run") \
 X(AT_TARGET,"At target - heater idle") X(HEAT_OFF_MODE,"Heater OFF (mode)") X(TOP_LIMIT,"Top at ceiling - heater paused") \
 X(TOP_DOWN,"Top sensor unusable - heater disabled") X(HEAT_WAIT,"Heater waiting for exhaust/mist to finish") \
 X(HUM,"Humidifier ON") X(HEAT_HUM,"Heater ON + humidifier ON") X(MIST,"Mist ON") X(MIST_SETTLE,"Mist settling - heater paused") \
 X(PURGE,"High humidity purge") X(FAE,"Fresh air exchange") X(MIST_YIELD,"Mist overdue - heater paused for mist")
enum class Why:uint8_t {
#define SHUNYA_W(id,text) id,
 SHUNYA_REASONS(SHUNYA_W)
#undef SHUNYA_W
 COUNT};
inline const char* whyText(Why w,uint8_t bottomUse){
#define SHUNYA_W(id,text) {text, text " [bottom RH ignored]", text " [bottom sensor ignored]"},
 static const char* table[][3]={SHUNYA_REASONS(SHUNYA_W)};
#undef SHUNYA_W
 return table[(unsigned)w][bottomUse<=BOTTOM_IGNORED?bottomUse:BOTTOM_RH_IGNORED];
}
struct Controller {
  Config cfg; ExtConfig ext; Sensor top,bottom; Outputs out;
  State state=State::BOOT_SAFE;   // reported (display / telemetry) state, derived each tick
  State chan=State::IDLE;         // water / air channel: IDLE, HUMIDIFYING, MISTING, POST_MIST_SETTLE, HIGH_RH_PURGE, FAE
  uint32_t chanAt=0;
  // Heat channel (independent of humidifier).
  bool heatPending=false,heatOn=false,heatStopped=false,heatResting=false;
  uint32_t heatOnAt=0,heatOffAt=0,heatRestAt=0;
  // Water / air channel.
  bool mistPending=false,faePending=false,manualMist=false,manualHum=false,manualExhaust=false;
  bool hotTop=false,hotBottom=false; // which sensor(s) tripped; a restored latch sets both (1.0.5 rule)
  bool hot=false,ota=false,shutdown=false,purgeIneffective=false,disagreement=false;
  bool mistStopped=false,humPaused=false,purgeDone=false,mistSkipped=false;
  bool recoveryTiming=false,clearTiming=false,spreadTiming=false;
  bool mistWaitTracking=false,humDemand=false;
  uint32_t mistPendingAt=0;
  uint8_t ineffectiveCount=0;
  uint32_t bootAt=0,stateAt=0,mistOffAt=0,humPauseAt=0,purgeOffAt=0;
  uint32_t mistDueAt=0,faeDueAt=0,manualHumAt=0,recoveryAt=0,clearAt=0,spreadAt=0;
  uint32_t waterGuardMs=BOOT_GUARD_MS,mistGuardMs=120000;
  float purgeStart=NAN;
  Why why=Why::BOOT;
  const char* reason="Waiting for sensors and boot cooldown";
  explicit Controller(uint32_t now=0):chanAt(now),bootAt(now),stateAt(now),mistDueAt(now),faeDueAt(now){}
  // ---- sensor roles ----
  bool both(uint32_t n)const{return top.usable(n)&&bottom.usable(n);}          // raw, display only
  bool bottomRH(uint32_t n)const{return ext.bottom_use==BOTTOM_FULL&&bottom.usable(n);}
  bool bottomT(uint32_t n)const{return ext.bottom_use!=BOTTOM_IGNORED&&bottom.tUsable(n);}
  bool heatReady(uint32_t n)const{return top.usable(n)&&top.fresh;}           // top is the ceiling sensor
  bool any(uint32_t n)const{return top.usable(n)||bottomT(n);}
  float low(uint32_t n)const {bool t=top.usable(n),b=bottomRH(n);if(t&&b)return std::min(top.rh,bottom.rh);return t?top.rh:b?bottom.rh:NAN;}
  float high(uint32_t n)const {bool t=top.usable(n),b=bottomRH(n);if(t&&b)return std::max(top.rh,bottom.rh);return t?top.rh:b?bottom.rh:NAN;}
  float humidityDemandRH(uint32_t n)const{return cfg.humidity_reducer==HumidityReducer::WETTEST?high(n):low(n);}
  float bottomWeight(uint32_t n)const{return bottomT(n)?ext.bottom_weight_pct/100.f:0.f;}
  // The temperature the heater regulates: top-led, bottom at a low weight.
  float controlT(uint32_t n)const{if(!top.usable(n))return NAN;float w=bottomWeight(n);return top.t*(1-w)+(w>0?bottom.tv*w:0);}
  float average(uint32_t n)const{return both(n)?(top.t+bottom.t)/2:NAN;}      // raw mean, as 1.0.5 telemetry
  // ---- timers ----
  bool mistStarved(uint32_t n)const{return mistPending&&mistWaitTracking&&elapsed(n,mistPendingAt)>=MIST_STARVATION_MS;}
  bool bootGuard(uint32_t n)const{return elapsed(n,bootAt)<BOOT_GUARD_MS;}
  bool heatCooling(uint32_t n)const{return heatStopped&&elapsed(n,heatOffAt)<waterGuardMs;}
  // Water lock now applies to MIST only (droplets near a hot element). The humidifier no longer waits for the heater.
  bool waterLocked(uint32_t n)const{return bootGuard(n)||heatOn||heatCooling(n);}
  bool mistSettling(uint32_t n)const{return mistStopped&&elapsed(n,mistOffAt)<mistGuardMs;}
  bool heatLocked(uint32_t n)const{return bootGuard(n)||mistSettling(n);}
  bool exhaustBusy()const{return chan==State::FAE||chan==State::HIGH_RH_PURGE;}
  bool mistCanRun(uint32_t n)const{return cfg.mist==Mode::AUTO&&high(n)<cfg.high_rh;}
  bool mistPriority(uint32_t n)const{return mistStarved(n)&&mistCanRun(n);}
  bool safeToReboot(uint32_t n)const{return !bootGuard(n)&&!heatCooling(n)&&!mistSettling(n)&&!out.heat&&!out.mist&&!out.hum&&!out.exhaust;}
  void change(State s,uint32_t n){
    if(s==chan)return;
    if(chan==State::MISTING){mistStopped=true;mistOffAt=n;mistGuardMs=cfg.post_mist_sec*1000;mistDueAt=n;manualMist=false;mistPending=false;mistWaitTracking=false;}
    if(chan==State::FAE){faePending=false;manualExhaust=false;faeDueAt=n;}
    if(chan==State::HUMIDIFYING){humPaused=true;humPauseAt=n;}
    chan=s;chanAt=n;
  }
  void setHeat(bool on,uint32_t n){
    if(on==heatOn)return;heatOn=on;
    if(on){heatOnAt=n;heatStopped=false;}
    else{heatOffAt=n;heatStopped=true;waterGuardMs=cfg.post_heat_sec*1000;}
  }
  void applyConfig(const Config& c,uint32_t n){
    if(c.mist_period_min!=cfg.mist_period_min){mistDueAt=n;if(!manualMist){mistPending=false;mistWaitTracking=false;}}
    if(c.fae_period_min!=cfg.fae_period_min){faeDueAt=n;faePending=false;}
    if(c.mist==Mode::OFF){mistPending=false;manualMist=false;mistWaitTracking=false;}
    if(c.humidifier==Mode::OFF){manualHum=false;humDemand=false;}
    if(c.exhaust==Mode::OFF){manualExhaust=false;faePending=false;}
    if(c.heater==Mode::OFF)heatPending=false;
    cfg=c;
  }
  void applyExt(const ExtConfig& e){if(validExt(e))ext=e;}
  void requestMist(){if(!mistPending&&chan!=State::MISTING){mistPending=true;manualMist=true;}}
  void requestHum(uint32_t n){if(!manualHum){manualHum=true;manualHumAt=n;}}
  void requestExhaust(){manualExhaust=true;}
  void finishPurge(uint32_t n){
    float drop=purgeStart-high(n);
    if(!std::isfinite(drop)||drop<PURGE_DROP){if(ineffectiveCount<255)++ineffectiveCount;}else ineffectiveCount=0;
    if(ineffectiveCount>=2)purgeIneffective=true;
    purgeDone=true;purgeOffAt=n;change(State::IDLE,n);
  }
  void show(State s,uint32_t n){if(s!=state){state=s;stateAt=n;}}
  void allOff(State s,Why w,uint32_t n){setHeat(false,n);heatPending=false;change(State::IDLE,n);show(s,n);why=w;out={};reason=whyText(why,ext.bottom_use);}
  void tick(uint32_t n){
    // A fresh plausible over-temperature sample trips even during 3-read qualification. Both sensors count here, always.
    // Temperature-only validity: RH plays no part in the safety latch.
    if(top.tRecent(n)&&top.tv>=HARD_TEMP_C){hot=true;hotTop=true;}
    if(bottom.tRecent(n)&&bottom.tv>=HARD_TEMP_C){hot=true;hotBottom=true;}
    if(hot){
      // A sensor that tripped must itself show recovery; going offline is not recovery.
      // A sensor that did not trip may be offline (ordinary loss still allows heat).
      bool coolTop=top.tUsable(n)&&top.tv<=RECOVERY_TEMP_C;
      bool coolBottom=hotBottom?(bottom.tUsable(n)&&bottom.tv<=RECOVERY_TEMP_C):(!bottom.tUsable(n)||bottom.tv<=RECOVERY_TEMP_C);
      if(heatReady(n)&&coolTop&&coolBottom){if(!recoveryTiming){recoveryTiming=true;recoveryAt=n;}if(elapsed(n,recoveryAt)>=HOT_RECOVERY_MS){hot=false;hotTop=hotBottom=false;recoveryTiming=false;}}
      else recoveryTiming=false;
    }
    float rh=high(n);
    // Disagreement only on quantities that are actually used for control.
    bool spread=both(n)&&((bottomT(n)&&std::fabs(top.t-bottom.t)>=6)||(bottomRH(n)&&std::fabs(top.rh-bottom.rh)>=15));
    if(spread){if(!spreadTiming){spreadTiming=true;spreadAt=n;}if(elapsed(n,spreadAt)>=DISAGREE_MS)disagreement=true;}
    else{spreadTiming=false;disagreement=false;}
    if(std::isfinite(rh)&&rh<PURGE_END_RH){if(!clearTiming){clearTiming=true;clearAt=n;}if(elapsed(n,clearAt)>=ADVISORY_CLEAR_MS){purgeIneffective=false;ineffectiveCount=0;}}else clearTiming=false;
    if(chan!=State::MISTING&&chan!=State::POST_MIST_SETTLE&&cfg.mist==Mode::AUTO&&cfg.mist_period_min&&elapsed(n,mistDueAt)>=cfg.mist_period_min*60000)mistPending=true;
    if(chan!=State::FAE&&cfg.exhaust==Mode::AUTO&&cfg.fae_period_min&&elapsed(n,faeDueAt)>=cfg.fae_period_min*60000)faePending=true;
    // 1.0.5 deadlock fix: a mist that cannot run because RH is already at or above
    // high_rh is skipped (schedule restarts) instead of holding a claim on the heater.
    if(mistPending&&cfg.mist==Mode::AUTO&&std::isfinite(rh)&&rh>=cfg.high_rh&&chan!=State::MISTING){mistPending=false;manualMist=false;mistWaitTracking=false;mistDueAt=n;mistSkipped=true;}
    if(mistPending){if(!mistWaitTracking){mistWaitTracking=true;mistPendingAt=n;}}else mistWaitTracking=false;
    if(cfg.humidifier==Mode::OFF)humDemand=false;
    else{
      float demandRH=humidityDemandRH(n);
      if(!std::isfinite(demandRH)||demandRH>=cfg.humidity_target)humDemand=false;
      else if(demandRH<=cfg.humidity_target-cfg.humidity_band)humDemand=true;
    }
    if(manualHum&&elapsed(n,manualHumAt)>=MANUAL_HUM_MS){manualHum=false;humPaused=true;humPauseAt=n;}
    if(humPaused&&elapsed(n,humPauseAt)>=HUM_PAUSE_MS)humPaused=false;
    if(heatResting&&elapsed(n,heatRestAt)>=HEAT_REST_MS)heatResting=false;
    // ---- safety gates: everything OFF ----
    if(hot){allOff(State::FAULT,Why::HOT,n);return;}
    if(ota||shutdown){allOff(State::OTA_SAFE,ota?Why::OTA:Why::SHUTDOWN,n);return;}
    if(!any(n)){allOff(State::FAULT,Why::NOSENSOR,n);return;}
    if(bootGuard(n)){allOff(State::BOOT_SAFE,Why::BOOT,n);return;}
    // ---- heat demand: thermostat with deadband on the control temperature ----
    float ct=controlT(n);
    bool ceiling=top.usable(n)&&top.t>=cfg.temperature_target+cfg.top_margin;
    if(cfg.heater==Mode::OFF||!heatReady(n)||!std::isfinite(ct)||ceiling)heatPending=false;
    else if(ct<=cfg.temperature_target-HEAT_ON_BELOW)heatPending=true;
    else if(ct>=cfg.temperature_target+HEAT_OFF_ABOVE)heatPending=false;
    // ---- water / air channel (one of humidifier, mist, exhaust at a time) ----
    switch(chan){
      case State::MISTING:
        if(cfg.mist==Mode::OFF||!(rh<cfg.high_rh)||elapsed(n,chanAt)>=cfg.mist_duration_sec*1000)change(State::POST_MIST_SETTLE,n);
        break;
      case State::POST_MIST_SETTLE:
        if(!mistSettling(n))change(State::IDLE,n);
        break;
      case State::HIGH_RH_PURGE:
        if(cfg.exhaust==Mode::OFF||!(rh>PURGE_END_RH)||purgeStart-rh>=PURGE_DROP||elapsed(n,chanAt)>=cfg.purge_max_sec*1000)finishPurge(n);
        break;
      case State::FAE:
        if(cfg.exhaust==Mode::OFF||elapsed(n,chanAt)>=cfg.fae_duration_sec*1000){manualExhaust=false;faeDueAt=n;change(State::IDLE,n);}
        break;
      case State::HUMIDIFYING:
        if(cfg.humidifier==Mode::OFF||(!manualHum&&!humDemand)||elapsed(n,chanAt)>=cfg.hum_max_sec*1000||mistPending||((faePending||manualExhaust)&&cfg.exhaust==Mode::AUTO&&!heatOn)||!(rh<cfg.high_rh)){
          if(elapsed(n,chanAt)>=cfg.hum_max_sec*1000)manualHum=false;
          change(State::IDLE,n);
        }
        break;
      default:break;
    }
    // ---- heater relay ----
    bool yieldToMist=mistPriority(n)&&chan==State::IDLE;     // bounded: one mist cycle
    bool blocked=heatLocked(n)||exhaustBusy()||chan==State::MISTING||yieldToMist;
    if(heatOn){
      bool minOn=elapsed(n,heatOnAt)<MIN_HEAT_ON_MS;
      bool capped=elapsed(n,heatOnAt)>=MAX_HEAT_MS;
      bool hardStop=cfg.heater==Mode::OFF||!heatReady(n)||ceiling||blocked||capped;
      if(hardStop||(!heatPending&&!minOn)){setHeat(false,n);if(capped){heatResting=true;heatRestAt=n;}}
    }else if(heatPending&&!blocked&&!heatResting&&(!heatStopped||elapsed(n,heatOffAt)>=MIN_HEAT_OFF_MS))setHeat(true,n);
    // ---- start a water / air activity when the channel is idle ----
    if(chan==State::IDLE){
      if(cfg.exhaust==Mode::AUTO&&!heatOn&&std::isfinite(rh)&&rh>=cfg.high_rh&&(!purgeDone||elapsed(n,purgeOffAt)>=cfg.purge_cooldown_sec*1000)){purgeStart=rh;change(State::HIGH_RH_PURGE,n);}
      else if(mistPending&&mistCanRun(n)&&!waterLocked(n)&&(!heatPending||mistStarved(n)))change(State::MISTING,n),mistPending=false,mistSkipped=false;
      else if((faePending||manualExhaust)&&cfg.exhaust==Mode::AUTO&&!heatOn)change(State::FAE,n),faePending=false;
      else if(cfg.humidifier==Mode::AUTO&&!humPaused&&rh<cfg.high_rh&&!mistPending&&(manualHum||humDemand))change(State::HUMIDIFYING,n);
    }
    // ---- outputs ----
    out={};
    out.heat=heatOn;
    switch(chan){
      case State::HUMIDIFYING:out.hum=cfg.humidifier==Mode::AUTO&&high(n)<cfg.high_rh;break;
      case State::MISTING:out.mist=cfg.mist==Mode::AUTO&&!heatOn&&!waterLocked(n)&&high(n)<cfg.high_rh;break;
      case State::FAE:case State::HIGH_RH_PURGE:out.exhaust=cfg.exhaust==Mode::AUTO&&!heatOn;break;
      default:break;
    }
    // ---- reported state and reason (refreshed every tick; never stale) ----
    State shown=chan;
    if(chan==State::IDLE&&heatOn)shown=State::HEATING;
    else if(chan==State::IDLE&&heatResting&&heatPending)shown=State::POST_HEAT_COOLDOWN;
    show(shown,n);
    if(chan==State::HUMIDIFYING)why=heatOn?Why::HEAT_HUM:Why::HUM;
    else if(chan==State::MISTING)why=Why::MIST;
    else if(chan==State::POST_MIST_SETTLE)why=Why::MIST_SETTLE;
    else if(chan==State::HIGH_RH_PURGE)why=Why::PURGE;
    else if(chan==State::FAE)why=Why::FAE;
    else if(heatOn)why=Why::HEAT_ON;
    else if(cfg.heater==Mode::OFF)why=Why::HEAT_OFF_MODE;
    else if(!heatReady(n))why=Why::TOP_DOWN;
    else if(ceiling)why=Why::TOP_LIMIT;
    else if(heatResting&&heatPending)why=Why::HEAT_REST;
    else if(yieldToMist)why=Why::MIST_YIELD;
    else if(heatPending)why=Why::HEAT_WAIT;
    else why=Why::AT_TARGET;
    reason=whyText(why,ext.bottom_use);
  }
};
}
