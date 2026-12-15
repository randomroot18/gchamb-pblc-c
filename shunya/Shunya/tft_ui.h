#pragma once
// Static cards, cached fields and text cells.
#include "src/qrcode/qrcode.h"
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#define C_BG     0x0000
#define C_CARD   0x10A2
#define C_BORDER 0x2945
#define C_TX     0xFFFF
#define C_DIM    0x8C51
#define C_FAINT  0x52AA
#define C_ACCENT 0x3C1E
#define C_ON     0x2DEC
#define C_OFF    0x39C7
#define C_BAD    0xE30D
#define C_AMBER  0xFCC0
#define C_BTN    0x2104
static constexpr int HERO_X=6,HERO_Y=32,HERO_W=228,HERO_H=96;
static constexpr int SEN_Y=134,SEN_H=54,SEN1_X=6,SEN2_X=123,SEN_W=111;
static constexpr int DEV_X=6,DEV_Y=194,DEV_W=228,DEV_H=100,DEV_ROWH=25;
struct UiCache {
  char ip[40],status[32],heroT[20],targetT[20],targetRH[20];
  char sensorT[2][20],sensorRH[2][20],sensorTag[2][20],devState[4][24],banner[112],banner2[48];
  int8_t devOn[4];uint16_t linkDot,bannerColor,sensorColor[2];
} ui;
static void resetUiCache(){
  memset(&ui,0,sizeof(ui));
  // A nonprinting sentinel forces each first draw, including blank banner cells.
  ui.ip[0]=ui.status[0]=ui.heroT[0]=ui.targetT[0]=ui.targetRH[0]=ui.banner[0]=ui.banner2[0]=1;
  for(int i=0;i<2;++i){ui.sensorT[i][0]=ui.sensorRH[i][0]=ui.sensorTag[i][0]=1;ui.sensorColor[i]=0xffff;}
  for(int i=0;i<4;++i){ui.devOn[i]=-1;ui.devState[i][0]=1;}
  ui.linkDot=ui.bannerColor=0xffff;
}
template<size_t N> static bool diff(char (&cache)[N],const char* s){
  if(!strcmp(cache,s))return false;snprintf(cache,N,"%s",s);return true;
}
static void drawTextCell(int x,int y,int w,int h,const char* s,const GFXfont* font,uint16_t fg,uint16_t bg,uint8_t align){
  tft.fillRect(x,y,w,h,bg);tft.setFont(font);tft.setTextSize(1);tft.setTextColor(fg);tft.setTextWrap(false);
  int16_t bx,by;uint16_t bw,bh;tft.getTextBounds(s,0,0,&bx,&by,&bw,&bh);
  if(bw>w-4){tft.setFont();tft.getTextBounds(s,0,0,&bx,&by,&bw,&bh);}
  int tx=align==1?x+(w-(int)bw)/2-bx:align==2?x+w-(int)bw-bx-2:x-bx+2;
  int ty=y+(h-(int)bh)/2-by;tft.setCursor(tx,ty);tft.print(s);tft.setFont();
}
static void drawCard(int x,int y,int w,int h){tft.fillRoundRect(x,y,w,h,10,C_CARD);tft.drawRoundRect(x,y,w,h,10,C_BORDER);}
static void drawTinyLabel(int x,int y,const char* s,uint16_t fg,uint16_t bg){tft.setFont();tft.setTextSize(1);tft.setTextColor(fg,bg);tft.setCursor(x,y);tft.print(s);}
static void drawGfxLeft(int x,int cy,const char* s,const GFXfont* font,uint16_t fg){
  tft.setFont(font);tft.setTextColor(fg);int16_t bx,by;uint16_t bw,bh;tft.getTextBounds(s,0,0,&bx,&by,&bw,&bh);
  tft.setCursor(x-bx,cy-bh/2-by);tft.print(s);tft.setFont();
}
static void clearDisplayFrame(){
  static bool first=true;
  if(first){tft.fillScreen(C_BG);first=false;}
  else tft.fillRect(0,0,240,320,C_BG); // Mode transitions only; never in steady-state passes.
  tft.setTextWrap(false);
}
#ifdef SHUNYA_SIM
#define FW_VERSION_COLOR C_AMBER
#else
#define FW_VERSION_COLOR C_TX
#endif
static void drawStaticDisplayFrame(){
  clearDisplayFrame();
  drawTinyLabel(24,8,FW_DISPLAY_VERSION,FW_VERSION_COLOR,C_BG);tft.drawFastHLine(6,28,228,C_BORDER);
  drawCard(HERO_X,HERO_Y,HERO_W,HERO_H);
  drawTinyLabel(18,44,"CONTROL C",C_DIM,C_CARD);
  drawTinyLabel(156,67,"TEMP TARGET",C_FAINT,C_CARD);
  drawTinyLabel(156,97,"RH TARGET",C_FAINT,C_CARD);
  drawCard(SEN1_X,SEN_Y,SEN_W,SEN_H);drawCard(SEN2_X,SEN_Y,SEN_W,SEN_H);
  drawTinyLabel(16,SEN_Y+7,"TOP",C_DIM,C_CARD);drawTinyLabel(133,SEN_Y+7,"BOTTOM",C_DIM,C_CARD);
  drawCard(DEV_X,DEV_Y,DEV_W,DEV_H);
  const char* names[]={"Heater","Humidifier","Misting","Exhaust"};
  for(int i=0;i<4;++i){int y=DEV_Y+i*DEV_ROWH;if(i)tft.drawFastHLine(18,y,204,C_BORDER);drawGfxLeft(34,y+DEV_ROWH/2,names[i],&FreeSans9pt7b,C_TX);}
}
static void drawBootDisplay(){
 clearDisplayFrame();drawTextCell(8,90,224,40,"SHUNYA",&FreeSansBold24pt7b,C_ACCENT,C_BG,1);
 drawTextCell(8,143,224,28,FW_DISPLAY_VERSION,&FreeSans9pt7b,C_TX,C_BG,1);
 drawTextCell(8,181,224,24,"Starting safely",&FreeSans9pt7b,C_DIM,C_BG,1);
}
static void drawRecoveryDisplay(){
 static bool drawn=false;static uint32_t last=UINT32_MAX;
 if(!drawn){drawn=true;clearDisplayFrame();drawTextCell(6,30,228,36,"SAFE MODE",&FreeSansBold12pt7b,C_BAD,C_BG,1);drawTextCell(6,78,228,26,FW_DISPLAY_VERSION,&FreeSans9pt7b,C_TX,C_BG,1);drawTextCell(6,120,228,24,resetReasonName(safeFailureReason()),&FreeSans9pt7b,C_AMBER,C_BG,1);drawTextCell(6,160,228,24,"Outputs OFF / Wi-Fi OFF",nullptr,C_DIM,C_BG,1);drawTextCell(6,264,228,24,"Power off to retry now",nullptr,C_DIM,C_BG,1);}
 uint32_t next=safeRetrySeconds();if(next!=last){last=next;char line[40]="";snprintf(line,sizeof(line),"Retry in %lu:%02lu",(unsigned long)next/60,(unsigned long)next%60);drawTextCell(6,204,228,30,line,&FreeSans9pt7b,C_ACCENT,C_BG,1);}
}
static void drawSetupDisplayFrame(){
 clearDisplayFrame();drawTextCell(6,5,228,18,FW_DISPLAY_VERSION,nullptr,C_DIM,C_BG,1);
 drawTextCell(6,26,228,22,"SCAN TO JOIN WI-FI",&FreeSans9pt7b,C_TX,C_BG,1);
 char payload[100]="";snprintf(payload,sizeof(payload),"WIFI:T:WPA;S:%s;P:%s;;",apName,apPassword);
 uint8_t modules[137]={};QRCode qr;
 tft.fillRect(38,52,164,164,0xffff);
 if(qrcode_initText(&qr,modules,4,ECC_MEDIUM,payload)==0){for(uint8_t y=0;y<qr.size;++y)for(uint8_t x=0;x<qr.size;++x)if(qrcode_getModule(&qr,x,y))tft.fillRect(54+x*4,68+y*4,4,4,0x0000);}
 drawTextCell(6,222,228,22,apName,&FreeSans9pt7b,C_TX,C_BG,1);
 char label[40]="";snprintf(label,sizeof(label),"Password: %s",apPassword);drawTextCell(6,248,228,18,label,nullptr,C_ACCENT,C_BG,1);
 drawTextCell(6,273,228,18,"Or open 192.168.4.1",nullptr,C_DIM,C_BG,1);
}
static void drawWifiProgress(int screen){
 clearDisplayFrame();drawTextCell(6,8,228,20,FW_DISPLAY_VERSION,nullptr,C_DIM,C_BG,1);
 drawTextCell(6,65,228,32,screen==3?"CONNECTED":wifiScreenTitle(),&FreeSansBold12pt7b,C_ACCENT,C_BG,1);
 drawTextCell(6,115,228,26,wifiScreenMessage(),nullptr,C_TX,C_BG,1);
 if(screen==3){drawTextCell(6,160,228,26,WiFi.localIP().toString().c_str(),&FreeSans9pt7b,C_TX,C_BG,1);char h[40]="";snprintf(h,sizeof(h),"%s.local",hostName);drawTextCell(6,204,228,24,h,nullptr,C_ACCENT,C_BG,1);}
 else drawTextCell(6,205,228,24,"Climate control continues",nullptr,C_DIM,C_BG,1);
}
static uint16_t stateColor(State s){
  switch(s){case State::FAULT:return C_BAD;case State::HEATING:return C_AMBER;case State::HUMIDIFYING:return C_ON;case State::MISTING:return C_AMBER;
  case State::FAE:case State::HIGH_RH_PURGE:case State::PREHEAT_PURGE:return C_BAD;
  case State::POST_HEAT_COOLDOWN:case State::POST_MIST_SETTLE:case State::PREHEAT_SETTLE:case State::OTA_SAFE:return C_ACCENT;default:return C_DIM;}
}
static const char* stateWord(State s){
  switch(s){case State::POST_HEAT_COOLDOWN:return "COOLING";case State::POST_MIST_SETTLE:case State::PREHEAT_SETTLE:return "SETTLING";
  case State::PREHEAT_PURGE:case State::HIGH_RH_PURGE:return "PURGING";case State::FAE:return "VENTING";case State::BOOT_SAFE:return "STARTING";case State::OTA_SAFE:return "UPDATE / RESTART";default:return stateName(s);}
}
// Caller supplies one immutable snapshot. No sensor reads, snapshot() or climate mutation here.
// Set by the panel health check after a re-initialisation: forces a full redraw.
static bool tftDirty=false;
// Caller supplies one immutable snapshot. No sensor reads, snapshot() or climate mutation here.
static void drawDisplay(const Snapshot& s){
  static int screen=-1;static char wifiText[112]="";bool online=WiFi.status()==WL_CONNECTED;int wanted=wifiScreenMode();
  if(tftDirty){tftDirty=false;screen=-1;wifiText[0]=0;}
  char current[112]="";snprintf(current,sizeof(current),"%s|%s",wifiScreenTitle(),wifiScreenMessage());
  if(screen!=wanted||(wanted==2&&strcmp(current,wifiText))){screen=wanted;strlcpy(wifiText,current,sizeof(wifiText));if(screen==1)drawSetupDisplayFrame();else if(screen)drawWifiProgress(screen);else drawStaticDisplayFrame();resetUiCache();}
  const auto& c=s.c;char buf[112]="";const char* kind;bannerFor(s,buf,sizeof(buf),kind);
  // Footer: line 1 = live advisory (or the code when nothing to report), line 2 = control code
  // whenever line 1 is busy, so the code needed for update approval is always on screen.
  char codeLine[48]="";snprintf(codeLine,sizeof(codeLine),"CODE %s  %s.local",apiKey,hostName);
  const bool advisory=buf[0]!=0;
  if(!advisory){strlcpy(buf,codeLine,sizeof(buf));kind="";}
  uint16_t bc=!strcmp(kind,"fault")?C_BAD:!strcmp(kind,"advisory")?C_AMBER:C_DIM;
  if(diff(ui.banner,buf)||bc!=ui.bannerColor){ui.bannerColor=bc;char line[38]="";strlcpy(line,buf,sizeof(line));drawTextCell(6,299,228,10,line,nullptr,bc,C_BG,0);}
  if(diff(ui.banner2,advisory?codeLine:""))drawTextCell(6,309,228,10,advisory?codeLine:"",nullptr,C_DIM,C_BG,0);
  if(screen)return; // Setup labels are drawn only on mode entry; banner still reflects live safety.
  const StatusView v=statusView(c,s.now);
  uint16_t dot=online?C_ON:apActive?C_AMBER:C_DIM;if(ui.linkDot!=dot){ui.linkDot=dot;tft.fillCircle(12,13,4,dot);}
  if(online)snprintf(buf,sizeof(buf),"%s",WiFi.localIP().toString().c_str());else if(apActive)snprintf(buf,sizeof(buf),"AP %s",apName);else snprintf(buf,sizeof(buf),"no wifi");
  if(diff(ui.ip,buf))drawTextCell(112,4,122,14,buf,nullptr,C_DIM,C_BG,2);
  if(diff(ui.status,stateWord(c.state)))drawTextCell(98,40,130,16,stateWord(c.state),nullptr,stateColor(c.state),C_CARD,2);
  // Hero: the temperature the heater actually regulates (top-led, bottom at its weight).
  float ct=c.controlT(s.now);if(std::isfinite(ct))snprintf(buf,sizeof(buf),"%.1f",ct);else snprintf(buf,sizeof(buf),"--");
  if(diff(ui.heroT,buf))drawTextCell(16,63,132,57,buf,&FreeSansBold24pt7b,std::isfinite(ct)?C_TX:C_BAD,C_CARD,0);
  snprintf(buf,sizeof(buf),"%.1f C",c.cfg.temperature_target);if(diff(ui.targetT,buf))drawTextCell(154,78,74,18,buf,&FreeSansBold9pt7b,C_ACCENT,C_CARD,0);
  snprintf(buf,sizeof(buf),"%.0f%%",c.cfg.humidity_target);if(diff(ui.targetRH,buf))drawTextCell(154,107,74,18,buf,&FreeSansBold9pt7b,C_ACCENT,C_CARD,0);
  // Sensor cards always show the raw readings. The tag says how each one is used.
  const Sensor* sensors[]={&c.top,&c.bottom};
  for(int i=0;i<2;++i){int x=i?SEN2_X:SEN1_X;bool ok=sensors[i]->usable(s.now);
    bool tUsed=i==0||c.ext.bottom_use!=BOTTOM_IGNORED,rhUsed=i==0||c.ext.bottom_use==BOTTOM_FULL;
    char tagText[20]="";uint16_t tagColor=C_DIM;
    if(!ok){strlcpy(tagText,"OFFLINE",sizeof(tagText));tagColor=C_BAD;}
    else if(i==0)snprintf(tagText,sizeof(tagText),c.bottomT(s.now)?"WT %u%%":"ONLY",(unsigned)(100-c.ext.bottom_weight_pct));
    else if(!tUsed){strlcpy(tagText,"IGNORED",sizeof(tagText));tagColor=C_AMBER;}
    else{snprintf(tagText,sizeof(tagText),"WT %u%%",(unsigned)c.ext.bottom_weight_pct);tagColor=rhUsed?C_DIM:C_AMBER;}
    if(diff(ui.sensorTag[i],tagText)||ui.sensorColor[i]!=tagColor){ui.sensorColor[i]=tagColor;tft.fillRect(x+(i?50:30),SEN_Y+5,(i?58:78),10,C_CARD);drawTinyLabel(x+104-6*(int)strlen(tagText),SEN_Y+7,tagText,tagColor,C_CARD);}
    if(ok)snprintf(buf,sizeof(buf),"%.1f C",sensors[i]->t);else snprintf(buf,sizeof(buf),"--");
    char key[24];snprintf(key,sizeof(key),"%s%d",buf,(int)tUsed);
    if(diff(ui.sensorT[i],key))drawTextCell(x+10,SEN_Y+16,92,21,buf,&FreeSansBold12pt7b,!ok?C_BAD:tUsed?C_TX:C_FAINT,C_CARD,0);
    if(ok)snprintf(buf,sizeof(buf),rhUsed?"%.0f%% RH":"%.0f%% RH ignored",sensors[i]->rh);else snprintf(buf,sizeof(buf),"offline");
    if(diff(ui.sensorRH[i],buf))drawTextCell(x+10,SEN_Y+37,92,15,buf,&FreeSans9pt7b,!ok?C_BAD:rhUsed?C_ACCENT:C_FAINT,C_CARD,0);
  }
  const bool on[]={c.out.heat,c.out.hum,c.out.mist,c.out.exhaust};const Mode modes[]={c.cfg.heater,c.cfg.humidifier,c.cfg.mist,c.cfg.exhaust};
  auto mmss=[&](uint32_t sec){snprintf(buf+16,24,"%lu:%02lu",(unsigned long)sec/60,(unsigned long)sec%60);return buf+16;};
  for(int i=0;i<4;++i){int y=DEV_Y+i*DEV_ROWH;const char* why=v.blocked_by[i];char text[24]="";
    if(ui.devOn[i]!=(int)on[i]){ui.devOn[i]=on[i];tft.fillCircle(21,y+DEV_ROWH/2,4,on[i]?C_ON:C_OFF);}
    if(on[i]&&i==2)snprintf(text,sizeof(text),"ON %lus",(unsigned long)v.mist_remaining_sec);
    else if(on[i])snprintf(text,sizeof(text),"ON");
    else if(modes[i]==Mode::OFF)snprintf(text,sizeof(text),"OFF");
    else if(why&&!strcmp(why,"startup lockout"))snprintf(text,sizeof(text),"START %s",mmss(v.heat_lock_remaining_sec));
    else if(i==0){
      if(!why)snprintf(text,sizeof(text),c.heatPending?"WAIT":"AT TEMP");
      else if(!strcmp(why,"run-limit rest"))snprintf(text,sizeof(text),"REST %s",mmss(v.heat_rest_remaining_sec));
      else if(!strcmp(why,"post-mist settle"))snprintf(text,sizeof(text),"MIST %s",mmss(v.heat_lock_remaining_sec));
      else if(!strcmp(why,"top at ceiling"))snprintf(text,sizeof(text),"TOP LIMIT");
      else if(!strncmp(why,"top sensor",10))snprintf(text,sizeof(text),"NO TOP");
      else snprintf(text,sizeof(text),"WAIT");
    }
    else if(i==1&&why&&!strcmp(why,"high humidity"))snprintf(text,sizeof(text),"HIGH RH");
    else if(i==1&&why&&!strcmp(why,"humidifier pause"))snprintf(text,sizeof(text),"PAUSE %s",mmss(v.hum_pause_remaining_sec));
    else if(i==2&&c.mistPending)snprintf(text,sizeof(text),"PENDING");
    else if(i==2&&c.cfg.mist_period_min){auto next=remainingSec(s.now,c.mistDueAt,c.cfg.mist_period_min*60000);snprintf(text,sizeof(text),"%lu:%02lu",(unsigned long)next/60,(unsigned long)next%60);}
    else snprintf(text,sizeof(text),"off");
    if(diff(ui.devState[i],text))drawTextCell(131,y+1,97,23,text,&FreeSans9pt7b,on[i]?C_ON:C_DIM,C_CARD,2);
  }
}
