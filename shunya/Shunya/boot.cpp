#include "runtime.h"
#include "boot_recovery.h"
#include <esp_system.h>
RTC_NOINIT_ATTR static recovery::Record rtcRecovery;
static recovery::History history;
bool safeMode=false;
uint32_t bootCount=0,resetStreak=0;
static uint32_t started=0;
static bool retained=false;
const char* resetReasonName(uint32_t reason){
 switch(reason){case ESP_RST_POWERON:return "POWERON";case ESP_RST_EXT:return "EXTERNAL";case ESP_RST_SW:return "SOFTWARE";case ESP_RST_PANIC:return "PANIC";case ESP_RST_INT_WDT:return "INT_WDT";case ESP_RST_TASK_WDT:return "TASK_WDT";case ESP_RST_WDT:return "WATCHDOG";case ESP_RST_DEEPSLEEP:return "DEEPSLEEP";case ESP_RST_BROWNOUT:return "BROWNOUT";case ESP_RST_SDIO:return "SDIO";default:return "UNKNOWN";}
}
void bootDiagnosticsPrime(){
 started=millis();retained=recovery::valid(rtcRecovery);
 safeMode=recovery::boot(rtcRecovery,esp_reset_reason(),esp_reset_reason()==ESP_RST_POWERON);
 bootCount=rtcRecovery.bootCount;resetStreak=rtcRecovery.streak;
}
uint32_t earlyBootCount(){return bootCount;}
static bool persist(){
 history.checkpoint=rtcRecovery;recovery::seal(history);
 Preferences p;bool ok=p.begin("sh-diag",false);if(ok){ok=p.putBytes("history",&history,sizeof(history))==sizeof(history);p.end();}
 if(!ok)Serial.println("DIAGNOSTICS: persistence unavailable; RTC recovery continues");return ok;
}
void bootDiagnosticsBegin(){
 const auto reason=esp_reset_reason();
 Preferences p;if(p.begin("sh-diag",true)){
  recovery::History candidate={};
  if(p.isKey("history")&&p.getBytesLength("history")==sizeof(candidate)&&p.getBytes("history",&candidate,sizeof(candidate))==sizeof(candidate)&&recovery::valid(candidate))history=candidate;
  p.end();
 }
 if(!retained&&reason==ESP_RST_BROWNOUT&&recovery::valid(history)){rtcRecovery=history.checkpoint;safeMode=recovery::boot(rtcRecovery,reason,false);Serial.println("RECOVERY: RTC invalid after brownout; using durable checkpoint");}
 bootCount=rtcRecovery.bootCount;resetStreak=rtcRecovery.streak;
 recovery::append(history,rtcRecovery,reason,retained);persist();
 Serial.printf("RESET: %s boot %lu streak %lu safe %u RTC_valid %u RTC_crc %08lX\n",resetReasonName(reason),(unsigned long)bootCount,(unsigned long)resetStreak,safeMode,retained,(unsigned long)rtcRecovery.crc);
}
uint32_t safeRetrySeconds(){uint32_t dt=millis()-started;return dt>=SAFE_RETRY_MS?0:(SAFE_RETRY_MS-dt+999)/1000;}
uint32_t safeFailureReason(){return rtcRecovery.lastFailure;}
void markIntentionalRestart(bool retry){recovery::restart(rtcRecovery,retry);persist();}
void bootDiagnosticsService(){
 if(safeMode){if(!safeRetrySeconds()){markIntentionalRestart(true);ESP.restart();}return;}
 if(recovery::milestone(rtcRecovery,millis()-started)){resetStreak=rtcRecovery.streak;persist();}
}
void bootDiagnosticsJson(JsonDocument& d){
 d["reset_reason"]=(uint32_t)esp_reset_reason();d["reset_reason_name"]=resetReasonName(esp_reset_reason());d["reset_streak"]=resetStreak;d["boot_count"]=bootCount;d["safe_mode"]=safeMode;
 auto a=d["reset_history"].to<JsonArray>();
 for(uint32_t i=0;i<history.count;++i){const auto& e=history.entries[(history.next+10-history.count+i)%10];auto o=a.add<JsonObject>();o["sequence"]=e.sequence;o["reset_reason"]=e.reason;o["reset_reason_name"]=resetReasonName(e.reason);o["boot_count"]=e.bootCount;o["rtc_valid"]=bool(e.rtcValid);}
}
