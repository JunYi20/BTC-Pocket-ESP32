#pragma once
#include "PerpNetwork.h"
#include "PinController.h"
#include "Portal.h"
namespace pocket {
namespace setupnet {
struct Config {
  uint32_t version=1;
  char ssid[33]={};
  char password[64]={};
  uint32_t low=0,high=0;
};
static Preferences store;
static Config config;
static httpd_handle_t server=nullptr;
static SemaphoreHandle_t changeLock=nullptr;
static bool available=false;
static QueueHandle_t pending=nullptr;
static bool configured=false;
inline void start(){
  changeLock=xSemaphoreCreateMutex();
  pending=xQueueCreate(1,sizeof(uint32_t));
  available=changeLock&&pending&&store.begin("btcperp",false);
  if(!available)return;
  if(store.getBytesLength("settings")==sizeof(Config)){
    Config saved;
    if(store.getBytes("settings",&saved,sizeof(saved))==sizeof(saved)&&
      saved.version==1&&saved.ssid[0]&&saved.ssid[32]==0&&saved.password[63]==0){
      config=saved;
      configured=true;
    }
  }
}
// Local alert edits share the web form's record but never restart the board.
inline bool saveLimits(uint32_t low,uint32_t high){
  if(!available||!configured||!settings::valid(low,high))return false;
  if(xSemaphoreTake(changeLock,pdMS_TO_TICKS(800))!=pdTRUE)return false;
  uint32_t restartAt=0;
  bool ok=xQueuePeek(pending,&restartAt,0)!=pdTRUE;
  if(ok&&(config.low!=low||config.high!=high)){
    Config next=config;
    next.low=low;next.high=high;
    Config saved{};
    ok=store.putBytes("settings",&next,sizeof(next))==sizeof(next)&&
       store.getBytes("settings",&saved,sizeof(saved))==sizeof(saved)&&
       !memcmp(&next,&saved,sizeof(next));
    if(ok){config.low=low;config.high=high;}
    pin::wipe(&next,sizeof(next));pin::wipe(&saved,sizeof(saved));
  }
  xSemaphoreGive(changeLock);return ok;
}
inline int acceptSettings(const char* msg,size_t n) {
  if(!available)return -1;
  if(n==0||n>512)return 0;
  JsonDocument d;
  if(deserializeJson(d,msg,n,DeserializationOption::NestingLimit(2)))return 0;
  JsonString name=d["ssid"].as<JsonString>(), pw=d["pass"].as<JsonString>();
  if(!name||!pw||name.size()>32||pw.size()>63||strlen(name.c_str())!=name.size()||
    strlen(pw.c_str())!=pw.size()||(!name.size()&&pw.size())||(name.size()&&pw.size()<8))return 0;
  if(!name.size()&&d["low"].isNull()&&d["high"].isNull())return 0;
  if(!d["low"].isNull()&&!d["low"].is<uint32_t>())return 0;
  if(!d["high"].isNull()&&!d["high"].is<uint32_t>())return 0;
  if(xSemaphoreTake(changeLock,pdMS_TO_TICKS(800))!=pdTRUE)return -1;
  Config next=config;
  if(name.size()){
    memset(next.ssid,0,sizeof(next.ssid));memset(next.password,0,sizeof(next.password));
    memcpy(next.ssid,name.c_str(),name.size());memcpy(next.password,pw.c_str(),pw.size());
  }
  if(!d["low"].isNull())next.low=d["low"].as<uint32_t>();
  if(!d["high"].isNull())next.high=d["high"].as<uint32_t>();
  int status=0;
  if(next.ssid[0]&&settings::valid(next.low,next.high)){
    status=store.putBytes("settings",&next,sizeof(next))==sizeof(next)?1:-1;
    if(status==1){uint32_t when=millis()+900;xQueueOverwrite(pending,&when);}
  }
  memset(&next,0,sizeof(next));xSemaphoreGive(changeLock);
  return status;
}
inline esp_err_t home(httpd_req_t* req){
  httpd_resp_set_type(req,"text/html; charset=utf-8");
  httpd_resp_set_hdr(req,"Cache-Control","no-store");
  httpd_resp_set_hdr(req,"X-Frame-Options","DENY");
  return httpd_resp_sendstr(req,portalHtml);
}
inline esp_err_t save(httpd_req_t* req) {
  char type[60]={},host[40]={};
  if(httpd_req_get_hdr_value_str(req,"Host",host,sizeof(host))!=ESP_OK ||
     (strcmp(host,"192.168.4.1")&&strcmp(host,"192.168.4.1:80"))||
     httpd_req_get_hdr_value_str(req,"Content-Type",type,sizeof(type))!=ESP_OK ||
     strcmp(type,"application/json")||req->content_len==0||req->content_len>512)
    return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Invalid request");
  char msg[513]={};size_t offset=0;
  while(offset<req->content_len){
    int read=httpd_req_recv(req,msg+offset,req->content_len-offset);
    if(read<=0)return ESP_FAIL;
    offset+=read;
  }
  int ok=acceptSettings(msg,offset);
  memset(msg,0,sizeof(msg));
  if(ok!=1)return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Invalid settings");
  httpd_resp_set_hdr(req,"Cache-Control","no-store");
  return httpd_resp_sendstr(req,"OK");
}
inline void startPortal(View& view) {
  if(server)return;
  const char* alphabet="23456789ABCDEFGHJKMNPQRSTUVWXYZ";
  uint32_t rnd=esp_random();
  snprintf(view.apName,sizeof(view.apName),"BTC-%04X",(unsigned)(rnd&0xffff));
  WiFi.mode(WIFI_AP);
  for(int i=0;i<10;i++)view.apKey[i]=alphabet[esp_random()%strlen(alphabet)];
  view.apKey[10]=0;
  if(!WiFi.softAP(view.apName,view.apKey,6,0,1))return;
  httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
  cfg.max_open_sockets=3;cfg.lru_purge_enable=true;cfg.stack_size=7168;
  cfg.recv_wait_timeout=4;
  if(httpd_start(&server,&cfg)!=ESP_OK){server=nullptr;WiFi.softAPdisconnect(true);return;}
  httpd_uri_t root{};root.uri="/";root.method=HTTP_GET;root.handler=home;
  httpd_uri_t submit{};submit.uri="/save";submit.method=HTTP_POST;submit.handler=save;
  view.ap=httpd_register_uri_handler(server,&root)==ESP_OK&&httpd_register_uri_handler(server,&submit)==ESP_OK;
}
inline void stopPortal(View& view) {
  if(server){httpd_stop(server);server=nullptr;}
  WiFi.softAPdisconnect(true);view.ap=false;
  memset(view.apKey,0,sizeof(view.apKey));
}
} // setupnet
}

