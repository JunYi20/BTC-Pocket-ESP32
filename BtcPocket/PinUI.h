#pragma once
#include <stdint.h>
namespace pocket { namespace pin {
enum class Stage : uint8_t { Locked, Open, Create, Repeat, Verify, New, Confirm, Fault, Voice };
enum class Error : uint8_t { None, Wrong, Mismatch, Conflict };
// Rendering gets progress only. Never copy the digits into the framebuffer model.
struct Ui {
  Stage stage=Stage::Locked;
  Error error=Error::None;
  uint8_t length=0, retry=0;
  bool voiceEdit=false;
  bool open() const {return stage==Stage::Open;}
  bool changing() const {return stage==Stage::Verify||stage==Stage::New||stage==Stage::Confirm;}
};
constexpr int left=16,top=68,stepX=114,stepY=92,keyW=108,keyH=86;
constexpr int clearKey=10,delKey=11;
struct Grid {
  int x,y,sx,sy,w,h;
  explicit Grid(bool wide):x(wide?23:left),y(wide?54:top),sx(wide?136:stepX),
    sy(wide?76:stepY),w(wide?130:keyW),h(wide?70:keyH){}
  int keyAt(int px,int py) const {
    if(px<x||py<y||px>=x+3*sx||py>=y+4*sy)return -1;
    int dx=px-x,dy=py-y;
    if(dx%sx>=w||dy%sy>=h)return -1;
    const int keys[]={1,2,3,4,5,6,7,8,9,clearKey,0,delKey};
    return keys[dy/sy*3+dx/sx];
  }
};
inline int keyAt(int x,int y,bool wide=false){
  return Grid(wide).keyAt(x,y);
}
} }

