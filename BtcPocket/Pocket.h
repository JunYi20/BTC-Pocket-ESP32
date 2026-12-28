#pragma once
#include "Board.h"
#include "Setup.h"
#include "PinStorage.h"
#include "Speaker.h"
#include "WeatherNet.h"
#include "VoiceNet.h"
#include "VoiceIO.h"

namespace pocket {
static View screen;
static pin::Controller keypad;
static pin::Storage ownerPin,voicePin("voice_lock_v1");
static pin::DualStore<pin::Storage> pinStorage{ownerPin,voicePin,screen.lock};
static uint32_t activeAt=0, nextPaint=0, portalSince=0, joinSince=0;
static uint32_t nextReconnect=0, lastBat=0, lastSerial=0;
static bool dirty=true,workerOK=false,hadWifi=false;
static int lastZone=0;
static Request wanted;

inline void info() {
  Serial.printf("BTCPOCKET/1.6.4 panel=%s touch=0x%02x screen=%d psram=%u cfg=%d ap=%d wifi=%d time=%d http=%d state=%d interval=%s bars=%d battery=%d idle=%d venue=Gate setupHold=8 page=%d locked=%d pinSet=%d refresh=3 lockFault=%d wakeLimit=%d\n",
        board::v2?"CO5300":"SH8601",unsigned(board::touch),int(board::ok),
        unsigned(ESP.getPsramSize()),int(setupnet::configured),int(screen.ap),int(screen.wifi),
        int(nowMs()>=btcperp::kClockReady),lastHTTP,int(screen.m.state),periods[screen.opt.interval],
        int(screen.m.chartPeriod==screen.opt.interval),screen.battery,int(screen.asleep),screen.page,
        int(!screen.lock.open()),int(keypad.configured()),int(screen.lock.stage==pin::Stage::Fault),screen.opt.faceSeconds);
  Serial.printf("BTC:LINK rssi=%d heap=%u worker=%d uptime=%lu charging=%d imu=%d rot=%d samples=%lu audio=%d chimes=%lu pwr=%d presses=%lu light=%d\n",screen.wifi?WiFi.RSSI():0,
    unsigned(ESP.getFreeHeap()),int(workerOK),millis()/1000UL,int(screen.charging),
    int(board::motionSensor.available()),int(screen.display.pose)*90,(unsigned long)board::motionSensor.samples,
    int(speaker::healthy),(unsigned long)speaker::played,
    int(board::powerKey.healthy),(unsigned long)board::powerKey.clicks,screen.opt.light);
  Serial.printf("BTC:FACE style=%d cover=%d weather=%d fresh=%d duration=%d\n",screen.opt.face+1,
    int(screen.watch()&&!screen.asleep),screen.weatherStatus,int(screen.forecast.fresh(screen.now)),screen.opt.faceSeconds);
  if(screen.usable()&&screen.page==7)Serial.printf("XZ:STATUS phase=%u mic=%d playing=%d\n",unsigned(screen.chat.phase),int(voice::receiving),int(voice::playing));
  auto& r=screen.m.routes;
  Serial.printf("BTC:ROUTES trades=%d candles=%d ticker=%d contract=%d\n",r[0],r[1],r[2],r[3]);
  if(screen.lock.open()&&screen.page==0&&live(screen)){
    const Market& m=screen.m;
    Serial.printf("GATE BTC_USDT PERP %.2f USDT ts=%lld id=%llu age=%lld\n",
      m.price,(long long)m.priceMs,(unsigned long long)m.tradeId,(long long)(screen.now-m.priceMs));
    Serial.printf("BTC:DATA bars=%d start=%lld ticker=%lld mark=%.2f index=%.2f rate=%.8f next=%lld pct=%.2f\n",
      m.chartPeriod==screen.opt.interval?N:0,(long long)m.barStart,(long long)m.markMs,
      m.mark,m.index,m.funding,(long long)m.nextFunding,m.pct);
  }
}
// Only emit network names on an explicit local USB request. Never dump Config.
inline void showNetworkName(){
  JsonDocument d;
  d["saved"]=setupnet::configured?setupnet::config.ssid:"";
  d["connected"]=WiFi.status()==WL_CONNECTED?WiFi.SSID():String("");
  Serial.print("BTC:NETWORK ");serializeJson(d,Serial);Serial.println();
}
// Every separate touch on the lock screen starts another five seconds.
// Receiving a quote, changing orientation or updating a countdown is not input.
inline uint32_t lockIdleMs(){return uint32_t(screen.opt.faceSeconds)*1000u;}
static uint32_t lockActivityAt=0;
// A chart tap commits once on release. Keep the raw point until then so
// a drag, long hold or a change of screen cannot select a new interval.
struct ChartContact {
  bool active=false;
  int x=0,y=0;
  uint32_t since=0;
  Pose pose=Pose::Portrait;
};
static ChartContact chartContact;
struct AppContact {
  bool active=false;
  int page=0,x=0,y=0,dx=0,dy=0;
  bool moved=false;
  uint32_t since=0;
  Pose pose=Pose::Portrait;
};
static AppContact swipe;
inline bool appReady(){
  return screen.usable()&&!screen.asleep&&!screen.alarm&&!screen.bootLeft&&
         (screen.page==0||screen.page==6);
}
enum class MenuMode : uint8_t { None, Pending, Scroll, Slider, Ignore };
struct MenuContact {
  MenuMode mode=MenuMode::None;
  int x=0,y=0,origin=0,previous=0;
  uint32_t since=0;
  Pose pose=Pose::Portrait;
  bool active() const {return mode!=MenuMode::None;}
};
static MenuContact menuContact;
static int scrollTarget=0;
inline bool menuReady(){
  return !screen.asleep&&screen.lock.open()&&screen.page==1&&!screen.alarm&&!screen.bootLeft;
}
inline void previewLight(int value){
  value=settings::clamp(value,settings::minLight,settings::maxLight);
  if(value==screen.opt.light)return;
  screen.opt.light=value;
  if(!screen.asleep)board::brightness(value);
  dirty=true;
}
inline void cancelMenuContact(){
  if(menuContact.mode==MenuMode::Slider)previewLight(menuContact.previous);
  if(menuContact.mode==MenuMode::Scroll)screen.menuScroll=scrollTarget;
  menuContact={};
}
inline void saveLight(int previous){
  const int value=screen.opt.light;
  if(value==previous)return;
  bool ok=setupnet::available&&setupnet::store.putInt("brightness",value)==sizeof(int)&&
          setupnet::store.getInt("brightness",-1)==value;
  if(!ok)previewLight(previous);
  screen.draft.notice=ok?settings::Notice::None:settings::Notice::Storage;
  dirty=true;
  if(Serial)Serial.printf("BTC:LIGHT light=%d saved=%d\n",screen.opt.light,int(ok));
}
inline bool chartReady(){
  return !screen.asleep&&screen.lock.open()&&screen.page==0&&!screen.alarm&&
         screen.m.priceMs>0&&!networkIssue(screen);
}
inline bool chartPoint(int x,int y){
  screen.display.toLogical(x,y);
  return chartReady()&&screen.display.chartArea(x,y);
}
inline bool lockTimerActive(){return !screen.asleep&&!screen.usable();}
inline void wake() {
  if(screen.asleep){
    screen.asleep=false;board::brightness(screen.opt.light);lockActivityAt=millis();
  }
  activeAt=millis();dirty=true;
}
inline bool btcOpen(){
  return screen.page==0&&screen.lock.open()&&!screen.asleep;
}
inline void publish(bool force,bool testInternet);
inline void stopMarket(){
  screen.alarm=0;
  publish(false,false);
}
inline void standby() {
  if(screen.asleep)return;
  voice::halt(screen);
  cancelMenuContact();
  screen.menuScroll=scrollTarget=0;
  chartContact.active=false;swipe={};
  board::powerKey.cancel();
  screen.keyFlash=-1;keypad.sleep(screen.lock);
  screen.cover=true;screen.details=false;
  screen.draft={};
  screen.page=0;screen.bootLeft=0;
  screen.asleep=true;stopMarket();
  if(!board::ok)return;
  board::brightness(0);
  board::motionSensor.pause();
  // Clear panel RAM as well, so the glass stays black on both panel revisions.
  board::lcd->fillScreen(0);
}
inline void publish(bool force=false,bool testInternet=false) {
  if(!workerOK)return;
  bool enabled=btcOpen()&&screen.wifi&&screen.now>=btcperp::kClockReady;
  if(enabled!=wanted.enabled){
    if(enabled){
      screen.m={};screen.m.state=State::Loading;screen.issue=lastHTTP=0;dirty=true;
    }
#ifdef ARDUINO
    Serial.printf("BTC:ACTIVE enabled=%d\n",int(enabled));
#endif
  }
  if(force||wanted.enabled!=enabled||wanted.interval!=screen.opt.interval||wanted.mainOnly!=screen.asleep){
    if(force||wanted.enabled!=enabled||wanted.mainOnly!=screen.asleep)wanted.generation++;
    wanted.enabled=enabled;wanted.interval=screen.opt.interval;wanted.mainOnly=screen.asleep;
    wanted.testInternet=testInternet&&enabled;
    xQueueOverwrite(changes,&wanted);
    wanted.testInternet=false;
  }
}
inline void portal(bool failed=false) {
  if(!screen.lock.open()||screen.asleep||screen.page==2)return;
  wake();
  voice::halt(screen);
  screen.wifi=false;screen.page=2;screen.alarm=0;screen.draft={};
  screen.canReturn=setupnet::configured;
  screen.m.state=failed?State::Disconnected:State::Setup;
  publish(true);
  if(hadWifi||setupnet::configured)WiFi.disconnect(true,false);
  hadWifi=false;
  setupnet::startPortal(screen);
  portalSince=millis();dirty=true;
}
inline void join() {
  if(screen.page==2)setupnet::stopPortal(screen);
  screen.page=0;screen.m.state=State::Joining;screen.wifi=false;
  WiFi.mode(WIFI_STA);
  if(!setupnet::configured){
    screen.m.state=State::Disconnected;wake();publish(true);return;
  }
  WiFi.setAutoReconnect(true);
  WiFi.begin(setupnet::config.ssid,setupnet::config.password);
  WiFi.setSleep(true);
  joinSince=millis();nextReconnect=joinSince+15000;hadWifi=false;
  wake();publish(true);
}
inline void checkAlert(){
  if(!btcOpen()||!live(screen))return;
  int zone=crossed(screen.m.price,screen.opt);
  if(zone&&zone!=lastZone){
    cancelMenuContact();
    voice::halt(screen);
    wake();screen.cover=false;screen.alarm=zone;
    speaker::play(zone);
  }
  if(!zone)screen.alarm=0;
  lastZone=zone;
}
inline void networkTick(uint32_t ms) {
  if(screen.page==2){
    if(ms-portalSince>=(setupnet::configured?180000u:300000u)){
      join();standby();
    }
    return;
  }
  if(!setupnet::configured)return;
  bool connected=WiFi.status()==WL_CONNECTED;
  screen.wifi=connected;
  if(connected&&!hadWifi){
    hadWifi=true;dirty=true;
    WiFi.SSID().toCharArray(screen.network,sizeof(screen.network));
    screen.rssi=WiFi.RSSI();memset(screen.m.routes,0,sizeof(screen.m.routes));
    configTime(0,0,"ntp.aliyun.com","time.cloudflare.com","pool.ntp.org");
    screen.m.state=State::Sync;
    publish(true);
  } else if(!connected&&hadWifi){
    hadWifi=false;dirty=true;screen.m.state=State::Disconnected;
    memset(screen.network,0,sizeof(screen.network));
    nextReconnect=ms+3000;joinSince=ms;
    publish(true);
  }
  if(!connected){
    if(ms-joinSince>15000)screen.m.state=State::Disconnected;
    if(due(ms,nextReconnect)){
      WiFi.reconnect();nextReconnect=ms+20000;dirty=true;
    }
  }else if(screen.m.state==State::Sync&&screen.now>=btcperp::kClockReady){
    screen.m.state=State::Loading;dirty=true;
    if(!screen.asleep)activeAt=ms;
  }
  if(!workerOK){screen.m.state=State::Error;return;}
  publish();
  Update event;
  if(xQueueReceive(results,&event,0)==pdTRUE&&wanted.enabled&&event.generation==wanted.generation){
    screen.issue=lastHTTP=event.code;
    bool changed=event.data.tradeId!=screen.m.tradeId;
    // Leave the first result visible even if connecting consumed most of
    // the initial screen timeout. Automatic retries must not keep it awake.
    if(screen.m.state==State::Loading&&event.data.state!=State::Loading&&!screen.asleep)
      activeAt=ms;
    screen.m=event.data;dirty=true;
    if(changed)checkAlert();
  }
}
inline void cycleTimeout(){
  int next=screen.opt.timeout==30?60:screen.opt.timeout==60?0:30;
  if(setupnet::available&&setupnet::store.putInt("blank",next)==sizeof(int)){
    screen.opt.timeout=next;screen.draft.notice=settings::Notice::None;
  }else screen.draft.notice=settings::Notice::Storage;
}
inline void apps();
inline void settingsTap(int x,int y){
  const settings::Layout layout(screen.display,screen.menuScroll);
  auto& d=screen.draft;
  using settings::Notice;
  using settings::Row;
  if(layout.back().hit(x,y)){
    if(screen.page==1)apps();else screen.page=1;d={};return;
  }
  if(screen.page==8){
    if(layout.powerChoice(false).hit(x,y)){screen.page=1;return;}
    if(layout.powerChoice(true).hit(x,y)&&screen.lock.open()&&!screen.asleep&&!screen.bootLeft)
      screen.powerNotice=board::powerOff();
    return;
  }
  if(screen.page==5){
    for(int i=0;i<3;i++)if(layout.style(i).hit(x,y)){
      if(screen.opt.face==i){d={};return;}
      if(!setupnet::available||setupnet::store.putInt("face",i)!=sizeof(int)||
         setupnet::store.getInt("face",-1)!=i){d.notice=Notice::Storage;return;}
      screen.opt.face=i;d={};
      if(Serial)Serial.printf("BTC:STYLE style=%d saved=1\n",i+1);
      return;
    }
    return;
  }
  if(screen.page==1){
    if(!layout.inList(y))return;
    d.notice=Notice::None;
    if(layout.row(Row::Timeout).hit(x,y))cycleTimeout();
    else if(layout.row(Row::PowerOff).hit(x,y)){
      screen.powerNotice=0;screen.page=8;
    }
    else if(layout.row(Row::FaceTime).hit(x,y)){
      int n=settings::nextDuration(screen.opt.faceSeconds);
      if(setupnet::available&&setupnet::store.putInt("face_time",n)==sizeof(int)&&setupnet::store.getInt("face_time",0)==n)
        screen.opt.faceSeconds=n;
      else d.notice=Notice::Storage;
    }else if(layout.row(Row::Brightness).hit(x,y)){
      int previous=screen.opt.light;
      if(layout.less().hit(x,y))previewLight(previous-5);
      else if(layout.more().hit(x,y))previewLight(previous+5);
      else if(layout.slider().hit(x,y))previewLight(layout.lightAt(x));
      saveLight(previous);
    }else if(layout.row(Row::Password).hit(x,y)||layout.row(Row::VoicePin).hit(x,y)){
      keypad.beginChange(screen.lock);screen.lock.voiceEdit=layout.row(Row::VoicePin).hit(x,y);lockActivityAt=millis();
    }else if(layout.row(Row::Alert).hit(x,y)){
      d.start(screen.opt.lower,screen.opt.upper);screen.page=4;
    }else if(layout.row(Row::Face).hit(x,y)){
      d={};screen.page=5;
    }else if(layout.row(Row::Connection).hit(x,y)){
      d={};screen.page=3;
      if(screen.wifi)screen.rssi=WiFi.RSSI();
    }
    return;
  }
  if(layout.save().hit(x,y)){
    uint32_t low=d.value[1],high=d.value[0];
    if(!settings::valid(low,high)){d.notice=Notice::Range;return;}
    if(!setupnet::configured){d.notice=Notice::NoWifi;return;}
    if(!setupnet::saveLimits(low,high)){d.notice=Notice::Storage;return;}
    bool changed=low!=screen.opt.lower||high!=screen.opt.upper;
    screen.opt.lower=low;screen.opt.upper=high;
    screen.page=1;d={};
    if(changed){
      lastZone=0;screen.alarm=0;checkAlert();
    }
    return;
  }
  if(layout.preview().hit(x,y)){
    d.notice=speaker::play(d.selected==0?1:-1,true)?Notice::Playing:Notice::NoAudio;
    return;
  }
  for(int i=0;i<2;i++)if(layout.field(i).hit(x,y)){d.select(i);return;}
  d.press(layout.keyAt(x,y));
}
inline void changePeriod(int i){
  if(i<0||i>3||i==screen.opt.interval)return;
  screen.opt.interval=i;screen.m.plotError=false;screen.m.routes[1]=0;
  if(setupnet::available)setupnet::store.putInt("period",i);
  publish();
  if(Serial)Serial.printf("BTC:PERIOD interval=%s\n",periods[i]);
}
inline void longAction(){
  if(screen.asleep||!screen.lock.open())return;
  if(screen.page==2){
    if(setupnet::configured)join();
    else {setupnet::stopPortal(screen);screen.page=0;portal();}
  }else portal();
}
// Page 6 is the owner-only launcher. Short PWR returns to the locked watch.
inline void apps(){
  voice::halt(screen);
  screen.cover=false;screen.details=false;
  screen.page=6;stopMarket();screen.menuScroll=scrollTarget=0;screen.draft={};
  wake();
}
inline void powerAction(){
  if(screen.page==2||screen.asleep||screen.watch())return;
  voice::halt(screen);
  cancelMenuContact();chartContact.active=false;swipe={};
  screen.menuScroll=scrollTarget=0;screen.page=0;screen.bootLeft=0;
  screen.keyFlash=-1;keypad.sleep(screen.lock);screen.draft={};screen.cover=true;screen.details=false;
  stopMarket();lockActivityAt=millis();wake();
  if(Serial)Serial.println("BTC:PWR watch=1");
}
inline void tap(int x,int y,bool key=false){
  // Touch must never start, resume or reconfigure the Wi-Fi portal.
  if(screen.page==2){if(key){join();standby();}return;}
  bool dark=screen.asleep;
  wake();
  if(dark){
    if(canRetry(screen))screen.m.state=State::Loading;
    publish(true);
    return;
  }
  if(key){standby();return;}
  const auto& layout=screen.display;
  layout.toLogical(x,y);
  if(!screen.usable()){
    lockActivityAt=millis();
    if(screen.watch()){
      if(y<screen.weatherTop()&&y>=48&&x>=16&&x<layout.width()-16)screen.cover=false;
      else if(y>=screen.weatherTop()&&y<layout.height()-43){
        if(screen.forecast.fresh(screen.now))screen.details=!screen.details;
      }
      return;
    }
    screen.cover=false;
    const int key=pin::keyAt(x,y,layout.wide());
    const auto stage=screen.lock.stage;
    const bool flash=key>=0&&!screen.lock.retry&&stage!=pin::Stage::Fault&&
      (key<10||screen.lock.length||(key==pin::clearKey&&screen.lock.changing()));
    if(flash){
      screen.keyFlash=key;screen.keyUntil=millis()+135;
      // Show contact before fourth-digit verification can block the UI.
      if(key<10&&screen.lock.length==3&&board::ok)board::render(screen);
    }
    keypad.press(screen.lock,x,y,millis(),pinStorage,layout.wide());
    if(screen.lock.stage!=stage||screen.lock.error!=pin::Error::None||screen.lock.retry)
      screen.keyFlash=-1;
    if(screen.lock.stage==pin::Stage::Voice){
      screen.page=7;screen.chat={};screen.draft={};screen.bootLeft=0;
      screen.menuScroll=scrollTarget=0;stopMarket();wake();
    }else if(screen.lock.open()){
      activeAt=millis();
      if(screen.page!=1)apps();
    }
    return;
  }
  if(screen.alarm){screen.alarm=0;return;}
  if(screen.page==7){
    const settings::Layout grid(layout);
    if(grid.back().hit(x,y))powerAction();
    else if(screen.chat.phase==voice::Phase::Ready?grid.holdHit(x,y):grid.voiceKey().hit(x,y))voice::press(screen);
    return;
  }
  if(screen.page==6){
    const settings::Layout grid(layout);
    if(grid.app(0).hit(x,y)){screen.page=0;publish();}
    else if(grid.app(1).hit(x,y)){screen.page=1;screen.menuScroll=scrollTarget=0;screen.draft={};}
    return;
  }
  if(screen.page==3){screen.page=1;return;}
  if(screen.page==1||screen.page==4||screen.page==5||screen.page==8){settingsTap(x,y);return;}
  // A retry or alarm acknowledgement must never also change the chart.
  if(layout.retryArea(y)&&canRetry(screen)){
    screen.m.state=State::Loading;publish(true);
  }else if(chartReady()&&layout.chartArea(x,y)){
    changePeriod((screen.opt.interval+1)%4);
  }
}
// Wait for direction or release before interpreting a touch on the scrolling list.
inline void startMenu(int x,int y,uint32_t ms){
  screen.display.toLogical(x,y);
  activeAt=ms;
  // Do not activate a row that was moving under the finger.
  bool moving=screen.menuScroll!=scrollTarget;
  screen.menuScroll=scrollTarget;
  menuContact={moving?MenuMode::Ignore:MenuMode::Pending,x,y,scrollTarget,screen.opt.light,ms,screen.display.pose};
  if(moving)dirty=true;
}
inline void moveMenu(int x,int y,uint32_t ms){
  auto& c=menuContact;
  screen.display.toLogical(x,y);
  const int dx=x-c.x,dy=y-c.y;
  const int ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
  const settings::Layout layout(screen.display,c.origin);
  if(c.mode==MenuMode::Pending){
    if(ax<12&&ay<12)return;
    if(ay>=ax)c.mode=MenuMode::Scroll;
    else if(layout.inList(c.y)&&layout.slider().hit(c.x,c.y)&&ax*2>=ay*3)c.mode=MenuMode::Slider;
    else c.mode=MenuMode::Ignore;
  }
  if(c.mode==MenuMode::Scroll){
    const int pos=settings::clamp(c.origin-dy*settings::rowStep/layout.travel(),0,settings::scrollEnd);
    if(screen.menuScroll!=pos){screen.menuScroll=pos;activeAt=ms;dirty=true;}
  }else if(c.mode==MenuMode::Slider){
    // A diagonal start followed by a vertical stroke is a list gesture.
    if(ay>32&&ay>ax){
      previewLight(c.previous);c.mode=MenuMode::Scroll;
      screen.menuScroll=settings::clamp(c.origin-dy*settings::rowStep/layout.travel(),0,settings::scrollEnd);
      dirty=true;
    }else{
      screen.draft.notice=settings::Notice::None;
      previewLight(layout.lightAt(x));
    }
    activeAt=ms;
  }
}
inline void endMenu(uint32_t lastTouch){
  auto c=menuContact;menuContact={};
  if(c.mode==MenuMode::Scroll){
    const bool moved=screen.menuScroll!=c.origin;
    if(moved){
      int dist=screen.menuScroll-c.origin;
      if(dist>=250||dist<=-250){
        int travel=dist<0?-dist:dist;
        int steps=travel>=1500?2:1;
        scrollTarget=settings::clamp(c.origin+(dist<0?-steps:steps)*settings::rowStep,0,settings::scrollEnd);
      }
      if(Serial&&scrollTarget!=c.origin)Serial.printf("BTC:SCROLL bottom=%d\n",int(scrollTarget!=0));
    }
  }else if(c.mode==MenuMode::Slider)saveLight(c.previous);
  else if(c.mode==MenuMode::Pending&&lastTouch-c.since<650u)settingsTap(c.x,c.y);
  activeAt=millis();dirty=true;
}
inline void settleMenu(){
  if(menuContact.active()||screen.menuScroll==scrollTarget||!menuReady())return;
  int remaining=scrollTarget-screen.menuScroll;
  screen.menuScroll+=remaining>0?(remaining+1)/2:(remaining-1)/2;
  if(remaining>=-32&&remaining<=32)screen.menuScroll=scrollTarget;
  dirty=true;
}
inline void inputs(uint32_t ms){
  static uint32_t pressedAt=0,lastTouch=0,lastPoll=0,holdMs=8000;
  static bool button=false,held=false,down=false,fromSetup=false;
  bool low=digitalRead(0)==LOW;
  if(low&&!button){
    button=true;held=false;pressedAt=ms;
    fromSetup=screen.page==2;
    // Opening or restarting a hotspot requires eight continuous seconds.
    // Returning to a saved network takes two seconds.
    holdMs=fromSetup&&setupnet::configured?2000u:8000u;
  }
  uint32_t elapsed=ms-pressedAt;
  if(button&&!held&&(screen.page==2)!=fromSetup){
    // The portal can time out during a press. Don't turn an exit into an entry.
    held=true;screen.bootLeft=0;dirty=true;
  }
  if(low&&!held&&screen.lock.open()&&!screen.asleep){
    if(elapsed>=holdMs){
      held=true;screen.bootLeft=0;dirty=true;longAction();
    }else if(holdMs==8000u&&elapsed>=1000u){
      uint8_t left=uint8_t((holdMs-elapsed+999)/1000);
      if(screen.bootLeft!=left){screen.bootLeft=left;wake();}
    }
  }
  if(!low&&button){
    button=false;
    if(screen.bootLeft){screen.bootLeft=0;dirty=true;}
    if(!held&&elapsed>=30u&&elapsed<700u)tap(0,0,true);
  }
  if(swipe.active&&(button||!appReady()||swipe.page!=screen.page||
     swipe.pose!=screen.display.pose||ms-swipe.since>=850u))swipe.active=false;
  if(chartContact.active&&(button||!chartReady()||chartContact.pose!=screen.display.pose||
      ms-chartContact.since>=650u))chartContact.active=false;
  if(menuContact.active()&&(button||!menuReady()||menuContact.pose!=screen.display.pose))
    cancelMenuContact();
  bool scan=ms-lastPoll>=(screen.asleep?70u:20u);
  if(scan){
    lastPoll=ms;
    int x=0,y=0;
    if(board::finger(x,y)){
      if(!down){
        down=true;
        if(!button){
          if(menuReady())startMenu(x,y,ms);
          else if(appReady()){
            int lx=x,ly=y;screen.display.toLogical(lx,ly);
            swipe={true,screen.page,lx,ly,0,0,false,ms,screen.display.pose};
            if(chartPoint(x,y))chartContact={true,x,y,ms,screen.display.pose};
            activeAt=ms;
          }else tap(x,y);
        }
      }else if(swipe.active){
        int lx=x,ly=y;screen.display.toLogical(lx,ly);
        swipe.dx=lx-swipe.x;swipe.dy=ly-swipe.y;
        if(swipe.dx*swipe.dx+swipe.dy*swipe.dy>22*22){
          swipe.moved=true;chartContact.active=false;
        }
        if(chartContact.active&&!chartPoint(x,y))chartContact.active=false;
      }else if(menuContact.active())moveMenu(x,y,ms);
      else if(chartContact.active){
        int dx=x-chartContact.x,dy=y-chartContact.y;
        if(dx*dx+dy*dy>22*22||!chartPoint(x,y))chartContact.active=false;
      }
      lastTouch=ms;
    }else if(down&&ms-lastTouch>((!menuContact.active()&&!chartContact.active&&!swipe.active&&screen.usable()&&screen.page!=4&&screen.page!=7)?140u:45u)){
      down=false;
      if(screen.page==7&&screen.usable()&&!screen.alarm){voice::released(screen);activeAt=ms;dirty=true;}
      if(menuContact.active())endMenu(lastTouch);
      else if(swipe.active){
        const auto s=swipe;swipe={};
        const bool isChart=chartContact.active;chartContact.active=false;
        if(s.page==0&&(s.dx>=72||s.dx<=-72)&&s.dy*s.dy*3<=s.dx*s.dx){
          apps();
        }else if(!s.moved&&lastTouch-s.since<650u&&
                 (s.page==6||isChart||(canRetry(screen)&&screen.display.retryArea(s.y)))){
          int raw=screen.display.offset(s.x,s.y);tap(raw%W,raw/W);
        }
      }
      chartContact.active=false;
    }
  }
  if(screen.asleep||!board::ok)return;
  settleMenu();
  bool allowed=screen.page!=2&&!down&&!button&&!screen.watch()&&
    (screen.usable()||screen.lock.stage==pin::Stage::Locked||screen.lock.changing());
  if(board::powerKey.poll(ms,allowed?screen.page:-1))powerAction();
  if(!scan)return;
  // Wait for release before reflowing controls under a finger.
  if(!screen.asleep&&board::ok&&board::motionSensor.poll(screen.display,ms,down||button)){
    dirty=true;
    if(Serial)Serial.printf("BTC:ROT degrees=%d\n",int(screen.display.pose)*90);
  }
}
inline void onSerial(){
  static char line[540]={};static size_t n=0;static bool overflow=false;
  int budget=576;
  while(budget-->0&&Serial.available()){
    int k=Serial.read();if(k<0)break;
    if(k=='\r')continue;
    if(k=='\n'){
      line[n]=0;
      if(!overflow){
        if(!strcmp(line,"BTC:ID")||!strcmp(line,"BTC:STATUS"))info();
        else if(!strcmp(line,"BTC:WAKE")){if(screen.asleep)tap(0,0);else wake();}
        else if(!screen.lock.open()){if(n)Serial.println("BTC:LOCKED");}
        else if(!strcmp(line,"BTC:NETWORK"))showNetworkName();
        else if(!strcmp(line,"BTC:TEST")){
          static uint32_t lastTest=0;
          if(btcOpen()&&screen.wifi&&screen.now>=btcperp::kClockReady&&
             (!lastTest||millis()-lastTest>=30000)){
            lastTest=millis();wake();publish(true,true);
          }
          info();
        }
        else if(!strcmp(line,"BTC:PORTAL")){if(screen.page!=2)portal();else if(!screen.ap)longAction();else wake();}
        else if(!strncmp(line,"BTC:SET ",8)){
          int saved=setupnet::acceptSettings(line+8,n-8);
          Serial.println(saved==1?"BTC:SAVED":saved==0?"BTC:INVALID":"BTC:SAVE_ERROR");
        }
      }
      memset(line,0,sizeof(line));n=0;overflow=false;
    }else if(n+1<sizeof(line))line[n++]=char(k);else overflow=true;
  }
}
inline void begin(){
  Serial.setRxBufferSize(1024);
  Serial.setTxBufferSize(1024);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(10);
  delay(240);
  bool screenOK=board::init();
  board::battery(screen);
  speaker::begin();
  setupnet::start();
  if(setupnet::available){
    const auto& cfg=setupnet::config;
    screen.opt.upper=cfg.high;screen.opt.lower=cfg.low;
    int idx=setupnet::store.getInt("period",1);screen.opt.interval=idx>=0&&idx<=3?idx:1;
    int blank=setupnet::store.getInt("blank",30);screen.opt.timeout=blank==0||blank==60?blank:30;
    screen.opt.faceSeconds=settings::faceDuration(setupnet::store.getInt("face_time",5));
    int face=setupnet::store.getInt("face",0);
    screen.opt.face=(face>=0&&face<3)?face:0;
    screen.opt.light=settings::savedLight(setupnet::store.getInt("brightness",settings::defaultLight));
  }
  board::brightness(screen.opt.light);
  WiFi.persistent(false);
  workerOK=workerInit();
  if(!screenOK)Serial.println("BTC:DISPLAY_ERROR");
#ifdef ARDUINO
  uint8_t pmid=0;
  if(board::readReg(board::PMU,3,&pmid,1))Serial.printf("BOARD: pmu=%u\n",unsigned(pmid));
#endif
  keypad.start(screen.lock,pinStorage,millis());
  screen.cover=true;screen.details=false;
  join();
  lockActivityAt=millis();
  info();
}
inline void tick(){
  uint32_t ms=millis();screen.now=nowMs();
  onSerial();
  uint32_t restartAt;
  if(setupnet::pending&&xQueuePeek(setupnet::pending,&restartAt,0)==pdTRUE&&due(ms,restartAt)){
    Serial.flush();ESP.restart();return;
  }
  ms=millis();
  if(lockTimerActive()&&ms-lockActivityAt>=lockIdleMs()){
    standby();
    if(Serial)Serial.printf("BTC:SLEEP wakeMs=%lu\n",(unsigned long)(ms-lockActivityAt));
  }
  inputs(millis());
  ms=millis();
  if(screen.keyFlash>=0&&due(ms,screen.keyUntil)){screen.keyFlash=-1;dirty=true;}
  if(keypad.tick(screen.lock,ms,pinStorage))dirty=true;
  if(speaker::tick()&&screen.draft.notice==settings::Notice::Playing){
    screen.draft.notice=speaker::healthy?settings::Notice::None:settings::Notice::NoAudio;
    dirty=true;
  }
  networkTick(ms);
  if(voice::service(screen)){dirty=true;activeAt=millis();}
  if(screen.page==7&&(screen.chat.phase==voice::Phase::Talking||screen.chat.phase==voice::Phase::Playing))activeAt=millis();
#ifdef ARDUINO
  if(weather::poll(screen,millis())&&screen.watch())dirty=true;
#endif
  ms=millis();
  if((ms-lastBat)>2000&&!screen.asleep){
    int level=screen.battery;bool charging=screen.charging;
    board::battery(screen);lastBat=ms;
    if(level!=screen.battery||charging!=screen.charging)dirty=true;
    if(screen.wifi)screen.rssi=WiFi.RSSI();
  }
  if(screen.page!=2&&!screen.asleep&&screen.usable()&&screen.opt.timeout&&
      ms-activeAt>=uint32_t(screen.opt.timeout)*1000u)standby();
  static int64_t lastFaceTime=-1;
  int64_t faceTime=screen.now/(screen.opt.face==2?1000:60000);
  if(!screen.asleep&&screen.watch()&&lastFaceTime!=faceTime)dirty=true;
  if(!screen.asleep&&(dirty||due(ms,nextPaint))){
    lastFaceTime=faceTime;
    const bool chat=screen.usable()&&screen.page==7&&screen.chat.phase!=voice::Phase::Bind&&
                    screen.chat.phase<=voice::Phase::Playing;
    const bool fast=chat&&(screen.chat.phase==voice::Phase::Talking||screen.chat.phase==voice::Phase::Playing);
    const uint32_t period=fast?95u:160u;
    screen.waveFrame=chat?1+(ms/period)%16:0;
    if(chat&&!dirty)board::renderWave(screen);
    else board::render(screen);
    dirty=false;nextPaint=chat?ms+period:millis()+1500;
  }
  if(ms-lastSerial>=15000){lastSerial=ms;if(Serial)info();}
  delay(screen.asleep?28:9);
}
} // namespace pocket
