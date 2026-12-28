#pragma once
#include "VoiceProtocol.h"
#include <atomic>
#include <esp_transport_ssl.h>
#include <esp_transport_ws.h>
#include <esp_mac.h>
#include "esp_opus_enc.h"
#include "esp_opus_dec.h"

namespace pocket { namespace voice {
using Flag=std::atomic<bool>;
constexpr uint32_t inputMax=hz*20, outputSize=1u<<17;
static struct Link {
  QueueHandle_t events=nullptr;
  Flag worker{false},cancel{false},start{false},finish{false},check{false},drained{false},complete{false};
  std::atomic<uint32_t> captured{0},produced{0},consumed{0};
  int16_t* samples=nullptr;
  int16_t* playback=nullptr;
  char device[18]={},client[37]={};
  bool running() const{return !cancel.load();}
  void post(Phase p,const char* c=nullptr){
    if(!running())return;
    Status e;e.phase=p;
    if(digitsOnly(c))strcpy(e.code,c);
    xQueueOverwrite(events,&e);
    if(Serial)Serial.printf("XZ:STATE phase=%u\n",unsigned(p));
  }
  bool allocate(){
    if(!events)events=xQueueCreate(1,sizeof(Status));
    if(!samples)samples=(int16_t*)ps_calloc(inputMax+frame,2);
    if(!playback)playback=(int16_t*)ps_calloc(outputSize,2);
    if(!events||!samples||!playback)return false;
    cancel=false;start=false;finish=false;check=false;drained=false;complete=false;
    captured=produced=consumed=0;xQueueReset(events);return true;
  }
  bool identify(){
    uint8_t m[6],u[16];
    if(!setupnet::available||esp_read_mac(m,ESP_MAC_WIFI_STA)!=ESP_OK)return false;
    snprintf(device,sizeof(device),"%02x:%02x:%02x:%02x:%02x:%02x",m[0],m[1],m[2],m[3],m[4],m[5]);
    auto& db=setupnet::store;
    if(db.getBytesLength("xzId")==16){
      if(db.getBytes("xzId",u,16)!=16)return false;
    }else{
      esp_fill_random(u,16);u[6]=(u[6]&15)|64;u[8]=(u[8]&63)|128;
      if(db.putBytes("xzId",u,16)!=16)return false;
    }
    snprintf(client,sizeof(client),"%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
      u[0],u[1],u[2],u[3],u[4],u[5],u[6],u[7],u[8],u[9],u[10],u[11],u[12],u[13],u[14],u[15]);
    return true;
  }
} bus;
struct Codecs {
  void* en=nullptr;
  void* de=nullptr;
  uint8_t packet[1536];
  int16_t pcm[1920];
  ~Codecs(){if(en)esp_opus_enc_close(en);if(de)esp_opus_dec_close(de);}
  bool init(){
    esp_opus_enc_config_t ec=ESP_OPUS_ENC_CONFIG_DEFAULT();
    ec.sample_rate=hz;ec.channel=1;ec.bitrate=20000;ec.complexity=1;
    ec.frame_duration=ESP_OPUS_ENC_FRAME_DURATION_60_MS;
    esp_opus_dec_cfg_t dc=ESP_OPUS_DEC_CONFIG_DEFAULT();
    // Opus always supports 16 kHz decoded output, even for a 24 kHz source.
    dc.sample_rate=hz;dc.channel=1;dc.enable_plc=false;
    if(esp_opus_enc_open(&ec,sizeof(ec),&en)!=0||esp_opus_dec_open(&dc,sizeof(dc),&de)!=0)return false;
    memset(pcm,0,sizeof(pcm));int n=encode(pcm,0);
    bool ok=n>0&&decode(packet,n)==frame;
    if(ok){esp_opus_enc_reset(en);esp_opus_dec_reset(de);}
    return ok;
  }
  int encode(int16_t* ptr,int h){
    esp_audio_enc_in_frame_t a{};a.buffer=(uint8_t*)ptr;a.len=2*frame;
    esp_audio_enc_out_frame_t b{};b.buffer=packet+h;b.len=sizeof(packet)-h;
    if(esp_opus_enc_process(en,&a,&b)!=0||b.encoded_bytes>1275)return 0;
    return b.encoded_bytes;
  }
  int decode(const uint8_t* ptr,int n){
    esp_audio_dec_in_raw_t a{};a.buffer=const_cast<uint8_t*>(ptr);a.len=n;
    esp_audio_dec_out_frame_t b{};b.buffer=(uint8_t*)pcm;b.len=sizeof(pcm);
    esp_audio_dec_info_t info{};
    if(esp_opus_dec_decode(de,&a,&b,&info)!=0||!b.decoded_size||b.decoded_size>sizeof(pcm))return 0;
    return b.decoded_size/2;
  }
};
struct Session {
  static constexpr int cap=12288;
  char data[cap+1],headers[1850],sid[144]={};
  Target target{};
  int version=1,used=0;
  bool hello=false,up=false,replied=false,waiting=false;
  uint32_t lastRx=0,deadline=0;
  esp_transport_handle_t secure=nullptr,ws=nullptr;
  Codecs codecs;
  Phase err=Phase::Failed;
  ~Session(){
    if(ws){esp_transport_close(ws);esp_transport_destroy(ws);}
    if(secure)esp_transport_destroy(secure);
  }
  bool fail(Phase p){err=p;return false;}
  static esp_err_t httpData(esp_http_client_event_t* ev){
    if(ev->event_id!=HTTP_EVENT_ON_DATA||ev->data_len<=0)return ESP_OK;
    auto s=(Session*)ev->user_data;
    if(s->used<0||ev->data_len>cap-s->used){s->used=-1;return ESP_FAIL;}
    memcpy(s->data+s->used,ev->data,ev->data_len);s->used+=ev->data_len;return ESP_OK;
  }
  int post(bool activate){
    if(!bus.running())return -1;
    used=0;
    esp_http_client_config_t cfg{};
    // Only request Xiaozhi service configuration. No firmware updates, arbitrary
    // redirects, remote settings or remote device-control tools are accepted.
    cfg.url=activate?"https://api.tenclass.net/xiaozhi/ota/activate":"https://api.tenclass.net/xiaozhi/ota/";
    cfg.crt_bundle_attach=esp_crt_bundle_attach;cfg.disable_auto_redirect=true;
    cfg.timeout_ms=activate?12500:10000;cfg.method=HTTP_METHOD_POST;
    cfg.user_data=this;cfg.event_handler=httpData;cfg.user_agent="esp32s3/1.6.4";
    auto h=esp_http_client_init(&cfg);
    if(!h)return -2;
    esp_http_client_set_header(h,"Content-Type","application/json");
    esp_http_client_set_header(h,"Accept-Language","zh-CN");
    esp_http_client_set_header(h,"Accept-Encoding","identity");
    esp_http_client_set_header(h,"Device-Id",bus.device);
    esp_http_client_set_header(h,"Client-Id",bus.client);
    esp_http_client_set_header(h,"Activation-Version","1");
    char req[900]="{}";
    if(!activate)snprintf(req,sizeof(req),
      "{\"version\":2,\"language\":\"zh-CN\",\"flash_size\":16777216,\"mac_address\":\"%s\",\"uuid\":\"%s\","
      "\"chip_model_name\":\"esp32s3\",\"application\":{\"name\":\"btc-pocket\",\"version\":\"1.6.4\",\"idf_version\":\"%s\"},"
      "\"board\":{\"type\":\"generic\",\"name\":\"esp32s3\",\"version\":\"1.0\",\"mac\":\"%s\"},"
      "\"display\":{\"width\":368,\"height\":448,\"monochrome\":false}}",bus.device,bus.client,esp_get_idf_version(),bus.device);
    esp_http_client_set_post_field(h,req,strlen(req));
    esp_err_t res=esp_http_client_perform(h);
    int code=esp_http_client_get_status_code(h);
    if(res!=ESP_OK||used<0||!esp_http_client_is_complete_data_received(h))code=-1;
    esp_http_client_cleanup(h);
    if(Serial)Serial.printf("XZ:HTTP stage=%u status=%d\n",unsigned(activate),code);
    return code;
  }
  bool configure(){
    uint32_t began=millis();
    while(bus.running()){
      int rc=post(false);
      if(rc!=200)return fail(rc<0?Phase::Failed:Phase::Service);
      if(!bus.running())return false;
      char code[13]={};bool activate=false;
      {
        JsonDocument d;
        if(deserializeJson(d,data,used))return fail(Phase::Service);
        auto a=d["activation"];
        const char* c=a["code"]|"";
        if(a["code"].is<unsigned>())snprintf(code,sizeof(code),"%u",a["code"].as<unsigned>());
        else if(digitsOnly(c))strcpy(code,c);
        activate=strlen(a["challenge"]|"")>0;
        if(!*code&&!activate){
          auto w=d["websocket"];
          if(!target.parse(w["url"]|""))return fail(Phase::Protocol);
          if(w["version"].is<int>())version=w["version"].as<int>();
          else if(w["version"].is<const char*>())version=atoi(w["version"].as<const char*>());
          if(prefix(version)<0)return fail(Phase::Protocol);
          const char* token=w["token"]|"";
          if(!headerValue(token,1450))return fail(Phase::Protocol);
          int n=snprintf(headers,sizeof(headers),"Device-Id: %s\r\nClient-Id: %s\r\nProtocol-Version: %d\r\n%s%s%s%s",
            bus.device,bus.client,version,*token?"Authorization: ":"",*token&&!strchr(token,' ')?"Bearer ":"",token,*token?"\r\n":"");
          return n>0&&size_t(n)<sizeof(headers);
        }
      }
      if(!digitsOnly(code))return fail(Phase::Service);
      bus.post(Phase::Bind,code);
      while(bus.running()&&!bus.check.exchange(false)){
        if(millis()-began>180000u)return fail(Phase::Timeout);
        vTaskDelay(pdMS_TO_TICKS(80));
      }
      if(!bus.running())return false;
      if(activate){
        int status=post(true);
        if(status!=200&&status!=202)return fail(Phase::Service);
      }
    }
    return false;
  }
  bool send(int op,const void* ptr,int n){
    if(!bus.running()||!ws)return false;
    return esp_transport_ws_send_raw(ws,ws_transport_opcodes_t(128|op),(const char*)ptr,n,2500)==n;
  }
  bool connect(){
    secure=esp_transport_ssl_init();if(!secure)return fail(Phase::Memory);
    esp_transport_ssl_crt_bundle_attach(secure,esp_crt_bundle_attach);
    ws=esp_transport_ws_init(secure);if(!ws)return fail(Phase::Memory);
    esp_transport_ws_config_t cfg{};
    cfg.ws_path=target.path;cfg.headers=headers;cfg.user_agent="BTC-Pocket/1.6.4";cfg.propagate_control_frames=true;
    if(esp_transport_ws_set_config(ws,&cfg)!=ESP_OK)return fail(Phase::Memory);
    if(esp_transport_connect(ws,target.host,target.port,9000)<0)return false;
    int n=snprintf(data,cap,"{\"type\":\"hello\",\"version\":%d,\"transport\":\"websocket\","
      "\"audio_params\":{\"format\":\"opus\",\"sample_rate\":16000,\"channels\":1,\"frame_duration\":60}}",version);
    lastRx=millis();deadline=lastRx+12000;
    return send(1,data,n);
  }
  bool listen(bool on){
    JsonDocument d;d["type"]="listen";d["session_id"]=sid;d["state"]=on?"start":"stop";
    if(on)d["mode"]="manual";
    char text[384];size_t n=serializeJson(d,text,sizeof(text));
    return n<sizeof(text)&&send(1,text,n);
  }
  bool textFrame(int len){
    JsonDocument d;if(deserializeJson(d,data,len))return fail(Phase::Protocol);
    const char* kind=d["type"]|"";
    if(!strcmp(kind,"hello")){
      if(hello||strcmp(d["transport"]|"","websocket"))return fail(Phase::Protocol);
      const char* id=d["session_id"]|"";
      if(!headerValue(id,sizeof(sid)-1))return fail(Phase::Protocol);
      strcpy(sid,id);
      if(!codecs.init())return fail(Phase::Audio);
      hello=true;bus.post(Phase::Ready);return true;
    }
    if(!strcmp(kind,"error")||!strcmp(kind,"alert"))return fail(Phase::Service);
    if(!strcmp(kind,"goodbye"))return fail(Phase::Ended);
    if(!strcmp(kind,"tts")&&waiting){
      const char* state=d["state"]|"";
      if(!strcmp(state,"stop")){
        waiting=false;
        if(!replied)return fail(Phase::NoVoice);
        bus.complete=true;
      }else deadline=millis()+30000;
    }
    // Transcripts are not retained or logged. No server command execution.
    return true;
  }
  bool audioFrame(int n){
    if(!waiting||!hello||bus.complete)return true;
    const uint8_t* b=(uint8_t*)data;
    if(!strip(b,n,version))return fail(Phase::Protocol);
    int count=codecs.decode(b,n);if(!count)return fail(Phase::Audio);
    uint32_t pos=bus.produced;
    while(bus.running()&&pos-bus.consumed.load()+count>outputSize)vTaskDelay(pdMS_TO_TICKS(10));
    if(!bus.running())return false;
    for(int k=0;k<count;k++)bus.playback[(pos+k)&(outputSize-1)]=codecs.pcm[k];
    bus.produced=pos+count;deadline=millis()+30000;
    if(!replied){replied=true;bus.post(Phase::Playing);}
    return true;
  }
  bool read(){
    int rc=esp_transport_poll_read(ws,up?0:20);
    if(rc<=0)return rc==0;
    int n=esp_transport_read(ws,data,cap,2500);
    if(n<0)return false;
    int op=int(esp_transport_ws_get_read_opcode(ws));
    int total=esp_transport_ws_get_read_payload_len(ws);
    if(total<0||total>cap||n>total||!esp_transport_ws_get_fin_flag(ws))return fail(Phase::Protocol);
    while(n<total){
      int count=esp_transport_read(ws,data+n,total-n,2500);
      if(count<=0)return false;
      n+=count;
    }
    lastRx=millis();
    switch(op){
      case 1:return textFrame(n);
      case 2:return audioFrame(n);
      case 8:return fail(Phase::Ended);
      case 9:return send(10,data,n);
      default:return true;
    }
  }
  bool step(){
    if(bus.drained.exchange(false)){
      bus.complete=false;bus.post(Phase::Ready);
    }
    if(hello&&bus.start.exchange(false)){
      if(waiting||up||bus.complete||!listen(true))return false;
      esp_opus_enc_reset(codecs.en);up=true;sent=0;
    }
    if(up){
      bool done=bus.finish.load();
      uint32_t have=bus.captured.load();
      if(sent+frame<=have||(done&&sent<have)){
        if(sent+frame>have)memset(bus.samples+have,0,2*(sent+frame-have));
        int h=prefix(version),len=codecs.encode(bus.samples+sent,h);
        if(!wrap(codecs.packet,len,version))return fail(Phase::Audio);
        if(!send(2,codecs.packet,len+h))return false;
        memset(bus.samples+sent,0,frame*2);sent+=frame;
      }else if(done){
        if(!listen(false))return false;
        up=false;waiting=true;replied=false;deadline=millis()+25000;
      }else vTaskDelay(pdMS_TO_TICKS(4));
    }
    if(!read())return false;
    if((!hello||waiting)&&due(millis(),deadline))return fail(Phase::Timeout);
    if(hello&&!up&&!waiting&&!bus.complete&&millis()-lastRx>60000)return fail(Phase::Ended);
    return true;
  }
  uint32_t sent=0;
  Phase execute(){
    if(!configure()||!bus.running()||!connect())return err;
    while(bus.running()&&WiFi.status()==WL_CONNECTED&&step()){}
    return WiFi.status()==WL_CONNECTED?err:Phase::Wifi;
  }
};
inline void task(void*){
  auto* mem=ps_calloc(1,sizeof(Session));Phase result=Phase::Memory;
  if(mem){
    Session* s=new(mem) Session;
    result=s->execute();s->~Session();memset(mem,0,sizeof(Session));free(mem);
  }
  if(Serial)Serial.printf("XZ:CLOSE result=%u stack=%u\n",unsigned(result),unsigned(uxTaskGetStackHighWaterMark(nullptr)));
  bus.post(result);bus.worker=false;
  vTaskDelete(nullptr);
}
} }
