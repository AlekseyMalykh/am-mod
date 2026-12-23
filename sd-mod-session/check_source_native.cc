/* The production input callback, with deterministic audio/engine fixtures.
 * This verifies handoff ordering and recording isolation, not a physical ADC. */
#include "src/rear_native.cc"
#include <cassert>
static unsigned selected_mode=1,physical_mode=REAR_STEREO;
static float input_pcm[2][8192],output_pcm[2][8192];
static unsigned synth_calls,original_calls,capture_calls;
static bool throw_before_mix;
extern "C" unsigned music_fx_mode_active(void){return 1;}
extern "C" unsigned input_fx_mode(void){return selected_mode;}
extern "C" int input_fx_audio(void*,unsigned){return 1;}
extern "C" void am_synth_render_add(float*l,float*r,unsigned n){++synth_calls;for(unsigned i=0;i<n;++i){l[i]=.125f;r[i]=.25f;}}
extern "C" unsigned rear_setting(unsigned,unsigned field){return field==REAR_MODE?physical_mode:field==REAR_ENABLED?1:0;}
extern "C" void rear_audio_process_prepared(const float*l,const float*r,float*,float*,unsigned,unsigned,int,int){++capture_calls;assert(l[0]==.25f&&r[0]==-.5f);}
extern "C" void rear_mix_prepare(const float*,const float*,float*,float*,unsigned,unsigned){}
extern "C" unsigned rear_record_state(void){return REAR_IDLE;}
static void*original_fixture(void*,void*,void*buffer){
 ++original_calls;float**p=FIELD(buffer,0x10,float**);unsigned frames=(unsigned)FIELD(buffer,4,int);
 assert(p[0][0]==(selected_mode==2?.125f:.25f));assert(p[1][0]==(selected_mode==2?.25f:-.5f));
 if(throw_before_mix)throw 1;
 assert(source_monitor_external_audible()==(selected_mode!=2));
 /* Simulate the live engine accumulating sources before its Master processing. */
 std::memset(output_pcm,0,sizeof output_pcm);assert(source_monitor_mix(output_pcm[0],output_pcm[1],frames,1));
 assert(!source_monitor_mix(output_pcm[0],output_pcm[1],frames,0));
 return buffer;
}
int main(){
 alignas(16) unsigned char buffer[0x130]{};float*p[2]={input_pcm[0],input_pcm[1]};
 FIELD(buffer,0,int)=2;FIELD(buffer,4,int)=8192;FIELD(buffer,0x10,float**)=p;
 input_active.store(1);source_channel_reset();
 for(unsigned pass=0;pass<4;++pass){selected_mode=pass&1?2:1;
  for(unsigned i=0;i<8192;++i){input_pcm[0][i]=.25f;input_pcm[1][i]=-.5f;}
  FIELD(buffer,0x128,unsigned char)=0;
  assert(rear_native_process(nullptr,nullptr,buffer,original_fixture)==buffer);
  assert(std::fabs(output_pcm[0][8191]-.375f)<.001f&&std::fabs(output_pcm[1][8191]+.25f)<.001f);
  assert(!source_monitor_mix(output_pcm[0],output_pcm[1],8192,0));
 }
 assert(synth_calls==4&&original_calls==4&&capture_calls==4);
 for(unsigned i=0;i<8192;++i){input_pcm[0][i]=.25f;input_pcm[1][i]=-.5f;}
 throw_before_mix=true;try{rear_native_process(nullptr,nullptr,buffer,original_fixture);assert(false);}catch(int e){assert(e==1);}
 assert(source_monitor_begin(16));assert(!source_monitor_end()); /* native failure releases render ownership */
 puts("PASS production input callback: concurrent Rear + Synth, isolated capture, one render, single pre-Master consumption, no stale replay");
}
