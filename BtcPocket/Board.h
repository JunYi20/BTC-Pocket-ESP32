#pragma once
#include "Screen.h"
#include "Qmi8658.h"
#include "PowerKey.h"
namespace pocket {
namespace board {
constexpr int ADDR_IO=0x20, PMU=0x34;
static Arduino_OLED* lcd=nullptr;
static uint16_t* frame=nullptr;
static uint8_t touch=0;
static bool v2=false,ok=false;
inline bool readReg(uint8_t addr,uint8_t reg,uint8_t* bytes,uint8_t len){
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if(Wire.endTransmission(false)!=0)return false;
  if(Wire.requestFrom(addr,size_t(len))!=len)return false;
  for(int i=0;i<len;i++)bytes[i]=(uint8_t)Wire.read();
  return true;
}
inline bool writeReg(uint8_t addr,uint8_t reg,uint8_t value){
  Wire.beginTransmission(addr);
  Wire.write(reg);Wire.write(value);
  return Wire.endTransmission(true)==0;
}
// AXP2101 IC type, VBUS status, then read-modify-write COMMON_CONFIG.
inline int powerOff(){
  uint8_t id=0,status=0,config=0;
  if(!readReg(PMU,3,&id,1)||id!=0x4a||!readReg(PMU,0,&status,1))return 2;
  if(status&0x20)return 1;
  if(!readReg(PMU,0x10,&config,1))return 2;
  if(writeReg(PMU,0x10,config|1))delay(500);
  return 2; // Still running: leave controls available for a retry.
}
inline bool resetPanel(){
  uint8_t cfg=0xff,out=0xff;
  if(!readReg(ADDR_IO,3,&cfg,1)||!readReg(ADDR_IO,1,&out,1))return false;
  // P0/P1/P2 control the panel. Leave P4 as input for the PWR key.
  if(!writeReg(ADDR_IO,1,out&0xf8)||!writeReg(ADDR_IO,3,(cfg&0xf8)|PowerKey::bit))return false;
  delay(25);
  return writeReg(ADDR_IO,1,out|7);
}
inline bool init() {
  pinMode(0,INPUT_PULLUP);
  pinMode(21,INPUT_PULLUP);
  if(!assets::expand())return false;
  Wire.begin(15,14,400000);
  Wire.setTimeOut(35);
  if(!resetPanel()){Serial.println("BOARD: expander missing");return false;}
  for(int i=0;i<12 && !touch;i++){
    delay(22);
    uint8_t value=0;
    if(readReg(0x15,0x02,&value,1))touch=0x15;
    else if(readReg(0x38,0x02,&value,1))touch=0x38;
  }
  // This unit's factory image uses CO5300. If no touch address responds,
  // the display can still be used with the side BOOT button.
  v2=touch!=0x38;
  if(touch==0x15)writeReg(touch,0xFA,0x40);
  if(touch==0x38)writeReg(touch,0xA5,1);
  auto* bus=new Arduino_ESP32QSPI(12,11,4,5,6,7);
  if(v2)lcd=new Arduino_CO5300(bus,GFX_NOT_DEFINED,0,W,H,16,0,0,0);
  else lcd=new Arduino_SH8601(bus,GFX_NOT_DEFINED,0,W,H);
  if(!lcd||!lcd->begin(40000000)){Serial.println("BOARD: display init failed");return false;}
  frame=(uint16_t*)ps_malloc(size_t(W)*H*2);
  if(!frame){Serial.println("BOARD: no PSRAM framebuffer");return false;}
  lcd->setBrightness(0);lcd->fillScreen(0);
  ok=true;return true;
}
inline void render(const View& v){
  if(!ok||v.asleep)return;
  display::Panel panel(frame);
  panel.paint(v);
  // Full-width even rows respect the display controllers' QSPI alignment.
  for(int y=0;y<H;y+=16)lcd->draw16bitRGBBitmap(0,y,frame+y*W,W,16);
}
inline void renderWave(const View& v){
  if(!ok||v.asleep)return;
  int center=display::Panel(frame).waveInterior(v);
  // All strokes fit within +/-44 px. Keep native coordinates even on QSPI.
  const int x=(center%W-48)&~1,y=(center/W-48)&~1;
  static uint16_t strip[96*8];
  for(int j=0;j<96;j+=8){
    for(int k=0;k<8;k++)memcpy(strip+96*k,frame+(y+j+k)*W+x,96*sizeof(uint16_t));
    lcd->draw16bitRGBBitmap(x,y+j,strip,96,8);
  }
}
inline void brightness(int percent) {
  if(ok)lcd->setBrightness(settings::panelValue(percent));
}
inline void battery(View& v) {
  uint8_t st[2]={},soc=0;
  v.battery=-1;v.charging=false;
  if(!readReg(PMU,0,st,2)||!(st[0]&8))return;
  if(readReg(PMU,0xa4,&soc,1)&&soc<=100)v.battery=soc;
  v.charging=(st[1]>>5)==1;
}
inline bool finger(int& x,int& y){
  uint8_t p[5]={};
  if(!touch||!readReg(touch,2,p,5)||(p[0]&15)!=1)return false;
  x=((p[1]&0x0f)<<8)|p[2];y=((p[3]&0x0f)<<8)|p[4];
  return x<W&&y<H;
}
} // namespace board
}
