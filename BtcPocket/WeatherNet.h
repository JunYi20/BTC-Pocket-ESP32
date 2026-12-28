#pragma once
#include "Weather.h"
#include <ArduinoJson.h>
namespace pocket { namespace weather {
using ArduinoJson::JsonVariantConst;
inline bool number(JsonVariantConst v,float low,float high){
  if(!v.is<float>())return false;
  float x=v.as<float>();return isfinite(x)&&x>=low&&x<=high;
}
inline bool flag(JsonVariantConst v,int upper){
  return v.is<int>()&&v.as<int>()>=0&&v.as<int>()<=upper;
}
inline bool decode(const char* json,size_t size,int64_t now,Forecast& out){
  if(!json||!size||size>10240||now<epoch)return false;
  ArduinoJson::JsonDocument doc;
  if(ArduinoJson::deserializeJson(doc,json,size))return false;
  JsonVariantConst c=doc["current"],d=doc["daily"],h=doc["hourly"];
  if((doc["utc_offset_seconds"]|-1)!=28800||!c["time"].is<int64_t>())return false;
  Forecast f;
  f.measured=c["time"].as<int64_t>();f.first=now-now%3600;
  if(!f.fresh(now*1000)||!number(c["temperature_2m"],-95,65)||!flag(c["weather_code"],99)||
     !flag(c["relative_humidity_2m"],100)||!flag(c["is_day"],1)||
     !number(c["wind_speed_10m"],0,150))return false;
  f.temp=int8_t(lroundf(c["temperature_2m"].as<float>()));
  f.code=c["weather_code"].as<int>();f.day=c["is_day"].as<int>();
  f.humidity=c["relative_humidity_2m"].as<int>();
  f.wind=force(c["wind_speed_10m"].as<float>());
  for(int i=0;i<2;i++){
    const auto hi=d["temperature_2m_max"][i],lo=d["temperature_2m_min"][i];
    if(d["time"][i].as<int64_t>()!=(localDay(now)+i)*86400-28800||
       !number(hi,-95,65)||!number(lo,-95,65)||hi.as<float>()<lo.as<float>())return false;
    f.high[i]=int8_t(lroundf(hi.as<float>()));f.low[i]=int8_t(lroundf(lo.as<float>()));
  }
  const int offset=int((now+28800)%86400/3600);
  for(int i=0;i<7;i++){
    const int j=offset+i;
    if(h["time"][j].as<int64_t>()!=f.first+3600*i||
       !number(h["temperature_2m"][j],-95,65)||!flag(h["weather_code"][j],99)||
       !flag(h["precipitation_probability"][j],100)||!flag(h["is_day"][j],1))return false;
    f.hours[i]={int8_t(lroundf(h["temperature_2m"][j].as<float>())),
      h["weather_code"][j].as<uint8_t>(),h["precipitation_probability"][j].as<uint8_t>(),
      h["is_day"][j].as<uint8_t>()};
  }
  out=f;return true;
}
#ifdef ARDUINO
// The weather request has a dedicated TLS session, buffer and mailbox.
// It never waits on, or mutates, the Gate connection or alert logic.
static constexpr const char* url="https://api.open-meteo.com/v1/forecast?latitude=31.23&longitude=121.47&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,is_day&hourly=temperature_2m,weather_code,precipitation_probability,is_day&daily=temperature_2m_max,temperature_2m_min&timezone=Asia%2FShanghai&timeformat=unixtime&forecast_days=2&wind_speed_unit=ms";
struct Result {Forecast data{};int status=0;};
static QueueHandle_t mailbox=nullptr;
static TaskHandle_t job=nullptr;
inline void fetch(void*){
  Service http;
  http.endpoint="weather";
  for(;;){
    ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    Result r;r.status=http.get(url);http.close();
    if(r.status==200&&!decode(http.body,http.len,nowMs()/1000,r.data))r.status=-11;
    xQueueOverwrite(mailbox,&r);
  }
}
inline bool poll(View& v,uint32_t ms){
  static uint32_t next=0;
  static bool busy=false,scheduled=false;
  bool changed=false;
  Result r;
  if(busy&&xQueueReceive(mailbox,&r,0)==pdTRUE){
    busy=false;v.weatherStatus=r.status;
    if(r.status==200)v.forecast=r.data;
    next=ms+((r.status==200||r.status==429)?900000u:120000u);scheduled=true;
    if(Serial)Serial.printf("BTC:WEATHER code=%d valid=%d\n",r.status,int(v.forecast.fresh(v.now)));
    changed=true;
  }
  if(!busy&&v.page!=2&&v.wifi&&v.now>=btcperp::kClockReady&&(!scheduled||due(ms,next))){
    if(!mailbox)mailbox=xQueueCreate(1,sizeof(Result));
    if(mailbox&&!job)xTaskCreatePinnedToCore(fetch,"meteo",12288,nullptr,1,&job,0);
    if(!job){v.weatherStatus=-1;next=ms+120000u;scheduled=true;return true;}
    busy=true;v.weatherStatus=0;xTaskNotifyGive(job);changed=true;
  }
  return changed;
}
#endif
} }
