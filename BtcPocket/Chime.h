#pragma once
#include <stdint.h>
#include <math.h>
namespace pocket { namespace chime {
constexpr int rate=16000,frames=160;
constexpr int noteFrames=2880,gap=960,lead=480,tail=1120;
constexpr int total=lead+noteFrames*2+gap+tail;
static_assert(total%frames==0,"whole frames");
inline int16_t sample(int i,int zone){
  // Send silence when checking hardware, with the amplifier disabled.
  if(!zone||i<lead)return 0;
  i-=lead;
  const bool second=i>=noteFrames+gap;
  if(second)i-=noteFrames+gap;
  if(i>=noteFrames)return 0;
  float frequency=(second==(zone>0))?1320.f:880.f;
  float envelope=i<160?i/160.f:1.f;
  if(i>=noteFrames-960)envelope=(noteFrames-1-i)/960.f;
  float angle=(6.28318530718f/rate)*frequency*i;
  return int16_t(11000.f*envelope*sinf(angle));
}
inline void block(int16_t* stereo,int offset,int zone){
  for(int i=0;i<frames;i++)stereo[i*2]=stereo[i*2+1]=sample(offset+i,zone);
}
} }

