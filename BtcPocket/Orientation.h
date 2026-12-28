#pragma once
#include <stdint.h>

namespace pocket {
constexpr int W=368,H=448;
// Named for the way the device is held, viewed from the glass side.
enum class Pose : int8_t { Portrait=0, Left=-1, Right=1 };
struct Geometry {
  Pose pose=Pose::Portrait;
  bool wide() const {return pose!=Pose::Portrait;}
  int width() const {return wide()?H:W;}
  int height() const {return wide()?W:H;}
  // Controller always sends and receives native 368 x 448 coordinates.
  int offset(int x,int y) const {
    if(pose==Pose::Left)return x*W+(W-1-y);
    if(pose==Pose::Right)return (H-1-x)*W+y;
    return y*W+x;
  }
  void toLogical(int& x,int& y) const {
    int px=x;
    if(pose==Pose::Left){x=y;y=W-1-px;}
    else if(pose==Pose::Right){x=H-1-y;y=px;}
  }
  int chartLabelY() const {return wide()?159:184;}
  int chartTop() const {return chartLabelY()+21;}
  int chartBottom() const {return height()-18;}
  bool chartArea(int x,int y) const {
    // Include the range legend but leave the bezel and daily change alone.
    return x>=14&&x<width()-14&&y>=chartLabelY()-11&&y<height()-8;
  }
  bool retryArea(int y) const {return wide()?(y>=161&&y<252):(y>=196&&y<318);}
};

namespace motion {
struct Tilt {
  Pose candidate=Pose::Portrait;
  bool pending=false;
  uint32_t started=0,last=0;
  void reset(){pending=false;}
  // QMI8658 fitted sideways. Its Y axis points to the right of the
  // portrait display (Waveshare's gravity demo uses screen dx = -ay).
  // Use gravity projected onto the glass, not integrated gyro drift.
  bool sample(Geometry& g,uint32_t now,int16_t ax,int16_t ay,int16_t az){
    const float x=ax/8192.f,y=ay/8192.f,z=az/8192.f;
    const float planar=x*x+y*y, mag=planar+z*z;
    if(mag<0.78f*0.78f||mag>1.22f*1.22f||planar<0.40f*0.40f){
      reset();return false;  // flat or moving abruptly
    }
    // sin^2(80 degrees) and sin^2(65 degrees): do not oscillate on an edge.
    Pose goal=g.pose;
    if(y*y>=0.96984631f*planar)goal=y>0?Pose::Left:Pose::Right;
    else if(y*y<=0.82139381f*planar)goal=Pose::Portrait;
    if(goal==g.pose){reset();return false;}
    if(!pending||goal!=candidate||now-last>160u){
      candidate=goal;started=now;pending=true;
    }
    last=now;
    if(now-started<180u)return false;
    g.pose=goal;reset();return true;
  }
};
} // namespace motion
} // namespace pocket

