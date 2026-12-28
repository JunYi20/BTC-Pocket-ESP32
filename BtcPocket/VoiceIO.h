#pragma once
// UI owns Wire, codec setup and shutdown. A single higher-priority worker
// feeds I2S until drained or cancelled. It never changes the UI or the codec.
namespace pocket { namespace voice {
static i2s_chan_handle_t rx=nullptr;
static bool receiving=false,playing=false,holding=false;
static uint32_t started=0;
static constexpr uint32_t primeSamples=hz/2;
static Flag pumping{false},stopPump{false},pumpError{false};
static uint32_t initialMs=0,starves=0,maxGap=0;
static bool awakeRadio=false;
static wifi_ps_type_t previousSleep=WIFI_PS_MIN_MODEM;
inline void radio(bool active){
  if(active==awakeRadio)return;
  if(active)previousSleep=WiFi.getSleep();
  bool ok=WiFi.setSleep(active?WIFI_PS_NONE:previousSleep);
  if(ok)awakeRadio=active;
  if(Serial)Serial.printf("XZ:POWER active=%d ok=%d\n",int(active),int(ok));
}
inline void audioPump(void*){
  uint32_t emptyAt=0,drainAt=0,lastProgress=millis();
  bool empty=false,draining=false,refill=false;
  int16_t stereo[320];
  while(!stopPump&&!bus.cancel){
    // Read complete first so the last producer write is visible on this core.
    bool done=bus.complete;
    uint32_t pos=bus.consumed.load(),available=bus.produced.load()-pos;
    uint32_t now=millis();
    if(!available&&done){
      if(!draining){drainAt=now+135;draining=true;}
      if(due(now,drainAt))break;
      vTaskDelay(1);continue;
    }
    if(!available){
      if(!empty){empty=true;emptyAt=now;}
      if(!refill&&now-emptyAt>=100){++starves;refill=true;}
      vTaskDelay(1);continue;
    }
    if(refill&&!done&&available<hz/4){vTaskDelay(1);continue;}
    if(empty){
      uint32_t gap=now-emptyAt;if(gap>maxGap)maxGap=gap;
      empty=refill=false;lastProgress=now;
    }
    const uint32_t n=available>160?160:available;
    for(uint32_t j=0;j<n;j++)stereo[2*j]=stereo[2*j+1]=bus.playback[(pos+j)&(outputSize-1)];
    size_t sent=0;
    auto e=i2s_channel_write(speaker::tx,stereo,4*n,&sent,20);
    if((e!=ESP_OK&&e!=ESP_ERR_TIMEOUT)||sent>4*n||sent%4){pumpError=true;break;}
    if(sent){bus.consumed=pos+sent/4;lastProgress=millis();}
    else if(millis()-lastProgress>=1000){pumpError=true;break;}
    else vTaskDelay(1);
  }
  memset(stereo,0,sizeof(stereo));
  pumping=false;
  vTaskDelete(nullptr);
}
inline void micOff(){
  if(!rx)return;
  speaker::reg(0x0a,0x4c);speaker::reg(0x0e,0xff);
  speaker::reg(0x0d,0xfa);speaker::reg(0x00,0);speaker::reg(0x01,0);
  if(receiving)i2s_channel_disable(rx);
  i2s_del_channel(rx);rx=nullptr;receiving=false;
}
inline bool micOn(){
  if(speaker::active||rx)return false;
  digitalWrite(speaker::amp,LOW);
  i2s_chan_config_t cfg=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO,I2S_ROLE_MASTER);
  cfg.dma_desc_num=10;cfg.dma_frame_num=240;
  if(i2s_new_channel(&cfg,nullptr,&rx)!=ESP_OK)return false;
  i2s_std_config_t fmt{};
  fmt.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(16000);
  fmt.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO);
  fmt.gpio_cfg.mclk=GPIO_NUM_16;fmt.gpio_cfg.bclk=GPIO_NUM_9;
  fmt.gpio_cfg.ws=GPIO_NUM_45;fmt.gpio_cfg.din=GPIO_NUM_10;fmt.gpio_cfg.dout=I2S_GPIO_UNUSED;
  if(i2s_channel_init_std_mode(rx,&fmt)!=ESP_OK||i2s_channel_enable(rx)!=ESP_OK){micOff();return false;}
  receiving=true;
  const uint8_t table[][2]={{0,0x1f},{0,0},{0,0x80},{1,0x3f},
    {2,0},{3,0x10},{4,0x10},{5,0},{6,3},{7,0},{8,0xff},
    {9,0x0c},{0x0a,0x0c},{0x0d,1},{0x0e,2},{0x12,0},{0x13,0x10},
    {0x1c,0x6a},{0x37,8},{0x14,0x1a},{0x16,3},{0x17,0xc8},{0x31,0x60}};
  for(auto& t:table)if(!speaker::reg(t[0],t[1])){micOff();return false;}
  if(!speaker::readEq(0x0a,0x0c)||!speaker::readEq(0x14,0x1a)){micOff();return false;}
  return true;
}
inline void speakerOff(){
  if(!playing)return;
  digitalWrite(speaker::amp,LOW);
  stopPump=true;
  while(pumping)vTaskDelay(1);
  speaker::close();playing=false;
  if(Serial)Serial.printf("XZ:PLAY initial=%u gaps=%u maxGap=%u error=%d\n",unsigned(initialMs),unsigned(starves),unsigned(maxGap),int(bool(pumpError)));
}
inline void halt(View& v,Phase reason=Phase::Idle){
  holding=false;bus.cancel=true;
  micOff();speakerOff();radio(false);
  v.chat={};v.chat.phase=reason;
}
inline void cleanup(){
  if(bus.cancel&&!bus.worker&&!pumping&&bus.samples){
    memset(bus.samples,0,(inputMax+frame)*sizeof(int16_t));free(bus.samples);bus.samples=nullptr;
    if(bus.playback){memset(bus.playback,0,outputSize*sizeof(int16_t));free(bus.playback);bus.playback=nullptr;}
  }
}
inline void startChat(View& v){
  if(!v.wifi||v.now<btcperp::kClockReady){v.chat.phase=Phase::Wifi;return;}
  if(bus.worker)return;
  cleanup();v.chat={};
  if(!bus.identify()||!bus.allocate()){halt(v,Phase::Memory);return;}
  v.chat.phase=Phase::Connecting;
  radio(true);
  bus.worker=true;
  if(xTaskCreatePinnedToCore(task,"xiaozhi",32768,nullptr,1,nullptr,1)!=pdPASS){
    bus.worker=false;halt(v,Phase::Memory);
  }
}
inline void press(View& v){
  switch(v.chat.phase){
    case Phase::Checking:case Phase::Connecting:case Phase::Playing:case Phase::Waiting:
      halt(v);return;
    case Phase::Bind:
      if(bus.worker){v.chat.phase=Phase::Checking;bus.check=true;}
      else startChat(v);
      return;
    case Phase::Ready:
      if(bus.worker&&!bus.cancel&&!holding&&!rx){
        if(!micOn()){halt(v,Phase::Audio);return;}
        bus.captured=0;bus.finish=false;
        v.chat.phase=Phase::Talking;holding=true;started=millis();
      }
      return;
    case Phase::Talking:return;
    default:startChat(v);
  }
}
inline void released(View& v){
  if(!holding)return;
  holding=false;micOff();
  if(bus.captured.load()<3200){
    bus.captured=0;v.chat.phase=Phase::Ready;return;
  }
  bus.finish=true;v.chat.phase=Phase::Waiting;
}
inline void record(View& v){
  static int16_t pcm[480];size_t n=0;
  for(int loop=0;loop<10;loop++){
    auto e=i2s_channel_read(rx,pcm,sizeof(pcm),&n,0);
    if(e!=ESP_OK&&e!=ESP_ERR_TIMEOUT){halt(v,Phase::Audio);return;}
    if(!n)break;
    uint32_t old=bus.captured,pos=old;
    for(int k=0;k<int(n/2)&&pos<inputMax;k+=2)bus.samples[pos++]=pcm[k];
    memset(pcm,0,n);
    bus.captured=pos;
    if(old<3200&&pos>=3200)bus.start=true;
    if(pos>=inputMax)break;
  }
  if(bus.captured.load()>=inputMax||millis()-started>=20000)released(v);
}
inline void play(View& v){
  if(!playing){
    bool done=bus.complete;
    uint32_t available=bus.produced.load()-bus.consumed.load();
    if(!available||(!done&&available<primeSamples)||speaker::active)return;
    if(!speaker::open(10)){speaker::close();halt(v,Phase::Audio);return;}
    initialMs=available/(hz/1000);starves=maxGap=0;
    stopPump=false;pumpError=false;pumping=true;
    playing=true;digitalWrite(speaker::amp,HIGH);
    if(xTaskCreatePinnedToCore(audioPump,"xz-audio",4608,nullptr,4,nullptr,1)!=pdPASS){
      pumping=false;halt(v,Phase::Memory);
    }
    return;
  }
  if(pumping)return;
  if(pumpError){halt(v,Phase::Audio);return;}
  speakerOff();v.chat.phase=Phase::Waiting;bus.drained=true;
}
inline bool service(View& v){
  cleanup();
  if(v.page!=7||v.asleep||!v.usable()||v.alarm||v.bootLeft){
    if(v.chat.phase!=Phase::Idle)halt(v);
    return false;
  }
  Phase before=v.chat.phase;
  if(!bus.cancel&&bus.events){
    Status next;
    if(xQueueReceive(bus.events,&next,0)==pdTRUE){
      if(next.phase>=Phase::Wifi)halt(v,next.phase);
      else v.chat=next;
    }
    if(!v.wifi&&!bus.cancel)halt(v,Phase::Wifi);
    if(holding&&rx)record(v);
    if(v.chat.phase==Phase::Playing)play(v);
  }
  return v.chat.phase!=before;
}
} }
