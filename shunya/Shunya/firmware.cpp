#include "firmware.h"
#include "runtime.h"
#include "settings_storage.h"
#include "device_identity.h"
#include "status_view.h"
#include "sim.h"
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_SHT4x.h>
#include <Adafruit_ILI9341.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <driver/gpio.h>
#include <esp_arduino_version.h>
#include <esp_system.h>
#include <LittleFS.h>
#include <new>

Settings settings;
SystemConfig& sys=settings.system;
Config& desired=settings.climate;
ExtConfig desiredExt;
WebServer server(80);
QueueHandle_t commandQueue=nullptr,sampleQueue=nullptr,netQueue=nullptr,netResults=nullptr;
char deviceId[20]="",hostName[32]="",apName[32]="",apPassword[20]="",apiKey[33]="";
bool apActive=false,netBusy=false,otaApproved=false,updateAvailable=false;
String otaResult="No check yet";
NetResult availableUpdate;
uint64_t lastRevision=0;

static portMUX_TYPE dataMux=portMUX_INITIALIZER_UNLOCKED,eventMux=portMUX_INITIALIZER_UNLOCKED;
static Snapshot shared;
static Event events[50];static uint32_t eventCount=0;
static char transient[112]="";static uint32_t transientAt=0;
static bool hotStored=false,fsFailEvent=false,controlStarted=false;
static uint32_t lastDisplay=0;
static bool restartPending=false,factoryPending=false;
static TwoWire bottomBus(1);
static Adafruit_SHT4x* topSensor=nullptr;
static Adafruit_SHT4x* bottomSensor=nullptr;
static SPIClass screenSPI(VSPI);
static Adafruit_ILI9341 tft(&screenSPI,TFT_DC,TFT_CS,TFT_RST);


