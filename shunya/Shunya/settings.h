#pragma once
#include "control.h"
#include <cstddef>
using chamber::Config;
struct SystemConfig {
  char name[49]=DEFAULT_DEVICE_NAME,ssid[33]="",password[65]="",otaUrl[384]=DEFAULT_OTA_MANIFEST_URL;
  char remoteUrl[256]="",token[160]="";
#define U(n,d,lo,hi) uint32_t n=d;
  SYSTEM_UINT(U)
#undef U
  bool remoteEnabled=false;
};
static_assert(sizeof(SystemConfig)==960,"System blob ABI changed");
static_assert(offsetof(SystemConfig,ssid)==49&&offsetof(SystemConfig,password)==82&&offsetof(SystemConfig,otaUrl)==147&&offsetof(SystemConfig,remoteUrl)==531&&offsetof(SystemConfig,token)==787&&offsetof(SystemConfig,otaMin)==948&&offsetof(SystemConfig,remoteSec)==952&&offsetof(SystemConfig,remoteEnabled)==956,"System offsets changed");
struct Settings {Config climate;SystemConfig system;};
using InvalidSetting=void(*)(const char*);
inline bool sanitizeClimate(Config& c,InvalidSetting log=nullptr){
 bool changed=false;
#define CHECK(n,d,lo,hi) if(!std::isfinite(static_cast<double>(c.n))||static_cast<double>(c.n)<lo||static_cast<double>(c.n)>hi){c.n=static_cast<decltype(c.n)>(d);changed=true;if(log)log(#n);}
 CLIMATE_FLOAT_V1(CHECK) CLIMATE_UINT_V1(CHECK) CLIMATE_RH_V1(CHECK) CLIMATE_PURGE_V1(CHECK) CLIMATE_MODES(CHECK) CLIMATE_OFFSETS(CHECK) CLIMATE_REDUCER(CHECK)
#undef CHECK
 if(c.preheat_rh>=c.high_rh){c.preheat_rh=Config().preheat_rh;changed=true;if(log)log("preheat_rh");}
 return changed;
}
template<size_t N> inline bool validStoredText(const char (&v)[N],size_t minimum=0){
 const void* end=memchr(v,0,N);if(!end)return false;
 size_t len=static_cast<const char*>(end)-v;if(len<minimum)return false;
 for(size_t i=0;i<len;++i)if(static_cast<unsigned char>(v[i])<32||v[i]==127)return false;
 return true;
}
inline bool httpsSetting(const char* s){return !s[0]||(!strncmp(s,"https://",8)&&strlen(s)>8&&!strchr(s,'@')&&!strchr(s,' '));}
inline bool sanitizeSystem(SystemConfig& s,InvalidSetting log=nullptr){
 const SystemConfig def;bool changed=false;
#define FIX(n,test) if(!(test)){memcpy(&s.n,&def.n,sizeof(s.n));changed=true;if(log)log(#n);}
 FIX(name,validStoredText(s.name,1))
 FIX(ssid,validStoredText(s.ssid))
 FIX(password,validStoredText(s.password)&&(strlen(s.password)==0||(strlen(s.password)>=8&&strlen(s.password)<=63)))
 FIX(otaUrl,validStoredText(s.otaUrl)&&httpsSetting(s.otaUrl))
 FIX(remoteUrl,validStoredText(s.remoteUrl)&&httpsSetting(s.remoteUrl))
 FIX(token,validStoredText(s.token))
#define U(n,d,lo,hi) FIX(n,s.n>=lo&&s.n<=hi)
 SYSTEM_UINT(U)
#undef U
 unsigned char enabled=0;memcpy(&enabled,&s.remoteEnabled,1);
 FIX(remoteEnabled,enabled<=1)
 if(s.remoteEnabled&&(!s.remoteUrl[0]||!s.token[0])){s.remoteEnabled=false;changed=true;if(log)log("remoteEnabled");}
#undef FIX
 return changed;
}
