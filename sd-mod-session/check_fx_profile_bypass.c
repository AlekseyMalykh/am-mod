/* Real chain + real profiler, deterministic substitute external DSP.
 * No actual plugin timing or performance claim is made by this fixture. */
#include "src/mixer_live_native.c"
#pragma GCC diagnostic push
/* The two production units normally link separately through weak hooks. */
#pragma GCC diagnostic ignored "-Waddress"
#include "src/fx_chain.c"
#pragma GCC diagnostic pop
#include <assert.h>
static unsigned external_calls;
static size_t external_frames;
void am_external_fx_process(void*p,float*pcm,size_t n){
 assert(p==(void*)1);++external_calls;external_frames+=n;
 for(size_t i=0;i<n*2;++i)pcm[i]*=2.f;
}
static uint64_t calls(unsigned kind,unsigned bypass,uint32_t id,size_t*frames){
 uint64_t total=0;*frames=0;
 for(unsigned i=0;i<AM_FX_PROFILE_SLOTS;++i){uint64_t row[7];if(!am_fx_profile_read(i,row))continue;
  unsigned tag=(unsigned)((row[0]>>32)&15);
  if((tag&AM_FX_PROFILE_KIND_MASK)!=kind||!!(tag&AM_FX_PROFILE_BYPASS)!=bypass||(uint32_t)row[0]!=id)continue;
  assert((row[0]>>40)==1&&((row[0]>>36)&15)==0);total+=row[1];*frames+=row[2];
 }
 return total;
}
int main(void){
 struct fx_program p={0};p.count=p.config.count=1;p.stage[0].kind=FX_STAGE_EXTERNAL;
 p.stage[0].external=(void*)1;p.config.stage[0].native_id=UINT32_C(0x58000001);
 dsp_local.active=dsp_local.fx_sample=1;am_fx_profile_scope(1);
 float pcm[1200];for(unsigned i=0;i<1200;++i)pcm[i]=.125f;
 fx_program_process(&p,pcm,600);
 for(unsigned i=0;i<1200;++i)assert(pcm[i]==.25f);
 size_t frames;assert(calls(FX_STAGE_EXTERNAL,0,p.config.stage[0].native_id,&frames)==1&&frames==600);
 p.stage[0].bypass=1;external_calls=0;external_frames=0;
 fx_program_process(&p,pcm,600);
 assert(external_calls==3&&external_frames==600);
 for(unsigned i=0;i<1200;++i)assert(pcm[i]==.25f);
 assert(calls(FX_STAGE_EXTERNAL,1,p.config.stage[0].native_id,&frames)==1&&frames==600);
 assert(calls(FX_STAGE_EXTERNAL,0,p.config.stage[0].native_id,&frames)==1);
 dsp_local.fx_sample=0;fx_program_process(&p,pcm,600);
 assert(calls(FX_STAGE_EXTERNAL,1,p.config.stage[0].native_id,&frames)==1);
 dsp_local.fx_sample=1;p.stage[0].kind=FX_STAGE_NATIVE;p.stage[0].external=NULL;
 fx_program_process(&p,pcm,600);
 assert(calls(FX_STAGE_NATIVE,1,p.config.stage[0].native_id,&frames)==0);
 p.stage[0].kind=FX_STAGE_EQ;p.stage[0].bypass=0;p.config.stage[0].eq.bypass=1;
 struct fx_eq_config eq;fx_eq_default(&eq);eq.bypass=1;assert(fx_eq_init(&p.stage[0].eq,44100,&eq));
 fx_program_process(&p,pcm,600);
 assert(calls(FX_STAGE_EQ,1,0,&frames)==1);
 for(unsigned i=0;i<1200;++i)assert(pcm[i]==.25f);
 uint64_t start=render_now_ns();am_fx_profile_end(0,16,1,600,0,start);
 am_fx_profile_end(0,5,1,600,0,start);am_fx_profile_end(0,0,1,600,0,start);
 unsigned rows=0;for(unsigned i=0;i<AM_FX_PROFILE_SLOTS;++i){uint64_t row[7];rows+=am_fx_profile_read(i,row)!=0;}
 assert(rows==3&&am_fx_profile_dropped()==0);
 puts("PASS external FX active/bypass separate rows, 600-frame scratch chunks preserve dry PCM, sampling gate, skipped native bypass, EQ internal bypass, invalid kinds rejected");
 return 0;
}
