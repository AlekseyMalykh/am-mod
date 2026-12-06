#include "src/arrange_pad_capture.h"
#include <assert.h>
#include <stdio.h>
static unsigned count,pad,key,velocity,down;
static int queue(unsigned k,unsigned p,unsigned v,int d){++count;key=k;pad=p;velocity=v;down=(unsigned)d;return 1;}
static unsigned tuned_pitch;
static int tuned(unsigned k,unsigned p,unsigned v,unsigned pitch,int d){tuned_pitch=pitch;return queue(k,p,v,d);}
int main(void){
 assert(am_arrange_pad_voice(am_arrange_pad_tone(71,12),2,18,93,1,queue,tuned,tuned)&&pad==71&&tuned_pitch==72&&key==2);
 assert(am_arrange_pad_voice(am_arrange_pad_tone(99,-7),2,18,0,0,queue,tuned,tuned)&&pad==18&&!down);
 assert(am_arrange_pad_voice(0x20000u,2,18,93,1,queue,tuned,tuned)&&tuned_pitch==128);
 assert(am_arrange_pad_voice(am_arrange_pad_chops(71,48),6,22,93,1,queue,tuned,tuned)&&pad==71&&tuned_pitch==23&&key==6);
 assert(am_arrange_pad_voice(am_arrange_pad_chops(71,23),2,99,0,0,queue,tuned,tuned)&&pad==99&&!down);
 assert(!am_arrange_pad_chops(128,1)&&!am_arrange_pad_chops(1,0)&&!am_arrange_pad_chops(1,129));
 unsigned unchanged=count;assert(am_arrange_pad_voice(am_arrange_pad_chops(71,4),2,18,93,1,queue,tuned,tuned)&&count==unchanged);
 unchanged=count;assert(am_arrange_pad_voice(0x80000u,2,18,93,1,queue,tuned,tuned)&&count==unchanged);
 assert(am_arrange_pad_tone(128,0)==0x20000u&&am_arrange_pad_tone(1,68)==0x20000u);count=0;

 struct am_arrange_pad_capture state={0};
 assert(!am_arrange_pad_capture(&state,0,0,1,0,0,90,queue)&&!count);
 assert(am_arrange_pad_capture(&state,1,1,1,0,1,73,queue)&&count==1&&pad==17&&key==1&&velocity==73&&down);
 assert(am_arrange_pad_capture(&state,1,7,1,0,1,88,queue)&&count==1); /* repeated Down is not another note */
 assert(am_arrange_pad_capture(&state,1,7,0,1,0,0,queue)&&count==2&&pad==17&&!down&&!state.owned);
 assert(am_arrange_pad_capture(&state,15,7,1,0,1,127,queue)&&pad==127&&velocity==127);
 assert(am_arrange_pad_capture(&state,0,0,1,0,1,0,queue)&&pad==0&&velocity==100&&state.owned==0x8001);
 assert(am_arrange_pad_capture(&state,15,0,0,1,0,0,queue)&&pad==127&&state.owned==1);
 assert(am_arrange_pad_capture(&state,0,7,0,1,0,0,queue)&&pad==0&&!state.owned);
 assert(!am_arrange_pad_capture(&state,16,0,1,0,1,100,queue));
 puts("PASS physical Pads capture: A/B/H banks, exact velocity, zero fallback, duplicate Down suppressed, overlapping pads, releases retain Down bank after UI/source changes, unrelated input passes through");
}
