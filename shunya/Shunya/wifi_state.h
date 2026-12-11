#pragma once
#include "config.h"
namespace provisioning {
enum class Phase {WAIT,SCAN,AP,SETUP_GRACE,CONNECT_GRACE,CONNECTING,ONLINE,OFFLINE,FAILED};
struct Flow {
 Phase phase=Phase::WAIT;uint32_t at=0,submitted=0;bool onboarding=false;
 void enter(Phase p,uint32_t now){phase=p;at=now;}
 bool due(uint32_t now,uint32_t ms)const{return uint32_t(now-at)>=ms;}
 void setup(uint32_t now){onboarding=false;enter(Phase::SETUP_GRACE,now);}
 void connect(uint32_t now){onboarding=true;submitted=now;enter(Phase::CONNECT_GRACE,now);}
 bool returnDue(uint32_t now)const{return phase==Phase::FAILED&&uint32_t(now-submitted)>=WIFI_RETURN_MS;}
};
}
