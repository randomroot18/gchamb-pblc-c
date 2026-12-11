#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
// Decode a bounded URL-encoded form without heap allocation. Reject ambiguity.
namespace portal {
struct Credentials {char ssid[33]="",password[64]="";};
inline int hex(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;}
inline bool decode(const char* in,size_t len,char* out,size_t cap){
 size_t n=0;for(size_t i=0;i<len;++i){unsigned char c=in[i];if(c=='+')c=' ';else if(c=='%'){if(i+2>=len)return false;int a=hex(in[++i]),b=hex(in[++i]);if(a<0||b<0)return false;c=(a<<4)|b;}if(c<32||c==127||n+1>=cap)return false;out[n++]=c;}out[n]=0;return true;
}
inline bool parse(const char* body,size_t length,Credentials& c){
 if(!body||length>1024)return false;bool ssid=false,password=false;
 for(size_t pos=0;pos<length;){size_t end=pos;while(end<length&&body[end]!='&')++end;size_t eq=pos;while(eq<end&&body[eq]!='=')++eq;if(eq==end)return false;
  char key[16]="";if(!decode(body+pos,eq-pos,key,sizeof(key)))return false;
  if(!strcmp(key,"ssid")){if(ssid||!decode(body+eq+1,end-eq-1,c.ssid,sizeof(c.ssid)))return false;ssid=true;}
  else if(!strcmp(key,"password")){if(password||!decode(body+eq+1,end-eq-1,c.password,sizeof(c.password)))return false;password=true;}
  else return false;pos=end+1;
 }
 size_t n=strlen(c.password);return ssid&&password&&c.ssid[0]&&(n==0||(n>=8&&n<=63));
}
}
