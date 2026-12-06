#define MIXER_LIVE_PROOF_MAIN unused_synth_live_main
#include "check_mixer_live_native.c"
#include "src/synth_mixer.h"
#include "src/arrange_audio_player.h"
static struct am_synth_channel synth_channels[2];
static unsigned fx_created,fx_processed,fx_deleted;
uint64_t pt_epoch(void){return 10;}
int pt_arr_synth_channels(struct am_synth_channel*out,unsigned cap,uint64_t*epoch){assert(!in_audio&&cap>=8);memcpy(out,synth_channels,sizeof synth_channels);*epoch=10;return 2;}
int __wrap_mixer_live_native_position(uint64_t e,void*p,uint64_t*b){(void)e;(void)p;(void)b;return 0;}
int arrange_audio_player_render(double t,double d,unsigned n,arrange_audio_emit e,void*u){(void)t;(void)d;(void)n;(void)e;(void)u;return 0;}
static void*make_fx(void*u,uint32_t id,double rate,const float*p){(void)u;assert(!in_audio&&id==1234&&rate==48000);float*f=malloc(sizeof *f);assert(f);*f=p[0];++fx_created;return f;}
static void delete_fx(void*u,void*f){(void)u;assert(!in_audio);++fx_deleted;free(f);}
static void process_fx(void*u,void*f,float*pcm,size_t n){(void)u;assert(in_audio);for(size_t i=0;i<2*n;++i)pcm[i]*=*(float*)f;++fx_processed;}
int main(int argc,char**argv){
 assert(argc==2);setbuf(stdout,NULL);load(argv[1]);assert(mixer_live_native_install(base));ops=mixer_live_native_ops()->route;collection_checks();
 service(0x220a4a0,reset_engine);service(0x2226d10,events);service(0x18c6990,render_list);service(0x221ee10,voice_chunk);service(0x2760ae0,native_source);
 assert(pad_eq_native_install(base));use_voice_pcm=1;live_fixture();pad_eq_native_program(program);
 struct am_track_synth voices[2]={0};for(unsigned i=0;i<2;++i){voices[i].id=70+i;voices[i].carrier=126-i;voices[i].output=1+i;voices[i].parameters[0]=i;voices[i].parameters[1]=100;voices[i].parameters[4]=127;voices[i].parameters[6]=100;
  synth_channels[i].id=voices[i].id;synth_channels[i].output=voices[i].output;synth_channels[i].fx.count=1;synth_channels[i].fx.stage[0].kind=FX_STAGE_NATIVE;synth_channels[i].fx.stage[0].native_id=1234;synth_channels[i].fx.stage[0].parameter[0]=.5f;}
 assert(am_synth_tracks_publish("kit",10,7,voices,2));
 struct fx_backend backend={NULL,make_fx,delete_fx,process_fx};struct mixer_project p;mixer_defaults(&p);enum mixer_bus_result error;
 struct mixer_live*s=mixer_live_prepare(&p,0,48000,N,11,engine_owner,program,mixer_live_native_ops(),&backend,&error);assert(s&&mixer_live_native_attach(s)&&fx_created==2);
 float baseline[2][N];live_fixture();run_live();struct mixer_pcm_view bus;assert(mixer_live_bus_view(s,0,&bus));memcpy(baseline[0],bus.channel[0],N*sizeof(float));memcpy(baseline[1],bus.channel[1],N*sizeof(float));
 unsigned slot;struct am_synth_handle h;assert(am_synth_track_slot(70,10,&slot)&&am_synth_instance_owned_on(slot,60,100,&h));
 unsigned first=fx_processed;live_fixture();run_live();assert(fx_processed>=first+2&&mixer_live_synth_channels_ready(s));assert(mixer_live_bus_view(s,0,&bus));float difference=0;for(unsigned i=0;i<N;++i)difference+=fabsf(bus.channel[0][i]-baseline[0][i]);assert(difference>.001f);
 synth_channels[0].mute=1;assert(mixer_live_synth_prepare(s));for(unsigned i=0;i<8;++i){live_fixture();run_live();mixer_live_collect(s);}assert(fx_created==2&&mixer_live_synth_channels_ready(s));
 assert(mixer_live_bus_view(s,0,&bus));for(unsigned i=0;i<N;++i){assert(fabsf(bus.channel[0][i]-baseline[0][i])<.00001f&&fabsf(bus.channel[1][i]-baseline[1][i])<.00001f);}
 assert(am_synth_instance_owned_off(slot,h));assert(mixer_live_native_attach(NULL)&&mixer_live_native_take_retired()==s);mixer_live_destroy(s);am_synth_tracks_clear();release_collections();assert(fx_created==fx_deleted);
 puts("PASS installed native Synth channel bridge: actual engine callback, two independent prepared FX, Store refresh, post-FX channel mute preserves native pad baseline, no audio allocations or destruction");return 0;
}
