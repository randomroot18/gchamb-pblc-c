#include "support/web_runtime.h"
#include <cassert>
#include <iostream>
#include <fstream>
static void at(uint32_t time){testClock=time;wifiService();}
int main(int argc,char**argv){
 wifiBegin(500);at(499);assert(WiFi.scans==0);at(500);assert(WiFi.scans==1&&!apActive);
 WiFi.found={{"<script>&\"'",-30},{"Hidden test",-40},{"Hidden test",-60}};WiFi.scanResult=3;at(501);assert(apActive&&WiFi.modeValue==WIFI_AP&&WiFi.power==WIFI_POWER_8_5dBm);
 server.request(HTTP_GET,"/");assert(server.code==200&&server.response.size()<20000);assert(server.response.find("<script>")==String::npos&&server.response.find("&lt;script&gt;")!=String::npos);assert(server.response.find("fetch(")==String::npos&&server.response.find("method='POST'")!=String::npos);if(argc>1)std::ofstream(argv[1])<<server.response;
 for(auto path:{"/hotspot-detect.html","/library/test/success.html","/generate_204","/gen_204","/connecttest.txt","/ncsi.txt","/canonical.html","/unknown","/api/unknown"}){server.request(HTTP_GET,path);assert(server.code==302&&server.outHeaders["Location"]=="http://192.168.4.1/");}
 server.request(HTTP_POST,"/unknown","x=1","application/x-www-form-urlencoded");assert(server.code==302);
 server.request(HTTP_GET,"/api/wifi/scan");assert(server.code==200&&WiFi.scans==1);JsonDocument scan;assert(!deserializeJson(scan,server.response));assert(scan["networks"].size()==2);
 server.request(HTTP_POST,"/api/wifi/setup","{}");assert(server.code==401);
 server.request(HTTP_POST,"/setup/save","ssid=test&password=bad","application/x-www-form-urlencoded");assert(server.code==400&&settingsWrites==0);
 saveOK=false;server.request(HTTP_POST,"/setup/save","ssid=test&password=12345678","application/x-www-form-urlencoded");assert(server.code==503&&sys.ssid[0]==0&&WiFi.connects==0);
 saveOK=true;server.request(HTTP_POST,"/setup/save",String(1025,'x'),"application/x-www-form-urlencoded");assert(server.code==413);
 server.request(HTTP_POST,"/setup/save","ssid=test&password=12345678","application/x-www-form-urlencoded");assert(server.code==200&&!strcmp(sys.ssid,"test")&&WiFi.connects==0&&apActive);
 at(2500);assert(apActive&&WiFi.connects==0);at(2501);assert(!apActive&&WiFi.connects==1&&WiFi.modeValue==WIFI_STA);
 WiFi.fail(WIFI_REASON_AUTH_FAIL);at(3501);assert(!strcmp(wifiScreenMessage(),"Wrong password"));at(55501);assert(WiFi.scans==2&&!apActive);WiFi.scanResult=0;at(55502);assert(apActive);server.request(HTTP_GET,"/");assert(server.response.find("Wrong password")!=String::npos);
 server.request(HTTP_POST,"/setup/rescan","","application/x-www-form-urlencoded");assert(server.code==200&&apActive&&WiFi.scans==2);at(57502);assert(WiFi.scans==3&&!apActive);WiFi.scanResult=0;at(57503);
 server.request(HTTP_POST,"/setup/save","ssid=test&password=12345678","application/x-www-form-urlencoded");at(59503);WiFi.connected=true;at(59504);assert(!apActive&&wifiScreenMode()==3);at(69504);assert(wifiScreenMode()==0);
 server.request(HTTP_POST,"/setup/save","ssid=x&password=12345678","application/x-www-form-urlencoded");assert(server.code==403);
 int tries=WiFi.connects;WiFi.connected=false;at(70000);at(369999);assert(WiFi.connects==tries&&!apActive);at(370000);assert(WiFi.connects==tries+1&&!apActive);
 saveOK=false;server.request(HTTP_POST,"/api/name","{\"name\":\"New\"}");assert(server.code==503&&strcmp(sys.name,"New"));
 server.request(HTTP_POST,"/api/config","{\"temperature_target\":29}");assert(server.code==503&&desired.temperature_target==27);
 saveOK=true;server.request(HTTP_POST,"/api/config","{\"temperature_target\":29}");assert(server.code==200&&desired.temperature_target==29);
 // 1.0.6 lower-sensor setting: own blob, validated, can be sent alone or with climate fields.
 server.request(HTTP_POST,"/api/config","{\"bottom_sensor\":\"bogus\"}");assert(server.code==400&&extStores==0);
 server.request(HTTP_POST,"/api/config","{\"bottom_weight\":60}");assert(server.code==400&&extStores==0);
 server.request(HTTP_POST,"/api/config","{\"bottom_sensor\":\"ignored\"}");assert(server.code==200&&extStores==1&&desiredExt.bottom_use==BOTTOM_IGNORED&&desired.temperature_target==29);
 server.request(HTTP_POST,"/api/config","{\"bottom_sensor\":\"use\",\"bottom_weight\":10,\"temperature_target\":28}");assert(server.code==200&&desiredExt.bottom_use==BOTTOM_FULL&&desiredExt.bottom_weight_pct==10&&desired.temperature_target==28);
 server.request(HTTP_POST,"/api/factory-reset","{\"confirm\":\"RESET\"}");assert(server.code==401&&resets==0);
 server.request(HTTP_POST,"/api/factory-reset","{\"confirm\":\"RESET\"}","application/json",true);assert(server.code==202&&resets==1);
 std::cout<<"PASS: actual web/Wi-Fi handlers, every captive probe, portal escaping/size, persistence errors, auth, deferred AP switching/rescan, wrong-password recovery and offline retries\n";
}
