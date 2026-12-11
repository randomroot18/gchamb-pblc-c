#pragma once
#include <algorithm>
#include <string>
#include <stdexcept>
#include <vector>
#include <map>
#include <functional>
#include <cstring>
#include <cstdio>
#include <ctime>
#include <cstdint>
#include "../../Shunya/settings.h"
using namespace chamber;
class String:public std::string {
public:using std::string::string;using std::string::operator=;String()=default;String(const std::string& s):std::string(s){}
 bool startsWith(const char* s)const{return rfind(s,0)==0;}
 int lastIndexOf(char c)const{auto p=rfind(c);return p==npos?-1:int(p);}
 String substring(size_t a,size_t b=npos)const{return substr(a,b==npos?npos:b-a);}
 size_t write(uint8_t b){push_back(char(b));return 1;}size_t write(const uint8_t* b,size_t n){append((const char*)b,n);return n;}
};
#include <ArduinoJson.h>
namespace ArduinoJson {template<>struct Converter<String>{static void toJson(const String& s,JsonVariant v){v.set(std::string(s));}static String fromJson(JsonVariantConst v){return v.as<std::string>();}static bool checkJson(JsonVariantConst v){return v.is<std::string>();}};}
#define PROGMEM
#define F(s) s
inline size_t strlcpy(char* dst,const char* src,size_t cap){size_t n=strlen(src);if(cap){size_t c=std::min(n,cap-1);memcpy(dst,src,c);dst[c]=0;}return n;}
enum HTTPMethod {HTTP_GET,HTTP_POST};
enum RawStatus {RAW_START,RAW_WRITE,RAW_END};
struct HTTPRaw {RawStatus status;size_t currentSize=0;uint8_t* buf=nullptr;};
class WebServer;
class RequestHandler {public:virtual ~RequestHandler()=default;virtual bool canHandle(WebServer&,HTTPMethod,const String&)=0;virtual bool canRaw(WebServer&,const String&){return false;}virtual void raw(WebServer&,const String&,HTTPRaw&){}virtual bool handle(WebServer&,HTTPMethod,const String&)=0;};
struct FakeClient {bool stopped=false;void stop(){stopped=true;}};
class WebServer {
 struct Handler {String route;HTTPMethod method;std::function<void()> fn;RequestHandler* raw=nullptr;};
 std::vector<Handler> handlers;std::function<void()> missing;FakeClient connection;
public:
 using THandlerFunction=std::function<void()>;String path;HTTPMethod verb;String input;std::map<std::string,String> headers,outHeaders;int code=0;String response;
 ~WebServer(){for(auto& h:handlers)delete h.raw;}
 String header(const char* key){return headers[key];}String uri(){return path;}HTTPMethod method(){return verb;}
 int clientContentLength(){return input.size();}FakeClient& client(){return connection;}
 void send(int c,const char*,const String& s){code=c;response=s;}void send_P(int c,const char* t,const char* s){send(c,t,s);}
 void sendHeader(const char* key,const String& v){outHeaders[key]=v;}
 void collectHeaders(const char**,int){}void begin(){}
 void addHandler(RequestHandler* h){handlers.push_back({"",HTTP_POST,{},h});}
 void on(const char* p,HTTPMethod m,THandlerFunction fn){handlers.push_back({p,m,fn,nullptr});}
 void onNotFound(THandlerFunction fn){missing=fn;}
 void request(HTTPMethod method,const char* uri,const String& body="",const char* contentType="application/json",bool auth=false){
  path=uri;verb=method;input=body;headers.clear();headers["Content-Type"]=contentType;if(auth)headers["X-Shunya-Key"]="1234ABCD";outHeaders.clear();code=0;response="";connection.stopped=false;
  for(auto& h:handlers){if(h.raw){if(!h.raw->canHandle(*this,method,path))continue;if(h.raw->canRaw(*this,path)){HTTPRaw raw{RAW_START};h.raw->raw(*this,path,raw);if(!connection.stopped){raw.status=RAW_WRITE;raw.buf=(uint8_t*)input.data();raw.currentSize=input.size();h.raw->raw(*this,path,raw);raw.status=RAW_END;h.raw->raw(*this,path,raw);}}h.raw->handle(*this,method,path);return;}
   if(h.method==method&&h.route==path){h.fn();return;}}
  if(missing)missing();
 }
};
inline WebServer server;
inline Settings settings;inline SystemConfig& sys=settings.system;inline Config& desired=settings.climate;
struct Snapshot {Controller c;bool controlReady=true;};inline Snapshot snap;inline Snapshot snapshot(){return snap;}
enum class CommandType:uint8_t {CONFIG,MIST,HUM,EXHAUST,OTA_ON,OTA_OFF,SHUTDOWN,EXT};
inline ExtConfig desiredExt;inline int extStores=0;inline bool storeExt(const ExtConfig& e){++extStores;return validExt(e);}inline bool sendExt(const ExtConfig&){return true;}
inline void* commandQueue=(void*)1;inline int queueSpace=12;inline int uxQueueSpacesAvailable(void*){return queueSpace;}
inline bool saveOK=true,otaApproved=false,apActive=false,fsOK=false;inline String otaResult="";
inline char apiKey[33]="1234ABCD",apName[32]="Shunya-Setup-238C",apPassword[20]="1234ABCD",hostName[32]="shunya-238c";
inline int settingsWrites=0,restarts=0,resets=0,commands=0;
inline bool storeSystem(const SystemConfig&){++settingsWrites;return saveOK;}
inline bool storeClimate(const Config&){++settingsWrites;return saveOK;}
inline bool sendCommand(CommandType,const Config* =nullptr){++commands;return queueSpace>0;}
inline void event(const char*,const char*){}inline void notice(const char*){}
inline void statusJson(JsonDocument& d,bool){d["version"]=FW_VERSION;}inline void eventsJson(JsonDocument& d){d["events"].to<JsonArray>();}
inline void sendHistory(){server.send(200,"text/plain","history stub");}
inline void requestOtaCheck(){}inline void requestOtaInstall(){otaApproved=true;}
inline bool requestRestart(){++restarts;return queueSpace>0;}inline bool requestFactoryReset(){++resets;return queueSpace>0;}
inline uint32_t testClock=0;inline uint32_t millis(){return testClock;}
inline void configTzTime(const char*,const char*,const char*){}
constexpr int WIFI_STA=1,WIFI_AP=2,WIFI_POWER_8_5dBm=34,WIFI_POWER_19_5dBm=78,WL_CONNECTED=3;
constexpr int WIFI_REASON_AUTH_FAIL=202,WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT=15,WIFI_REASON_HANDSHAKE_TIMEOUT=204,WIFI_REASON_NO_AP_FOUND=201,WIFI_REASON_ASSOC_LEAVE=8;
constexpr int ARDUINO_EVENT_WIFI_STA_CONNECTED=1,ARDUINO_EVENT_WIFI_STA_DISCONNECTED=2;
using WiFiEvent_t=int;struct WiFiEventInfo_t{struct {uint8_t reason=0;}wifi_sta_disconnected;};
struct IPAddress{IPAddress(int,int,int,int){}};
struct FakeWiFi {
 bool connected=false,ap=false;int modeValue=0,scans=0,connects=0,power=0,scanResult=-1;std::vector<std::pair<String,int>> found;
 std::function<void(WiFiEvent_t,WiFiEventInfo_t)> callback;
 void persistent(bool){}void setAutoReconnect(bool){}void setHostname(const char*){}
 void onEvent(std::function<void(WiFiEvent_t,WiFiEventInfo_t)> f){callback=f;}
 int status(){return connected?WL_CONNECTED:0;}void mode(int m){modeValue=m;}
 void disconnect(bool,bool){connected=false;}void softAPdisconnect(bool){ap=false;}
 void scanDelete(){}void scanNetworks(bool,bool,bool,int){if(ap)throw std::runtime_error("scan while AP active");++scans;scanResult=-1;}
 int scanComplete(){return scanResult;}String SSID(int i){return found[i].first;}int RSSI(int i){return found[i].second;}
 void softAPConfig(IPAddress,IPAddress,IPAddress){}bool softAP(const char*,const char*){ap=true;return true;}void setTxPower(int p){power=p;}
 void begin(const char*,const char*){++connects;}void fail(uint8_t reason){if(callback)callback(ARDUINO_EVENT_WIFI_STA_DISCONNECTED,{{reason}});}
};inline FakeWiFi WiFi;
struct DNSServer{void stop(){}void start(int,const char*,IPAddress){}void processNextRequest(){}};
struct FakeMDNS{void end(){}bool begin(const char*){return true;}void addService(const char*,const char*,int){}};inline FakeMDNS MDNS;
void webBegin();void wifiBegin(uint32_t);void wifiService();void wifiScanJson(JsonDocument&);String portalPage();
void requestWifiSetup();void requestWifiConnect();int wifiScreenMode();const char* wifiScreenTitle();const char* wifiScreenMessage();
