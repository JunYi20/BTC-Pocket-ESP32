void wave(int x,int y,int k,Color c,int frame){
    const int h[]={7,15,24,12,19,10,5};
    for(int j=0;j<7;j++){
      int u=x+(j-3)*k/8,m=h[j]*k/80;
      if(frame){
        // A travelling pulse, with tapered outer bars. No microphone input.
        const int pulse[]={0,1,3,6,10,14,17,18,17,14,10,6,3,1,0,0};
        int scale=3-(j>3?j-3:3-j);
        m=(5+scale*2+pulse[(frame+16-2*j)&15]*(scale+1)/4)*k/80;
      }
      stroke(u,y-m,u,y+m,k/26.f,c);
    }
  }
  // Repaint only the disc interior. The outer rings and labels stay in place.
  int waveInterior(const View& v,bool full=false){
    layout=v.display;
    using voice::Phase;
    const bool talk=v.chat.phase==Phase::Talking, hold=talk||v.chat.phase==Phase::Ready;
    int x=mid(),y=line(hold?133:160);
    int n=hold?(wide()?39:49):(wide()?56:69);
    dot(x,y,full?n-2:n-6,rgb(8,22,37));
    wave(x,y,hold?(wide()?60:75):(wide()?83:104),
      talk?mint:v.chat.phase==Phase::Playing?amber:rgb(99,208,255),v.waveFrame);
    return layout.offset(x,y);
  }
  void assistantPage(const View& v){
    using voice::Phase;
    const auto phase=v.chat.phase;
    const settings::Layout z(v.display);
    auto back=z.back();label(L_icoArrowLeft,back.cx(),back.cy(),amber);
    label(X_title,mid(),back.cy());battery(v,true);
    const bool hold=phase==Phase::Ready||phase==Phase::Talking;
    auto key=hold?z.talkKey():z.voiceKey();
    const bool bind=phase==Phase::Bind;
    const bool talk=phase==Phase::Talking;
    const bool responding=phase==Phase::Playing;
    const Color accent=talk?mint:responding?amber:rgb(99,208,255);
    const Glyph* state=&X_welcome;const Glyph* act=&X_go;const Glyph* caption=&X_privacy;
    switch(phase){
      case Phase::Connecting:state=&X_loading;act=&X_cancel;break;
      case Phase::Checking:state=&X_wait;act=&X_cancel;break;
      case Phase::Ready:state=&X_ready;act=&X_talk;caption=&X_hold;break;
      case Phase::Talking:state=&X_hearing;act=&X_speak;caption=&X_limit;break;
      case Phase::Waiting:state=&X_waiting;act=&X_cancel;caption=&X_end;break;
      case Phase::Playing:state=&X_playing;act=&X_stop;caption=&X_interrupt;break;
      case Phase::Bind:state=&X_support;act=&X_bind;caption=&X_activate;break;
      case Phase::Wifi:state=&X_needWifi;break;
      case Phase::Failed:state=&X_fail;break;
      case Phase::Service:state=&X_service;break;
      case Phase::Audio:state=&X_audio;break;
      case Phase::Memory:state=&X_memory;break;
      case Phase::Protocol:state=&X_protocol;break;
      case Phase::Timeout:state=&X_timeout;break;
      case Phase::Ended:state=&X_timed;break;
      case Phase::NoVoice:state=&X_noVoice;break;
      default:break;
    }
    if(phase>=Phase::Wifi)act=&X_retry;
    if(bind){
      label(X_code,mid(),line(106),gray);
      text(v.chat.code,mid(),line(161),amber,strlen(v.chat.code)>8?frac:num,1);
      text("xiaozhi.me",mid(),line(222),accent,ui,1);
    }else{
      int n=hold?(wide()?39:49):(wide()?56:69),x=mid(),y=line(hold?133:160);
      dot(x,y,n+6,blend(black,accent,2));
      dot(x,y,n,blend(black,accent,5));
      waveInterior(v,true);
    }
    label(*state,mid(),line(hold?211:265),phase>=Phase::Wifi?amber:white);
    label(*caption,mid(),line(hold?248:303),gray);
    roundBox(key.x,key.y,key.w,key.h,hold?38:key.h/2,accent);
    label(*act,key.cx(),key.cy(),black);
  }
