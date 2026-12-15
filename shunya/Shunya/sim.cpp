// BENCH SIMULATOR (see sim.h). Empty translation unit in release builds.
#include "config.h"
#ifdef SHUNYA_SIM
#include "sim.h"
#include <esp_system.h>
#include <algorithm>
extern "C" const char SIM_IMAGE_MARKER[] __attribute__((used))="SHUNYA_SIM_BUILD_NOT_FOR_RELEASE";
namespace {
portMUX_TYPE simMux=portMUX_INITIALIZER_UNLOCKED;
struct SimState{
  float ambT=18,ambRH=70;          // room outside the chamber
  float topT=20,botT=19.4f,rh=75;  // chamber air
  bool wet=false,topOff=false,botOff=false,init=false;
  uint32_t last=0;
} S;
float jitter(float span){return span*(((int)(esp_random()%201)-100)/100.0f);}
}
void simStep(const Outputs& o,uint32_t now,Sensor& top,Sensor& bottom,const Config& cfg){
  volatile char keep=SIM_IMAGE_MARKER[esp_random()%sizeof(SIM_IMAGE_MARKER)];(void)keep;
  portENTER_CRITICAL(&simMux);
  if(!S.init){S.init=true;S.last=now;}
  float dt=(now-S.last)/1000.0f;S.last=now;if(dt>5)dt=5;
  float before=S.topT;
  // Heater ~1.8 C/min, loss to room, exhaust pulls toward room air.
  S.topT+=dt*((o.heat?0.03f:0)-0.0015f*(S.topT-S.ambT)-(o.exhaust?0.01f*(S.topT-S.ambT):0));
  S.botT+=dt*0.01f*((S.topT-0.6f)-S.botT);   // bottom lags and sits a little cooler
  S.rh+=dt*((o.hum?0.12f:0)+(o.mist?0.6f:0)-0.0008f*(S.rh-S.ambRH)-(o.exhaust?0.02f*(S.rh-S.ambRH):0));
  S.rh-=3.5f*(S.topT-before);                 // warming the same air lowers RH
  S.rh=std::min(100.0f,std::max(5.0f,S.rh));
  float tt=S.topT+jitter(0.05f),tr=std::min(100.0f,S.rh+jitter(0.4f));
  float bt=S.botT+jitter(0.05f),br=S.wet?98.5f+jitter(0.5f):std::min(100.0f,S.rh+3+jitter(0.4f));
  bool topOk=!S.topOff,botOk=!S.botOff;
  portEXIT_CRITICAL(&simMux);
  top.ingest(topOk,tt,tr,now,cfg.top_t_offset,cfg.top_rh_offset);
  bottom.ingest(botOk,bt,std::min(100.0f,br),now,cfg.bottom_t_offset,cfg.bottom_rh_offset);
}
String simCommand(const String& raw){
  String c=raw;c.trim();c.toLowerCase();float a=0,b=0;const char* msg="ok";
  int n=sscanf(c.c_str(),"%*s %f %f",&a,&b);bool room=c.startsWith("room ")&&n==2,set=c.startsWith("set ")&&n==2;
  portENTER_CRITICAL(&simMux);
  if(c=="wet on")S.wet=true;else if(c=="wet off")S.wet=false;
  else if(c=="top off")S.topOff=true;else if(c=="top on")S.topOff=false;
  else if(c=="bottom off")S.botOff=true;else if(c=="bottom on")S.botOff=false;
  else if(room&&a>-10&&a<50&&b>=0&&b<=100){S.ambT=a;S.ambRH=b;}
  else if(set&&a>-10&&a<60&&b>=0&&b<=100){S.topT=a;S.botT=a-0.6f;S.rh=b;}
  else if(c==""||c=="status"){}
  else msg="commands: wet on|off, top on|off, bottom on|off, room <C> <RH>, set <C> <RH>, status";
  SimState v=S;
  portEXIT_CRITICAL(&simMux);
  char out[200];snprintf(out,sizeof(out),"%s\nSIM top %.2fC %.1f%%%s | bottom %.2fC %s%s | room %.1fC %.0f%%\n",msg,
    v.topT,v.rh,v.topOff?" (OFFLINE)":"",v.botT,v.wet?"wet 98.5%":"dry",v.botOff?" (OFFLINE)":"",v.ambT,v.ambRH);
  return String(out);
}
void simSerial(){
  static char line[64];static size_t len=0;
  while(Serial.available()){
    int ch=Serial.read();
    if(ch=='\r')continue;
    if(ch=='\n'){line[len]=0;len=0;if(!strncmp(line,"sim",3))Serial.print(simCommand(String(line+3)));continue;}
    if(len<sizeof(line)-1)line[len++]=(char)ch;
  }
}
#endif
