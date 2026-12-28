#pragma once
#include "Model.h"
#include "Assets.h"
#include "FaceAssets.h"
#include "VoicePixels.h"
namespace pocket {
namespace display {
using namespace assets;
using Color=uint16_t;
constexpr Color rgb(int r,int g,int b){return Color((r>>3)<<11|(g>>2)<<5|(b>>3));}
constexpr Color black=0,white=rgb(250,251,252),gray=rgb(161,175,189),dim=rgb(112,126,142),
 amber=rgb(255,167,47),mint=rgb(37,230,164),rose=rgb(255,94,119),soft=rgb(22,27,35),
 rule=rgb(38,47,58),goldbg=rgb(50,34,13);
inline Color blend(Color a,Color b,int n){
  if(n<=0)return a;
  if(n>=15)return b;
  int k=15-n;
  return Color((((((a>>11)*k+(b>>11)*n)+7)/15)<<11) |
              (((((a>>5&63)*k+(b>>5&63)*n)+7)/15)<<5) |
              ((((a&31)*k+(b&31)*n)+7)/15));
}
class Panel {
  Color* buf;
  Geometry layout;
  bool wide() const {return layout.wide();}
  int mid() const {return layout.width()/2;}
  // Compact secondary pages vertically without shrinking their type.
  int line(int y) const {return wide()?(y*W+H/2)/H:y;}
public:
  explicit Panel(Color* p):buf(p){}
  void pixel(int x,int y,Color c) {
    if(unsigned(x)<layout.width()&&unsigned(y)<layout.height())buf[layout.offset(x,y)]=c;
  }
  void rect(int x,int y,int w,int h,Color c){
    if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}
    if(x+w>layout.width())w=layout.width()-x;if(y+h>layout.height())h=layout.height()-y;
    if(w<=0||h<=0)return;
    if(wide()){
      int oldX=x,oldW=w;
      x=layout.pose==Pose::Left?W-y-h:y;
      y=layout.pose==Pose::Left?oldX:H-oldX-oldW;
      w=h;h=oldW;
    }
    for(int j=y;j<y+h;j++){Color* p=buf+j*W+x;for(int i=0;i<w;i++)p[i]=c;}
  }
  void roundBox(int x,int y,int w,int h,int r,Color c){
    if(2*r>w)r=w/2;if(2*r>h)r=h/2;
    for(int i=0;i<h;i++){
      int a=i<r?r-i-1:i>=h-r?i-(h-r):0;
      int dx=a?r-int(sqrtf(float(r*r-a*a))):0;
      rect(x+dx,y+i,w-2*dx,1,c);
    }
  }
  void glyph(const Glyph& g,int x,int y,Color c){
    int k=0;
    for(int j=0;j<g.h;j++)for(int i=0;i<g.w;i++,k++){
      uint8_t a=mask[g.off+(k>>1)];
      int n=(k&1)?a&15:a>>4;
      if(n&&(unsigned)(x+i)<layout.width()&&(unsigned)(y+j)<layout.height()){
        Color& px=buf[layout.offset(x+i,y+j)];px=blend(px,c,n);
      }
    }
  }
  void label(const Glyph& g,int x,int y,Color c=white){
    glyph(g,x-g.w/2,y-g.h/2,c);
  }
  const Glyph* get(char ch,const Glyph* font){
    if(font==num||font==frac){
      const char* map=",-.0123456789";
      const char* pos=strchr(map,ch);
      return pos?font+(pos-map):nullptr;
    }
    return ch>=32&&ch<=126?font+ch-32:nullptr;
  }
  int width(const char* s,const Glyph* f,int spacing=0){
    int w=0;for(;*s;s++){const Glyph *g=get(*s,f);if(g)w+=g->w+spacing;}
    return w?w-spacing:0;
  }
  int text(const char* s,int x,int cy,Color c=white,const Glyph* f=mini,int align=0,int spacing=0){
    if(align)x-=width(s,f,spacing)/(align==1?2:1);
    for(;*s;s++){const Glyph* g=get(*s,f);if(g){glyph(*g,x,cy-g->h/2,c);x+=g->w+spacing;}}
    return x;
  }
  void pair(const Glyph& g,const char* value,int x,int y,Color col=white,const Glyph* f=ui){
    int l=x-(g.w+8+width(value,f))/2;
    glyph(g,l,y-g.h/2,gray);
    text(value,l+g.w+8,y,col,f);
  }
  void battery(const View& v,bool compact=false) {
    int dx=layout.width()-W;
    if(!compact){
      char b[12];
      if(v.battery>=0&&v.battery<=100)snprintf(b,sizeof(b),"%d%%",v.battery);
      else snprintf(b,sizeof(b),"USB");
      text(b,303+dx,39,gray,mini,2);
    }
    const Color c=v.battery>=0&&v.battery<15?rose:v.charging?mint:white;
    roundBox(309+dx,30,27,17,4,gray);rect(336+dx,35,3,7,gray);
    roundBox(311+dx,32,23,13,2,black);
    if(v.battery>=0)rect(313+dx,34,(19*v.battery+50)/100,9,c);
    else rect(314+dx,38,17,2,dim);
    if(v.charging){
      // A one-pixel dark outline keeps the bolt visible at any charge level.
      constexpr uint8_t start[]={6,5,4,3,2,1,0,0,4,4,3,3,3};
      constexpr uint8_t end[]={6,6,6,5,5,5,8,7,6,5,5,4,3};
      for(int i=0;i<13;i++)rect(dx+317+start[i],31+i,end[i]-start[i]+3,3,black);
      for(int i=0;i<13;i++)rect(dx+318+start[i],32+i,end[i]-start[i]+1,1,rgb(255,215,70));
    }
  }
  void wifiIcon(const View& v,int x,int y){
    if(!v.wifi){label(L_icoWiOff,x,y,gray);return;}
    const Color on=rgb(129,192,255),off=rgb(52,66,81);
    label(L_icoWiOuter,x,y,v.rssi>=-65?on:off);
    label(L_icoWiMiddle,x,y,v.rssi>=-78?on:off);
    label(L_icoWiInner,x,y,on);
  }
  void header(const View& v){
    roundBox(28,22,34,34,17,amber);
    text("B",45,39,black,ui,1);
    rect(42,27,2,4,black);rect(47,27,2,4,black);
    rect(42,47,2,4,black);rect(47,47,2,4,black);
    text("BTCUSDT",70,39,white,ui);
    const int right=layout.width();
    if(v.opt.upper||v.opt.lower)label(L_icoBellOn,right-168,39,amber);
    wifiIcon(v,right-134,39);
    battery(v);
  }
  void amount(double p,Color c){
    char tmp[30];priceText(tmp,sizeof(tmp),p);
    char* dec=strchr(tmp,'.');
    char fraction[5]="";
    if(dec){snprintf(fraction,sizeof(fraction),"%.3s",dec);*dec=0;}
    int span=width(tmp,num,-1)+width(fraction,frac,-1);
    int cy=wide()?90:102;
    if(span>layout.width()-38){text(tmp,mid(),cy,c,frac,1);return;}
    int end=text(tmp,(layout.width()-span)/2,cy,c,num,0,-1);
    if(*fraction)text(fraction,end+1,cy+10,c==white?rgb(216,225,238):c,frac,0,-1);
  }
  void chart(const View& v){
    const auto& m=v.m;int sel=v.opt.interval;
    const int top=layout.chartTop(),bottom=layout.chartBottom();
    const int labelY=layout.chartLabelY(),center=(top+bottom)/2;
    const int spanPx=bottom-top;
    if(v.wifi&&m.state==State::Loading&&!m.priceMs){
      label(L_quoteCheck,mid(),center,gray);
      return;
    }
    if(networkIssue(v)){
      const Glyph* msg=&L_failTLS;
      if(m.state==State::Limited)msg=&L_limited;
      else if(m.state==State::Old)msg=&L_outdated;
      else if(m.state==State::Invalid)msg=&L_bad;
      else if(v.issue==-7)msg=&L_netSlow;
      else if(v.issue==-8)msg=&L_checkTLS;
      else if(v.issue==-9)msg=&L_dns;
      else if(v.issue==-10)msg=&L_secureFail;
      else if(v.issue==401||v.issue==403||v.issue==451)msg=&L_restricted;
      label(*msg,mid(),line(206),amber);
      if(canRetry(v)){
        roundBox(mid()-109,line(261)-27,218,54,16,soft);
        label(L_refresh,mid(),line(261),white);
      }else{
        char why[24];snprintf(why,sizeof(why),"HTTP %d",v.issue);
        text(why,mid(),line(260),gray,ui,1);
      }
      return;
    }
    // The period is an inline legend. The entire plot changes it with a tap.
    if(m.priceMs)text(periods[sel],mid(),labelY,amber,mini,1);
    for(int row=0;row<=4;row++){
      int gy=top+(row*spanPx+2)/4;
      for(int x=25;x<layout.width()-25;x+=9)rect(x,gy,4,1,rule);
    }
    if(m.chartPeriod!=sel||!m.chartMs||m.barStart<=0){
      roundBox(mid()-111,center-22,222,44,12,soft);
      label(m.plotError?L_candleFailed:!v.wifi?L_noBars:L_fetching,mid(),center,gray);return;
    }
    bool old=!live(v)||!recent(m.chartMs,v.now,120000)||v.now-m.barStart>periodMs[sel]+60000;
    float hi=m.bars[0].h,lo=m.bars[0].l;
    for(auto& k:m.bars){if(k.h>hi)hi=k.h;if(k.l<lo)lo=k.l;}
    const float span=(hi>lo)?(hi-lo):1;
    auto y=[&](float p){return hi==lo?center:bottom-int(spanPx*(p-lo)/span+0.5f);};
    char txt[20];priceText(txt,sizeof(txt),hi,false);
    glyph(L_high,24,labelY-9,dim);text(txt,51,labelY,gray,mini);
    priceText(txt,sizeof(txt),lo,false);
    int start=layout.width()-25-width(txt,mini);
    glyph(L_low,start-26,labelY-9,dim);text(txt,start,labelY,gray,mini);
    for(int i=0;i<N;i++){
      const Candle& k=m.bars[i];
      int x=wide()?32+16*i:28+13*i;int a=y(k.o),b=y(k.c);
      Color c=old?dim:(k.c>=k.o?mint:rose);
      rect(x-1,y(k.h),2,y(k.l)-y(k.h)+1,c);
      int h=abs(a-b)+1;
      int half=wide()?5:4;
      int bodyTop=a<b?a:b;
      if(bodyTop==bottom)--bodyTop;
      rect(x-half,bodyTop,2*half,h<2?2:h,c);
    }
    if(old){roundBox(mid()-71,center-17,143,34,10,soft);label(L_stalePlot,mid(),center,amber);}
  }
  void home(const View& v){
    const auto& m=v.m;
    header(v);bool ok=live(v);
    amount(m.price,ok?white:gray);
    int summary=wide()?136:149;
    if(ok && recent(m.dayMs,v.now,90000)){
      char b[28];snprintf(b,sizeof(b),"24h  %+.2f%%",m.pct);
      text(b,mid(),summary,m.pct>=0?mint:rose,ui,1);
    }else if(ok)label(L_latest,mid(),summary,mint);
    else label(m.priceMs?(v.wifi?L_old:L_lost):v.wifi?L_wifiReady:L_configHelp,mid(),summary,m.priceMs?amber:gray);
    chart(v);
    if(!m.priceMs&&m.state!=State::Loading){
      const Glyph& status=networkIssue(v)?L_switchNet:m.state==State::Joining?L_connect:
                          m.state==State::Sync?L_clock:L_waiting;
      label(status,mid(),networkIssue(v)?line(321):layout.chartBottom()-26,gray);
    }
  }
  void lightBar(const settings::Layout& zones,int percent,int titleY){
    const Color sun=rgb(255,205,86);
    char value[8];snprintf(value,sizeof(value),"%d%%",percent);
    text(value,zones.width-46,titleY,sun,ui,2);
    const int y=zones.trackY(),x=zones.trackStart(),k=zones.thumb(percent);
    roundBox(x-5,y-5,zones.trackSpan()+10,10,5,rgb(61,69,83));
    roundBox(x-5,y-5,k-x+10,10,5,sun);
    roundBox(k-14,y-14,28,28,14,black);
    roundBox(k-12,y-12,24,24,12,white);
    for(int side=0;side<2;side++){
      const int cx=(side?zones.more():zones.less()).cx();
      const bool edge=percent==(side?settings::maxLight:settings::minLight);
      roundBox(cx-18,y-18,36,36,12,edge?rule:rgb(57,48,28));
      rect(cx-9,y-1,18,3,edge?dim:sun);
      if(side)rect(cx-1,y-9,3,19,edge?dim:sun);
    }
  }
  #include "VoiceUI.h"
  #include "Faces.h"
  void settingsPage(const View& v){
    using settings::Row;
    const settings::Layout zones(v.display,v.menuScroll);
    const Glyph* icons[]={&L_icoClock,&L_icoSun,&L_icoPadlock,&L_icoBell,&L_icoWiFull,&L_icoFace,&L_icoPadlock,&L_icoClock};
    const Glyph* titles[]={&L_prefSleep,&L_prefLight,&L_prefPin,&L_prefAlert,&L_prefLink,&L_prefFace,&X_pass,&X_duration};
    const Color accent[]={amber,rgb(255,205,86),rgb(129,192,255),mint,rgb(185,163,255),rgb(255,170,88),rgb(99,208,255),amber};
    const Color base[]={goldbg,rgb(57,48,28),rgb(15,38,62),rgb(10,47,40),rgb(42,32,67),rgb(61,34,17),rgb(10,40,65),goldbg};
    for(int i=0;i<int(Row::Count);i++){
      const Row item=Row(i);
      auto a=zones.row(item);
      if(a.y+a.h<=zones.top()||a.y>=zones.bottom())continue;
      if(item==Row::PowerOff){
        roundBox(a.x,a.y,a.w,a.h,wide()?17:20,rgb(50,19,26));
        label(X_off,a.cx()+17,a.cy(),rose);
        int u=a.cx()-29,b=a.cy();
        dot(u,b,11,rose);dot(u,b,8,rgb(50,19,26));
        rect(u-5,b-13,11,8,rgb(50,19,26));stroke(u,b-13,u,b-1,1.6,rose);
        continue;
      }
      const bool light=item==Row::Brightness;
      int y=light?a.y+(wide()?26:31):a.cy();
      roundBox(a.x,a.y,a.w,a.h,wide()?17:20,soft);
      int r=wide()?20:22;
      roundBox(a.x+39-r,y-r,2*r,2*r,13,base[i]);
      label(*icons[i],a.x+39,y,accent[i]);
      const Glyph& title=*titles[i];
      glyph(title,a.x+78,y-title.h/2,white);
      int right=a.x+a.w;
      if(light)lightBar(zones,v.opt.light,y);
      else if(item==Row::FaceTime){
        roundBox(right-97,y-20,81,40,12,goldbg);
        char sec[10];snprintf(sec,sizeof(sec),"%ds",v.opt.faceSeconds);
        text(sec,right-56,y,amber,ui,1);
      }else if(item==Row::Timeout){
        roundBox(right-97,y-20,81,40,12,goldbg);
        label(!v.opt.timeout?L_alertTimeOn:v.opt.timeout==30?L_alertTime30:L_alertTime60,right-56,y,amber);
      }else{
        if(item==Row::Alert){
          bool enabled=v.opt.upper||v.opt.lower;
          label(enabled?L_on:L_off,right-73,y,enabled?mint:gray);
        }
        if(item==Row::Face)label(v.opt.face==0?L_short0:v.opt.face==1?L_short1:L_short2,right-73,y,amber);
        if(item==Row::Connection)label(v.wifi?L_linkGood:L_linkDown,right-73,y,v.wifi?mint:gray);
        label(L_icoArrowRight,right-25,y,gray);
      }
    }
    // Clip the moving content before painting the fixed header and scroll cues.
    rect(0,0,zones.width,zones.top(),black);
    rect(0,zones.bottom(),zones.width,layout.height()-zones.bottom(),black);
    auto back=zones.back();
    label(L_icoArrowLeft,back.cx(),back.cy(),amber);
    if(v.draft.notice==settings::Notice::Storage)label(L_storeErr,mid(),back.cy(),rose);
    else label(L_prefs,mid(),back.cy(),white);
    battery(v,true);
    int h=zones.bottom()-zones.top()-16;
    int thumbH=h*h/(h+5*zones.travel()+ (wide()?37:41));
    roundBox(zones.width-14,zones.top()+8,4,h,2,soft);
    roundBox(zones.width-14,zones.top()+8+(h-thumbH)*zones.scroll/settings::scrollEnd,4,thumbH,2,dim);
    if(zones.scroll==0)label(L_icoScrollDown,mid(),(zones.bottom()+layout.height())/2,gray);
    if(zones.scroll==settings::scrollEnd)label(L_icoScrollUp,mid(),(zones.bottom()+layout.height())/2,gray);
  }
  void alertEditor(const View& v){
    using settings::Notice;
    const settings::Layout zones(v.display);
    const auto& d=v.draft;
    auto back=zones.back(),save=zones.save(),play=zones.preview();
    label(L_icoArrowLeft,back.cx(),back.cy(),amber);
    label(L_alertTitle,mid(),back.cy(),white);
    roundBox(save.x,save.y,save.w,save.h,14,amber);
    label(L_save,save.cx(),save.cy(),black);
    for(int i=0;i<2;++i){
      auto a=zones.field(i);
      bool selected=i==d.selected;
      roundBox(a.x,a.y,a.w,a.h,15,selected?amber:soft);
      if(selected)roundBox(a.x+2,a.y+2,a.w-4,a.h-4,13,goldbg);
      label(i?L_lowInput:L_highInput,a.cx(),a.cy()-13,selected?amber:gray);
      if(d.value[i]){
        char amount[18];priceText(amount,sizeof(amount),d.value[i],false);
        text(amount,a.cx(),a.cy()+12,white,ui,1);
      }else label(L_off,a.cx(),a.cy()+12,selected?white:gray);
    }
    const Glyph* hint=&L_alertHint;
    if(d.notice==Notice::Digits)hint=&L_digits;
    else if(d.notice==Notice::Range)hint=&L_rangeErr;
    else if(d.notice==Notice::NoWifi)hint=&L_setupFirst;
    else if(d.notice==Notice::Storage)hint=&L_storeErr;
    else if(d.notice==Notice::NoAudio)hint=&L_audioErr;
    label(*hint,(play.x+18)/2,play.cy(),hint==&L_alertHint?gray:rose);
    roundBox(play.x,play.y,play.w,play.h,12,rgb(13,43,39));
    if(d.notice==Notice::Playing)label(L_playing,play.cx(),play.cy(),mint);
    else{
      label(L_icoSound,play.cx()-24,play.cy(),mint);
      label(L_play,play.cx()+13,play.cy(),mint);
    }
    for(int i=0;i<12;i++){
      auto a=zones.key(i);
      if(i==9||i==11){
        label(i==9?L_erase:L_delete,a.cx(),a.cy(),i==9?gray:amber);
      }else{
        roundBox(a.x,a.y,a.w,a.h,13,soft);
        char digit[2]={char(i==10?'0':'1'+i),0};
        text(digit,a.cx(),a.cy(),white,ui,1);
      }
    }
  }
  void setupView(const View& v){
    const bool failed=v.m.state==State::Disconnected;
    label(failed?L_connectErr:L_wifi,mid(),line(48),failed?rose:white);
    label(failed?L_check:L_pairUSB,mid(),line(94),gray);
    if(v.ap){
      label(L_orAP,mid(),line(135),gray);
      roundBox(25,line(157),layout.width()-50,line(126),20,soft);
      text(v.apName,mid(),line(184),amber,ui,1);
      label(L_secret,mid(),line(222),gray);
      text(v.apKey,mid(),line(255),white,ui,1,2);
      label(L_visit,mid(),line(310),gray);
      text("192.168.4.1",mid(),line(349),white,ui,1);
    }else label(L_usb,mid(),line(223),amber);
    label(v.canReturn?L_setupBoot:L_startAgain,mid(),line(400),gray);
  }
  void linkDetails(const View& v) {
    label(L_icoArrowLeft,48,line(40),amber);
    label(L_linkTitle,mid(),line(40),white);
    roundBox(23,line(70),layout.width()-46,line(91),18,soft);
    if(v.wifi){
      bool supported=v.network[0]!=0;
      for(const char *s=v.network;*s;s++)if(*s<32||*s>126)supported=false;
      if(supported&&width(v.network,mini)<=layout.width()-72)
        text(v.network,mid(),line(100),white,width(v.network,ui)<=layout.width()-72?ui:mini,1);
      else label(L_notASCII,mid(),line(100),white);
      char strength[16];snprintf(strength,sizeof(strength),"%d dBm",v.rssi);
      pair(L_signal,strength,mid(),line(133),v.rssi<-78?amber:mint,mini);
    }else label(L_netNo,mid(),line(116),amber);
    label(L_linkStatus,mid(),line(189),dim);
    const Glyph* name[]={&L_tradeRoute,&L_barRoute,&L_tickerRoute,&L_fundRoute};
    for(unsigned i=0;i<4;i++){
      int cy=line(229+42*i),code=v.m.routes[i];
      glyph(*name[i],35,cy-name[i]->h/2,white);
      const Glyph* description=nullptr;
      switch(code){
        case 0:description=&L_netTest;break;
        case 200:description=&L_netSuccess;break;
        case -4:description=&L_netBlocked;break;
        case -7:description=&L_netTimeout;break;
        case -8:description=&L_netCert;break;
        case -9:description=&L_netDNS;break;
        case -10:description=&L_netTLS;break;
        case -11:description=&L_netInvalid;break;
        case -12:description=&L_netOld;break;
        default:if(code<0)description=&L_netFail;
      }
      bool valid=i==0?live(v):i==1?v.m.chartPeriod==v.opt.interval&&recent(v.m.chartMs,v.now,120000):
        i==2?recent(v.m.markMs,v.now,90000):v.m.nextFunding>v.now;
      if(!v.wifi)description=&L_netNo;
      else if(code==200&&!valid)description=&L_netOld;
      Color c=!v.wifi||!code?dim:code==200&&valid?mint:amber;
      if(description)glyph(*description,layout.width()-35-description->w,cy-description->h/2,c);
      else {char str[20];snprintf(str,sizeof(str),"HTTP %d",code);text(str,layout.width()-35,cy,c,mini,2);}
      if(i<3)rect(34,cy+line(21),layout.width()-68,1,soft);
    }
    label(L_linkReturn,mid(),line(409),gray);
  }
  void keypadView(const View& v){
    using pin::Stage;

    const auto& state=v.lock;
    if(state.stage==Stage::Fault){
      label(L_pinFault,mid(),line(194),rose);
      label(L_pinRestart,mid(),line(246),gray);
      return;
    }
    const auto& title=state.stage==Stage::Create?L_pinCreate:state.stage==Stage::Repeat?L_pinRepeat:
      state.stage==Stage::Verify?L_pinVerify:state.stage==Stage::New?(state.voiceEdit?X_newPin:L_pinNew):
      state.stage==Stage::Confirm?(state.voiceEdit?X_again:L_pinConfirm):L_pinEntry;
    const int cyTop=wide()?28:36;
    if(state.retry){
      char sec[8];snprintf(sec,sizeof(sec),"%us",unsigned(state.retry));
      pair(L_pinRetry,sec,mid(),cyTop,amber,mini);
    }else if(state.error==pin::Error::Wrong)label(L_pinWrong,mid(),cyTop,rose);
    else if(state.error==pin::Error::Conflict)label(X_conflict,mid(),cyTop,rose);
    else if(state.error==pin::Error::Mismatch)label(L_pinMismatch,mid(),cyTop,rose);
    else if(state.length){
      for(int i=0;i<4;i++){
        int x=mid()+26*i-39;
        dot(x,cyTop,6,i<state.length?white:rgb(70,82,111));
        if(i>=state.length)dot(x,cyTop,4,black);
      }
    }else label(state.stage==Stage::Locked?K_title:title,mid(),cyTop,white);
    const pin::Grid grid(wide());
    const Glyph* digit[]={&K_0,&K_1,&K_2,&K_3,&K_4,&K_5,&K_6,&K_7,&K_8,&K_9};
    for(int row=0;row<4;row++)for(int col=0;col<3;col++){
      const int x=grid.x+col*grid.sx,y=grid.y+row*grid.sy;
      const int cx=x+grid.w/2,cy=y+grid.h/2;
      const int key=grid.keyAt(cx,cy);
      const bool lit=v.keyFlash==key&&!state.retry;
      if(key<=9){
        const int d=lit?3:0;
        gradient(x+d,y+d,grid.w-2*d,grid.h-2*d,wide()?19:23,
          lit?rgb(160,202,255):rgb(49,63,91),lit?rgb(93,159,247):rgb(32,42,65));
        label(*digit[key],cx,cy,lit?rgb(5,19,40):state.retry?dim:white);
      }else if(!state.retry&&(state.length||(state.changing()&&key==pin::clearKey))){
        const Glyph& action=key==pin::delKey?L_pinBack:state.changing()?L_pinCancel:L_pinClear;
        if(lit)roundBox(x+5,y+6,grid.w-10,grid.h-12,18,rgb(57,87,130));
        label(action,cx,cy,lit?white:rgb(170,191,222));
      }
    }
  }
  void paint(const View& v){
    layout=v.display;
    memset(buf,0,W*H*2);
    if(!v.usable()){if(v.watch())watchFace(v);else keypadView(v);return;}
    // Use a clean surface in landscape instead of covering part of a
    // price, keyboard or network row with a shorter modal.
    if((wide()||v.page==1||v.page==4||v.page==5||v.page==6||v.page==7||v.page==8)&&(v.bootLeft||(v.alarm&&v.page!=2))){
      header(v);
      if(v.bootLeft){
        roundBox(28,88,layout.width()-56,209,23,soft);
        label(L_holdTitle,mid(),132,white);
        char seconds[8];snprintf(seconds,sizeof(seconds),"%us",unsigned(v.bootLeft));
        text(seconds,mid(),176,amber,ui,1);
        roundBox(68,210,layout.width()-136,7,3,rule);
        roundBox(68,210,(layout.width()-136)*(8-v.bootLeft)/8,7,3,amber);
        label(L_holdCancel,mid(),254,gray);
      }else{
        Color c=v.alarm>0?mint:rose;
        roundBox(28,88,layout.width()-56,209,24,c);roundBox(32,92,layout.width()-64,201,20,black);
        label(v.alarm>0?L_upperHit:L_lowerHit,mid(),137,c);
        char amt[28];priceText(amt,sizeof(amt),v.alarm>0?v.opt.upper:v.opt.lower,false);
        text(amt,mid(),193,white,frac,1);
        label(L_confirm,mid(),250,gray);
      }
      return;
    }
    if(v.page==7)assistantPage(v);
    else if(v.page==6)appGrid(v);
    else if(v.page==3)linkDetails(v);
    else if(v.page==2)setupView(v);
    else if(v.page==1)settingsPage(v);
    else if(v.page==4)alertEditor(v);
    else if(v.page==5)facePicker(v);
    else if(v.page==8){
      settings::Layout z(v.display);
      label(L_icoArrowLeft,z.back().cx(),z.back().cy(),amber);
      label(X_ask,mid(),line(103),white);
      label(v.powerNotice==1?X_usb:v.powerNotice==2?X_failed:X_hint,mid(),line(157),v.powerNotice?amber:gray);
      for(int k=0;k<2;k++){
        auto a=z.powerChoice(k==0);
        roundBox(a.x,a.y,a.w,a.h,24,k?soft:rgb(194,45,65));
        label(k?L_pinCancel:X_off,a.cx(),a.cy(),white);
      }
    }
    else home(v);
    if(v.bootLeft){
      rect(0,line(126),layout.width(),line(225),black);
      roundBox(25,line(137),layout.width()-50,line(174),23,soft);
      label(L_holdTitle,mid(),line(168),white);
      char sec[8];snprintf(sec,sizeof(sec),"%us",unsigned(v.bootLeft));
      text(sec,mid(),line(209),amber,ui,1);
      roundBox(55,line(241),layout.width()-110,7,3,rule);
      roundBox(55,line(241),(layout.width()-110)*(8-v.bootLeft)/8,7,3,amber);
      label(L_holdCancel,mid(),line(278),gray);
      return;
    }
    if(v.alarm&&v.page!=2){
      rect(0,line(135),layout.width(),line(192),black);
      roundBox(13,line(143),layout.width()-26,line(157),24,v.alarm>0?mint:rose);
      roundBox(17,line(143)+4,layout.width()-34,line(157)-8,21,black);
      label(v.alarm>0?L_upperHit:L_lowerHit,mid(),line(182),v.alarm>0?mint:rose);
      char price[28];priceText(price,sizeof(price),v.alarm>0?v.opt.upper:v.opt.lower,false);
      text(price,mid(),line(225),white,ui,1);
      label(L_confirm,mid(),line(266),gray);
    }
  }
};
}
}

