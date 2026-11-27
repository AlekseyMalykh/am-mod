#define main legacy_input_checks
#include "check_input_fx.cc"
#undef main
#include "src/spectrum_plot.h"
static float re[4096],im[4096],rr[4096],ri[4096];
static unsigned sample_position;
static void guitar_right(unsigned frames){
 buffer_setup(2,frames);for(unsigned n=0;n<frames;++n){l[n]=0;r[n]=.005f*std::sin(6.283185307179586*440*(sample_position+n)/44100.);}sample_position+=frames;
 on_audio=1;assert(input_fx_audio(native_buffer,44100));on_audio=0;
}
static float tone_db(const float*mono,const float*right){
 spectrum_stereo_power(mono,right,4096,re,im,rr,ri);float peak=0;unsigned k=(unsigned)std::lround(440*4096./44100);
 for(unsigned i=k-2;i<=k+2;++i)peak=std::max(peak,re[i]*re[i]);
 return 10*std::log10(peak)-60;
}
int main(){
 setbuf(stdout,nullptr);mixer_defaults(&test_model);rear_settings_reset();Session test_session;session.store(&test_session);test_session.source.store(1);input_active.store(1);rear_set_setting(0,REAR_MODE,REAR_RIGHT);
 render();auto&eq=test_model.input.fx;eq.count=1;eq.stage[0].kind=FX_STAGE_EQ;eq.stage[0].eq.count=1;eq.stage[0].eq.band[0]={1800,0,.707,FX_EQ_HIGH_PASS,1};settle();
 static mixer_fx_monitor snapshot;
 for(unsigned frames:{64u,73u,128u,256u,512u}){
  input_fx_monitor(~0u,nullptr);render();input_fx_monitor(0,&snapshot);
  unsigned blocks=(4096+frames-1)/frames;
  for(unsigned b=0;b<blocks-1;++b){guitar_right(frames);assert(!input_fx_monitor(0,&snapshot));}
  guitar_right(frames);assert(input_fx_monitor(0,&snapshot)&&snapshot.channel==9&&snapshot.slot==0&&snapshot.stereo);
  assert(snapshot.input_peak>.0049f&&snapshot.input_peak<.0051f);float input=tone_db(snapshot.input_pcm,snapshot.input_right),output=tone_db(snapshot.pcm,snapshot.output_right);
  assert(input>-60&&output<input-20);
  for(unsigned i=0;i<4096;++i)assert(std::fabs(2*snapshot.input_pcm[i]-snapshot.input_right[i])<1e-8f);
  std::printf("PASS Rear R only, quiet -46 dBFS, block %u: Input EQ input spectrum %.1f dB, filtered %.1f dB\n",frames,input,output);
 }
 input_fx_monitor(~0u,nullptr);test_model.input.fx_bypass=1;settle();input_fx_monitor(0,&snapshot);
 for(unsigned i=0;i<8;++i)guitar_right(512);
 assert(input_fx_monitor(0,&snapshot)&&tone_db(snapshot.input_pcm,snapshot.input_right)>-60);assert(std::fabs(tone_db(snapshot.input_pcm,snapshot.input_right)-tone_db(snapshot.pcm,snapshot.output_right))<.1f);
 input_fx_monitor(~0u,nullptr);session.store(nullptr);std::puts("PASS Input FX EQ accumulates full FFT windows, preserves R signal, non-divisor blocks and chain-bypass input analysis; no render allocations");return 0;
}
