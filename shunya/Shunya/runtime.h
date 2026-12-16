#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>
#include <time.h>
#include "control.h"
using namespace chamber;
#include "settings.h"
struct Snapshot {Controller c; uint32_t now=0;uint64_t uptime=0;uint32_t flags=0;bool controlReady=false;};
struct Event {uint64_t uptime=0;int64_t epoch=0;char type[16]="",message[112]="";};
struct Sample {
  uint64_t id=0,uptime=0;int64_t epoch=0;
  float top=NAN,topRH=NAN,bottom=NAN,bottomRH=NAN,average=NAN,rhLow=NAN,rhHigh=NAN;
  uint32_t flags=0,boot=0;int16_t rssi=0;uint8_t state=0,outputs=0;
};
enum class CommandType:uint8_t {CONFIG,MIST,HUM,EXHAUST,OTA_ON,OTA_OFF,SHUTDOWN,EXT};
struct Command {CommandType type;Config cfg;ExtConfig ext;};
struct NetJob {uint8_t type;SystemConfig sys;char version[32]="",url[384]="",sha[65]="",logs[2048]="";uint64_t logsThrough=0,revision=0;};
struct NetResult {uint8_t type=0;bool ok=false,available=false;uint64_t logsThrough=0;char message[160]="",version[32]="",url[384]="",sha[65]="",command[1024]="";};
extern Settings settings;
extern SystemConfig& sys;
extern Config& desired;
extern ExtConfig desiredExt;
bool storeExt(const ExtConfig& e);
bool sendExt(const ExtConfig& e);
extern WebServer server;
extern QueueHandle_t commandQueue,sampleQueue,netQueue,netResults;
extern char deviceId[20],hostName[32],apName[32],apPassword[20],apiKey[33];
extern bool fsOK,apActive,netBusy,otaApproved,updateAvailable;
extern String otaResult;
extern String ntfyResult;
extern NetResult availableUpdate;
extern uint32_t resetStreak;
extern uint64_t lastRevision;
Snapshot snapshot();
void event(const char* type,const char* message);
void notice(const char* message);
void eventsJson(JsonDocument& d);
bool saveClimate();
bool storeClimate(const Config& c);
bool saveSystem();
bool storeSystem(const SystemConfig& c);
bool sendCommand(CommandType type,const Config* c=nullptr);
bool parseClimate(JsonVariantConst data,Config& c,String& error);
void configJson(JsonObject o,const Config& c);
void statusJson(JsonDocument& d,bool secrets=false);
void networkTask(void*);
void loggingBegin();
void loggingService();
void sendHistory();
void sampleJson(JsonObject o,const Sample& s);
String recentSamplesJson();
String remoteSamples(uint64_t after,uint64_t& through);
void wifiService();
void webBegin();
void networkService();
void requestOtaCheck();
extern bool manifestVerifiedSinceBoot;
bool otaVerifyPending();
void requestOtaInstall();
bool requestRestart();
extern bool safeMode;
extern uint32_t bootCount;
const char* resetReasonName(uint32_t);
uint32_t earlyBootCount();
void bootDiagnosticsPrime();
void bootDiagnosticsBegin();
void bootDiagnosticsService();
void bootDiagnosticsJson(JsonDocument&);
uint32_t safeRetrySeconds();
uint32_t safeFailureReason();
void markIntentionalRestart(bool retry=false);
bool requestFactoryReset();
void requestWifiSetup();
void requestWifiConnect();
void wifiBegin(uint32_t earliest);
void wifiScanJson(JsonDocument&);
String portalPage();
const char* wifiScreenTitle();
const char* wifiScreenMessage();
int wifiScreenMode();
