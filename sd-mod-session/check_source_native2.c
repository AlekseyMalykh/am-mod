#define MIXER_LIVE_PROOF_MAIN unused_source_live_main
#include "check_mixer_live_native.c"
#include "src/source_channel.h"
int main(int argc,char**argv){
 assert(argc==2);setbuf(stdout,NULL);struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};sigaction(SIGSEGV,&sa,NULL);sigaction(SIGILL,&sa,NULL);sigaction(SIGABRT,&sa,NULL);
 load(argv[1]);phase="source FX before actual native Track/Master";assert(mixer_live_native_install(base));ops=mixer_live_native_ops()->route;collection_checks();
 service(0x220a4a0,reset_engine);service(0x2226d10,events);service(0x18c6990,render_list);service(0x221ee10,voice_chunk);service(0x2760ae0,native_source);
 assert(pad_eq_native_install(base));use_voice_pcm=1;live_fixture();pad_eq_native_program(program);
 struct mixer_project p;mixer_defaults(&p);p.output[0]=1;p.output[1]=2;p.master.mix.level_db=-6.0206f;p.track[0].mix.level_db=-6.0206f;
 p.source_output[0]=1;p.source_output[1]=2;p.source[0].fx.count=1;p.source[0].fx.stage[0].kind=FX_STAGE_EQ;p.source[0].fx.stage[0].eq.output_db=6.0206;
 enum mixer_bus_result error;struct mixer_live*s=mixer_live_prepare(&p,0,48000,N,11,engine_owner,program,mixer_live_native_ops(),NULL,&error);assert(s&&mixer_live_native_attach(s));
 live_fixture();run_live();float reference[2][N],track[2][N],synth[2][N],rear[2][N];memcpy(reference,root_pcm,sizeof reference);
 struct mixer_pcm_view v;assert(mixer_live_bus_view(s,0,&v));memcpy(track[0],v.channel[0],N*sizeof(float));memcpy(track[1],v.channel[1],N*sizeof(float));
 struct mixer_meter_snapshot snapshot;while(mixer_live_take_meter(s,&snapshot)){}
 for(unsigned n=0;n<N;++n){synth[0][n]=.04f;synth[1][n]=.08f;rear[0][n]=.12f;rear[1][n]=-.1f;}
 assert(source_monitor_begin(N));in_audio=1;source_monitor_accumulate(0,synth[0],synth[1],N,48000);source_monitor_accumulate(1,rear[0],rear[1],N,48000);in_audio=0;live_fixture();run_live();assert(source_monitor_end());
 printf("source delta L/R %.8f %.8f\n",root_pcm[0][N-1]-reference[0][N-1],root_pcm[1][N-1]-reference[1][N-1]);
 for(unsigned n=0;n<N;++n){assert(fabsf(root_pcm[0][n]-reference[0][n]-.08f*.375f)<2e-6f);assert(fabsf(root_pcm[1][n]-reference[1][n]+.01f*.375f)<2e-6f);}
 assert(mixer_live_bus_view(s,0,&v));for(unsigned n=0;n<N;++n){assert(fabsf(v.channel[0][n]-track[0][n]-.04f)<2e-6f);assert(fabsf(v.channel[1][n]-track[1][n]-.08f)<2e-6f);}
 assert(mixer_live_take_meter(s,&snapshot));for(unsigned c=0;c<2;++c){float peak=0;for(unsigned n=0;n<N;++n)peak=fmaxf(peak,fabsf(root_pcm[c][n]));assert(fabsf(snapshot.peak[9][c]-peak)<1e-6f);}
 mixer_live_collect(s);p.source_output[0]=8;p.source[1].mix.mute=1;assert(mixer_live_publish(s,&p,0,1)==MIXER_BUS_OK);
 for(unsigned pass=0;pass<3;++pass){assert(source_monitor_begin(N));source_monitor_accumulate(0,synth[0],synth[1],N,48000);source_monitor_accumulate(1,rear[0],rear[1],N,48000);live_fixture();run_live();assert(source_monitor_end());mixer_live_collect(s);}
 assert(mixer_live_applied_revision(s)==1&&mixer_live_bus_view(s,7,&v));assert(fabsf(v.channel[0][N-1]-.08f)<2e-6f&&fabsf(v.channel[1][N-1]-.16f)<2e-6f);
 /* No active Pad sources: a live instrument must not need a sounding Pad
  * just to reach its Track. Keep the native count and active list coherent. */
 assert(source_monitor_begin(N));source_monitor_accumulate(0,synth[0],synth[1],N,48000);
 live_fixture();F(program,0x1234,unsigned)=0;F(program,0x2828,void*)=F(program,0x2820,void*);run_live();assert(source_monitor_end());
 assert(mixer_live_bus_view(s,7,&v)&&fabsf(v.channel[0][N-1]-.08f)<2e-6f);
 assert(mixer_live_native_attach(NULL));assert(mixer_live_native_take_retired()==s);mixer_live_destroy(s);release_collections();
 puts("PASS source FX and routes on installed native engine: Synth A / Rear B, source EQ -> Track gain -> Master, native meters, coherent update to H, no render allocation");return 0;
}
