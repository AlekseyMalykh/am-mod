#define _GNU_SOURCE
#define main fixture_main
#include "check_arrange_flex.c"
#undef main
#define main native_loader_main
#include "check_fx_native.c"
#undef main
#include "src/performance_automation.inc"
static unsigned performance_replay;
uint64_t pt_epoch(void){return 7;}
int pt_arr_auto_armed(void){return 0;}
int am_arrange_playback_automation_position(uint64_t*e,long double*t){*e=7;*t=span.tick;return performance_replay;}
unsigned pt_arr_auto_target_values(uint64_t e,unsigned kind,uint64_t id,long double t,struct am_auto_plugin_value out[AM_AUTO_PLUGIN_LANES]){
 (void)t;assert(e==7&&kind==AM_AUTO_PERFORMANCE);
 if(id==1&&performance_replay){out[0]=(struct am_auto_plugin_value){35,1};return 1;}return 0;
}
struct native_performance_parameter {const void**vtable;float value;unsigned index,sets;};
static float native_performance_get(void*p){return ((struct native_performance_parameter*)p)->value;}
static void native_performance_set(void*p,float v){
 struct native_performance_parameter*parameter=p;parameter->value=v;++parameter->sets;
 FN(0x2506e50,void(*)(void*,unsigned,float))(effect,parameter->index,v);
}
int main(int argc,char**argv){
 assert(argc==2);setbuf(stdout,NULL);load(argv[1]);
 struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};sigaction(SIGSEGV,&sa,NULL);sigaction(SIGILL,&sa,NULL);sigaction(SIGABRT,&sa,NULL);
 assert(fixture_main()==0);
 struct am_arrange_tempo_point points[]={{0,120,AM_TEMPO_STEP},{3840,90,AM_TEMPO_STEP}};
 struct am_arrange_tempo_segment segments[2];assert(am_arrange_tempo_prepare(points,2,segments,2,&plan.tempo));
 phase="real Flex DSP constructor/prepare";
 void*dsp=calloc(1,0x1528);assert(dsp);FN(0xd416c0,void(*)(void*))(dsp);FN(0xd41980,void(*)(void*,float))(dsp,48000.f);
 setup();memcpy(effect+464,&dsp,sizeof dsp);unsigned two=2;memcpy(effect+216,&two,4);memcpy(effect+220,&two,4);
 unsigned presets=FN(0xd43170,unsigned(*)(void*))(dsp);memcpy(effect+1056,&presets,4);printf("REAL Flex patterns %u\n",presets);
 flex_original=FN(0x25070d0,void(*)(void*,void*));
 struct am_arrange_timeline_transport transport;assert(am_arrange_timeline_start(&transport,&plan,3838));
 phase="real Flex master PCM";
 struct am_arrange_tempo_point curve[]={{0,90,AM_TEMPO_LINEAR},{1920,165,AM_TEMPO_LINEAR},
   {3840,75,AM_TEMPO_STEP},{5760,135,AM_TEMPO_STEP}};
 struct am_arrange_tempo_segment ramp_segments[4];
 for(unsigned ramp=0;ramp<2;++ramp){
 if(ramp){
  assert(am_arrange_tempo_prepare(curve,4,ramp_segments,4,&plan.tempo));
  assert(am_arrange_timeline_start(&transport,&plan,0));
 }
 unsigned wraps=0;
 double delta=0,energy=0;
 for(unsigned block=0;block<500;++block){
  assert(am_arrange_timeline_advance(&transport,7,48000,512,&span));
  wraps+=span.wraps;
  FN(0x2506e50,void(*)(void*,int,float))(effect,0,1.f);
  if(block==20){FN(0x2506e50,void(*)(void*,int,float))(effect,52,1.f);}
  for(unsigned c=0;c<2;++c)for(unsigned at=0;at<512;++at){pcm[c][at]=.25f*sinf((float)(block*512+at)*.03f);click_pcm[c][at]=at==19?.8f:0;}
  float before[2][512];memcpy(before,pcm,sizeof before);
  flex_begin(output,512,1);assert(flex.active);flex_process(effect,stock);int result;
  assert(flex_metronome_sum(program+0x78,click,output,&plan,512,&result));flex_end();
  assert(!flex.failed);
  for(unsigned c=0;c<2;++c)for(unsigned at=0;at<512;++at){assert(isfinite(pcm[c][at]));delta+=fabs(pcm[c][at]-before[c][at]-(at==19?.8f:0));energy+=fabs(pcm[c][at]);}
  assert(flex_ptr(effect,16)==&flex.playhead&&!flex.active&&!flex.effect);
 }
 printf("REAL Flex delta %.9f energy %.9f\n",delta,energy);assert(energy>1&&delta>100);
 assert(wraps>0);
 printf("PASS real Flex %s, wraps=%u\n",ramp?"Linear up/down + Step":"Step",wraps);
 }
 phase="native Flex automation gate";
 const void*pv[]={NULL,NULL,(void*)native_performance_get,(void*)native_performance_set};
 struct native_performance_parameter parameters[67];void*pp[67];
 for(unsigned i=0;i<67;++i){parameters[i]=(struct native_performance_parameter){pv,0,i,0};pp[i]=parameters+i;}
 void*array=pp;unsigned count=67;memcpy(effect+272,&array,sizeof array);memcpy(effect+284,&count,4);
 am_performance_apply(effect,1);performance_replay=1;am_performance_apply(effect,1);
 assert(parameters[35].value==1&&parameters[35].sets==1);
 am_performance_apply(effect,1);assert(parameters[35].sets==1);
 performance_replay=0;am_performance_apply(effect,1);assert(!parameters[35].value&&parameters[35].sets==2);
 am_performance_apply(effect,1);assert(!parameters[35].value&&parameters[35].sets==2);
 puts("PASS actual Flex setter automation: paired gate On/Off, unchanged value never retriggers, Stop restores released base");
 FN(0xd414b0,void(*)(void*))(dsp);free(dsp);
 puts("PASS real native Flex DSP: Arrange sum, cursor/tempo/Loop playhead, hot trigger, click bypass, finite PCM, borrowed playhead restored");return 0;
}
