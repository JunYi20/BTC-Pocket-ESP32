// Included inside Panel. Assets are run-length encoded rows, never a full
  // second framebuffer. Mapping at the pixel boundary keeps both rotations equal.
  void art(const uint8_t* src,const Color* lut,int sw,int sh,int x,int y,int w,int h,const uint8_t* alpha=nullptr){
    uint8_t row[368];int oy=0;
    for(int sy=0;sy<sh;sy++){
      for(int i=0;i<sw;){
        int b=*src++,n=(b&127)+1;
        if(b&128)memset(row+i,*src++,n);
        else {memcpy(row+i,src,n);src+=n;}
        i+=n;
      }
      while(oy<h&&oy*sh/h==sy){
        for(int ox=0;ox<w;ox++){
          int sx=ox*sw/w;
          // Preserve the circular sun and moon when the sky fills a wide panel.
          if(sw==368&&w==448){
            if(ox<309)sx=ox*245/309;
            else if(ox<353)sx=245+(ox-309)*56/44;
            else sx=301+(ox-353)*67/95;
          }
          int idx=row[sx];
          int px=x+ox,py=y+oy;
          if(unsigned(px)>=layout.width()||unsigned(py)>=layout.height())continue;
          Color& dest=buf[layout.offset(px,py)];
          dest=alpha?blend(dest,lut[idx],alpha[idx]):lut[idx];
        }
        oy++;
      }
    }
  }
  void scaled(const Glyph& g,int x,int y,int w,int h,Color color){
    for(int j=0;j<h;j++)for(int i=0;i<w;i++){
      int k=(j*g.h/h)*g.w+(i*g.w/w);
      int n=mask[g.off+(k>>1)];n=k&1?n&15:n>>4;
      if(n&&unsigned(x+i)<layout.width()&&unsigned(y+j)<layout.height()){
        Color& dest=buf[layout.offset(x+i,y+j)];dest=blend(dest,color,n);
      }
    }
  }
  void stroke(float x,float y,float x2,float y2,float r,Color color){
    const float dx=x2-x,dy=y2-y,den=dx*dx+dy*dy;
    const int xe=int(fmaxf(x,x2)+r+1),ye=int(fmaxf(y,y2)+r+1);
    for(int j=int(fminf(y,y2)-r-1);j<=ye;j++)for(int i=int(fminf(x,x2)-r-1);i<=xe;i++){
      if(unsigned(i)>=layout.width()||unsigned(j)>=layout.height())continue;
      float t=den?((i-x)*dx+(j-y)*dy)/den:0;t=t<0?0:t>1?1:t;
      float a=i-x-t*dx,b=j-y-t*dy,dist=a*a+b*b;
      if(dist>(r+0.5f)*(r+0.5f))continue;
      Color& dest=buf[layout.offset(i,j)];
      dest=blend(dest,color,int((r+0.5f-sqrtf(dist))*15+0.5f));
    }
  }
  void dot(int x,int y,int r,Color c){stroke(x,y,x,y,r,c);}
  void gradient(int x,int y,int w,int h,int r,Color top,Color bottom){
    for(int i=0;i<h;i++){
      int a=i<r?r-i-1:i>=h-r?i-h+1+r:0;
      int margin=a?r-int(sqrtf(float(r*r-a*a))):0;
      int u=h-1-i;
      auto mix=[&](int shift,int mask){return (((top>>shift)&mask)*u+((bottom>>shift)&mask)*i+(h-1)/2)/(h-1);};
      rect(x+margin,y+i,w-margin*2,1,Color((mix(11,31)<<11)|(mix(5,63)<<5)|mix(0,31)));
    }
  }
  void faceHeader(const View& v,const weather::Clock& t){
    const Glyph* weeks[]={&L_wk0,&L_wk1,&L_wk2,&L_wk3,&L_wk4,&L_wk5,&L_wk6};
    int y=38;
    if(t.valid){
      char b[8];label(*weeks[t.week],55,y,amber);
      snprintf(b,sizeof(b),"%d",t.month);
      int x=text(b,84,y,white,mini);
      label(L_month,x+10,y);snprintf(b,sizeof(b),"%d",t.day);
      x=text(b,x+22,y,white,mini);label(L_date,x+10,y);
    }else label(L_wClock,83,y,gray);
    wifiIcon(v,layout.width()-133,y);battery(v);
  }
  void digits(const weather::Clock& t,int cy,int h){
    const Glyph* digits[]={&L_digit0,&L_digit1,&L_digit2,&L_digit3,&L_digit4,
                          &L_digit5,&L_digit6,&L_digit7,&L_digit8,&L_digit9};
    int n[]={t.h/10,t.h%10,t.m/10,t.m%10},w[4],gap=h*7/96,sep=h*38/96,total=gap*2+sep;
    for(int i=0;i<4;i++){w[i]=(digits[n[i]]->w*h+48)/96;total+=w[i];}
    int x=mid()-total/2;
    for(int i=0;i<4;i++){
      if(i==2){
        dot(x+sep/2,cy-h/5,h/12,amber);dot(x+sep/2,cy+h/5,h/12,amber);x+=sep;
      }
      if(t.valid)scaled(*digits[n[i]],x,cy-h/2,w[i],h,white);
      else roundBox(x+2,cy-h/16,w[i]-4,h/8,h/16,gray);
      x+=w[i]+((i==0||i==2)?gap:0);
    }
  }
  void analog(const weather::Clock& t){
    const int cx=mid(),cy=wide()?151:186,n=wide()?196:264;
    art(dialPixels,dialLut,274,274,cx-n/2,cy-n/2,n,n);
    if(!t.valid){label(L_wClock,cx,cy,gray);return;}
    float k=n/274.f;
    auto hand=[&](float a,int len,int tail,float r,Color c){
      float dx=sinf(a*.017453293f)*k,dy=-cosf(a*.017453293f)*k;
      stroke(cx-dx*tail,cy-dy*tail,cx+dx*len,cy+dy*len,k*r,c);
    };
    hand(t.h%12*30+t.m*.5f+t.s/120.f,69,0,6,white);
    hand(t.m*6+t.s*.1f,104,0,4.6f,white);
    dot(cx,cy,n/28,white);
    hand(t.s*6,123,28,1.2f,amber);
    dot(cx,cy,n/45,amber);dot(cx,cy,2,black);
  }
  void weatherSymbol(int code,bool day,int x,int y,int size){
    int kind=weather::kind(code);
    #define SKY(name) art(name##Pixels,name##Lut,80,80,x-size/2,y-size/2,size,size,name##Alpha)
    if(kind==0){if(day)SKY(sunicon);else SKY(moonicon);}
    else if(kind==1){if(day)SKY(partlyday);else SKY(partlynight);}
    else if(kind==4)SKY(rainicon);
    else if(kind==7)text("?",x,y,gray,ui,1);
    else{
      if(kind!=2)y-=size/9;
      SKY(cloudicon);
      int d=size/6;
      if(kind==3)for(int i=0;i<2;i++)roundBox(x-d*2,y+2*d+i*d/2,d*4,2,1,gray);
      if(kind==5)for(int i=-1;i<=1;i++)dot(x+i*d,y+2*d+(i==0?d/2:0),1+size/35,white);
      if(kind==6){
        stroke(x+d/2,y+d,x-d/2,y+2*d,2,amber);
        stroke(x-d/2,y+2*d,x+d/2,y+2*d,2,amber);
        stroke(x+d/2,y+2*d,x-d/2,y+3*d,2,amber);
      }
    }
    #undef SKY
  }
  void temperature(int x,int y,int t,const Glyph* font,Color c){
    char b[9];snprintf(b,sizeof(b),"%d",t);
    bool big=font==num;int r=big?8:font==frac?6:4;
    int end=text(b,x-(width(b,font)+r*2+4)/2,y,c,font);
    int dy=big?16:font==frac?10:6;
    for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){
      int px=end+r+2+i,py=y-dy+j;
      if(unsigned(px)>=layout.width()||unsigned(py)>=layout.height())continue;
      float distance=fabsf(sqrtf(float(i*i+j*j))-(big?r-2.f:r-1.5f));
      Color& dest=buf[layout.offset(px,py)];
      dest=blend(dest,c,int(((big?2.1f:1.35f)-distance)*15));
    }
  }
  void summary(const View& v,int cy){
    const auto& f=v.forecast;int k=int(weather::localDay(v.now/1000)-weather::localDay(f.first));
    const Glyph* names[]={&L_wx0,&L_wx1,&L_wx2,&L_wx3,&L_wx4,&L_wx5,&L_wx6,&L_wx7};
    const Glyph& word=*names[weather::kind(f.code)];
    const bool small=f.temp<=-10;
    weatherSymbol(f.code,f.day,mid()-122,cy,wide()?66:74);
    temperature(mid()-36,cy+1,f.temp,small?frac:num,white);
    int x=mid()+97-(L_wCity.w+word.w+16)/2;
    label(L_wCity,x+L_wCity.w/2,cy-14);
    dot(x+L_wCity.w+8,cy-14,2,amber);
    label(word,x+L_wCity.w+16+word.w/2,cy-14);
    Color c=rgb(189,213,236);
    label(L_wHigh,mid()+43,cy+17,c);temperature(mid()+75,cy+17,f.high[k],mini,c);
    label(L_wLow,mid()+109,cy+17,c);temperature(mid()+141,cy+17,f.low[k],mini,c);
  }
  void hourly(const View& v,const weather::Clock& t,int cy){
    const auto& f=v.forecast;
    const int offset=f.offset(v.now),gap=wide()?84:67,dy=wide()?24:28;
    for(int i=0;i<5;i++){
      const auto& a=f.hours[offset+i];
      int x=mid()+(i-2)*gap;
      if(i==0)label(L_wNow,x,cy-dy,amber);
      else{
        char b[8];snprintf(b,sizeof(b),"%02d",(t.h+i)%24);
        text(b,x-9,cy-dy,gray,mini,1);label(L_wHour,x+12,cy-dy,gray);
      }
      weatherSymbol(i?a.code:f.code,i?a.day:f.day,x,cy,wide()?29:34);
      temperature(x,cy+dy,i?a.temp:f.temp,mini,white);
    }
  }
  void rings(const View& v,int cy){
    const auto& f=v.forecast;
    const int values[]={f.hours[f.offset(v.now)].rain,f.humidity,f.wind};
    const Color colors[]={rgb(103,203,255),rgb(90,227,199),amber};
    const Glyph* titles[]={&L_wRain,&L_wHum,&L_wWind};
    const int r=wide()?28:33;
    for(int i=0;i<3;i++){
      int x=mid()+(i-1)*(wide()?125:108),y=cy-9,limit=i==2?12:100;
      for(int n=0;n<=100;n++){
        float a=2.3561945f+n*.04712389f;
        dot(x+int(r*cosf(a)),y+int(r*sinf(a)),3,n*limit<values[i]*100?colors[i]:blend(black,colors[i],4));
      }
      char b[8];snprintf(b,sizeof(b),i==2?"%d":"%d%%",values[i]);
      text(b,x-(i==2?8:0),y,white,mini,1);
      if(i==2)label(L_wForce,x+12,y,white);
      label(*titles[i],x,y+r+6,colors[i]);
    }
  }
  void watchFace(const View& v){
    weather::Clock t(v.now);
    const bool fresh=v.forecast.fresh(v.now),w=wide();
    const bool day=fresh?v.forecast.day:t.valid&&t.h>=6&&t.h<18;
    int top=v.weatherTop(),bottom=layout.height()-43;
    if(v.opt.face==1){
      art(day?dayPixels:nightPixels,day?dayLut:nightLut,368,312,0,0,layout.width(),top+10);
      digits(t,w?95:100,w?63:75);
    }else if(v.opt.face==2)analog(t);
    else{
      digits(t,w?100:113,w?78:96);
      gradient(mid()-(w?192:168),top,w?384:336,w?82:106,24,rgb(24,59,95),rgb(11,24,43));
    }
    faceHeader(v,t);
    if(fresh){
      if(v.opt.face==0){
        summary(v,top+(w?41:53));
        if(v.details)rings(v,w?279:346);
        else hourly(v,t,w?279:346);
      }else if(v.details)hourly(v,t,(top+bottom)/2);
      else summary(v,(top+bottom)/2);
    }else{
      int cy=v.opt.face==0?top+(w?41:53):(top+bottom)/2;
      label(L_wCity,mid()-70,cy,white);
      label(!v.wifi?L_wOffline:!t.valid?L_wClock:v.weatherStatus?L_wRetry:L_wLoading,mid()+45,cy,gray);
    }
  }
  void facePicker(const View& v){
    const settings::Layout zones(v.display);
    const auto back=zones.back();label(L_icoArrowLeft,back.cx(),back.cy(),amber);
    if(v.draft.notice==settings::Notice::Storage)label(L_storeErr,mid(),back.cy(),rose);
    else label(L_prefFace,mid(),back.cy());
    battery(v,true);
    const Glyph* titles[]={&L_face0,&L_face1,&L_face2};
    for(int i=0;i<3;i++){
      auto a=zones.style(i);const bool on=i==v.opt.face;
      int x=a.x+54,y=a.cy();
      roundBox(a.x,a.y,a.w,a.h,21,on?amber:soft);
      roundBox(a.x+2,a.y+2,a.w-4,a.h-4,19,on?rgb(43,31,16):soft);
      roundBox(x-35,y-35,70,70,15,black);
      if(i==2)art(dialPixels,dialLut,274,274,x-31,y-31,62,62);
      if(i==2){stroke(x,y,x-12,y-8,2,white);stroke(x,y,x+15,y-11,1.5f,amber);}
      else{
        if(i==1)art(nightPixels,nightLut,368,312,x-33,y-27,66,55);
        text("10:09",x,y-9,white,mini,1);
        if(!i){roundBox(x-27,y+7,54,14,6,rgb(19,43,77));dot(x-15,y+14,4,amber);rect(x-4,y+13,21,2,white);}
      }
      label(*titles[i],x+105,y,on?amber:white);
      int tx=a.x+a.w-37;
      dot(tx,y,14,on?amber:rule);
      if(on){stroke(tx-6,y,tx-1,y+5,2,black);stroke(tx-1,y+5,tx+7,y-5,2,black);}
      else dot(tx,y,12,soft);
    }
  }
  void appGrid(const View& v){
    const settings::Layout z(v.display);
    weather::Clock t(v.now);faceHeader(v,t);
    label(L_apps,mid(),wide()?83:101);
    for(int i=0;i<2;i++){
      auto a=z.app(i);int x=a.cx(),y=a.y+49;
      Color top[]={rgb(255,184,57),rgb(148,169,200),rgb(40,213,232)};
      Color bottom[]={rgb(241,112,10),rgb(51,68,94),rgb(36,79,226)};
      gradient(x-46,y-46,92,92,27,top[i],bottom[i]);
      if(i==1){scaled(L_appGear,x-34,y-34,68,68,white);dot(x,y,7,white);dot(x,y,4,rgb(77,97,128));}
      else scaled(L_appCoin,x-40,y-40,80,80,white);
      if(i)label(L_appSettings,x,a.y+120);
      else text("BTC",x,a.y+120,white,ui,1);
    }
    char b[10];localTime(b,sizeof(b),t.valid?v.now:0,false);
    text(b,mid(),layout.height()-(wide()?46:73),amber,ui,1);
  }
