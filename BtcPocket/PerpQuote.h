#pragma once
#include <ArduinoJson.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// Gate API v4, linear BTC_USDT perpetual, settled in USDT.
// Only trades may populate the home price and trigger alerts.
namespace btcperp {
constexpr char kPriceUrl[]="https://api.gateio.ws/api/v4/futures/usdt/trades?contract=BTC_USDT&limit=1";
constexpr char kCandleUrl[]="https://api.gateio.ws/api/v4/futures/usdt/candlesticks?contract=BTC_USDT&interval=%s&limit=25";
constexpr char kTickerUrl[]="https://api.gateio.ws/api/v4/futures/usdt/tickers?contract=BTC_USDT";
constexpr char kContractUrl[]="https://api.gateio.ws/api/v4/futures/usdt/contracts/BTC_USDT";
constexpr int64_t kMaxAgeMs=30000, kClockSkewMs=5000, kClockReady=1704067200000LL;
enum class Status { Fresh, BadQuote, Stale };
struct Quote {
  double price=0;
  int64_t tradedMs=0;
  uint64_t id=0;
};
inline bool decimal(JsonVariantConst value,double& out,bool signedValue=false){
  JsonString s=value.as<JsonString>();
  if(!s||!s.size()||s.size()>23||s.size()!=strlen(s.c_str()))return false;
  const char* p=s.c_str();
  size_t start=signedValue&&(*p=='-'||*p=='+')?1:0;
  if(start==s.size())return false;
  bool dot=false;
  for(size_t i=start;i<s.size();++i){
    if(p[i]=='.'&&i>start&&i+1<s.size()&&!dot)dot=true;
    else if(p[i]<'0'||p[i]>'9')return false;
  }
  char* end=nullptr;
  double n=strtod(p,&end);
  if(!end||*end||!isfinite(n)||(!signedValue&&(n<=0||n>=10000000.0)))return false;
  out=n;
  return true;
}
inline bool contract(JsonVariantConst value){
  JsonString name=value.as<JsonString>();
  return name&&name.size()==8&&!memcmp(name.c_str(),"BTC_USDT",8);
}
// Keep the last valid observation intact on stale, malformed or reordered data.
inline Status decode(const char* body,size_t length,int64_t now,Quote& last){
  if(!body||!length||length>1024||now<kClockReady)return Status::BadQuote;
  JsonDocument doc;
  if(deserializeJson(doc,body,length,DeserializationOption::NestingLimit(3))||
     !doc.is<JsonArray>()||doc.size()!=1)return Status::BadQuote;
  auto t=doc[0].as<JsonObjectConst>();
  if(!contract(t["contract"])||t["is_internal"].as<bool>()||!t["id"].is<uint64_t>()||
     !t["create_time"].is<double>())return Status::BadQuote;
  uint64_t id=t["id"].as<uint64_t>();
  // create_time is Unix seconds including fractions, even on replies where
  // Gate's similarly named create_time_ms field is also expressed in seconds.
  double seconds=t["create_time"].as<double>(),p=0;
  if(!id||!isfinite(seconds)||seconds<1704067200.0||seconds>4102444800.0||
     !decimal(t["price"],p))return Status::BadQuote;
  int64_t stamp=llround(seconds*1000.0);
  if(stamp-now>kClockSkewMs)return Status::BadQuote;
  if(now-stamp>kMaxAgeMs||stamp<last.tradedMs||id<last.id)return Status::Stale;
  if(id==last.id&&(last.price!=p||stamp!=last.tradedMs))return Status::BadQuote;
  last={p,stamp,id};
  return Status::Fresh;
}
}

