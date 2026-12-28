#pragma once
#include <driver/i2s_std.h>
#include "Chime.h"
namespace pocket { namespace speaker {
// ESP32-S3-Touch-AMOLED-1.8 V2. DAC playback only. All I2C operations
// stay on the UI task, which also owns touch, battery and orientation.
constexpr uint8_t codec=0x18,amp=46;
static i2s_chan_handle_t tx=nullptr;
static QueueHandle_t done=nullptr;
static bool active=false,healthy=false;
static uint32_t played=0;
static int request=0,queuedAlert=0;
inline bool reg(uint8_t a,uint8_t v){return board::writeReg(codec,a,v);}
inline bool readEq(uint8_t a,uint8_t expected){
  uint8_t v=0;return board::readReg(codec,a,&v,1)&&v==expected;
}
inline void close(){
  digitalWrite(amp,LOW);
  if(tx){
    if(active){
      reg(0x31,0x60);reg(0x32,0);reg(0x12,0x02);
      reg(0x0d,0xfa);reg(0x00,0);reg(0x01,0);
      i2s_channel_disable(tx);
    }
    i2s_del_channel(tx);tx=nullptr;
  }
  active=false;
}
inline bool open(int descriptors=4){
  if(!readEq(0xfd,0x83)||!readEq(0xfe,0x11))return false;
  i2s_chan_config_t channel=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO,I2S_ROLE_MASTER);
  channel.dma_desc_num=descriptors;channel.dma_frame_num=chime::frames;
  channel.auto_clear=true;
  if(i2s_new_channel(&channel,&tx,nullptr)!=ESP_OK)return false;
  i2s_std_config_t fmt{};
  fmt.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(chime::rate);
  fmt.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO);
  fmt.gpio_cfg.mclk=GPIO_NUM_16;fmt.gpio_cfg.bclk=GPIO_NUM_9;
  fmt.gpio_cfg.ws=GPIO_NUM_45;fmt.gpio_cfg.dout=GPIO_NUM_8;
  fmt.gpio_cfg.din=I2S_GPIO_UNUSED;
  if(i2s_channel_init_std_mode(tx,&fmt)!=ESP_OK||i2s_channel_enable(tx)!=ESP_OK)return false;
  active=true;
  // ES8311 slave, external MCLK=256*16 kHz, I2S 16-bit.
  const uint8_t setup[][2]={
    {0x00,0x1f},{0x00,0x00},{0x00,0x80},{0x01,0x3f},
    {0x02,0x00},{0x03,0x10},{0x04,0x10},{0x05,0x00},
    {0x06,0x03},{0x07,0x00},{0x08,0xff},{0x09,0x0c},
    {0x0a,0x4c},{0x0d,0x01},{0x12,0x00},{0x13,0x10},
    {0x37,0x08},{0x32,0xbb},{0x31,0x00}
  };
  for(auto& pair:setup)if(!reg(pair[0],pair[1]))return false;
  return readEq(0x09,0x0c)&&readEq(0x32,0xbb);
}
inline bool send(int16_t* pcm){
  size_t count=0;
  constexpr size_t bytes=chime::frames*2*sizeof(int16_t);
  return i2s_channel_write(tx,pcm,bytes,&count,120)==ESP_OK&&count==bytes;
}
inline void run(void*){
  int16_t pcm[chime::frames*2];
  bool ok=true;
  vTaskDelay(pdMS_TO_TICKS(35));
  digitalWrite(amp,HIGH);
  for(int i=0;i<chime::total;i+=chime::frames){
    chime::block(pcm,i,request);
    if(!send(pcm)){ok=false;break;}
  }
  digitalWrite(amp,LOW);
  xQueueOverwrite(done,&ok);
  vTaskDelete(nullptr);
}
inline void begin(){
  pinMode(amp,OUTPUT);digitalWrite(amp,LOW);
  done=xQueueCreate(1,sizeof(bool));
  int16_t silent[chime::frames*2]={};
  healthy=done&&open()&&send(silent);
  close();
}
inline bool start(int zone){
  request=zone;
  if(open()&&xTaskCreate(run,"chime",4096,nullptr,2,nullptr)==pdPASS)return true;
  healthy=false;close();return false;
}
inline bool tick(){
  bool result=false;
  if(!active||!done||xQueueReceive(done,&result,0)!=pdTRUE)return false;
  close();healthy=result;
  if(result)++played;
  Serial.printf("BTC:CHIME ok=%d count=%lu\n",int(result),(unsigned long)played);
  if(queuedAlert){
    int next=queuedAlert;queuedAlert=0;
    if(start(next))return false;
  }
  return true;
}
inline bool play(int zone,bool preview=false){
  tick();
  if(!done||!zone)return false;
  if(active){
    // A price crossing during a preview still gets its own audible signal.
    // Ignore repeated taps on Preview while playback is in progress.
    if(!preview)queuedAlert=zone;
    return true;
  }
  return start(zone);
}
} }

