#pragma once
#include <stdint.h>
#include "Orientation.h"
namespace pocket {
namespace settings {
struct Rect {
  int x,y,w,h;
  bool hit(int px,int py) const {return px>=x&&py>=y&&px<x+w&&py<y+h;}
  int cx() const {return x+w/2;}
  int cy() const {return y+h/2;}
};
enum class Row : int { Timeout, Brightness, Password, Alert, Connection, Face, VoicePin, FaceTime, PowerOff, Count };
constexpr int defaultLight=56, minLight=10, maxLight=100;
constexpr int rowStep=1000, scrollEnd=5*rowStep;
inline int clamp(int value,int low,int high){
  return value<low?low:value>high?high:value;
}
inline int faceDuration(int n){return n==10||n==15||n==30||n==60?n:5;}
inline int nextDuration(int n){return n==5?10:n==10?15:n==15?30:n==30?60:5;}
inline int savedLight(int value){
  return value>=minLight&&value<=maxLight?value:defaultLight;
}
// Zero is reserved for standby. 56% preserves the previous panel setting of 142.
constexpr uint8_t panelValue(int percent){
  return percent<=0?0:uint8_t((percent>=100?100:percent)*255/100);
}
static_assert(panelValue(defaultLight)==142 && panelValue(minLight)>0 && panelValue(100)==255);
enum class Notice : uint8_t { None, Range, Digits, Storage, NoAudio, NoWifi, Playing };
constexpr int erase=10,backspace=11;
struct Layout {
  int width;
  bool wide;
  int scroll;
  explicit Layout(const Geometry& g,int position=0):
    width(g.width()),wide(g.wide()),scroll(clamp(position,0,scrollEnd)){}
  Rect back() const {return {16,wide?5:13,64,wide?48:54};}
  Rect save() const {return {width-95,wide?6:14,72,wide?44:49};}
  // Store row fraction to preserve the current item on rotation.
  int top() const {return wide?59:73;}
  int bottom() const {return wide?353:421;}
  int travel() const {return wide?66:79;}
  int offset() const {
    const int extra=wide?37:41;
    return (scroll*travel()+clamp(scroll-rowStep,0,rowStep)*extra+rowStep/2)/rowStep;
  }
  Rect app(int i) const {
    const int step=wide?78:70;
    if(i!=1&&i!=0)return {0,0,0,0};
    return {width/2+(i==0?-step:step)-53,(wide?114:153),106,139};
  }
  Rect powerChoice(bool yes) const {return {width/2-135,(wide?164:207)+(yes?0:80),270,66};}
  Rect talkKey() const {return {18,wide?235:281,width-36,wide?113:145};}
  bool holdHit(int x,int y) const {return x>=0&&x<width&&y>=talkKey().y-9&&y<(wide?368:448);}
  Rect voiceKey() const {
    return {44,wide?278:340,width-88,wide?62:72};
  }
  Rect style(int i) const {return {24,top()+i*(wide?96:115),width-48,wide?85:102};}
  bool inList(int y) const {return y>=top()&&y<bottom();}
  Rect row(Row item) const {
    const int extra=wide?37:41;
    const int y=top()+int(item)*travel()+(item>Row::Brightness?extra:0)-offset();
    const int pad=clamp(scroll-rowStep,0,rowStep)*extra/rowStep;
    const int add=item<Row::Password?0:clamp((int(item)-2)*2+1,0,7)*pad/8;
    return {24,y+add,width-48,(wide?59:70)+(item==Row::Brightness?extra:0)};
  }
  int trackY() const {
    const auto r=row(Row::Brightness);
    return r.y+r.h-(wide?26:30);
  }
  Rect less() const {return {28,trackY()-23,50,46};}
  Rect more() const {return {width-78,trackY()-23,50,46};}
  Rect slider() const {return {81,trackY()-22,width-162,44};}
  int trackStart() const {return 91;}
  int trackSpan() const {return width-2*trackStart();}
  int thumb(int percent) const {
    return trackStart()+((percent-minLight)*trackSpan()+(maxLight-minLight)/2)/(maxLight-minLight);
  }
  int lightAt(int x) const {
    return minLight+(clamp(x-trackStart(),0,trackSpan())*(maxLight-minLight)+trackSpan()/2)/trackSpan();
  }
  Rect field(int i) const {
    int w=width/2-26;
    return {20+(w+12)*i,wide?58:78,w,wide?57:67};
  }
  Rect preview() const {return {width-117,wide?120:152,97,wide?40:46};}
  Rect key(int index) const {
    int stride=wide?136:110;
    return {(width-3*stride+8)/2+index%3*stride,(wide?166:206)+index/3*(wide?46:56),stride-8,wide?40:49};
  }
  int keyAt(int x,int y) const {
    for(int i=0;i<12;i++)if(key(i).hit(x,y))
      return i<9?i+1:i==9?erase:i==10?0:backspace;
    return -1;
  }
};
inline bool valid(uint32_t lower,uint32_t upper){
  return lower<=999999&&upper<=999999&&(!upper||lower<upper);
}
struct Draft {
  uint32_t value[2]={}; // upper, lower
  int selected=0;
  bool replace=true;
  Notice notice=Notice::None;
  void start(uint32_t lower,uint32_t upper){
    value[0]=upper;value[1]=lower;select(0);
  }
  void select(int index){selected=index;replace=true;notice=Notice::None;}
  void press(int k){
    if(k<0||k>backspace)return;
    auto& v=value[selected];
    notice=Notice::None;
    if(k==erase)v=0;
    else if(k==backspace)v/=10;
    else if(replace)v=uint32_t(k);
    else if(v>=100000){notice=Notice::Digits;return;}
    else v=v*10+uint32_t(k);
    replace=false;
  }
};
} // settings
} // pocket

