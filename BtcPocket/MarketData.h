#pragma once
#include "Model.h"
#include "PerpQuote.h"
namespace pocket {
inline bool trade(Market& m,const char* data,size_t len,int64_t now){
  btcperp::Quote q{m.price,m.priceMs,m.tradeId};
  auto code=btcperp::decode(data,len,now,q);
  if(code!=btcperp::Status::Fresh){
    m.state=code==btcperp::Status::Stale?State::Old:State::Invalid;
    return false;
  }
  bool changed=m.tradeId!=q.id;
  m.price=q.price;m.priceMs=q.tradedMs;m.tradeId=q.id;m.state=State::Live;
  if(changed&&m.chartPeriod>=0&&m.chartPeriod<4&&m.priceMs>=m.barStart&&
     m.priceMs<m.barStart+periodMs[m.chartPeriod]){
    Candle& bar=m.bars[N-1];
    bar.c=float(m.price);
    if(bar.c>bar.h)bar.h=bar.c;
    if(bar.c<bar.l)bar.l=bar.c;
  }
  return true;
}
inline bool ticker(Market& m,const char* data,size_t len,int64_t now){
  JsonDocument d;
  if(deserializeJson(d,data,len,DeserializationOption::NestingLimit(3))||
     !d.is<JsonArray>()||d.size()!=1)return false;
  auto t=d[0].as<JsonObjectConst>();
  if(!btcperp::contract(t["contract"])||!t["cur_time"].is<int64_t>())return false;
  int64_t stamp=t["cur_time"].as<int64_t>();
  double pct,high,low,mark,index,rate;
  if(!recent(stamp,now,90000)||stamp<m.markMs||stamp<m.dayMs||
     !btcperp::decimal(t["change_percentage"],pct,true)||pct< -100||pct>10000||
     !btcperp::decimal(t["high_24h"],high)||!btcperp::decimal(t["low_24h"],low)||high<low||
     !btcperp::decimal(t["mark_price"],mark)||!btcperp::decimal(t["index_price"],index)||
     !btcperp::decimal(t["funding_rate"],rate,true)||fabs(rate)>1.0)return false;
  m.markMs=m.dayMs=stamp;m.mark=mark;m.index=index;m.funding=rate;
  m.pct=pct;m.high=high;m.low=low;
  return true;
}
inline bool schedule(Market& m,const char* data,size_t len,int64_t now){
  JsonDocument d;
  if(deserializeJson(d,data,len,DeserializationOption::NestingLimit(3))||
     !btcperp::contract(d["name"])||d["type"]!="direct"||d["status"]!="trading"||
     d["in_delisting"]!=false||!d["funding_interval"].is<int>()||!d["funding_next_apply"].is<int64_t>())return false;
  int interval=d["funding_interval"].as<int>();
  int64_t next=d["funding_next_apply"].as<int64_t>();
  if(now<btcperp::kClockReady||interval<=0||interval>86400||
     next<=now/1000||next>now/1000+interval+5)return false;
  m.nextFunding=next*1000;
  return true;
}
inline bool candles(Market& m,const char* data,size_t len,int interval,int64_t now){
  if(interval<0||interval>3||now<btcperp::kClockReady)return false;
  JsonDocument d;
  if(deserializeJson(d,data,len,DeserializationOption::NestingLimit(3))||
     !d.is<JsonArray>()||d.size()!=N)return false;
  Candle next[N];
  int64_t stamp=0,step=periodMs[interval];
  for(int i=0;i<N;i++){
    auto row=d[i].as<JsonObjectConst>();
    if(!row["t"].is<int64_t>())return false;
    int64_t sec=row["t"].as<int64_t>();
    if(sec<1704067200LL||sec>4102444800LL)return false;
    int64_t ts=sec*1000;
    if(ts%step!=0||(i&&ts!=stamp+step))return false;
    stamp=ts;
    double o,h,l,c;
    if(!btcperp::decimal(row["o"],o)||!btcperp::decimal(row["h"],h)||
       !btcperp::decimal(row["l"],l)||!btcperp::decimal(row["c"],c)||
       h<o||h<c||l>o||l>c)return false;
    next[i]={(float)o,(float)h,(float)l,(float)c};
  }
  if(!recent(stamp,now,step+45000)||(m.chartPeriod==interval&&stamp<m.barStart))return false;
  memcpy(m.bars,next,sizeof(next));
  m.chartPeriod=interval;m.barStart=stamp;m.chartMs=now;
  return true;
}
}

