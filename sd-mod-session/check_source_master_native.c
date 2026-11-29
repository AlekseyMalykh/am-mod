#define MIXER_LIVE_PROOF_MAIN unused_source_legacy_live_main
#include "check_mixer_live_native.c"
#include "src/source_channel.h"
int main(int argc,char**argv){
 assert(argc==2);setbuf(stdout,NULL);struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};
 sigaction(SIGSEGV,&sa,NULL);sigaction(SIGILL,&sa,NULL);sigaction(SIGABRT,&sa,NULL);
 load(argv[1]);phase="independent sources into real native Master";
 assert(mixer_live_native_install(base));ops=mixer_live_native_ops()->route;collection_checks();
 service(0x220a4a0,reset_engine);service(0x2226d10,events);service(0x18c6990,render_list);service(0x221ee10,voice_chunk);service(0x2760ae0,native_source);
 assert(pad_eq_native_install(base));use_voice_pcm=1;live_fixture();pad_eq_native_program(program);run_live();
 float baseline[2][N],synth[2][N];memcpy(baseline,root_pcm,sizeof baseline);
 for(unsigned n=0;n<N;++n){synth[0][n]=.04f;synth[1][n]=.08f;}
 struct mixer_project p;mixer_defaults(&p);p.output[0]=1;p.output[1]=2;p.master.mix.level_db=-6.0206f;
 enum mixer_bus_result error;struct mixer_live*s=mixer_live_prepare(&p,0,48000,N,11,engine_owner,program,mixer_live_native_ops(),NULL,&error);
 assert(s&&mixer_live_native_attach(s));source_channel_reset();
 assert(source_monitor_begin(N));in_audio=1;source_monitor_accumulate(SOURCE_SYNTH,synth[0],synth[1],N,48000);in_audio=0;
 live_fixture();run_live();assert(source_monitor_end());
 float smooth=1.f-expf(-1.f/(48000.f*.005f)),gain=0;
 for(unsigned n=0;n<N;++n){gain+=(1-gain)*smooth;
  for(unsigned c=0;c<2;++c)assert(fabsf(root_pcm[c][n]-(baseline[c][n]+synth[c][n]*gain)*.5f)<2e-6f);
 }
 struct mixer_meter_snapshot snapshot;assert(mixer_live_take_meter(s,&snapshot));
 for(unsigned c=0;c<2;++c){float peak=0;for(unsigned n=0;n<N;++n)peak=fmaxf(peak,fabsf(root_pcm[c][n]));assert(fabsf(snapshot.peak[9][c]-peak)<1e-6f);}
 p.master.mix.level_db=-INFINITY;assert(mixer_live_publish(s,&p,0,1)==MIXER_BUS_OK);
 assert(source_monitor_begin(N));source_monitor_accumulate(SOURCE_SYNTH,synth[0],synth[1],N,48000);live_fixture();run_live();assert(source_monitor_end());
 /* Master gain ramps on edit. Its settled tail must silence Synth with the mix. */
 for(unsigned n=N-32;n<N;++n)assert(fabsf(root_pcm[0][n])<1e-6f&&fabsf(root_pcm[1][n])<1e-6f);
 assert(mixer_live_native_attach(NULL));assert(mixer_live_native_take_retired()==s);mixer_live_destroy(s);release_collections();
 puts("PASS independent sources through installed native engine: summed once before Master, Master gain/off/meters include Synth, no render allocations");return 0;
}
