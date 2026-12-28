#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
namespace pocket { namespace voice {
enum class Phase:uint8_t {
  Idle, Connecting, Bind, Checking, Ready, Talking, Waiting, Playing,
  Wifi, Failed, Service, Audio, Memory, Protocol, Timeout, Ended, NoVoice
};
struct Status {Phase phase=Phase::Idle;char code[13]={};};
constexpr int frame=960,hz=16000;
inline bool digitsOnly(const char* s){
  if(!s)return false;
  int i=0;
  while(s[i]){if(s[i]<'0'||s[i]>'9'||i>=12)return false;++i;}
  return i>=4;
}
inline bool headerValue(const char* s,int len){
  if(!s)return false;
  for(int i=0;s[i];++i)if(i>=len||s[i]<' '||s[i]>126)return false;
  return true;
}
struct Target {
  char host[150]={},path[512]={};int port=443;
  bool parse(const char* url){
    if(!url||strncmp(url,"wss://",6)||!headerValue(url,648)||strchr(url,' ')||strchr(url,'#'))return false;
    auto p=url+6;auto end=strchr(p,'/');
    if(!end||p==end||size_t(end-p)>=sizeof(host)||strlen(end)>=sizeof(path))return false;
    auto mark=p;
    while(mark<end&&*mark!=':'){
      char c=*mark++;
      if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='-'))return false;
    }
    if(mark==p||*p=='.'||mark[-1]=='.')return false;
    memcpy(host,p,mark-p);host[mark-p]=0;
    port=443;
    if(mark<end){
      port=0;
      while(++mark<end){
        if(*mark<'0'||*mark>'9')return false;
        port=10*port+*mark-'0';if(port>65535)return false;
      }
      if(!port)return false;
    }
    strcpy(path,end);return true;
  }
};
inline void put16(uint8_t* b,uint16_t x){b[0]=x>>8;b[1]=uint8_t(x);}
inline int get16(const uint8_t* b){return int(b[0])*256+b[1];}
inline int prefix(int version){return version==1?0:version==2?16:version==3?4:-1;}
inline bool wrap(uint8_t* b,int n,int v){
  if(n<1||n>1275||prefix(v)<0)return false;
  if(v==1)return true;
  memset(b,0,prefix(v));
  if(v==2)put16(b,2);
  put16(b+prefix(v)-2,n);return true;
}
inline bool strip(const uint8_t*& b,int& n,int v){
  int h=prefix(v);if(h<0||n<=h||n-h>1275)return false;
  if(v==2&&(get16(b)!=2||get16(b+2)!=0||get16(b+12)!=0))return false;
  if(v==3&&b[0]!=0)return false;
  if(h&&get16(b+h-2)!=n-h)return false;
  b+=h;n-=h;return true;
}
} }
