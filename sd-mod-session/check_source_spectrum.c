#include "src/source_mixer.h"
#include "src/source_channel.h"
#include "src/spectrum_plot.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define N 512u
static float l[N],r[N],re[4096],im[4096],rr[4096],ri[4096];
static struct mixer_fx_monitor packet;
static unsigned offset;
static void run(struct source_mixer*s,struct mixer_buses*d,unsigned source,int signal){
 for(unsigned n=0;n<N;++n){float x=.4f*sinf(6.283185307179586f*440*(offset+n)/48000.f),y=.3f*sinf(6.283185307179586f*3000*(offset+n)/48000.f);
  l[n]=signal==0?0:signal==1?x:signal==2?x:x+y;r[n]=signal==0?x:signal==1?-x:signal==2?x:x+y;
 }offset+=N;
 assert(source_monitor_begin(N));source_monitor_accumulate(source==0?SOURCE_SYNTH:SOURCE_REAR_STEREO,l,r,N,48000);
 assert(mixer_buses_begin(d,N)==MIXER_BUS_OK);assert(source_mixer_render(s,d,N,1));assert(mixer_buses_finish(d,NULL,0)==MIXER_BUS_OK);assert(source_monitor_complete(N)&&source_monitor_end());
}
static float power(const float*mono,const float*right,unsigned hz){
 spectrum_stereo_power(mono,right,4096,re,im,rr,ri);unsigned bin=(unsigned)lroundf(hz*4096.f/48000.f);float result=0;
 for(unsigned k=bin-2;k<=bin+2;++k)result=fmaxf(result,re[k]*re[k]+im[k]*im[k]);
 return result;
}
static struct source_mixer*prepare(struct mixer_project*p,struct mixer_buses**d){enum mixer_bus_result error;*d=mixer_buses_prepare(p,0,48000,N,NULL,&error);assert(*d);struct source_mixer*s=source_mixer_prepare(p,48000,N,NULL,&error);assert(s);return s;}
static void capture(struct source_mixer*s,struct mixer_buses*d,unsigned source,int signal){
 (void)source_mixer_fx_monitor(s,source,0,&packet);
 for(unsigned i=0;i<8;++i)run(s,d,source,signal);
 assert(source_mixer_fx_monitor(s,source,0,&packet));assert(packet.stereo&&packet.channel==source&&packet.slot==0);assert(source==2&&signal==0?packet.input_peak==0:packet.input_peak>.35f);
}
int main(void){
 struct mixer_project p;mixer_defaults(&p);p.source[0].fx.count=1;p.source[0].fx.stage[0].kind=FX_STAGE_EQ;p.source[0].fx.stage[0].eq.count=1;
 p.source[0].fx.stage[0].eq.band[0]=(struct fx_eq_band){1800,0,.707,FX_EQ_HIGH_PASS,1};
 struct mixer_buses*d;struct source_mixer*s=prepare(&p,&d);
 capture(s,d,0,3);float low_in=power(packet.input_pcm,packet.input_right,440),high_in=power(packet.input_pcm,packet.input_right,3000),low_out=power(packet.pcm,packet.output_right,440),high_out=power(packet.pcm,packet.output_right,3000);
 assert(low_in>100&&high_in>100&&low_out<low_in*.02f&&high_out>high_in*.6f);
 capture(s,d,0,0);float right_only=power(packet.input_pcm,packet.input_right,440);assert(right_only>100);
 capture(s,d,0,1);float anti=power(packet.input_pcm,packet.input_right,440);capture(s,d,0,2);float in_phase=power(packet.input_pcm,packet.input_right,440);
 assert(anti>100&&fabsf(anti/in_phase-1)<.01f&&fabsf(right_only/in_phase-.5f)<.01f);
 /* An unread packet from Synth must never be returned as Rear. */
 for(unsigned i=0;i<8;++i)run(s,d,0,3);
 assert(!source_mixer_fx_monitor(s,1,0,&packet));
 for(unsigned i=0;i<8;++i)run(s,d,1,0);
 assert(source_mixer_fx_monitor(s,1,0,&packet));assert(packet.channel==1&&power(packet.input_pcm,packet.input_right,440)>100);
 for(unsigned i=0;i<8;++i){memset(l,0,sizeof l);memset(r,0,sizeof r);assert(source_monitor_begin(N));source_monitor_accumulate(1,l,r,N,48000);assert(mixer_buses_begin(d,N)==MIXER_BUS_OK&&source_mixer_render(s,d,N,1)&&mixer_buses_finish(d,NULL,0)==MIXER_BUS_OK);assert(source_monitor_complete(N)&&source_monitor_end());}
 assert(source_mixer_fx_monitor(s,1,0,&packet)&&packet.input_peak==0);source_mixer_destroy(s);mixer_buses_destroy(d);
 for(unsigned bypass=0;bypass<2;++bypass){mixer_defaults(&p);p.source[0].fx.count=1;p.source[0].fx.stage[0].kind=FX_STAGE_EQ;p.source[0].fx.stage[0].eq.count=1;p.source[0].fx.stage[0].eq.band[0]=(struct fx_eq_band){1800,0,.707,FX_EQ_HIGH_PASS,1};if(bypass)p.source[0].fx_bypass=1;else p.source[0].fx.stage[0].bypass=1;
  s=prepare(&p,&d);capture(s,d,0,2);float input=power(packet.input_pcm,packet.input_right,440),output=power(packet.pcm,packet.output_right,440);assert(fabsf(output/input-1)<.01f);source_mixer_destroy(s);mixer_buses_destroy(d);
 }
 for(unsigned source=2;source<=3;++source){mixer_defaults(&p);p.source_split=1;p.source[source].fx.count=1;p.source[source].fx.stage[0].kind=FX_STAGE_EQ;s=prepare(&p,&d);capture(s,d,source,0);if(source==2)assert(packet.input_peak==0);else assert(power(packet.input_pcm,packet.input_right,440)>100);source_mixer_destroy(s);mixer_buses_destroy(d);}
 puts("PASS source EQ analysis: real pre/post taps and filter response, right-only, anti-phase stereo power, channel/slot isolation, silence, effect/chain bypass and Split L/R");return 0;
}
