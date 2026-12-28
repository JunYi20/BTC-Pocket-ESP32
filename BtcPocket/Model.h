#pragma once
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "PinUI.h"
#include "Orientation.h"
#include "Settings.h"
#include "Weather.h"
#include "VoiceProtocol.h"
namespace pocket {
constexpr int N=25;
constexpr const char* periods[]={"5m","15m","1h","4h"};
constexpr int64_t periodMs[]={300000,900000,3600000,14400000};
enum class State { Setup, Joining, Sync, Loading, Live, Disconnected, Error, Invalid, Old, Limited };
struct Candle { float o,h,l,c; };
struct Market {
  uint64_t tradeId=0;
  double price=0, mark=0, index=0, funding=0, pct=0, high=0, low=0;
  int64_t priceMs=0, markMs=0, dayMs=0, nextFunding=0, barStart=0, chartMs=0;
  int chartPeriod=-1;
  Candle bars[N]={};
  State state=State::Joining;
  bool plotError=false;
  int routes[4]={};
};
struct Options {
  int interval=1, timeout=30, faceSeconds=5;
  int light=settings::defaultLight;
  int face=0;
  uint32_t upper=0,lower=0;
};
struct View {
  Geometry display{};
  voice::Status chat{};
  uint8_t waveFrame=0;
  int8_t keyFlash=-1;
  uint32_t keyUntil=0;
  pin::Ui lock{};
  settings::Draft draft{};
  Market m{};
  Options opt{};
  int powerNotice=0;
  int menuScroll=0;
  bool cover=false,details=false;
  weather::Forecast forecast{};
  int weatherStatus=0;
  bool usable() const {return lock.open()||(page==7&&lock.stage==pin::Stage::Voice);}
  bool watch() const {
    return cover&&!alarm&&lock.stage==pin::Stage::Locked&&!lock.retry;
  }
  int weatherTop() const {
    return opt.face==0?(display.wide()?150:181):
           opt.face==1?(display.wide()?236:299):(display.wide()?248:319);
  }
  int battery=-1,page=0,alarm=0,issue=0;
  uint8_t bootLeft=0;
  bool wifi=false,charging=false,asleep=false,ap=false,canReturn=false;
  char apName[24]={},apKey[16]={};
  char network[33]={};
  int rssi=0;
  int64_t now=0;
};
inline bool recent(int64_t ts,int64_t now,int64_t maxAge) {
  return ts>0 && ts-now<=5000 && now-ts<=maxAge;
}
inline bool live(const View &v) {
  return v.wifi && v.m.state==State::Live && recent(v.m.priceMs,v.now,30000);
}
inline bool networkIssue(const View& v){
  return v.wifi && (v.m.state==State::Error||v.m.state==State::Old||
        v.m.state==State::Invalid||v.m.state==State::Limited);
}
inline bool canRetry(const View& v){
  return networkIssue(v)&&v.m.state!=State::Limited&&v.issue!=401&&v.issue!=403&&v.issue!=451;
}
inline int crossed(double p,const Options& o) {
  return o.upper && p>=o.upper ? 1 : o.lower && p<=o.lower ? -1 : 0;
}
inline void priceText(char* buf,size_t cap,double p,bool cents=true) {
  if(!isfinite(p)||p<=0||p>=10000000) {snprintf(buf,cap,"--");return;}
  long long n=llround(p*(cents?100.0:1.0));
  int big=int(n/(cents?100:1));
  if(big>=1000 && big<1000000)snprintf(buf,cap,"%d,%03d",big/1000,big%1000);
  else snprintf(buf,cap,"%d",big);
  if(cents && strlen(buf)+4<=cap)snprintf(buf+strlen(buf),cap-strlen(buf),".%02d",int(n%100));
}
inline void localTime(char* buf,size_t cap,int64_t ms,bool secs=true) {
  if(ms<=0){snprintf(buf,cap,"--:--");return;}
  int t=(int)((ms/1000+28800)%86400);
  if(secs)snprintf(buf,cap,"%02d:%02d:%02d",t/3600,t/60%60,t%60);
  else snprintf(buf,cap,"%02d:%02d",t/3600,t/60%60);
}
}
