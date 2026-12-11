#include "../Shunya/config_migration.h"
#include <cassert>
#include <iostream>
#include <vector>
#include <string>
#include <limits>
using namespace chamber;
static std::vector<std::string> errors;
static void logInvalid(const char* key){errors.emplace_back(key);}
int main(){
 Config original;original.temperature_target=31.5;original.top_t_offset=1.25;original.mist_duration_sec=47;Config loaded;
 assert(decodeClimateBlob(2,&original,sizeof(original),checksum(&original,sizeof(original)),loaded));assert(!sanitizeClimate(loaded));assert(!memcmp(&original,&loaded,sizeof(loaded)));
 assert(!decodeClimateBlob(2,&original,sizeof(original)-1,checksum(&original,sizeof(original)-1),loaded));assert(!decodeClimateBlob(2,&original,sizeof(original),42,loaded));assert(!decodeClimateBlob(99,&original,sizeof(original),checksum(&original,sizeof(original)),loaded));
 ConfigV1 old;old.temperature_target=32;assert(decodeClimateBlob(1,&old,sizeof(old),checksum(&old,sizeof(old)),loaded));assert(loaded.temperature_target==32&&loaded.top_t_offset==0);
#define BAD(n,d,lo,hi) {Config c=original;c.n=static_cast<decltype(c.n)>(hi+1);errors.clear();assert(sanitizeClimate(c,logInvalid));assert(c.n==static_cast<decltype(c.n)>(d));assert(errors.size()==1&&errors[0]==#n);assert(validConfig(c));}
 CLIMATE_FLOAT_V1(BAD) CLIMATE_UINT_V1(BAD) CLIMATE_RH_V1(BAD) CLIMATE_PURGE_V1(BAD) CLIMATE_MODES(BAD) CLIMATE_OFFSETS(BAD) CLIMATE_REDUCER(BAD)
#undef BAD
 loaded=original;loaded.humidity_target=NAN;loaded.bottom_t_offset=INFINITY;loaded.preheat_rh=95;loaded.high_rh=93;assert(sanitizeClimate(loaded,logInvalid));assert(loaded.humidity_target==85&&loaded.bottom_t_offset==0&&loaded.preheat_rh==90);assert(loaded.temperature_target==31.5&&loaded.mist_duration_sec==47);
 SystemConfig s;strcpy(s.ssid,"Saved network");strcpy(s.password,"preserve me");s.otaMin=15;s.remoteSec=31;assert(!sanitizeSystem(s));
 s.otaMin=0;s.remoteSec=99999;memset(s.name,'X',sizeof(s.name));memset(s.otaUrl,'X',sizeof(s.otaUrl));unsigned char invalid=7;memcpy(&s.remoteEnabled,&invalid,1);assert(sanitizeSystem(s,logInvalid));assert(!strcmp(s.ssid,"Saved network")&&!strcmp(s.password,"preserve me"));assert(s.otaMin==10&&s.remoteSec==60&&!s.remoteEnabled&&!strcmp(s.name,DEFAULT_DEVICE_NAME));
 s.otaUrl[0]=s.ssid[0]=s.password[0]=0;assert(!sanitizeSystem(s));s.remoteEnabled=true;assert(sanitizeSystem(s)&&!s.remoteEnabled);
 assert(sizeof(Config)==88&&sizeof(ConfigV1)==68&&sizeof(SystemConfig)==960);
 std::cout<<"PASS: unchanged blob ABI, legacy decode, integrity rejection, per-field defaults, invalid floats/enums/bools/text, empty features\n";
}
