#pragma once
#include <stdint.h>
#include <math.h>
#include <time.h>
namespace pocket { namespace weather {
constexpr int64_t epoch=1704067200LL;
inline int64_t localDay(int64_t t){return (t+28800)/86400;}
struct Clock {
  int month=0,day=0,week=0,h=0,m=0,s=0;
  bool valid=false;
  explicit Clock(int64_t ms){
    if(ms<epoch*1000LL)return;
    time_t stamp=time_t(ms/1000+28800);
    struct tm t{};
#ifdef _WIN32
    if(gmtime_s(&t,&stamp)!=0)return;
#else
    if(!gmtime_r(&stamp,&t))return;
#endif
    month=t.tm_mon+1;day=t.tm_mday;week=t.tm_wday;
    h=t.tm_hour;m=t.tm_min;s=t.tm_sec;valid=true;
  }
};
struct Hour {int8_t temp=0;uint8_t code=0,rain=0,day=0;};
struct Forecast {
  int64_t measured=0,first=0;
  int8_t temp=0,high[2]={},low[2]={};
  uint8_t code=0,day=0,humidity=0,wind=0;
  Hour hours[7]={};
  int offset(int64_t ms) const {return int((ms/1000-first)/3600);}
  bool fresh(int64_t ms) const {
    return measured>=epoch&&ms/1000>=measured-300&&ms/1000>=first&&
           ms/1000-measured<3600&&offset(ms)<=2;
  }
};
inline unsigned force(float speed){
  const float threshold[]={0.3f,1.6f,3.4f,5.5f,8.0f,10.8f,13.9f,17.2f,20.8f,24.5f,28.5f,32.7f};
  unsigned n=0;
  while(n<12&&speed>=threshold[n])++n;
  return n;
}
inline int kind(int code){
  if(code==0)return 0;
  if(code==1||code==2)return 1;
  if(code==3)return 2;
  if(code==45||code==48)return 3;
  if((code>=71&&code<=77)||code==85||code==86)return 5;
  if(code==95||code==96||code==99)return 6;
  if((code>=51&&code<=67)||(code>=80&&code<=82))return 4;
  return 7;
}
} }
