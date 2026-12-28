#pragma once
#include "PinController.h"
#include <nvs.h>
#include <esp_random.h>
#include <mbedtls/pkcs5.h>
extern "C" {
#include <mbedtls/constant_time.h>
}
#include <string.h>

namespace pocket { namespace pin {
class Storage {
  // This record is independent of the existing Wi-Fi/settings format.
  struct Record {
    uint8_t version=1, failures=0;
    uint8_t salt[16]={}, digest[32]={};
  } current;
  static_assert(sizeof(Record)==50,"lock record format");
  nvs_handle_t handle=0;
  const char* key;
  static bool derive(const uint8_t* code,const uint8_t* salt,uint8_t* digest){
    return mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256,code,4,salt,16,10000,32,digest)==0;
  }
  // Known-answer test with non-numeric input. Never writes a test PIN.
  static bool selfTest(){
    const uint8_t salt[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
    const uint8_t input[]={'t','e','s','t'};
    const uint8_t expected[]={0xc5,0xff,0x9a,0x52,0x25,0x12,0x88,0x95,0xe4,0xe8,0x0e,0xd1,0x2c,0xbb,0xe2,0x55,
                              0x9e,0x3e,0x2e,0x3a,0x79,0x63,0xac,0x4a,0x61,0x16,0x93,0x6f,0x95,0xe0,0x1e,0x0f};
    uint8_t out[32];
    return derive(input,salt,out)&&!mbedtls_ct_memcmp(expected,out,32);
  }
  bool commit(const Record& record){
    if(nvs_set_blob(handle,key,&record,sizeof(record))!=ESP_OK||nvs_commit(handle)!=ESP_OK)return false;
    Record copy;
    size_t size=sizeof(copy);
    if(nvs_get_blob(handle,key,&copy,&size)!=ESP_OK||size!=sizeof(copy)||
       mbedtls_ct_memcmp(&record,&copy,size))return false;
    current=copy;return true;
  }
 public:
  explicit Storage(const char* record="lock_v1"):key(record){}
  bool load(bool& known,uint8_t& failures){
    if(!selfTest()||nvs_open("btcperp",NVS_READWRITE,&handle)!=ESP_OK)return false;
    size_t size=sizeof(current);
    auto result=nvs_get_blob(handle,key,&current,&size);
    if(result==ESP_ERR_NVS_NOT_FOUND){known=false;failures=0;return true;}
    if(result!=ESP_OK||size!=sizeof(current)||current.version!=1)return false;
    known=true;failures=current.failures;return true;
  }
  bool save(const uint8_t* code){
    Record next;
    esp_fill_random(next.salt,sizeof(next.salt));
    return derive(code,next.salt,next.digest)&&commit(next);
  }
  int check(const uint8_t* code){
    uint8_t out[32]={};
    int result=derive(code,current.salt,out)?int(!mbedtls_ct_memcmp(out,current.digest,32)):-1;
    wipe(out,sizeof(out));return result;
  }
  bool setFailures(uint8_t n){
    Record next=current;next.failures=n;return commit(next);
  }
};
} }

