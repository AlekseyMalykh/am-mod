#define MPC_MULTI_INPUT_STAGE1 1
#define MPC_MULTI_INPUT_STAGE2 1
#define MPC_ARRANGE_PCM_TRIAL 1
#include "src/mixer_live.c"
#include <assert.h>
#include "src/arrange_audio_clock.h"
#include <stdio.h>
static unsigned char test_position[88];static unsigned calls,accumulated;static int last_live,fail_player;static double tick_seen,step_seen;
int mixer_live_native_input_position(void*out){memcpy(out,test_position,88);return 1;}
int mixer_live_native_position(uint64_t epoch,void*out,uint64_t*block){(void)epoch;*block=1;memcpy(out,test_position,88);return 1;}
enum mixer_bus_result mixer_buses_accumulate_destination(struct mixer_buses*b,unsigned output,const float*l,const float*r){(void)b;(void)output;(void)l;(void)r;assert(0);return MIXER_BUS_INVALID;}
int source_mixer_render(struct source_mixer*s,struct mixer_buses*b,unsigned n,int live){assert(s==(void*)1&&b==(void*)2&&n==64);last_live=live;return 1;}
enum mixer_bus_result mixer_buses_accumulate(struct mixer_buses*b,unsigned pad,const float*l,const float*r,unsigned channels,unsigned clear){assert(b==(void*)2&&pad==5&&l&&r&&channels==2&&!clear);++accumulated;return MIXER_BUS_OK;}
int arrange_audio_player_render(double tick,double step,unsigned frames,arrange_audio_emit emit,void*user){assert(frames==64);++calls;tick_seen=tick;step_seen=step;if(fail_player)return -1;float pcm[64]={0};return emit(user,5,255,pcm,pcm,frames);}
static void position(unsigned char*p,double bpm,double ppq,unsigned playing){memset(p,0,88);memcpy(p,&bpm,8);memcpy(p+40,&ppq,8);p[56]=(unsigned char)playing;}
int main(void){struct mixer_live live={0};live.source=(void*)1;live.rate=44100;
 position(test_position,120,2,1);assert(render_sources(&live,(void*)2,64)==1&&calls==1&&accumulated==1&&last_live);assert(tick_seen==1920&&fabs(step_seen-120.*960/(60*44100))<1e-12);
 position(test_position,120,2,0);assert(render_sources(&live,(void*)2,64)==1&&calls==1);
 unsigned char offline[88];position(offline,96,4,0);offline_kit_vptr=42;arrange_offline_position=offline;assert(render_sources(&live,(void*)2,64)==1&&calls==2&&!last_live);assert(tick_seen==3840&&fabs(step_seen-96.*960/(60*44100))<1e-12);
 arrange_offline_position=NULL;position(test_position,120,99,1);assert(render_sources(&live,(void*)2,64)==1&&calls==2);
 arrange_offline_position=offline;position(offline,NAN,4,1);assert(render_sources(&live,(void*)2,64)==1&&calls==2);
 position(offline,96,4,0);fail_player=1;assert(!render_sources(&live,(void*)2,64)&&calls==3);
 unsigned char continuous[88];position(offline,128,0,0);
 assert(am_arrange_audio_export_position(continuous,offline,44100,44100*15));arrange_offline_position=continuous;fail_player=0;
 assert(render_sources(&live,(void*)2,64)==1&&tick_seen==30720); /* native tail PPQ reset must not replay WAV start */
 assert(am_arrange_audio_export_position(continuous,offline,44100,44100*18));assert(render_sources(&live,(void*)2,64)==1&&tick_seen==36864);
 position(offline,NAN,0,0);assert(!am_arrange_audio_export_position(continuous,offline,44100,0));
 puts("PASS Arrange PCM clock bridge: live transport gate, native offline PPQ/tempo with stopped live playhead, no live-input spill into export, absent/invalid offline position excluded, player error propagates");return 0;}
