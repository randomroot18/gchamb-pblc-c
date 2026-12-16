#pragma once
// OTA verification guard state machine (1.0.6). ESP-IDF calls are injected so
// host tests can exercise every failure path. Return codes: 0 = ESP_OK.
#include <cstdint>
#include <cstdio>
namespace chamber{
struct OtaGuardOps{
  int(*markValid)();            // esp_ota_mark_app_valid_cancel_rollback
  int(*rollback)();             // esp_ota_mark_app_invalid_rollback_and_reboot (returns only on failure)
  bool(*hold)(bool on);         // OTA_ON / OTA_OFF command to the controller
  void(*log)(const char* msg);  // event log
  const char*(*errName)(int);
};
struct OtaGuard{
  bool pending=false,rollingBack=false,rollbackFailed=false,releaseHold=false;
  uint16_t markFails=0,holdFails=0;
  void service(const OtaGuardOps& io,uint32_t up,bool ready,bool verified,bool approved,bool inOta,bool safe,uint32_t confirmMs,uint32_t deadlineMs){
    char m[112]="";
    // A hold taken for the rollback is released only by a successful OTA_OFF; retried every pass.
    if(releaseHold){
      if(io.hold(false)){releaseHold=false;holdFails=0;io.log("OTA hold released; control resumed");}
      else if(holdFails<65535&&(++holdFails==1||holdFails%30==0))io.log("OTA hold release failed; retrying");
    }
    if(!pending)return;
    if(rollbackFailed){ // keep this image: pending clears only when it is really marked valid
      int e=io.markValid();
      if(e==0){pending=false;io.log("Image marked valid after failed rollback");}
      else if(markFails<65535&&(++markFails==1||markFails%30==0)){snprintf(m,sizeof(m),"Mark valid failed (%s); retrying",io.errName(e));io.log(m);}
      return;
    }
    if(rollingBack){
      if(inOta&&safe){
        int e=io.rollback();
        snprintf(m,sizeof(m),"Rollback impossible (%s); keeping this image and resuming control",io.errName(e));io.log(m);
        rollingBack=false;rollbackFailed=true;releaseHold=true;
        if(io.hold(false)){releaseHold=false;io.log("OTA hold released; control resumed");}
        int v=io.markValid();if(v==0){pending=false;io.log("Image marked valid after failed rollback");}
        else{markFails=1;snprintf(m,sizeof(m),"Mark valid failed (%s); retrying",io.errName(v));io.log(m);}
      }
      return;
    }
    if(up>=confirmMs&&ready&&verified){
      int e=io.markValid();
      if(e==0){pending=false;io.log("Update confirmed; image kept");return;}
      if(markFails<65535&&(++markFails==1||markFails%30==0)){snprintf(m,sizeof(m),"Confirm failed (%s); retrying",io.errName(e));io.log(m);}
    }
    if(up>=deadlineMs&&!approved){
      if(io.hold(true)){rollingBack=true;io.log("No valid manifest within the deadline; rolling back after cooldown");}
    }
  }
};
}