// Load HIGH into all GPIO output latches before enabling any output driver.
// This is the FIRST action of firmwareSetup(), before Serial/NVS/allocations.
// Firmware cannot control pins during ROM/reset. Relay input hardware must
// hold OFF during that interval; confirm with an oscilloscope at commissioning.
static void allRelaysOff(){
  const int pins[]={PIN_HUM,PIN_MIST,PIN_SPARE,PIN_EXHAUST,PIN_HEAT};
  for(int p:pins)gpio_set_level((gpio_num_t)p,1);
  for(int p:pins)gpio_set_direction((gpio_num_t)p,GPIO_MODE_OUTPUT);
}
static void writeOutputs(const Outputs& o){
#ifdef SHUNYA_SIM
  // Bench simulator: the model reads c.out; real relays are never energised.
  (void)o;for(int p:{PIN_HUM,PIN_MIST,PIN_SPARE,PIN_EXHAUST,PIN_HEAT})gpio_set_level((gpio_num_t)p,1);return;
#endif
  // Break before make: first de-energize every unwanted load, then energize.
  if(!o.heat)gpio_set_level((gpio_num_t)PIN_HEAT,1);
  if(!o.hum)gpio_set_level((gpio_num_t)PIN_HUM,1);
  if(!o.mist)gpio_set_level((gpio_num_t)PIN_MIST,1);
  if(!o.exhaust)gpio_set_level((gpio_num_t)PIN_EXHAUST,1);
  gpio_set_level((gpio_num_t)PIN_SPARE,1);
  if(o.heat)gpio_set_level((gpio_num_t)PIN_HEAT,0);
  if(o.hum)gpio_set_level((gpio_num_t)PIN_HUM,0); // 1.0.6: humidifier may run with the heater
  if(o.mist&&!o.heat&&!o.hum)gpio_set_level((gpio_num_t)PIN_MIST,0);
  if(o.exhaust&&!o.heat&&!o.mist&&!o.hum)gpio_set_level((gpio_num_t)PIN_EXHAUST,0);
}
Snapshot snapshot(){Snapshot s;portENTER_CRITICAL(&dataMux);s=shared;portEXIT_CRITICAL(&dataMux);return s;}
void event(const char* type,const char* msg){
  Event e;e.uptime=esp_timer_get_time()/1000;time_t t=time(nullptr);e.epoch=t>1700000000?t:0;
  strlcpy(e.type,type,sizeof(e.type));strlcpy(e.message,msg,sizeof(e.message));
  portENTER_CRITICAL(&eventMux);events[eventCount%50]=e;++eventCount;portEXIT_CRITICAL(&eventMux);
}
void notice(const char* msg){portENTER_CRITICAL(&eventMux);strlcpy(transient,msg,sizeof(transient));transientAt=millis();portEXIT_CRITICAL(&eventMux);}
void eventsJson(JsonDocument& d){
  static Event copy[50];uint32_t count; // Main-task scratch; keep 7 KB off the loop stack.
  portENTER_CRITICAL(&eventMux);count=std::min<uint32_t>(eventCount,50U);for(uint32_t i=0;i<count;++i)copy[i]=events[(eventCount-count+i)%50];portEXIT_CRITICAL(&eventMux);
  JsonArray a=d["events"].to<JsonArray>();for(uint32_t i=0;i<count;++i){auto o=a.add<JsonObject>();o["uptime_ms"]=copy[i].uptime;o["epoch"]=copy[i].epoch;o["type"]=copy[i].type;o["message"]=copy[i].message;}
}
bool sendCommand(CommandType type,const Config* c){Command cmd;cmd.type=type;if(c)cmd.cfg=*c;return commandQueue&&xQueueSend(commandQueue,&cmd,0)==pdTRUE;}
bool sendExt(const ExtConfig& e){Command cmd;cmd.type=CommandType::EXT;cmd.ext=e;return commandQueue&&xQueueSend(commandQueue,&cmd,0)==pdTRUE;}
static void invalidSetting(const char* key){
 char msg[112]="";snprintf(msg,sizeof(msg),"SETTINGS: %s invalid, using default",key);Serial.println(msg);event("SETTINGS",msg);
}
static bool writeBlob(const char* ns,uint32_t schema,const void* data,size_t size){
 Preferences p;if(!p.begin(ns,false)){event("SETTINGS","Storage unavailable; settings not saved");return false;}
 bool ok=storage::write(p,schema,data,size);
 p.end();if(!ok)event("SETTINGS","Storage write failed; settings not saved");return ok;
}
bool storeClimate(const Config& c){return writeBlob("uj-climate",SCHEMA,&c,sizeof(c));}
bool storeSystem(const SystemConfig& c){return writeBlob("uj-system",SYSTEM_SCHEMA,&c,sizeof(c));}
bool saveClimate(){return storeClimate(desired);}
bool storeExt(const ExtConfig& e){return validExt(e)&&writeBlob("sh-ext",EXT_SCHEMA,&e,sizeof(e));}
static void loadExt(){
 // Absent on first boot after the 1.0.5 -> 1.0.6 update: defaults (bottom RH ignored, bottom temperature at 25%).
 desiredExt=ExtConfig();Preferences p;bool ok=false;
 if(p.begin("sh-ext",true)){
  if(p.isKey("schema")&&p.isKey("cfg")&&p.isKey("crc")&&p.getUInt("schema",0)==EXT_SCHEMA&&p.getBytesLength("cfg")==sizeof(ExtConfig)){
   ExtConfig e;if(p.getBytes("cfg",&e,sizeof(e))==sizeof(e)&&p.getUInt("crc",0)==chamber::checksum(&e,sizeof(e))&&validExt(e)){desiredExt=e;ok=true;}
  }
  p.end();
 }
 if(!ok){Serial.println("SETTINGS: ext defaults (bottom RH ignored)");storeExt(desiredExt);}
}
bool saveSystem(){return storeSystem(sys);}
static void loadSettings(){
 settings=Settings();Preferences p;bool climateOK=false,systemOK=false,repairClimate=false,repairSystem=false;
 if(p.begin("uj-climate",true)){
  climateOK=storage::climate(p,desired,repairClimate,invalidSetting)==storage::Result::VALID;p.end();
 }
 if(!climateOK){Serial.println("SETTINGS: climate defaults loaded");repairClimate=true;}
 if(p.begin("uj-system",true)){
  systemOK=storage::system(p,sys,repairSystem,invalidSetting)==storage::Result::VALID;p.end();
 }
 if(!systemOK){Serial.println("SETTINGS: system defaults loaded");repairSystem=true;}
 // Exact legacy defaults only: preserve every custom name and URL.
 if(!strcmp(sys.name,"Ujjain Chamber 01")){strlcpy(sys.name,DEFAULT_DEVICE_NAME,sizeof(sys.name));repairSystem=true;}
 if(!strcmp(sys.otaUrl,"https://raw.githubusercontent.com/randomroot18/gchamb-pblc-c/main/firmware/ujjain/manifest.json")){strlcpy(sys.otaUrl,DEFAULT_OTA_MANIFEST_URL,sizeof(sys.otaUrl));repairSystem=true;}
 if(repairClimate)saveClimate();if(repairSystem)saveSystem();
 if(p.begin("uj-safety",true)){if(p.isKey("hot"))hotStored=p.getBool("hot",false);if(p.isKey("revision"))lastRevision=p.getULong64("revision",0);p.end();}
 loadExt();
 Serial.println("SETTINGS: ready");
}
static bool initSensor(Adafruit_SHT4x*& sensor,TwoWire& bus){
  // Adafruit SHT4x 1.0.5 begin() deletes internal helpers without nulling
  // them before an early failure. Never call begin() twice on one instance.
  delete sensor;sensor=new(std::nothrow) Adafruit_SHT4x();
  if(!sensor||!sensor->begin(&bus))return false;
  sensor->setPrecision(SHT4X_HIGH_PRECISION);sensor->setHeater(SHT4X_NO_HEATER);return true;
}
static void readOne(Adafruit_SHT4x*& sensor,TwoWire& bus,Sensor& health,bool& begun,uint32_t& lastTry,uint32_t now,float tOffset,float rhOffset){
  if(!begun&&elapsed(now,lastTry)>=SENSOR_RETRY_MS){lastTry=now;begun=initSensor(sensor,bus);}
  sensors_event_t rh,t;bool ok=begun&&sensor->getEvent(&rh,&t);
  health.ingest(ok,ok?t.temperature:NAN,ok?rh.relative_humidity:NAN,now,tOffset,rhOffset);
  if(health.bad>=3)begun=false;
}
static uint32_t flagBits(const Controller& c,uint32_t n){
  return (c.hot?1:0)|(!c.top.usable(n)?2:0)|(!c.bottom.usable(n)?4:0)|(c.purgeIneffective?8:0)|(c.mistPending?16:0)|(c.disagreement?32:0);
}
static void controlTask(void*){
  esp_task_wdt_add(nullptr);
  Controller c(millis());c.cfg=desired;c.ext=desiredExt;c.hot=hotStored;c.hotTop=c.hotBottom=hotStored; // restored latch: both sensors must show recovery
  Wire.begin(21,22,100000);bottomBus.begin(32,33,100000);Wire.setTimeOut(30);bottomBus.setTimeOut(30);
  bool tBegin=initSensor(topSensor,Wire),bBegin=initSensor(bottomSensor,bottomBus);
  uint32_t tTry=millis(),bTry=millis(),lastRead=millis()-SENSOR_MS,lastSample=millis();
  uint32_t bootId=esp_random();double sums[7]={};uint32_t counts[7]={};uint32_t aggregateFlags=0;uint8_t aggregateOutputs=0;
  TickType_t wake=xTaskGetTickCount();bool oldHot=c.hot;uint32_t oldFlags=0;
  for(;;){
    uint32_t n=millis();Command cmd;
    while(xQueueReceive(commandQueue,&cmd,0)==pdTRUE){
      switch(cmd.type){
        case CommandType::CONFIG:if(validConfig(cmd.cfg)){
          if(cmd.cfg.top_t_offset!=c.cfg.top_t_offset||cmd.cfg.top_rh_offset!=c.cfg.top_rh_offset||cmd.cfg.bottom_t_offset!=c.cfg.bottom_t_offset||cmd.cfg.bottom_rh_offset!=c.cfg.bottom_rh_offset)lastRead=n-SENSOR_MS;
          c.applyConfig(cmd.cfg,n);
        }break;
        case CommandType::MIST:c.requestMist();break;
        case CommandType::HUM:c.requestHum(n);break;
        case CommandType::EXHAUST:c.requestExhaust();break;
        case CommandType::OTA_ON:c.ota=true;break;
        case CommandType::OTA_OFF:c.ota=false;break;
        case CommandType::SHUTDOWN:c.shutdown=true;break;
        case CommandType::EXT:c.applyExt(cmd.ext);break;
      }
    }
    bool sampled=elapsed(n,lastRead)>=SENSOR_MS;
    if(sampled){
      lastRead=n;bool oldT=c.top.healthy,oldB=c.bottom.healthy;
#ifdef SHUNYA_SIM
      simStep(c.out,n,c.top,c.bottom,c.cfg);(void)tBegin;(void)bBegin;(void)tTry;(void)bTry;
#else
      readOne(topSensor,Wire,c.top,tBegin,tTry,n,c.cfg.top_t_offset,c.cfg.top_rh_offset);readOne(bottomSensor,bottomBus,c.bottom,bBegin,bTry,n,c.cfg.bottom_t_offset,c.cfg.bottom_rh_offset);
#endif
      if(oldT!=c.top.healthy){event(c.top.healthy?"NOTICE":"FAULT",c.top.healthy?"TOP sensor recovered / qualified":"TOP sensor offline - heating disabled");if(c.top.healthy)notice("SENSOR RECOVERED - TOP");}
      if(oldB!=c.bottom.healthy){event(c.bottom.healthy?"NOTICE":"FAULT",c.bottom.healthy?"BOTTOM sensor recovered / qualified":"BOTTOM sensor offline - heating disabled");if(c.bottom.healthy)notice("SENSOR RECOVERED - BOTTOM");}
    }
    State before=c.state;Outputs oldOut=c.out;bool oldSkip=c.mistSkipped;c.tick(n);writeOutputs(c.out);
    if(c.mistSkipped&&!oldSkip)event("STATE","Mist skipped - humidity already at/above high limit");
    if(before!=c.state){event("STATE",c.reason);if(before==State::MISTING)notice("MIST COMPLETE");if(before==State::HEATING&&c.controlT(n)>=c.cfg.temperature_target)notice("TARGET REACHED");}
    if(oldOut.heat&&!c.out.heat)event("OUTPUT","Heater OFF");
    if(!oldOut.heat&&c.out.heat)event("OUTPUT","Heater ON");
    if(c.hot!=oldHot){event(c.hot?"FAULT":"NOTICE",c.hot?"HIGH TEMPERATURE - heater locked out":"Temperature recovered for 120 seconds");oldHot=c.hot;}
    uint32_t flags=flagBits(c,n);if((flags&16)&&!(oldFlags&16))event("ADVISORY","Mist pending - waiting for safe conditions");if((flags&8)&&!(oldFlags&8))event("ADVISORY","HIGH HUMIDITY - PURGE INEFFECTIVE");oldFlags=flags;
    Snapshot s;s.c=c;s.now=n;s.uptime=esp_timer_get_time()/1000;s.flags=flags;s.controlReady=true;
    portENTER_CRITICAL(&dataMux);shared=s;portEXIT_CRITICAL(&dataMux);
    if(sampled){
      float values[]={c.top.usable(n)?c.top.t:NAN,c.top.usable(n)?c.top.rh:NAN,c.bottom.usable(n)?c.bottom.t:NAN,c.bottom.usable(n)?c.bottom.rh:NAN,c.average(n),c.low(n),c.high(n)};
      for(int i=0;i<7;++i)if(std::isfinite(values[i])){sums[i]+=values[i];++counts[i];}
      aggregateFlags|=flags;aggregateOutputs|=(c.out.heat?1:0)|(c.out.hum?2:0)|(c.out.mist?4:0)|(c.out.exhaust?8:0);
    }
    if(elapsed(n,lastSample)>=60000){
      lastSample=n;Sample row;row.uptime=s.uptime;time_t epoch=time(nullptr);row.epoch=epoch>1700000000?epoch:0;row.boot=bootId;
      float v[7];for(int i=0;i<7;++i){v[i]=counts[i]?sums[i]/counts[i]:NAN;sums[i]=0;counts[i]=0;}
      row.top=v[0];row.topRH=v[1];row.bottom=v[2];row.bottomRH=v[3];row.average=v[4];row.rhLow=v[5];row.rhHigh=v[6];
      row.flags=aggregateFlags;row.outputs=aggregateOutputs;aggregateFlags=0;aggregateOutputs=0;row.state=(uint8_t)c.state;
      if(xQueueSend(sampleQueue,&row,0)!=pdTRUE)event("ADVISORY","History buffer full; a minute sample was dropped");
    }
    esp_task_wdt_reset();vTaskDelayUntil(&wake,pdMS_TO_TICKS(50));
  }
}
// Shared banner priority for TFT and web; read the transient under its mutex.
static void bannerFor(const Snapshot& s,char* text,size_t size,const char*& kind){
  const auto& c=s.c;const char* msg="";kind="";
  if(restartPending){snprintf(text,size,"%s - COOLING %lus",factoryPending?"FACTORY RESET":"RESTART",(unsigned long)statusView(c,s.now).water_lock_remaining_sec);kind="notice";return;}
  if(c.hot){msg="HIGH TEMPERATURE - HEATER LOCKED";kind="fault";}
  else if(!c.any(s.now)){msg="BOTH SENSORS OFFLINE / VALIDATING";kind="fault";}
  else {
    kind="advisory";
    if(!c.top.usable(s.now))msg="TOP SENSOR OFFLINE - HEAT DISABLED";
    else if(!c.heatReady(s.now))msg="TOP SENSOR READ GLITCH - HEAT PAUSED";
    else if(!c.bottom.usable(s.now)&&c.ext.bottom_use!=BOTTOM_IGNORED)msg="BOTTOM SENSOR OFFLINE - TOP ONLY";
    else if(c.purgeIneffective)msg="HIGH RH - PURGE INEFFECTIVE";
    else if(c.mistPending)msg="MIST DELAYED - REQUEST RETAINED";
    else if(c.disagreement)msg="SENSOR DISAGREEMENT";
    else if(resetStreak>=3)msg="REPEATED RESETS - CHECK POWER";
    else if(!fsOK)msg="PERSISTENT HISTORY UNAVAILABLE";
    else if(WiFi.status()!=WL_CONNECTED)msg="WI-FI OFFLINE - CONTROL CONTINUES";
    else if(updateAvailable)msg="UPDATE AVAILABLE - OPEN SYSTEM";
    else {
      kind="notice";portENTER_CRITICAL(&eventMux);
      strlcpy(text,elapsed(s.now,transientAt)<5000?transient:"",size);
      portEXIT_CRITICAL(&eventMux);if(!text[0])kind="";return;
    }
  }
  strlcpy(text,msg,size);
}
#include "tft_ui.h"
// ---- Display self-heal (1.0.6) ----------------------------------------------
// 1.0.5 initialised the ILI9341 once. A supply dip or relay transient can reset
// the panel controller, which then shows a white screen until reboot. Read back
// the display power mode; if it changes, re-initialise and redraw everything.
// If the MISO line is not wired (readback unavailable), re-initialise blindly.
// RDMODE bits D4 (sleep out), D3 (normal mode) and D2 (display on) must all be
// set on a working panel; a reset panel reads 0x08. Readback is trusted only if
// three boot probes agree and show those bits; otherwise blind mode.
static bool tftReadback=false;static uint8_t tftMode=0,tftBad=0,tftFailStreak=0;static uint32_t tftCheckAt=0,tftInitAt=0;static uint32_t tftReinits=0;
static bool tftModeOk(uint8_t m){return (m&0x1C)==0x1C;}
static void tftInit(){tft.begin(TFT_HZ);tft.setRotation(0);tftInitAt=millis();}
static void tftProbe(){
  uint8_t a=tft.readcommand8(ILI9341_RDMODE);delay(5);uint8_t b=tft.readcommand8(ILI9341_RDMODE);delay(5);uint8_t m=tft.readcommand8(ILI9341_RDMODE);
  tftReadback=a==b&&b==m&&tftModeOk(m);tftMode=m;
  Serial.printf("TFT: power mode 0x%02X/0x%02X/0x%02X; %s\n",a,b,m,tftReadback?"readback self-heal active":"no trusted readback (MISO?) - blind re-init every 5 min");
}
static void tftService(){
  uint32_t n=millis();if(elapsed(n,tftCheckAt)<TFT_CHECK_MS)return;tftCheckAt=n;
  bool reinit=false;
  if(tftReadback){uint8_t m=tft.readcommand8(ILI9341_RDMODE);tftMode=m;
    if(!tftModeOk(m)){if(++tftBad>=2)reinit=true;}else{tftBad=0;tftFailStreak=0;}
    if(reinit){char msg[72]="";snprintf(msg,sizeof(msg),"Display reset detected (mode 0x%02X); redrawn",m);event("DISPLAY",msg);
      // Re-inits that never restore a good mode mean the readback itself is unreliable.
      if(++tftFailStreak>=3){tftReadback=false;event("DISPLAY","Readback unreliable; switching to blind re-init every 5 min");}}}
  else if(elapsed(n,tftInitAt)>=TFT_BLIND_REINIT_MS)reinit=true;
  if(reinit){tftBad=0;++tftReinits;tftInit();tftDirty=true;}
}
// ---- OTA rollback guard (1.0.6) ---------------------------------------------
// The bootloader supports rollback, but Arduino marks every new image valid at
// boot. Defer that: confirm only after OTA_CONFIRM_MS of normal running AND a
// VALID manifest fetched since boot (the update path itself works; an HTTP
// error status or an ntfy delivery does not count). While pending, the manifest
// is retried every OTA_VERIFY_RETRY_MS. With no proof by the deadline, outputs go
// to OTA_SAFE and, after the heater cooldown, the previous image is booted.
// Every ESP-IDF call is checked: if rollback is impossible the unit keeps this
// image, marks it valid and resumes control rather than holding outputs off.
extern "C" bool verifyRollbackLater(){return true;}
static bool otaPending=false,otaRollback=false,otaStateLogged=false;static esp_err_t otaStateErr=ESP_OK;static uint8_t otaMarkFails=0;
bool otaVerifyPending(){return otaPending;}
static void rollbackBegin(){
  const esp_partition_t* run=esp_ota_get_running_partition();esp_ota_img_states_t st=ESP_OTA_IMG_UNDEFINED;
  otaStateErr=run?esp_ota_get_state_partition(run,&st):ESP_ERR_NOT_FOUND;
  otaPending=otaStateErr==ESP_OK&&st==ESP_OTA_IMG_PENDING_VERIFY;
  if(otaPending)Serial.println("OTA: new image pending verification");
  else if(otaStateErr!=ESP_OK&&otaStateErr!=ESP_ERR_NOT_SUPPORTED)Serial.printf("OTA: image state unreadable (%s)\n",esp_err_to_name(otaStateErr));
}
static void rollbackService(const Snapshot& s){
  if(!otaStateLogged){otaStateLogged=true;if(otaStateErr!=ESP_OK&&otaStateErr!=ESP_ERR_NOT_SUPPORTED){char m[80]="";snprintf(m,sizeof(m),"Image state unreadable (%s); rollback guard inactive",esp_err_to_name(otaStateErr));event("OTA",m);}}
  if(!otaPending)return;uint32_t up=(uint32_t)(s.uptime);
  if(otaRollback){
    if(s.c.ota&&s.c.safeToReboot(s.now)){
      markIntentionalRestart();esp_err_t e=esp_ota_mark_app_invalid_rollback_and_reboot(); // returns only on failure
      char m[96]="";snprintf(m,sizeof(m),"Rollback impossible (%s); keeping " FW_VERSION " and resuming control",esp_err_to_name(e));event("OTA",m);Serial.println(m);
      esp_ota_mark_app_valid_cancel_rollback();otaPending=false;otaRollback=false;sendCommand(CommandType::OTA_OFF);
    }
    return;
  }
  if(up>=OTA_CONFIRM_MS&&s.controlReady&&manifestVerifiedSinceBoot){
    esp_err_t e=esp_ota_mark_app_valid_cancel_rollback();
    if(e==ESP_OK){otaPending=false;event("OTA","Update confirmed; " FW_VERSION " kept");Serial.println("OTA: image confirmed");return;}
    if(otaMarkFails<255&&(++otaMarkFails==1||otaMarkFails%30==0)){char m[80]="";snprintf(m,sizeof(m),"Confirm failed (%s); retrying",esp_err_to_name(e));event("OTA",m);}
  }
  if(up>=OTA_CONFIRM_DEADLINE_MS&&!otaApproved){
    if(sendCommand(CommandType::OTA_ON)){otaRollback=true;event("OTA","No valid manifest within 30 min; rolling back after cooldown");Serial.println("OTA: rolling back");}
  }
}
bool requestRestart(){if(!sendCommand(CommandType::SHUTDOWN))return false;restartPending=true;event("SYSTEM","Restart scheduled after heater cooldown");return true;}
bool requestFactoryReset(){if(!requestRestart())return false;factoryPending=true;return true;}
void firmwareSetup(){
  allRelaysOff(); // MUST REMAIN FIRST.
  Serial.begin(115200);bootDiagnosticsPrime();
  const auto* run=esp_ota_get_running_partition();
  Serial.printf("Shunya %s reset %s boot %lu partition %s\n",FW_VERSION,resetReasonName(esp_reset_reason()),(unsigned long)earlyBootCount(),run?run->label:"unknown");
  screenSPI.begin(TFT_SCK,TFT_MISO,TFT_MOSI,TFT_CS);tftInit();drawBootDisplay();tftProbe();uint32_t screenAt=millis();rollbackBegin();
  bootDiagnosticsBegin();if(safeMode){drawRecoveryDisplay();return;}
  uint64_t mac=ESP.getEfuseMac();char suffix[5]="";formatDeviceIdentity(mac,deviceId,suffix);
  snprintf(hostName,sizeof(hostName),"shunya-%s",suffix);snprintf(apName,sizeof(apName),"Shunya-Setup-%s",suffix);
  loadSettings();
  Preferences auth;String key="";bool authOK=auth.begin("uj-auth",false);
  if(authOK&&auth.isKey("key"))key=auth.getString("key","");
  bool validCode=key.length()==8;for(unsigned i=0;i<key.length();++i)if(!isxdigit((unsigned char)key[i]))validCode=false;
  if(!validCode){char k[9]="";snprintf(k,sizeof(k),"%08X",esp_random());key=k;if(!authOK||auth.putString("key",key)!=key.length())Serial.println("SETTINGS: control code persistence failed");}
  if(authOK)auth.end();strlcpy(apiKey,key.c_str(),sizeof(apiKey));strlcpy(apPassword,apiKey,sizeof(apPassword));
  Serial.printf("Control code: %s  Setup: %s\n",apiKey,apName);
  commandQueue=xQueueCreate(12,sizeof(Command));sampleQueue=xQueueCreate(16,sizeof(Sample));netQueue=xQueueCreate(1,sizeof(NetJob));netResults=xQueueCreate(2,sizeof(NetResult));
  if(!commandQueue||!sampleQueue||!netQueue||!netResults){Serial.println("FATAL: queue allocation failed; outputs OFF");ESP.restart();return;}
  esp_task_wdt_config_t wdt={};wdt.timeout_ms=WDT_SECONDS*1000;wdt.idle_core_mask=0;wdt.trigger_panic=true;
  if(esp_task_wdt_reconfigure(&wdt)!=ESP_OK)esp_task_wdt_init(&wdt);
  if(xTaskCreatePinnedToCore(controlTask,"climate",8192,nullptr,3,nullptr,1)!=pdPASS){Serial.println("FATAL: climate task failed; outputs OFF");ESP.restart();return;}controlStarted=true;
  loggingBegin();
  if(xTaskCreatePinnedToCore(networkTask,"https",16384,nullptr,1,nullptr,0)!=pdPASS){event("FAULT","HTTPS task unavailable; OTA/remote disabled");otaResult="HTTPS task could not start";}
  wifiBegin(screenAt+500);
}
void firmwareLoop(){
  bootDiagnosticsService();if(safeMode){drawRecoveryDisplay();delay(2);return;}
  wifiService();server.handleClient();networkService();loggingService();
#ifdef SHUNYA_SIM
  simSerial();
#endif
  Snapshot s=snapshot();
  if(s.controlReady&&s.c.hot!=hotStored){Preferences p;if(p.begin("uj-safety",false)){if(p.putBool("hot",s.c.hot)==1)hotStored=s.c.hot;p.end();}}
  if(restartPending&&s.controlReady&&s.c.shutdown&&s.c.safeToReboot(s.now)){
    bool ok=true;if(factoryPending){Preferences p;for(const char* ns:{"uj-climate","uj-system","uj-auth","sh-ext"}){if(!p.begin(ns,false)){ok=false;continue;}if(!p.clear())ok=false;p.end();}}
    if(ok){event("SYSTEM","Restarting; outputs OFF");markIntentionalRestart();ESP.restart();}
    else{restartPending=factoryPending=false;notice("RESET FAILED - STORAGE ERROR");event("FAULT","Reset could not clear settings; safe hold retained");}
  }
  rollbackService(s);
  tftService();
  if(elapsed(millis(),lastDisplay)>=120){lastDisplay=millis();drawDisplay(s);}
  if(!fsOK&&!fsFailEvent){event("ADVISORY","Persistent history unavailable; RAM logging continues");fsFailEvent=true;}
  delay(2);
}
void configJson(JsonObject o,const Config& c){
#define C(x) o[#x]=c.x
 C(top_t_offset);C(top_rh_offset);C(bottom_t_offset);C(bottom_rh_offset);
 o["humidity_reducer"]=c.humidity_reducer==HumidityReducer::DRIEST?"driest":"wettest";
 C(temperature_target);C(temperature_band);C(top_margin);C(humidity_target);C(humidity_band);C(post_heat_sec);C(post_mist_sec);C(hum_max_sec);C(mist_period_min);C(mist_duration_sec);C(fae_period_min);C(fae_duration_sec);C(high_rh);C(preheat_rh);C(purge_max_sec);C(purge_cooldown_sec);
#undef C
 o["heater"]=c.heater==Mode::AUTO?"AUTO":"OFF";o["humidifier"]=c.humidifier==Mode::AUTO?"AUTO":"OFF";o["mist"]=c.mist==Mode::AUTO?"AUTO":"OFF";o["exhaust"]=c.exhaust==Mode::AUTO?"AUTO":"OFF";
}
void statusJson(JsonDocument& d,bool secrets){
 Snapshot s=snapshot();const Controller& c=s.c;
 d["device_id"]=deviceId;d["name"]=sys.name;d["version"]=FW_VERSION;d["banner"]=FW_BANNER;d["family"]=FW_DEVICE_FAMILY;d["uptime_ms"]=s.uptime;d["state"]=stateName(c.state);d["reason"]=c.reason;d["notice"]="";
 char note[112]="";portENTER_CRITICAL(&eventMux);strlcpy(note,elapsed(millis(),transientAt)<5000?transient:"",sizeof(note));portEXIT_CRITICAL(&eventMux);d["notice"]=note;
 auto sensor=[&](const char* name,const Sensor& v){auto o=d[name].to<JsonObject>();bool valid=v.usable(s.now);o["healthy"]=v.healthy;o["fresh"]=v.fresh;o["valid"]=valid;o["temperature"]=valid?v.t:NAN;o["rh"]=valid?v.rh:NAN;o["consecutive_good"]=v.good;o["consecutive_bad"]=v.bad;};
 sensor("top",c.top);sensor("bottom",c.bottom);d["average"]=c.average(s.now);d["control_temperature"]=c.controlT(s.now);
 {auto b=d["bottom_sensor"].to<JsonObject>();b["use"]=bottomUseName(c.ext.bottom_use);b["weight_pct"]=c.ext.bottom_use==BOTTOM_IGNORED?0:c.ext.bottom_weight_pct;b["temperature_used"]=c.bottomT(s.now);b["rh_used"]=c.bottomRH(s.now);}
 d["heat_on_below"]=c.cfg.temperature_target-HEAT_ON_BELOW;d["heat_off_above"]=c.cfg.temperature_target+HEAT_OFF_ABOVE;d["heat_ceiling_top"]=c.cfg.temperature_target+c.cfg.top_margin;d["rh_low"]=c.low(s.now);d["rh_high"]=c.high(s.now);d["temperature_spread"]=c.both(s.now)?fabs(c.top.t-c.bottom.t):NAN;d["rh_spread"]=c.both(s.now)?fabs(c.top.rh-c.bottom.rh):NAN;
 auto o=d["outputs"].to<JsonObject>();o["heater"]=c.out.heat;o["humidifier"]=c.out.hum;o["mist"]=c.out.mist;o["exhaust"]=c.out.exhaust;
 const StatusView view=statusView(c,s.now);
#define V(x) d[#x]=view.x
 V(heat_lock_remaining_sec);V(water_lock_remaining_sec);V(state_elapsed_sec);V(mist_remaining_sec);V(hum_runtime_remaining_sec);V(purge_remaining_sec);V(purge_cooldown_remaining_sec);
 V(heat_runtime_remaining_sec);V(heat_rest_remaining_sec);V(fae_remaining_sec);V(hum_pause_remaining_sec);V(preheat_settle_remaining_sec);
#undef V
 auto blocked=d["blocked_by"].to<JsonObject>();const char* actuator[]={"heater","humidifier","mist","exhaust"};
 for(int i=0;i<4;++i){if(view.blocked_by[i])blocked[actuator[i]]=view.blocked_by[i];else blocked[actuator[i]]=nullptr;}
 d["manual_mist"]=c.manualMist;
 char bannerText[112]="";const char* bannerKind;bannerFor(s,bannerText,sizeof(bannerText),bannerKind);
 auto banner=d["banner_message"].to<JsonObject>();banner["text"]=bannerText;banner["kind"]=bannerKind;
 d["heat_pending"]=c.heatPending;d["mist_pending"]=c.mistPending;d["fae_pending"]=c.faePending;
 d["mist_next_sec"]=c.cfg.mist_period_min?std::max<int64_t>(0,(int64_t)c.cfg.mist_period_min*60-elapsed(s.now,c.mistDueAt)/1000):-1;
 d["water_locked"]=c.waterLocked(s.now);d["heat_locked"]=c.heatLocked(s.now);d["manual_humidifier"]=c.manualHum;d["manual_exhaust"]=c.manualExhaust;
 JsonArray faults=d["faults"].to<JsonArray>();if(c.hot)faults.add("HIGH TEMPERATURE - HEATER LOCKED OUT");if(!c.any(s.now))faults.add("BOTH SENSORS OFFLINE / VALIDATING - ALL OUTPUTS DISABLED");
 JsonArray advice=d["advisories"].to<JsonArray>();if(!c.top.usable(s.now))advice.add("TOP SENSOR OFFLINE - HEATING DISABLED (top is the heater ceiling sensor)");else if(!c.heatReady(s.now))advice.add("TOP SENSOR READ GLITCH - HEATING PAUSED UNTIL FRESH READINGS");if(!c.bottom.usable(s.now)&&c.ext.bottom_use!=BOTTOM_IGNORED)advice.add("BOTTOM SENSOR OFFLINE - control uses the top sensor only");
 if(c.ext.bottom_use==BOTTOM_RH_IGNORED)advice.add("BOTTOM HUMIDITY DISREGARDED - humidity control uses the top sensor; bottom temperature counts at a low weight");else if(c.ext.bottom_use==BOTTOM_IGNORED)advice.add("BOTTOM SENSOR DISREGARDED - all control uses the top sensor");if(c.purgeIneffective)advice.add("HIGH HUMIDITY - PURGE INEFFECTIVE. Ambient humidity may be high. Check room humidity and exhaust airflow.");if(c.mistPending)advice.add("MIST DELAYED - request retained");if(c.disagreement)advice.add("SENSOR DISAGREEMENT - inspect placement");if(resetStreak>=3)advice.add("REPEATED RESETS - inspect power and diagnostics");if(!fsOK)advice.add("PERSISTENT HISTORY UNAVAILABLE");
 bool online=WiFi.status()==WL_CONNECTED;if(!online)advice.add("WI-FI OFFLINE - chamber control continues normally");if(updateAvailable)advice.add("UPDATE AVAILABLE - installation requires approval");if(!netBusy&&(ESP.getFreeHeap()<LOW_HEAP_WARN||ESP.getMaxAllocHeap()<LOW_BLOCK_WARN))advice.add("LOW MEMORY - updates and notifications may fail");
 {auto cfg=d["config"].to<JsonObject>();configJson(cfg,c.cfg);cfg["bottom_sensor"]=bottomUseName(c.ext.bottom_use);cfg["bottom_weight"]=c.ext.bottom_weight_pct;}
 {auto cfg=d["saved_config"].to<JsonObject>();configJson(cfg,desired);cfg["bottom_sensor"]=bottomUseName(desiredExt.bottom_use);cfg["bottom_weight"]=desiredExt.bottom_weight_pct;}
 auto w=d["wifi"].to<JsonObject>();w["connected"]=online;w["ip"]=online?WiFi.localIP().toString():"";w["ssid"]=sys.ssid;w["rssi"]=online?WiFi.RSSI():0;w["ap_active"]=apActive;w["ap_name"]=apName;w["hostname"]=hostName;
 const auto* run=esp_ota_get_running_partition();const auto* target=esp_ota_get_next_update_partition(nullptr);auto u=d["ota"].to<JsonObject>();u["running_partition"]=run?run->label:"?";u["target_partition"]=target?target->label:"NONE - OTA unavailable";u["slot_bytes"]=target?target->size:0;u["available"]=updateAvailable;u["version"]=availableUpdate.version;u["result"]=otaResult;u["busy"]=netBusy;u["approved"]=otaApproved;
 bootDiagnosticsJson(d);d["free_heap"]=ESP.getFreeHeap();d["min_heap"]=ESP.getMinFreeHeap();d["max_alloc_heap"]=ESP.getMaxAllocHeap();d["ntfy"]=ntfyResult;d["core_version"]=ESP_ARDUINO_VERSION_STR;d["history_persistent"]=fsOK;d["last_remote_revision"]=lastRevision;d["hard_temperature_limit"]=HARD_TEMP_C;
 {auto t=d["display"].to<JsonObject>();t["readback"]=tftReadback;t["mode"]=tftMode;t["reinits"]=tftReinits;}d["ota_pending_verify"]=otaPending;
 if(secrets){auto settings=d["system"].to<JsonObject>();settings["ota_url"]=sys.otaUrl;settings["ota_min"]=sys.otaMin;settings["remote_enabled"]=sys.remoteEnabled;settings["remote_url"]=sys.remoteUrl;settings["remote_sec"]=sys.remoteSec;settings["token_configured"]=sys.token[0]!=0;}
}
