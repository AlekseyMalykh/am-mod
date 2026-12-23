#define _POSIX_C_SOURCE 200809L
#include "src/source_mixer.h"
#include "src/source_channel.h"
#include "src/sample_record.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define CAP 512u
static unsigned recording,current_frames;
static FILE*output;
static float input[2][CAP];
int sample_record_audio_begin(unsigned n,unsigned rate){assert(rate==44100);current_frames=n;return recording;}
void sample_record_audio_bind(const void*d){assert(d);}
void sample_record_audio_source(unsigned source,unsigned tap,const float*l,const float*r,float gl,float gr){
 assert(source<4&&tap<=SAMPLE_RECORD_SOURCE_FX&&gl==1&&gr==1);
 if(output){assert(fwrite(l,sizeof(float),current_frames,output)==current_frames);assert(fwrite(r,sizeof(float),current_frames,output)==current_frames);}
}
static double now_us(void){struct timespec t;assert(!clock_gettime(CLOCK_MONOTONIC,&t));return t.tv_sec*1e6+t.tv_nsec/1000.;}
int main(int argc,char**argv){
 assert(argc==4);unsigned mode=(unsigned)atoi(argv[1]);assert(mode<6);int bench=!strcmp(argv[2],"bench");
 if(!bench){output=fopen(argv[3],"wb");assert(output);}
 struct mixer_project p;mixer_defaults(&p);p.source_split=mode==2;
 for(unsigned i=0;i<4;++i){p.source_output[i]=(unsigned char)(i+1);p.source_monitor[i]=mode==0?0:1;}
 if(mode==3||mode==4){p.source[0].fx.count=1;p.source[0].fx.stage[0].kind=FX_STAGE_EQ;fx_eq_default(&p.source[0].fx.stage[0].eq);p.source[0].fx.stage[0].eq.output_db=3;}
 if(mode==4)p.source[0].mix.mute=1;
 enum mixer_bus_result error;struct source_mixer*s=source_mixer_prepare(&p,44100,CAP,NULL,&error);assert(s);
 struct mixer_buses*d=mixer_buses_prepare(&p,0,44100,CAP,NULL,&error);assert(d);
 double elapsed=0;unsigned lengths[]={1,17,128,255,512};unsigned loops=bench?2200:96;
 for(unsigned block=0;block<loops;++block){
  unsigned n=bench?128:lengths[block%5];
  if(mode==5&&block&&block%13==0){
   source_mixer_collect(s);assert(source_mixer_ready_audio(s));struct fx_chain_config previous[9];source_mixer_configs(&p,previous);
   p.source_split^=1;p.source_output[0]=(unsigned char)((block/13)%9);p.source[0].mix.level_db=(block%2)?-17.3f:3.1f;
   p.source[1].mix.mute^=1;p.source[2].mix.pan=(block%2)?-.7f:.45f;
   struct source_mixer_update*u=source_mixer_update_prepare(&p,44100,block,NULL,previous,&error);assert(u&&source_mixer_publish(s,u)==MIXER_BUS_OK);
  }
  for(unsigned i=0;i<n;++i){input[0][i]=((int)((i+block)%19)-9)*.017f;input[1][i]=((int)((i+3*block)%23)-11)*.011f;}
  assert(source_monitor_begin(n));source_monitor_external_monitor(mode!=5||block%23<12);
  source_monitor_accumulate(SOURCE_SYNTH,input[0],input[1],n,44100);source_monitor_accumulate(SOURCE_REAR_STEREO,input[0],input[1],n,44100);
  assert(mixer_buses_begin(d,n)==MIXER_BUS_OK);
  if(mode==5){unsigned bit=block%7<3?1u:0;assert(mixer_buses_synth_solo(d,bit,bit?0:1,block%11,221));}
  recording=!bench&&(mode==0||mode==4||mode==5);
  double start=now_us();assert(source_mixer_render(s,d,n,1));double duration=now_us()-start;
  if(block>=200)elapsed+=duration;
  assert(mixer_buses_finish(d,NULL,0)==MIXER_BUS_OK);assert(source_monitor_complete(n));assert(source_monitor_end());
  if(output)for(unsigned bus=0;bus<10;++bus){struct mixer_pcm_view v;assert(mixer_buses_view(d,bus,&v));
   for(unsigned ch=0;ch<2;++ch)assert(fwrite(v.channel[ch],sizeof(float),n,output)==n);
  }
  source_mixer_collect(s);
 }
 if(output)assert(!fclose(output));
 printf("SOURCE_COST mode=%u mean_us=%.6f\n",mode,elapsed/(loops>200?loops-200:1));
 source_mixer_destroy(s);mixer_buses_destroy(d);return 0;
}
