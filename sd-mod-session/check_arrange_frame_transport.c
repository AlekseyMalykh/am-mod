#include "src/arrange_frame_transport.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static void check_rate(unsigned rate){
 struct am_arrange_frame_plan p={1,3840,11520,120,rate,0};struct am_arrange_frame_transport s={0};struct am_arrange_frame_span b;
 assert(am_arrange_frame_start(&s,&p,3840));uint64_t total=0;unsigned size[]={97,257,511,1024};
 while(s.running){assert(am_arrange_frame_advance(&s,1,rate,size[total%4],&b));assert(b.frames&&b.frame==total&&fabs(b.position-(3840+total*1920./rate))<1e-7);total+=b.frames;}
 assert(total==(uint64_t)rate*4&&b.ended&&b.next_position==11520);assert(!am_arrange_frame_advance(&s,1,rate,256,&b));
 p.looping=1;assert(am_arrange_frame_start(&s,&p,3840));total=0;uint64_t wraps=0;
 while(total<(uint64_t)rate*4){unsigned n=(unsigned)((uint64_t)rate*4-total);if(n>257)n=257;assert(am_arrange_frame_advance(&s,1,rate,n,&b));total+=n;wraps+=b.wraps;}
 assert(wraps==1&&b.next_position==3840&&s.running);am_arrange_frame_stop(&s);assert(!s.running&&!am_arrange_frame_advance(&s,1,rate,256,&b));
}
int main(void){
 check_rate(44100);check_rate(48000);check_rate(96000);
 struct am_arrange_frame_transport a={0},b={0};struct am_arrange_frame_span x,y;
 struct am_arrange_frame_plan p={7,3840,11520,123.456,48000,1};assert(am_arrange_frame_start(&a,&p,3840)&&am_arrange_frame_start(&b,&p,3840));
 uint64_t total=0,wraps=0;for(unsigned i=0;i<50000;++i){unsigned n=97+i%1024;assert(am_arrange_frame_advance(&a,7,48000,n,&x));total+=n;wraps+=x.wraps;}
 uint64_t left=total;while(left){unsigned n=left>8192?8192:(unsigned)left;assert(am_arrange_frame_advance(&b,7,48000,n,&y));left-=n;}
 assert(fabs(x.next_position-y.next_position)<1e-8&&wraps==(uint64_t)floorl((long double)total*p.bpm*16/(48000*7680.L)));
 double before=x.next_position;assert(am_arrange_frame_tempo(&a,90));assert(am_arrange_frame_advance(&a,7,48000,256,&x)&&fabs(x.position-before)<1e-8);
 assert(am_arrange_frame_seek(&a,5000));assert(am_arrange_frame_advance(&a,7,48000,256,&x)&&x.position==5000);
 struct am_arrange_frame_transport saved=a;struct am_arrange_frame_plan bad=p;bad.bpm=NAN;assert(!am_arrange_frame_start(&a,&bad,3840)&&!memcmp(&a,&saved,sizeof a));assert(!am_arrange_frame_tempo(&a,0));assert(!am_arrange_frame_seek(&a,0));
 assert(!am_arrange_frame_advance(&a,8,48000,256,&x)&&a.fault==AM_FRAME_EPOCH&&!a.running);
 assert(am_arrange_frame_start(&a,&p,3840));assert(!am_arrange_frame_advance(&a,7,44100,256,&x)&&a.fault==AM_FRAME_RATE&&!a.running);
 assert(am_arrange_frame_start(&a,&p,3840));a.frames=UINT64_MAX;assert(!am_arrange_frame_advance(&a,7,48000,256,&x)&&a.fault==AM_FRAME_OVERFLOW);
 puts("PASS independent frame transport: exact 44.1/48/96kHz ends and loops, long fractional-tempo partition invariance, tempo/seek continuity, stale project/rate/overflow refusal; no native clock or Sequence");
}
