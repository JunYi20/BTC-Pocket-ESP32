#pragma once
#include "PinUI.h"

namespace pocket { namespace pin {
inline void wipe(void* data, unsigned n){
  auto p=static_cast<volatile uint8_t*>(data);
  while(n--)*p++=0;
}
constexpr uint8_t maxFailures=5;
constexpr uint32_t waitMs=30000;
// The owner record keeps the existing failure counter for both roles.
// The secondary record is optional and is never used for owner verification.
template<class Store> struct DualStore {
  Store& owner;
  Store& voice;
  Ui& ui;
  bool hasVoice=false;
  bool load(bool& known,uint8_t& failures){
    uint8_t unused=0;
    return owner.load(known,failures)&&voice.load(hasVoice,unused)&&(!hasVoice||known);
  }
  bool setFailures(uint8_t n){return owner.setFailures(n);}
  int check(const uint8_t* digits){
    int a=owner.check(digits);
    int b=hasVoice?voice.check(digits):0;
    if(a<0||b<0||(a&&b))return -1;
    return a?1:(b&&ui.stage==Stage::Locked?2:0);
  }
  int save(const uint8_t* digits){
    bool second=ui.voiceEdit&&ui.stage==Stage::Confirm;
    int other=second?owner.check(digits):(hasVoice?voice.check(digits):0);
    if(other!=0)return other<0?0:-1;
    if(!second)return owner.save(digits);
    if(!voice.save(digits))return 0;
    hasVoice=true;return 1;
  }
};
class Controller {
  uint8_t digits[4]={}, draft[4]={};
  uint8_t failures=0;
  uint32_t blockedAt=0;
  bool known=false, fault=true;
  void reset(Ui& u,Stage stage,Error error=Error::None){
    wipe(digits,4);
    if(stage!=Stage::Repeat&&stage!=Stage::Confirm)wipe(draft,4);
    u.length=0;u.stage=stage;u.error=error;
    if(!u.changing())u.voiceEdit=false;
  }
  void failed(Ui& u){
    fault=true;u.retry=0;reset(u,Stage::Fault);
  }
 public:
  bool configured() const {return known;}
  template<class Store> void start(Ui& u,Store& db,uint32_t now){
    u=Ui{};known=false;failures=0;
    if(!db.load(known,failures)||failures>maxFailures){failed(u);return;}
    fault=false;
    if(failures==maxFailures){blockedAt=now;u.retry=waitMs/1000;}
    sleep(u);
  }
  void sleep(Ui& u){
    reset(u,fault?Stage::Fault:known?Stage::Locked:Stage::Create);
  }
  void beginChange(Ui& u){
    if(u.open()&&known&&!fault)reset(u,Stage::Verify);
  }
  template<class Store> bool tick(Ui& u,uint32_t now,Store& db){
    if(!u.retry||fault)return false;
    uint32_t elapsed=now-blockedAt;
    if(elapsed>=waitMs){
      if(!db.setFailures(0)){failed(u);return true;}
      failures=0;u.retry=0;u.error=Error::None;return true;
    }
    uint8_t left=(waitMs-elapsed+999)/1000;
    if(left==u.retry)return false;
    u.retry=left;return true;
  }
  template<class Store> void press(Ui& u,int x,int y,uint32_t now,Store& db,bool wide=false){
    if(fault||u.open()||u.stage==Stage::Voice||u.retry)return;
    int key=keyAt(x,y,wide);
    if(key<0)return;
    if(key==clearKey){
      if(u.changing())reset(u,Stage::Open);
      else reset(u,known?Stage::Locked:Stage::Create);
      return;
    }
    u.error=Error::None;
    if(key==delKey){
      if(u.length)digits[--u.length]=0;
      return;
    }
    digits[u.length++]=uint8_t('0'+key);
    if(u.length<4)return;
    Stage s=u.stage;
    if(s==Stage::Create||s==Stage::New){
      for(int i=0;i<4;i++)draft[i]=digits[i];
      reset(u,s==Stage::Create?Stage::Repeat:Stage::Confirm);
    }else if(s==Stage::Repeat||s==Stage::Confirm){
      unsigned diff=0;
      for(int i=0;i<4;i++)diff|=draft[i]^digits[i];
      if(diff){reset(u,known?Stage::New:Stage::Create,Error::Mismatch);return;}
      int saved=db.save(digits);
      if(saved<0){reset(u,Stage::New,Error::Conflict);return;}
      if(!saved){failed(u);return;}
      known=true;reset(u,Stage::Open);
    }else if(known&&(s==Stage::Locked||s==Stage::Verify)){
      int result=db.check(digits);
      if(result<0){failed(u);return;}
      if(result==0){
        if(!db.setFailures(++failures)){failed(u);return;}
        reset(u,s,Error::Wrong);
        if(failures==maxFailures){
          blockedAt=now;u.retry=waitMs/1000;
          // After repeated failures even a settings session must re-authenticate.
          reset(u,Stage::Locked);
        }
        return;
      }
      if(failures&&!db.setFailures(0)){failed(u);return;}
      failures=0;reset(u,s==Stage::Verify?Stage::New:result==2?Stage::Voice:Stage::Open);
    }else failed(u);
  }
};
} }

