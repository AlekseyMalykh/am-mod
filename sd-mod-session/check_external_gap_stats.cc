/* Analysis fixture: installed Audio2 DSP; inject the ownership state used by UI capture. */
#include "../out/r33c-fixes5/source/sd-mod-session/src/external_plugin_runtime.cc"
#include <cassert>
#include <cstdio>
#include <cmath>
int main(int argc,char**argv){
 assert(argc==2);Handle h;std::string error;h.instance=Instance::open(argv[1],Format::Vst2,nullptr,44100,256,error);
 if(!h.instance){std::fprintf(stderr,"OPEN %s\n",error.c_str());return 2;}
 Snapshot snapshot;
 for(const auto&p:h.instance->descriptor().parameters)snapshot.values.push_back(p.maximum==p.minimum?0.f:(float)((p.initial-p.minimum)/(p.maximum-p.minimum)));
 h.snapshot=&snapshot;h.button_values=h.button_baseline=h.block_values=snapshot.values;
 h.button_override.resize(snapshot.values.size());h.button_held.resize(snapshot.values.size());
 float pcm[256];auto fill=[&]{for(float&v:pcm)v=.125f;};
 for(unsigned k=0;k<64;++k){fill();am_external_fx_process(&h,pcm,128);assert(!h.fault.load());}
 float wet_last=pcm[254];double diff=0;for(float v:pcm)diff=fmax(diff,fabs(v-.125f));assert(diff>1e-6);
 unsigned control_pending=h.instance->control_pending();
 auto before=h.frame;auto processed=h.rendered.load();h.owner.store(2);fill();am_external_fx_process(&h,pcm,128);
 for(float v:pcm)assert(v==.125f);assert(h.frame==before&&h.rendered.load()==processed);
 float jump=fabsf(pcm[0]-wet_last);
 uint64_t gaps[3]={0};am_external_audio_diag(gaps);assert(gaps[0]==1&&gaps[1]==0&&gaps[2]==0);
 instruments[0].audio=&h;instruments[0].selected.store(1);h.instrument_id=7;float silent[128]={0};
 unsigned note=60,velocity=90;uint64_t token=1;assert(am_external_instrument_render(0,7,silent,nullptr,128,&note,&velocity,&token,1,0,0));
 instruments[0].audio=nullptr;instruments[0].selected.store(0);am_external_audio_diag(gaps);assert(gaps[0]==1&&gaps[1]==1&&gaps[2]==0&&h.frame==before);
 puts("PASS diagnostic counters distinguish injected FX and instrument owner collisions without false DSP errors");
 h.owner.store(0);fill();am_external_fx_process(&h,pcm,128);
 assert(h.frame==before+128&&h.rendered.load()==processed+1&&!h.fault.load());
 std::printf("KNOWN remaining UI-owner collision: plugin=%s dry_frame=%.8f preceding_wet=%.8f boundary_jump=%.8f max_wet_dry_delta=%.8f skipped_frames=128 dsp_clock_frozen=1 control_pending=%u\n",h.instance->descriptor().name.c_str(),.125f,wet_last,jump,diff,control_pending);
}
