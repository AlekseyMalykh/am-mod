#include "src/mixer_buses.h"
#include "src/source_mixer.h"
#include "src/source_channel.h"
#include "src/synth_mixer.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define N 256
static float a[N],b[N];
uint64_t am_synth_tracks_audio_epoch(int offline){(void)offline;return 10;}
int am_synth_tracks_render_channels(unsigned n,int o,am_synth_channel_emit e,void*u){(void)o;assert(n==N);for(unsigned i=0;i<n;++i){a[i]=.3f;b[i]=.4f;}return e(u,10,100,a,a,n)&&e(u,10,101,b,b,n);}
static int emit(void*bus,unsigned out,const float*l,const float*r,unsigned n){assert(n==N);return mixer_buses_accumulate_destination(bus,out,l,r)==MIXER_BUS_OK;}
static float gate(void*bus,unsigned solo,unsigned out,unsigned n,unsigned previous){return mixer_buses_synth_gate(bus,solo,out,n,previous);}
static void run(unsigned synth_solo,unsigned source_solo,unsigned track_solo,unsigned direct,unsigned muted,float expected){
 struct mixer_project p;mixer_defaults(&p);p.output[0]=1;p.output[1]=2;p.output[2]=0;p.source_output[0]=p.source_output[1]=1;p.source[1].mix.solo=source_solo==1;p.source_split=source_solo>=2;p.source_output[2]=1;p.source_output[3]=2;p.source[2].mix.solo=source_solo==2;p.source[3].mix.solo=source_solo==3;
 p.track[0].mix.solo=track_solo==1;p.track[1].mix.solo=track_solo==2;p.track[0].mix.mute=muted;
 enum mixer_bus_result error;struct mixer_buses*bus=mixer_buses_prepare(&p,0,44100,N,NULL,&error);struct source_mixer*source=source_mixer_prepare(&p,44100,N,NULL,&error);struct am_synth_mixer*synth=am_synth_mixer_create(44100,N,NULL);assert(bus&&source&&synth);
 struct am_synth_channel channels[2]={0};for(unsigned i=0;i<2;++i){channels[i].id=100+i;channels[i].output=i+1;}channels[0].solo=synth_solo;channels[0].output=direct?0:1;assert(am_synth_mixer_update(synth,channels,2,10,0));
 for(unsigned pass=0;pass<2;++pass){
 assert(mixer_buses_begin(bus,N)==MIXER_BUS_OK);
 for(unsigned i=0;i<N;++i){a[i]=.1f;}assert(mixer_buses_accumulate(bus,0,a,a,2,0)==MIXER_BUS_OK);
 for(unsigned i=0;i<N;++i){a[i]=.2f;}assert(mixer_buses_accumulate(bus,1,a,a,2,0)==MIXER_BUS_OK);
 for(unsigned i=0;i<N;++i){a[i]=.05f;}assert(mixer_buses_accumulate(bus,2,a,a,2,0)==MIXER_BUS_OK);
 unsigned now,old,at,total;am_synth_mixer_begin(synth,0,&now,&old,&at,&total);assert(mixer_buses_synth_solo(bus,now,old,at,total));
 assert(source_monitor_begin(N));for(unsigned i=0;i<N;++i){a[i]=.03f;}source_monitor_accumulate(0,a,a,N,44100);for(unsigned i=0;i<N;++i){a[i]=.07f;}source_monitor_accumulate(1,a,a,N,44100);
 assert(source_mixer_render(source,bus,N,1)&&am_synth_mixer_render_gated(synth,N,0,emit,bus,gate,bus));assert(source_monitor_complete(N)&&source_monitor_end());
 assert(mixer_buses_finish(bus,NULL,0)==MIXER_BUS_OK);struct mixer_pcm_view v;assert(mixer_buses_view(bus,9,&v));if(pass)for(unsigned i=0;i<N;++i)assert(fabsf(v.channel[0][i]-expected)<.00001f&&fabsf(v.channel[1][i]-expected)<.00001f);
 am_synth_mixer_collect(synth);source_mixer_collect(source);
 }
 am_synth_mixer_destroy(synth);source_mixer_destroy(source);mixer_buses_destroy(bus);
}
/* Both Synths and a native pad share A. The newly soloed Synth must
 * remain at unity while the OTHER inputs fade, including within one block. */
static void transition(void){
 struct mixer_project p;mixer_defaults(&p);p.output[0]=1;
 enum mixer_bus_result error;struct mixer_buses*bus=mixer_buses_prepare(&p,0,44100,N,NULL,&error);
 struct am_synth_mixer*synth=am_synth_mixer_create(44100,N,NULL);assert(bus&&synth);
 struct am_synth_channel channels[2]={0};for(unsigned i=0;i<2;++i){channels[i].id=100+i;channels[i].output=1;}
 assert(am_synth_mixer_update(synth,channels,2,10,0));
 for(unsigned pass=0;pass<3;++pass){
  if(pass){channels[0].solo=pass==1;assert(am_synth_mixer_update(synth,channels,2,10,0));}
  assert(mixer_buses_begin(bus,N)==MIXER_BUS_OK);for(unsigned i=0;i<N;++i)a[i]=.1f;
  assert(mixer_buses_accumulate(bus,0,a,a,2,0)==MIXER_BUS_OK);
  unsigned now,old,at,total;am_synth_mixer_begin(synth,0,&now,&old,&at,&total);
  assert(mixer_buses_synth_solo(bus,now,old,at,total));
  assert(am_synth_mixer_render_gated(synth,N,0,emit,bus,gate,bus));assert(mixer_buses_finish(bus,NULL,0)==MIXER_BUS_OK);
  struct mixer_pcm_view v;assert(mixer_buses_view(bus,9,&v));
  for(unsigned i=0;i<N;++i){float t=total?fminf(1.f,(float)(at+i+1)/total):1;
   float expected=pass==1?.3f+.5f*(1-t):pass==2?.3f+.5f*t:.8f;
   assert(fabsf(v.channel[0][i]-expected)<.00001f&&fabsf(v.channel[1][i]-expected)<.00001f);
  }
  am_synth_mixer_collect(synth);
 }
 am_synth_mixer_destroy(synth);mixer_buses_destroy(bus);
}
int main(void){
 transition();
 run(0,0,0,0,0,1.15f);run(1,0,0,0,0,.3f);run(1,1,0,0,0,.37f);run(0,1,0,0,0,.07f);
 run(0,0,1,0,0,.5f);run(1,0,2,0,0,.9f);run(1,0,0,1,0,.3f);run(1,1,0,1,0,.37f);run(1,0,0,0,1,0);
 run(1,2,0,0,0,.3f+.07f*.7071067812f);run(1,3,0,0,0,.3f+.07f*.7071067812f);
 puts("PASS common Synth Solo: native pads/legacy Synth/Rear share the SAME destination without leaking, OR with Track/Source Solo, Master Direct, explicit track Mute, unchanged no-Solo mix");return 0;
}
