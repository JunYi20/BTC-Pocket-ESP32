#pragma once
#include "MarketData.h"
#include <esp_tls_errors.h>
namespace pocket {
inline int64_t nowMs() {
  timeval tv{};gettimeofday(&tv,nullptr);
  return int64_t(tv.tv_sec)*1000+tv.tv_usec/1000;
}
inline bool due(uint32_t now,uint32_t target){return int32_t(now-target)>=0;}
struct Request {
  bool enabled=false;
  bool mainOnly=false;
  bool testInternet=false;
  int interval=1;
  uint32_t generation=0;
};
static QueueHandle_t changes=nullptr,results=nullptr;
static int lastHTTP=0;
// On explicit local USB request only. HEAD the vendor wiki for an HTTPS
// comparison without sending configuration or accepting any quote from it.
inline void checkInternet(){
  esp_http_client_config_t cfg{};
  cfg.url="https://www.waveshare.net/wiki/ESP32-S3-Touch-AMOLED-1.8";
  cfg.method=HTTP_METHOD_HEAD;
  cfg.crt_bundle_attach=esp_crt_bundle_attach;
  cfg.disable_auto_redirect=true;
  cfg.timeout_ms=5500;
  auto client=esp_http_client_init(&cfg);
  if(!client)return;
  uint32_t t=millis();
  esp_err_t result=esp_http_client_perform(client);
  int code=esp_http_client_get_status_code(client);
  Serial.printf("NET: control=waveshare elapsed=%lu result=%s http=%d\n",
    (unsigned long)(millis()-t),esp_err_to_name(result),code);
  esp_http_client_cleanup(client);
}
class Service {
 public:
  void close(){if(client){esp_http_client_cleanup(client);client=nullptr;}}
  const char* endpoint="gate";
  char* body=nullptr;
  size_t len=0;
  int get(const char* url) {
    const bool reused=client!=nullptr;
    int code=once(url);
    // A pooled socket may have been closed by the server while idle.
    if(reused&&code==-4&&WiFi.status()==WL_CONNECTED){
      close();code=once(url);
    }
    return code;
  }
  int once(const char* url){
    if(!body)body=(char*)ps_malloc(maxResponse);
    if(!body)return -1;
    if(!client){
      esp_http_client_config_t cfg{};
      cfg.url=url;
      cfg.method=HTTP_METHOD_GET;
      cfg.crt_bundle_attach=esp_crt_bundle_attach;
      cfg.timeout_ms=6500;
      cfg.user_agent="BTC-Pocket/1.6.4";
      cfg.disable_auto_redirect=true;
      cfg.event_handler=onData;
      cfg.user_data=this;
      client=esp_http_client_init(&cfg);
      if(!client)return -2;
      esp_http_client_set_header(client,"Accept","application/json");
      esp_http_client_set_header(client,"Accept-Encoding","identity");
      esp_http_client_set_header(client,"Cache-Control","no-cache");
    } else if(esp_http_client_set_url(client,url)!=ESP_OK){close();return -3;}
    len=0;overflow=false;
    uint32_t started=millis();
    auto res=esp_http_client_perform(client);
    int code=esp_http_client_get_status_code(client);
    if(res!=ESP_OK||overflow||!esp_http_client_is_complete_data_received(client)){
      const uint32_t elapsed=millis()-started;
      int tls=0,flags=0;
      int cause=esp_http_client_get_and_clear_last_tls_error(client,&tls,&flags);
      Serial.printf("NET: endpoint=%s elapsed=%lu result=%s http=%d tls=%d reason=%d flags=%d bytes=%u\n",
        endpoint,(unsigned long)elapsed,esp_err_to_name(res),code,tls,cause,flags,unsigned(len));
      close();
      if(code>=400)return code;
      if(overflow)return -6;
      if(flags||cause==ESP_ERR_MBEDTLS_X509_CRT_PARSE_FAILED)return -8;
      if(cause==ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME)return -9;
      if(tls==80||tls==-80)return -4;
      if(cause==ESP_ERR_MBEDTLS_SSL_HANDSHAKE_FAILED)return -10;
      if(cause==ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT)return -7;
      return elapsed>=6250?-7:-4;
    }
    if(code!=200)close();
    return code;
  }
 private:
  static constexpr size_t maxResponse=10240;
  esp_http_client_handle_t client=nullptr;
  bool overflow=false;
  static esp_err_t onData(esp_http_client_event_t* e){
    if(e->event_id!=HTTP_EVENT_ON_DATA||e->data_len<=0)return ESP_OK;
    Service& self=*static_cast<Service*>(e->user_data);
    size_t size=size_t(e->data_len);
    if(size>maxResponse-self.len){self.overflow=true;return ESP_FAIL;}
    memcpy(self.body+self.len,e->data,size);self.len+=size;return ESP_OK;
  }
};
struct Update {Market data;int code;uint32_t generation;};
inline void requestTask(void*) {
  Service service;
  Request req{};
  Update out{};
  Market& m=out.data;
  const char* names[]={"trades","candles","ticker","contract"};
  uint32_t nextPrice=0,nextBars=0,nextStats=0,nextContract=0,hold=0;
  uint8_t errors=0;
  bool running=false,paused=false;
  for(;;){
    Request next{};
    if(xQueueReceive(changes,&next,req.enabled?pdMS_TO_TICKS(75):portMAX_DELAY)==pdTRUE){
      if(next.interval!=req.interval){
        nextBars=millis();m.plotError=false;m.routes[1]=0;
      }
      if(next.generation!=req.generation||(!req.enabled&&next.enabled)){
        nextPrice=nextBars=nextStats=nextContract=millis();
        if(next.enabled&&!paused){m={};m.state=State::Loading;out.code=0;}
        errors=0;
      }
      req=next;out.generation=req.generation;
    }
    if(!req.enabled||WiFi.status()!=WL_CONNECTED||nowMs()<btcperp::kClockReady){
      if(running){
        service.close();
        free(service.body);service.body=nullptr;service.len=0;
        Serial.printf("BTC:RELEASE buffer=0\n");
      }
      running=false;continue;
    }
    running=true;
    if(req.testInternet){req.testInternet=false;checkInternet();}
    uint32_t ms=millis();
    if(paused){
      if(!due(ms,hold)){
        if(next.enabled)xQueueOverwrite(results,&out);
        continue;
      }
      paused=false;nextPrice=ms;
    }
    int kind=-1;
    char path[148]={};
    const char* url=nullptr;
    if(due(ms,nextPrice)){kind=0;url=btcperp::kPriceUrl;}
    else if(m.state==State::Live&&!req.mainOnly){
      if(due(ms,nextBars)&&req.interval>=0&&req.interval<4){
        kind=1;
        snprintf(path,sizeof(path),btcperp::kCandleUrl,periods[req.interval]);url=path;
      }else if(due(ms,nextStats)){kind=2;url=btcperp::kTickerUrl;}
      else if(due(ms,nextContract)){kind=3;url=btcperp::kContractUrl;}
    }
    if(kind<0)continue;
    uint32_t start=millis();
    int code=service.get(url);
    int64_t now=nowMs();ms=millis();
    bool success=code==200;
    if(code==401||code==403||code==451||code==418||code==429){
      hold=ms+(code==418?86400000u:300000u);paused=true;
      m.state=(code==418||code==429)?State::Limited:State::Error;
      out.code=code;
    }else if(kind==0){
      if(!success)m.state=State::Error;
      else if(!trade(m,service.body,service.len,now)){
        success=false;code=m.state==State::Old?-12:-11;
      }
      if(success)errors=0;
      else if(errors<5)errors++;
      // Start trades requests 3 s apart. Skip missed polls after a slow reply.
      constexpr uint32_t pricePeriod=3000u;
      nextPrice=errors?ms+(3000u<<(errors-1)):
        (ms-start>=pricePeriod?ms:start)+pricePeriod;
      out.code=code;
    }else if(kind==1){
      if(success&&!candles(m,service.body,service.len,req.interval,now))code=-11;
      m.plotError=code!=200;
      nextBars=ms+(m.plotError?12000u:30000u);
    }else if(kind==2){
      if(success&&!ticker(m,service.body,service.len,now))code=-11;
      nextStats=ms+(code==200?20000u:12000u);
    }else if(kind==3){
      if(success&&!schedule(m,service.body,service.len,now))code=-11;
      uint32_t delayMs=code==200?300000u:30000u;
      if(code==200&&m.nextFunding>now&&m.nextFunding-now<delayMs)
        delayMs=uint32_t(m.nextFunding-now)+1000u;
      nextContract=ms+delayMs;
    }
    m.routes[kind]=code;
    Serial.printf("NET: gate=%s code=%d elapsed=%lu state=%d stack=%u\n",names[kind],code,
      (unsigned long)(ms-start),int(m.state),unsigned(uxTaskGetStackHighWaterMark(nullptr)));
    xQueueOverwrite(results,&out);
  }
}
inline bool workerInit(){
  changes=xQueueCreate(1,sizeof(Request));
  results=xQueueCreate(1,sizeof(Update));
  return changes&&results&&xTaskCreatePinnedToCore(requestTask,"perp",16384,nullptr,1,nullptr,0)==pdPASS;
}
}
