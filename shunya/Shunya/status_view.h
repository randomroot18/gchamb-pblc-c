#pragma once
#include "control.h"
// Read-only presentation of controller timers/interlocks. Never schedules outputs.
namespace chamber {
inline uint32_t remainingSec(uint32_t now,uint32_t since,uint32_t duration){
  uint32_t used=elapsed(now,since);return used>=duration?0:(duration-used+999)/1000;
}
struct StatusView {
  uint32_t heat_lock_remaining_sec=0,water_lock_remaining_sec=0,state_elapsed_sec=0;
  uint32_t mist_remaining_sec=0,hum_runtime_remaining_sec=0,purge_remaining_sec=0,purge_cooldown_remaining_sec=0;
  uint32_t heat_runtime_remaining_sec=0,fae_remaining_sec=0,hum_pause_remaining_sec=0,preheat_settle_remaining_sec=0;
  uint32_t heat_rest_remaining_sec=0;
  const char* blocked_by[4]={nullptr,nullptr,nullptr,nullptr}; // heater, humidifier, mist, exhaust
};
inline StatusView statusView(const Controller& c,uint32_t n){
  StatusView v;
  auto boot=remainingSec(n,c.bootAt,BOOT_GUARD_MS);
  auto postHeat=c.heatStopped?remainingSec(n,c.heatOffAt,c.waterGuardMs):0;
  auto postMist=c.mistStopped?remainingSec(n,c.mistOffAt,c.mistGuardMs):0;
  v.water_lock_remaining_sec=std::max(boot,postHeat);        // mist only in 1.0.6
  v.heat_lock_remaining_sec=std::max(boot,postMist);
  v.state_elapsed_sec=elapsed(n,c.stateAt)/1000;
  if(c.chan==State::MISTING)v.mist_remaining_sec=remainingSec(n,c.chanAt,c.cfg.mist_duration_sec*1000);
  if(c.chan==State::HUMIDIFYING)v.hum_runtime_remaining_sec=remainingSec(n,c.chanAt,c.cfg.hum_max_sec*1000);
  if(c.heatOn)v.heat_runtime_remaining_sec=remainingSec(n,c.heatOnAt,MAX_HEAT_MS);
  if(c.heatResting)v.heat_rest_remaining_sec=remainingSec(n,c.heatRestAt,HEAT_REST_MS);
  if(c.chan==State::FAE)v.fae_remaining_sec=remainingSec(n,c.chanAt,c.cfg.fae_duration_sec*1000);
  if(c.chan==State::HIGH_RH_PURGE)v.purge_remaining_sec=remainingSec(n,c.chanAt,c.cfg.purge_max_sec*1000);
  if(c.purgeDone)v.purge_cooldown_remaining_sec=remainingSec(n,c.purgeOffAt,c.cfg.purge_cooldown_sec*1000);
  if(c.humPaused)v.hum_pause_remaining_sec=remainingSec(n,c.humPauseAt,HUM_PAUSE_MS);
  const Mode modes[]={c.cfg.heater,c.cfg.humidifier,c.cfg.mist,c.cfg.exhaust};
  const bool on[]={c.out.heat,c.out.hum,c.out.mist,c.out.exhaust};
  const float rh=c.high(n);const bool wet=std::isfinite(rh)&&rh>=c.cfg.high_rh;
  for(int i=0;i<4;++i){
    const char*& why=v.blocked_by[i];
    if(on[i])continue;
    if(c.hot){why="high temperature";continue;}
    if(c.ota||c.shutdown){why=c.ota?"firmware update":"restart pending";continue;}
    if(!c.any(n)){why="no usable sensor";continue;}
    if(modes[i]==Mode::OFF){why="mode OFF";continue;}
    if(boot){why="startup lockout";continue;}
    if(i==0){ // heater
      if(!c.heatReady(n)){why=c.top.usable(n)?"top sensor read glitch":"top sensor offline";continue;}
      if(c.top.t>=c.cfg.temperature_target+c.cfg.top_margin){why="top at ceiling";continue;}
      if(!c.heatPending)continue; // at target: not blocked
      if(c.heatResting){why="run-limit rest";continue;}
      if(postMist){why="post-mist settle";continue;}
      if(c.chan==State::MISTING){why="misting";continue;}
      if(c.exhaustBusy()){why=c.chan==State::FAE?"ventilating":"purging";continue;}
      if(c.mistPriority(n)){why="overdue mist";continue;}
      why="minimum off time";continue;
    }
    if(i==1){ // humidifier (independent of the heater)
      if(!std::isfinite(rh)){why="no humidity sensor";continue;}
      if(wet){why="high humidity";continue;}
      if(c.chan==State::MISTING||c.chan==State::POST_MIST_SETTLE){why="mist cycle";continue;}
      if(c.exhaustBusy()){why=c.chan==State::FAE?"ventilating":"purging";continue;}
      if(v.hum_pause_remaining_sec){why="humidifier pause";continue;}
      if(c.mistPending){why="mist pending";continue;}
      continue;
    }
    if(i==2){ // mist
      if(!c.mistPending)continue;
      if(wet){why="high humidity";continue;}
      if(c.heatOn||postHeat){why=c.heatOn?"heater on":"post-heat lockout";continue;}
      if(c.heatPending&&!c.mistStarved(n)){why="heat pending";continue;}
      if(c.chan!=State::IDLE){why="water/air channel busy";continue;}
      continue;
    }
    // exhaust
    if(c.heatOn&&(c.faePending||c.manualExhaust||wet)){why="heater on";continue;}
    if(c.chan==State::MISTING||c.chan==State::POST_MIST_SETTLE){why="mist cycle";continue;}
    if(wet&&v.purge_cooldown_remaining_sec){why="purge cooldown";continue;}
  }
  return v;
}
}
