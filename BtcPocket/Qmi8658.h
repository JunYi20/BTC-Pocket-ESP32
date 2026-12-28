#pragma once
#include "Orientation.h"

namespace pocket { namespace board {
// Implemented by Board.h, on the existing display/touch I2C bus.
inline bool readReg(uint8_t addr,uint8_t reg,uint8_t* bytes,uint8_t len);
inline bool writeReg(uint8_t addr,uint8_t reg,uint8_t value);

class Qmi8658 {
  static constexpr uint8_t id=0x00,ctrl1=0x02,ctrl2=0x03,ctrl5=0x06,ctrl7=0x08;
  static constexpr uint8_t status=0x2e,accelData=0x35;
  uint8_t address=0;
  bool on=false,sampled=false;
  uint32_t lastPoll=0,lastGood=0,lastProbe=0;
  bool tried=false;
  motion::Tilt tilt;
  bool configure(uint32_t ms){
    if(tried&&ms-lastProbe<3500u)return false;
    tried=true;lastProbe=ms;
    for(int i=0;i<2;i++){
      uint8_t a=i?0x6a:0x6b,who=0;
      if(!readReg(a,id,&who,1)||who!=0x05)continue;
      // Register auto-increment, little-endian data, +/-4 g, 62.5 Hz
      // with the accelerometer low-pass filter. Leave the gyro off.
      if(!writeReg(a,ctrl7,0)||!writeReg(a,ctrl1,0x40)||
         !writeReg(a,ctrl2,0x17)||!writeReg(a,ctrl5,0x03))continue;
      uint8_t verify=0;
      if(!readReg(a,ctrl2,&verify,1)||verify!=0x17)continue;
      address=a;return true;
    }
    return false;
  }
  void forget(uint32_t ms){
    if(address)writeReg(address,ctrl7,0);
    address=0;sampled=on=false;lastProbe=ms;tilt.reset();
  }
  static int16_t value(const uint8_t* b){return int16_t(uint16_t(b[1])<<8|b[0]);}
 public:
  uint32_t samples=0;
  bool available() const {return sampled;}
  void pause(){
    tilt.reset();
    if(on&&!writeReg(address,ctrl7,0)){address=0;sampled=false;tried=false;}
    on=false;
  }
  bool poll(Geometry& g,uint32_t ms,bool touching){
    if(touching){tilt.reset();return false;}
    if(!address&&!configure(ms))return false;
    if(!on){
      if(!writeReg(address,ctrl7,1)){forget(ms);return false;}
      on=true;lastGood=lastPoll=ms;return false;
    }
    if(ms-lastPoll<50u)return false;
    lastPoll=ms;
    uint8_t flag=0,data[6];
    if(!readReg(address,status,&flag,1)||!(flag&1)||!readReg(address,accelData,data,6)){
      tilt.reset();
      if(ms-lastGood>=650u)forget(ms);
      return false;
    }
    int16_t ax=value(data),ay=value(data+2),az=value(data+4);
    if((ax==0&&ay==0&&az==0)||(ax==-1&&ay==-1&&az==-1)){
      tilt.reset();if(ms-lastGood>=650u)forget(ms);return false;
    }
    lastGood=ms;sampled=true;samples++;
    return tilt.sample(g,ms,ax,ay,az);
  }
};
static Qmi8658 motionSensor;
} }

