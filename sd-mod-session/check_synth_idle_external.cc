/* Real local VST/CLAP instance with the production Synth queues/sleep policy.
 * Only the runtime registry is an adapter; DSP and MIDI are the author's code. */
#include "src/external_plugin.h"
#include "src/synth.h"
#include "src/synth_tracks.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace am_external;
static std::unique_ptr<Instance> plugin;
static std::vector<float> parameters;
static uint64_t previous[128],frame;
static unsigned calls,pending=1;
extern "C" int am_external_instrument_active(unsigned slot){return slot==0;}
extern "C" int am_external_instrument_pending(unsigned slot){return slot==0&&pending;}
extern "C" int am_external_instrument_render(unsigned slot,uint64_t,float*l,float*r,unsigned n,
 const unsigned*notes,const unsigned*velocities,const uint64_t*tokens,unsigned count,float,float){
 if(slot)return 0;
 ++calls;pending=0;assert(n==128);
 uint64_t desired[128]{};unsigned velocity[128]{};
 for(unsigned i=0;i<count;++i)if(tokens[i]>=desired[notes[i]]){desired[notes[i]]=tokens[i];velocity[notes[i]]=velocities[i];}
 Midi events[256];unsigned used=0;
 for(unsigned note=0;note<128;++note)if(previous[note]!=desired[note]){
  if(previous[note]){Midi e;e.data[0]=0x80;e.data[1]=note;events[used++]=e;}
  if(desired[note]){Midi e;e.data[0]=0x90;e.data[1]=note;e.data[2]=velocity[note];events[used++]=e;}
  previous[note]=desired[note];
 }
 float pcm[256]{};Transport t;t.sample=frame;t.beat=frame/44100.*2;t.playing=count!=0;
 assert(plugin->process(pcm,n,events,used,t,parameters.data(),parameters.size()));frame+=n;
 bool silent=true;for(unsigned i=0;i<n;++i){assert(std::isfinite(pcm[2*i])&&std::isfinite(pcm[2*i+1]));l[i]+=pcm[2*i];r[i]+=pcm[2*i+1];silent&=std::fabs(pcm[2*i])<1e-5f&&std::fabs(pcm[2*i+1])<1e-5f;}
 am_synth_slot_quiet(0,n,silent);return 1;
}
static float block(){float l[128]{},r[128]{};am_synth_render_add(l,r,128);float sum=0;for(unsigned i=0;i<128;++i)sum+=std::fabs(l[i])+std::fabs(r[i]);return sum;}
int main(int argc,char**argv){
 assert(argc==2);std::string error;plugin=Instance::open(argv[1],Format::Vst2,nullptr,44100,128,error);
 if(!plugin){std::fprintf(stderr,"%s\n",error.c_str());return 1;}
 assert(plugin->descriptor().instrument);parameters=plugin->parameter_values();auto*identity=plugin.get();auto original=parameters;
 am_synth_keys_set(1);am_synth_tracks_live_slot(0);am_synth_handle h{};assert(am_synth_owned_on(48,100,&h));
 double energy=0;for(unsigned i=0;i<100;++i)energy+=block();assert(energy>1e-8&&am_synth_owned_off(h));
 for(unsigned i=0;i<12000&&!am_synth_slot_sleeping(0);++i)block();
 assert(am_synth_slot_sleeping(0));unsigned before=calls;
 for(unsigned i=0;i<1000;++i)assert(block()==0);
 assert(calls==before&&plugin.get()==identity&&parameters==original);
 assert(am_synth_owned_on(60,100,&h));assert(block()>1e-8&&calls==before+1&&!am_synth_slot_sleeping(0));
 assert(am_synth_owned_off(h));block();
 std::printf("PASS real %s: release/tail -> sleep with Keys/live enabled; 1000 idle buffers produce zero DSP calls; identical retained instance/parameters; first owned note produces PCM in same buffer\n",plugin->descriptor().name.c_str());
}
