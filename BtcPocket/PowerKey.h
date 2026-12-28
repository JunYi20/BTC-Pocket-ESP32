#pragma once
#include <stdint.h>
namespace pocket { namespace board {
inline bool readReg(uint8_t addr,uint8_t reg,uint8_t* bytes,uint8_t len);
// Waveshare EXIO4 is active high on the TCA9554 input port. The PMU owns
// power-on and long-press shutdown. Only a clean short release navigates.
class PowerKey {
  enum class Phase : uint8_t { Blocked, Quiet, Ready, Held, Releasing };
  Phase phase=Phase::Blocked;
  uint32_t edge=0,began=0,last=0;
  int origin=-1;
  bool seenTwice=false;
 public:
  static constexpr uint8_t bit=1u<<4;
  static constexpr uint32_t debounce=25,minimum=30,maximum=700;
  bool healthy=false;
  uint32_t clicks=0;
  void cancel(){phase=Phase::Blocked;}
  bool poll(uint32_t now,int page){
    uint8_t value=0;
    healthy=readReg(0x20,0x00,&value,1);
    if(!healthy||page<0){cancel();return false;}
    if(now-last>250u)cancel();
    last=now;
    if((phase==Phase::Held||phase==Phase::Releasing)&&origin!=page)cancel();
    if(value&bit){
      if(phase==Phase::Blocked||phase==Phase::Quiet){cancel();return false;}
      if(phase==Phase::Ready){
        began=now;origin=page;seenTwice=false;
      }else{
        if(now-began>=maximum){cancel();return false;}
        seenTwice=true;
      }
      phase=Phase::Held;
      return false;
    }
    if(phase==Phase::Blocked){phase=Phase::Quiet;edge=now;}
    if(phase==Phase::Held){phase=Phase::Releasing;edge=now;}
    if(now-edge<debounce)return false;
    bool released=phase==Phase::Releasing;
    phase=Phase::Ready;
    if(!released||!seenTwice||edge-began<minimum||edge-began>=maximum)return false;
    ++clicks;
    return true;
  }
};
static PowerKey powerKey;
} }
