#include "src/arrange_flex_position.h"
#include <assert.h>
#include <stdio.h>
#include <stdatomic.h>
#include <stdint.h>
static unsigned mode=1,owned=1,playing=1;
static uint64_t clock_scope=1;
static struct am_arrange_timeline_plan plan;
static struct am_arrange_timeline_span span;
static int native_sum(void*,void*,void*,const void*,unsigned);
static struct {struct {int(*sum)(void*,void*,void*,const void*,unsigned);}route;}ops={{native_sum}};
#include "src/arrange_flex_native.inc"
unsigned music_fx_mode_active(void){return mode;}
int am_arrange_playback_flex_position(unsigned offset,void*out,unsigned*n){
 if(!owned)return 0;
 int result=am_arrange_flex_position(&plan,&span,offset,out,n);
 if(result&&!playing)((unsigned char*)out)[60]=0;
 return result;
}
static unsigned calls;static double seen_ppq[32],seen_bpm[32];static unsigned seen_play[32],seen_frames[32];
static void native_effect(void*object,void*buffer){
 float**pcm=flex_ptr(buffer,16);unsigned n=flex_word(buffer,4);
 struct flex_playhead*p=flex_ptr(object,16);unsigned char pos[88];assert(flex_position_get(p,pos));
 memcpy(seen_ppq+calls,pos+40,8);memcpy(seen_bpm+calls,pos,8);seen_play[calls]=pos[60];seen_frames[calls]=n;++calls;
 for(unsigned i=0;i<n;++i){pcm[0][i]*=.25f;pcm[1][i]*=.25f;}
}
static int native_sum(void*i,void*s,void*d,const void*r,unsigned n){
 (void)i;assert(r);float**from=flex_ptr(s,16),**to=flex_ptr(d,16);
 if(!*((unsigned char*)s+0x128)){
  for(unsigned c=0;c<2;++c)for(unsigned at=0;at<n;++at)to[c][at]+=from[c][at];
  *((unsigned char*)d+0x128)=0;
 }return 1;
}
static unsigned char engine[0x800],metro[0x340],program[0x100],effect[0x428],output[0x130],click[0x130],stock[0x130];
static void*music_clock;
uintptr_t am_arrange_take_click_key(unsigned frames){
 return frames==512?am_flex_click_key(engine,music_clock):0;
}
static float pcm[2][512],click_pcm[2][512],stock_pcm[2][512],*channels[2],*click_channels[2],*stock_channels[2];
static void buffer(void*b,float**channel,unsigned n){unsigned two=2;memset(b,0,0x130);memcpy(b,&two,4);memcpy((char*)b+4,&n,4);memcpy((char*)b+16,&channel,sizeof channel);}
static void setup(void){
 music_clock=output;memcpy(engine+0x788,&music_clock,sizeof music_clock);
 void*p=metro;memcpy(engine+0x748,&p,sizeof p);p=program;memcpy(metro+0x328,&p,sizeof p);
 for(unsigned c=0;c<2;++c){channels[c]=pcm[c];click_channels[c]=click_pcm[c];stock_channels[c]=stock_pcm[c];}
 buffer(output,channels,512);buffer(click,click_channels,512);buffer(stock,stock_channels,512);
 for(unsigned c=0;c<2;++c)for(unsigned n=0;n<512;++n){
  // Distinct Pads, WAV, Synth contribution summed before the master bridge.
  pcm[c][n]=.1f+.2f+.4f;click_pcm[c][n]=n==19?.8f:0;stock_pcm[c][n]=.1f;
 }
 calls=0;void*head=&flex.playhead;memcpy(effect+16,&head,sizeof head);flex_original=native_effect;
}
int main(void){
 struct am_arrange_tempo_point points[]={{0,120,AM_TEMPO_STEP},{3840,90,AM_TEMPO_STEP}};
 struct am_arrange_tempo_segment segments[2];plan=(struct am_arrange_timeline_plan){.epoch=7,.from=0,.to=7680,.rate=48000,.looping=1};
 assert(am_arrange_tempo_prepare(points,2,segments,2,&plan.tempo));
 struct am_arrange_timeline_transport transport;assert(am_arrange_timeline_start(&transport,&plan,7678));
 assert(am_arrange_timeline_advance(&transport,7,48000,512,&span));assert(span.wraps==1);
 setup();
 unsigned char render[0x800]={0};
 uintptr_t wrong=UINT64_C(0x3f8000003f800000);
 memcpy(render+0x748,&wrong,sizeof wrong);
 assert(!am_flex_click_key(render,music_clock));
 assert(!am_flex_click_key(engine,NULL));
 music_clock=NULL;flex_begin(output,512,1);assert(!flex.active);
 setup();flex_begin(output,512,1);assert(flex.active);flex_process(effect,stock);assert(!calls);
 int result;assert(flex_metronome_sum(program+0x78,click,output,&plan,512,&result)&&result==1);
 unsigned silent=0;am_arrange_flex_music(pcm[0],pcm[1],512,&silent);assert(!silent&&calls==2);
 assert(seen_bpm[0]==90&&seen_bpm[1]==120&&seen_ppq[0]>7.99&&seen_ppq[1]<.001);
 assert(seen_frames[0]+seen_frames[1]==512);
 for(unsigned c=0;c<2;++c)for(unsigned n=0;n<512;++n)assert(fabsf(pcm[c][n]-(.7f*.25f+(n==19?.8f:0)))<1e-6f);
 assert(flex_ptr(effect,16)==&flex.playhead);flex_end();assert(!flex.effect&&!flex.active);
 puts("PASS Flex Arrange sum: Pads/WAV/Synth, exact Loop split, native metronome route bypass, playhead restore, pointer expiry");
 // Cursor start and tempo step inside a buffer.
 assert(am_arrange_timeline_start(&transport,&plan,3838));assert(am_arrange_timeline_advance(&transport,7,48000,512,&span));
 setup();flex_begin(output,512,1);flex_process(effect,stock);flex_end();assert(calls==2&&seen_bpm[0]==120&&seen_bpm[1]==90&&seen_ppq[0]>3.99);
 // Re-enter a new callback after stop, then enable/disable Flex during play.
 playing=0;setup();flex_begin(output,512,1);flex_process(effect,stock);flex_end();assert(calls&&seen_play[0]==0);playing=1;
 setup();flex_begin(output,512,1);flex_end();assert(!calls&&fabsf(pcm[0][0]-.7f)<1e-6f);
 setup();flex_begin(output,512,1);flex_process(effect,stock);flex_end();assert(calls==2);
 // Stock, offline and nested calls do not enter the bridge.
 for(unsigned n=0;n<3;++n){setup();mode=n==0?0:1;owned=n==1?0:1;flex_begin(output,512,n!=2);assert(!flex.active);}
 mode=owned=1;setup();flex_begin(output,512,1);clock_scope=0;flex_process(effect,stock);assert(calls==1&&!flex.effect);clock_scope=1;flex_end();
 puts("PASS Flex cursor/tempo/Stop/hot toggle and Stock/offline/nested isolation");return 0;
}
