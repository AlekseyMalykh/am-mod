#include "src/performance_keys.h"
#include "src/control_takeover.h"
#include "src/fader_curve.h"
#include <assert.h>
#include <stdio.h>
static unsigned sounding,ons,offs;static int last_pitch;
static int emit(void*p,unsigned key,const struct am_keys_note*n,int down,int64_t tick){(void)p;assert(key<16&&tick>=0);unsigned bit=1u<<key;
 if(down){assert(!(sounding&bit));sounding|=bit;++ons;last_pitch=n->pitch;}else{assert(sounding&bit);sounding&=~bit;++offs;}return 1;}
int main(void){
 for(unsigned pattern=1;pattern<=7;++pattern){struct am_performance_keys s;am_keys_reset(&s);sounding=ons=offs=0;
  struct am_keys_note chord[]={{67,67,91},{60,60,91},{64,64,91}},shared[]={{64,64,80},{67,67,80},{71,71,80}};
  assert(am_keys_step(&s,0,pattern,240,0,emit,0)&&!ons);
  assert(am_keys_press(&s,0,chord,3,0,emit,0)&&ons==3);
  assert(am_keys_press(&s,1,shared,3,0,emit,0)&&ons==4);
  assert(am_keys_press(&s,1,shared,3,0,emit,0)&&ons==4);
  assert(am_keys_release(&s,0,10,emit,0)&&offs==1); // shared E/G remain held
  assert(am_keys_step(&s,1,pattern,240,20,emit,0));
  assert(__builtin_popcount(sounding)==(pattern==7?3:1));
  unsigned before=ons;assert(am_keys_step(&s,1,pattern,240,21,emit,0)&&ons==before);
  assert(am_keys_step(&s,1,pattern,240,140,emit,0)&&!sounding);
  assert(am_keys_step(&s,1,pattern,240,240,emit,0)&&sounding);
  assert(am_keys_step(&s,0,pattern,240,241,emit,0)&&__builtin_popcount(sounding)==3);
  assert(am_keys_release(&s,1,242,emit,0)&&!sounding&&!s.physical&&ons==offs);
 }
 {struct am_performance_keys s;am_keys_reset(&s);sounding=ons=offs=0;
  struct am_keys_note n={1,60,100};assert(am_keys_step(&s,1,1,240,0,emit,0)&&!ons);
  assert(am_keys_press(&s,0,&n,1,13,emit,0)&&!ons);assert(am_keys_step(&s,1,1,240,13,emit,0)&&ons==1&&last_pitch==60);
  assert(am_keys_step(&s,1,1,120,14,emit,0));assert(am_keys_step(&s,1,1,120,2,emit,0));
  assert(am_keys_release(&s,0,3,emit,0)&&!sounding&&ons==offs);
 }
 for(unsigned curve=0;curve<4;++curve){assert(!isfinite(am_fader_curve_db(curve,0)));float previous=-INFINITY;
  for(unsigned raw=1;raw<=127;++raw){float db=am_fader_curve_db(curve,raw);assert(db>previous);previous=db;assert(fabsf(am_fader_curve_position(curve,db)-raw)<.001f);}
  assert(fabsf(previous-6)<.0001f);
 }
 assert(am_fader_curve_db(3,88)==0&&am_fader_curve_db(3,89)==.125f&&am_fader_curve_db(3,87)==-.125f);
 {struct am_control_takeover a={0};int value=0;
  assert(!am_control_takeover_input(&a,0,1,10,0,-24,24,&value));
  assert(!am_control_takeover_input(&a,0,1,40,0,-24,24,&value));
  assert(am_control_takeover_input(&a,0,1,64,0,-24,24,&value)&&value==0);
  assert(!am_control_takeover_input(&a,0,2,127,0,-2,2,&value)); // new parameter rearms pickup
  assert(!am_control_takeover_input(&a,1,3,90,0,-24,24,&value));
  assert(am_control_takeover_input(&a,1,3,91,0,-24,24,&value)&&value<5&&value>=0);
  assert(am_control_takeover_input(&a,1,3,127,value,-24,24,&value)&&value==24);
  for(unsigned raw=126;raw>=124;--raw)assert(am_control_takeover_input(&a,1,3,raw,value,-24,24,&value));
  assert(value<24); // quantized semitone bins retain fractional Scaled travel
  assert(am_control_takeover_input(&a,2,4,0,0,-2,2,&value)&&value==-2);
  assert(am_control_takeover_input(&a,2,4,127,0,-2,2,&value)&&value==2);
 }
 puts("PASS held-note Arp: seven patterns, NR required, shared chord ownership, exact releases, resume, rates and rewind; four monotonic fader curves and inverse, 0.125 dB near unity; Pickup/Scaled/Jump and context reset");
}
