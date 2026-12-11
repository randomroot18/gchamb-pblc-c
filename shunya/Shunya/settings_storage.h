#pragma once
#include "config_migration.h"
namespace storage {
enum class Result {MISSING,INVALID,VALID};
template<class Prefs> Result climate(Prefs& p,Config& value,bool& repair,InvalidSetting log=nullptr){
 if(!p.isKey("schema")||!p.isKey("cfg")||!p.isKey("crc"))return Result::MISSING;
 uint32_t schema=p.getUInt("schema",0);size_t size=p.getBytesLength("cfg");uint8_t bytes[sizeof(Config)]={};Config next;
 if(!size||size>sizeof(bytes)||p.getBytes("cfg",bytes,size)!=size||!chamber::decodeClimateBlob(schema,bytes,size,p.getUInt("crc",0),next))return Result::INVALID;
 repair=sanitizeClimate(next,log)||schema!=SCHEMA;value=next;return Result::VALID;
}
template<class Prefs> Result system(Prefs& p,SystemConfig& value,bool& repair,InvalidSetting log=nullptr){
 if(!p.isKey("schema")||!p.isKey("cfg")||!p.isKey("crc"))return Result::MISSING;
 SystemConfig next;
 if(p.getUInt("schema",0)!=SYSTEM_SCHEMA||p.getBytesLength("cfg")!=sizeof(next)||p.getBytes("cfg",&next,sizeof(next))!=sizeof(next)||p.getUInt("crc",0)!=chamber::checksum(&next,sizeof(next)))return Result::INVALID;
 repair=sanitizeSystem(next,log);value=next;return Result::VALID;
}
template<class Prefs> bool write(Prefs& p,uint32_t schema,const void* data,size_t size){
 if(p.putBytes("cfg",data,size)!=size)return false;
 if(p.putUInt("crc",chamber::checksum(data,size))!=sizeof(uint32_t))return false;
 return p.putUInt("schema",schema)==sizeof(uint32_t);
}
}
