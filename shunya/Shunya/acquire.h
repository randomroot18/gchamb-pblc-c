#pragma once
// Sensor acquisition retry (1.0.6). Kept free of Arduino types so the host
// tests drive the same code the firmware runs.
#include "control.h"
namespace chamber{
// init(): (re)start the sensor; read(t,rh): one measurement, false on a bus failure.
// The sensor is re-initialised only after three TEMPERATURE failures (bus error
// or implausible temperature). An invalid RH alone never stops acquisition, so
// temperature keeps feeding the over-temperature latch.
template<class Init,class Read>
void acquire(Init init,Read read,Sensor& health,bool& begun,uint32_t& lastTry,uint32_t now,float tOffset,float rhOffset){
  if(!begun&&elapsed(now,lastTry)>=SENSOR_RETRY_MS){lastTry=now;begun=init();}
  float t=NAN,rh=NAN;bool ok=begun&&read(t,rh);
  health.ingest(ok,ok?t:NAN,ok?rh:NAN,now,tOffset,rhOffset);
  if(health.tBad>=3)begun=false;
}
}
