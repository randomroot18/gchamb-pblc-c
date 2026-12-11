#ifdef SHUNYA_HOST_TEST
#include "../tests/support/web_runtime.h"
#else
#include "runtime.h"
#endif
#include "wifi_state.h"
#ifndef SHUNYA_HOST_TEST
#include <DNSServer.h>
#include <ESPmDNS.h>
#endif
#include <atomic>
using provisioning::Phase;
static provisioning::Flow flow;
static DNSServer dns;
static bool begun=false,mdnsUp=false,connectedBefore=false;
static uint32_t earliest=0;
static std::atomic<uint32_t> disconnectReason{0};
static std::atomic<bool> associated{false},acceptEvents{false};
static char failure[80]="";
struct CachedNetwork {char ssid[33]="";int32_t rssi=0;};
static CachedNetwork networks[25];static unsigned networkCount=0;
static void stopAP(){if(apActive){dns.stop();WiFi.softAPdisconnect(true);apActive=false;}if(mdnsUp){MDNS.end();mdnsUp=false;}}
static void startScan(){
 acceptEvents=false;stopAP();WiFi.mode(WIFI_STA);WiFi.disconnect(false,false);WiFi.scanDelete();networkCount=0;
 flow.enter(Phase::SCAN,millis());WiFi.scanNetworks(true,true,false,100);
}
static void startAP(){
 acceptEvents=false;WiFi.disconnect(false,false);WiFi.mode(WIFI_AP);
 WiFi.softAPConfig(IPAddress(192,168,4,1),IPAddress(192,168,4,1),IPAddress(255,255,255,0));
 apActive=WiFi.softAP(apName,apPassword);WiFi.setTxPower(WIFI_POWER_8_5dBm);
 if(apActive){dns.start(53,"*",IPAddress(192,168,4,1));flow.enter(Phase::AP,millis());event("WIFI","Setup access point ready");}
 else{strlcpy(failure,"Setup unavailable; retrying",sizeof(failure));flow.setup(millis());}
}
static void cacheScan(int count){
 for(int i=0;i<count;++i){String ssid=WiFi.SSID(i);if(!ssid.length()||ssid.length()>32)continue;int32_t rssi=WiFi.RSSI(i);unsigned slot=networkCount;
  for(unsigned j=0;j<networkCount;++j)if(ssid==networks[j].ssid){slot=j;break;}
  if(slot<networkCount){networks[slot].rssi=std::max(networks[slot].rssi,rssi);continue;}
  if(networkCount==25){slot=0;for(unsigned j=1;j<25;++j)if(networks[j].rssi<networks[slot].rssi)slot=j;if(rssi<=networks[slot].rssi)continue;}else ++networkCount;
  strlcpy(networks[slot].ssid,ssid.c_str(),sizeof(networks[slot].ssid));networks[slot].rssi=rssi;
 }
 std::sort(networks,networks+networkCount,[](const CachedNetwork&a,const CachedNetwork&b){return a.rssi>b.rssi;});
}
static void connectSTA(){
 acceptEvents=false;stopAP();WiFi.mode(WIFI_STA);WiFi.setTxPower(WIFI_POWER_19_5dBm);WiFi.disconnect(false,false);
 disconnectReason=0;associated=false;flow.enter(Phase::CONNECTING,millis());acceptEvents=true;WiFi.begin(sys.ssid,sys.password);
}
void wifiBegin(uint32_t when){earliest=when;}
void requestWifiSetup(){failure[0]=0;flow.setup(millis());}
void requestWifiConnect(){failure[0]=0;flow.connect(millis());}
static const char* failureFor(uint32_t reason){
 switch(reason){case WIFI_REASON_AUTH_FAIL:case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:case WIFI_REASON_HANDSHAKE_TIMEOUT:return "Wrong password";
 case WIFI_REASON_NO_AP_FOUND:return "Network not found";default:return associated?"No IP":"Could not connect";}
}
void wifiService(){
 if(!begun){if((int32_t)(millis()-earliest)<0||!snapshot().controlReady)return;begun=true;
  WiFi.persistent(false);WiFi.setAutoReconnect(false);WiFi.setHostname(hostName);
  WiFi.onEvent([](WiFiEvent_t event,WiFiEventInfo_t info){if(!acceptEvents)return;if(event==ARDUINO_EVENT_WIFI_STA_CONNECTED)associated=true;if(event==ARDUINO_EVENT_WIFI_STA_DISCONNECTED&&info.wifi_sta_disconnected.reason!=WIFI_REASON_ASSOC_LEAVE)disconnectReason=info.wifi_sta_disconnected.reason;});
  if(sys.ssid[0])connectSTA();else startScan();webBegin();
 }
 const uint32_t n=millis();if(apActive)dns.processNextRequest();
 bool connected=WiFi.status()==WL_CONNECTED;
 if(connected&&!connectedBefore){configTzTime("IST-5:30","pool.ntp.org","time.google.com");mdnsUp=MDNS.begin(hostName);if(mdnsUp)MDNS.addService("http","tcp",80);event("WIFI","Wi-Fi connected");notice("WI-FI CONNECTED");}
 if(!connected&&connectedBefore){if(mdnsUp){MDNS.end();mdnsUp=false;}event("WIFI","Wi-Fi lost; climate control continues");if(flow.phase==Phase::ONLINE)flow.enter(Phase::OFFLINE,n);}
 connectedBefore=connected;
 switch(flow.phase){
 case Phase::SCAN:{int count=WiFi.scanComplete();if(count>=0||flow.due(n,WIFI_SCAN_MS)){if(count>=0)cacheScan(count);WiFi.scanDelete();startAP();}break;}
 case Phase::SETUP_GRACE:if(flow.due(n,WIFI_RESPONSE_MS))startScan();break;
 case Phase::CONNECT_GRACE:if(flow.due(n,WIFI_RESPONSE_MS))connectSTA();break;
 case Phase::CONNECTING:
  if(connected){flow.enter(Phase::ONLINE,n);failure[0]=0;}
  else if(flow.due(n,WIFI_CONNECT_MS)||(disconnectReason.load()&&flow.due(n,1000))){strlcpy(failure,failureFor(disconnectReason.load()),sizeof(failure));event("WIFI",failure);acceptEvents=false;WiFi.disconnect(false,false);flow.enter(flow.onboarding?Phase::FAILED:Phase::OFFLINE,n);}
  break;
 case Phase::FAILED:if(flow.returnDue(n))startScan();break;
 case Phase::OFFLINE:if(sys.ssid[0]&&flow.due(n,WIFI_RETRY_MS)){flow.onboarding=false;connectSTA();}break;
 default:break;
 }
}
void wifiScanJson(JsonDocument& d){auto a=d["networks"].to<JsonArray>();for(unsigned i=0;i<networkCount;++i){auto o=a.add<JsonObject>();o["ssid"]=networks[i].ssid;o["rssi"]=networks[i].rssi;}d["scanning"]=flow.phase==Phase::SCAN;d["cached"]=true;}
static String escaped(const char* text){String s;for(const unsigned char* p=(const unsigned char*)text;*p;++p){switch(*p){case '&':s+="&amp;";break;case '<':s+="&lt;";break;case '>':s+="&gt;";break;case '\"':s+="&quot;";break;case '\'':s+="&#39;";break;default:if(*p>=32)s+=char(*p);}}return s;}
String portalPage(){
 String page;page.reserve(10000);
 page=F("<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'><meta charset='utf-8'><title>Shunya setup</title><style>body{font:18px system-ui;margin:28px auto;max-width:480px;padding:0 18px;color:#172924;background:#f5f8f6}input,button{box-sizing:border-box;width:100%;padding:13px;margin:8px 0;font:inherit}button{background:#175e49;color:white;border:0;border-radius:7px}.error{color:#a32323}label{display:block;margin-top:18px}small{display:block}</style></head><body><h1>Connect Shunya</h1><p>Choose or type a 2.4 GHz network. Climate control continues during setup.</p>");
 if(failure[0])page+="<p class='error' role='alert'>"+escaped(failure)+"</p>";
 page+=F("<form method='POST' action='/setup/save'><label for='ssid'>Network name</label><input id='ssid' name='ssid' list='networks' maxlength='32' required autocomplete='off'><datalist id='networks'>");
 for(unsigned i=0;i<networkCount;++i)page+="<option value='"+escaped(networks[i].ssid)+"'></option>";
 page+=F("</datalist><small>For a hidden network, type its name.</small><label for='password'>Password</label><input id='password' name='password' type='password' maxlength='63' autocomplete='new-password'><button type='button' onclick=\"var p=document.getElementById('password');p.type=p.type==='password'?'text':'password';this.textContent=p.type==='password'?'Show password':'Hide password'\">Show password</button><small>Leave blank for an open network.</small><button type='submit'>Save Wi-Fi</button></form><form method='POST' action='/setup/rescan'><p>Rescan briefly disconnects this setup network. Rejoin it after scanning finishes.</p><button type='submit'>Rescan networks</button></form></body></html>");return page;
}
int wifiScreenMode(){if(apActive)return 1;if(flow.phase==Phase::SCAN||flow.phase==Phase::CONNECT_GRACE||flow.phase==Phase::CONNECTING||flow.phase==Phase::FAILED||flow.phase==Phase::SETUP_GRACE)return 2;if(flow.phase==Phase::ONLINE&&flow.onboarding&&!flow.due(millis(),10000))return 3;return 0;}
const char* wifiScreenTitle(){if(flow.phase==Phase::SCAN)return "FINDING NETWORKS";if(flow.phase==Phase::FAILED)return "WI-FI FAILED";if(flow.phase==Phase::SETUP_GRACE)return "STARTING SETUP";return "CONNECTING";}
const char* wifiScreenMessage(){return failure[0]?failure:sys.ssid;}
