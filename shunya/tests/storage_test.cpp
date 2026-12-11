#include "../Shunya/settings_storage.h"
#include <vector>
#include <map>
#include <string>
#include <cassert>
#include <iostream>
struct Prefs {
 std::vector<unsigned char> bytes;std::map<std::string,uint32_t> ints;int failAt=-1,writes=0;bool shortRead=false;
 bool isKey(const char* k){return std::string(k)=="cfg"?!bytes.empty():ints.count(k);}
 uint32_t getUInt(const char* k,uint32_t d){return ints.count(k)?ints[k]:d;}
 size_t getBytesLength(const char*){return bytes.size();}
 size_t getBytes(const char*,void* to,size_t n){if(shortRead)return 0;memcpy(to,bytes.data(),n);return n;}
 size_t putBytes(const char*,const void* p,size_t n){if(writes++==failAt)return 0;bytes.assign((const unsigned char*)p,(const unsigned char*)p+n);return n;}
 size_t putUInt(const char* k,uint32_t v){if(writes++==failAt)return 0;ints[k]=v;return sizeof(v);}
};
int main(){
 Prefs p;Config c;bool repair=false;assert(storage::climate(p,c,repair)==storage::Result::MISSING&&c.temperature_target==27);
 c.temperature_target=31;c.humidity_target=86;c.top_t_offset=-1.5;c.mist=chamber::Mode::OFF;
 assert(storage::write(p,SCHEMA,&c,sizeof(c)));Config loaded;assert(storage::climate(p,loaded,repair)==storage::Result::VALID&&!repair);assert(loaded.temperature_target==31&&loaded.humidity_target==86&&loaded.top_t_offset==-1.5&&loaded.mist==chamber::Mode::OFF);
 c.temperature_band=NAN;assert(storage::write(p,SCHEMA,&c,sizeof(c)));assert(storage::climate(p,loaded,repair)==storage::Result::VALID&&repair);assert(loaded.temperature_target==31&&loaded.humidity_target==86&&loaded.top_t_offset==-1.5&&loaded.mist==chamber::Mode::OFF&&loaded.temperature_band==3);
 p.bytes[0]^=1;assert(storage::climate(p,loaded,repair)==storage::Result::INVALID);p.bytes[0]^=1;p.shortRead=true;assert(storage::climate(p,loaded,repair)==storage::Result::INVALID);
 for(int i=0;i<3;++i){Prefs failed;failed.failAt=i;assert(!storage::write(failed,SCHEMA,&c,sizeof(c)));assert(failed.writes==i+1);}
 SystemConfig sys;strcpy(sys.ssid,"real settings fixture");strcpy(sys.password,"unchanged-pass");strcpy(sys.name,"Custom chamber");strcpy(sys.otaUrl,"https://example.com/custom.json");strcpy(sys.remoteUrl,"https://example.com/service");strcpy(sys.token,"token fixture");sys.remoteEnabled=true;sys.otaMin=37;sys.remoteSec=123;
 Prefs sp;assert(storage::write(sp,SYSTEM_SCHEMA,&sys,sizeof(sys)));SystemConfig got;repair=false;assert(storage::system(sp,got,repair)==storage::Result::VALID&&!repair);assert(!strcmp(sys.name,got.name)&&!strcmp(sys.ssid,got.ssid)&&!strcmp(sys.password,got.password)&&!strcmp(sys.otaUrl,got.otaUrl)&&!strcmp(sys.remoteUrl,got.remoteUrl)&&!strcmp(sys.token,got.token)&&got.remoteEnabled&&got.otaMin==37&&got.remoteSec==123);
 sp.ints["schema"]=99;assert(storage::system(sp,got,repair)==storage::Result::INVALID);
 std::cout<<"PASS: missing NVS, blob round-trip, real-settings fixture, corruption/short reads, and failure at every persistence step\n";
}
