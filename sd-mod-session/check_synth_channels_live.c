#define MIXER_LIVE_PROOF_MAIN unused_synth_live_main
#include "check_mixer_live_native.c"
#include "src/synth_mixer.h"
#include "src/arrange_audio_player.h"
static struct am_synth_channel synth_channels[3];
static unsigned fx_created,fx_processed,fx_deleted,reject_store,fail_factory,store_calls;static uint64_t store_receipt=3;static unsigned audio_blocks;
int pt_arr_set_synth_channel(const struct am_synth_channel*in,uint64_t epoch,uint64_t receipt){assert(!in_audio);++store_calls;if(reject_store||epoch!=10||receipt!=store_receipt)return 0;for(unsigned i=0;i<3;++i)if(synth_channels[i].id==in->id){synth_channels[i]=*in;++store_receipt;return 1;}return 0;}
uint64_t pt_epoch(void){return 10;}
int pt_arr_synth_channels(struct am_synth_channel*out,unsigned cap,uint64_t*epoch){assert(!in_audio&&cap>=8);memcpy(out,synth_channels,sizeof synth_channels);*epoch=10;return 3;}
int __wrap_mixer_live_native_position(uint64_t e,void*p,uint64_t*b){(void)e;static uint64_t block=0;double bpm=120,ppq=(double)(block*N)/24000.;int64_t frame=(int64_t)(block*N);memset(p,0,88);memcpy(p,&bpm,8);memcpy((char*)p+16,&frame,8);memcpy((char*)p+40,&ppq,8);((char*)p)[56]=1;*b=++block;return 1;}
int arrange_audio_player_render(double t,double d,unsigned n,arrange_audio_emit e,void*u){(void)t;(void)d;assert(in_audio&&n<=N);float pcm[N];for(unsigned i=0;i<n;++i)pcm[i]=.02f;++audio_blocks;return e(u,0,1,pcm,pcm,n)&&e(u,1,2,pcm,pcm,n)&&e(u,0,255,pcm,pcm,n)?3:-1;}
static void*make_fx(void*u,uint32_t id,double rate,const float*p){(void)u;assert(!in_audio&&id==1234&&rate==48000);if(fail_factory)return NULL;float*f=malloc(sizeof *f);assert(f);*f=p[0];++fx_created;return f;}
static void delete_fx(void*u,void*f){(void)u;assert(!in_audio);++fx_deleted;free(f);}
static void process_fx(void*u,void*f,float*pcm,size_t n){(void)u;assert(in_audio);for(size_t i=0;i<2*n;++i)pcm[i]*=*(float*)f;++fx_processed;}
int main(int argc,char**argv){
 assert(argc==2);setbuf(stdout,NULL);load(argv[1]);assert(mixer_live_native_install(base));ops=mixer_live_native_ops()->route;collection_checks();
 service(0x220a4a0,reset_engine);service(0x2226d10,events);service(0x18c6990,render_list);service(0x221ee10,voice_chunk);service(0x2760ae0,native_source);
 assert(pad_eq_native_install(base));use_voice_pcm=1;live_fixture();pad_eq_native_program(program);
 struct am_track_synth voices[3]={0};for(unsigned i=0;i<3;++i){voices[i].id=70+i;voices[i].carrier=126-i;voices[i].output=1+i;voices[i].parameters[0]=i;voices[i].parameters[1]=100;voices[i].parameters[4]=127;voices[i].parameters[6]=100;
  synth_channels[i].id=voices[i].id;synth_channels[i].output=voices[i].output;synth_channels[i].fx.count=1;synth_channels[i].fx.stage[0].kind=FX_STAGE_NATIVE;synth_channels[i].fx.stage[0].native_id=1234;synth_channels[i].fx.stage[0].parameter[0]=.5f;}
 assert(am_synth_tracks_publish("kit",10,7,voices,3));
 struct fx_backend backend={NULL,make_fx,delete_fx,process_fx};struct mixer_project p;mixer_defaults(&p);p.output[0]=1;p.output[1]=2;enum mixer_bus_result error;
 struct mixer_live*s=mixer_live_prepare(&p,0,48000,N,11,engine_owner,program,mixer_live_native_ops(),&backend,&error);assert(s&&mixer_live_native_attach(s)&&fx_created==3);
 float baseline[2][N];live_fixture();run_live();struct mixer_pcm_view bus;assert(mixer_live_bus_view(s,0,&bus));memcpy(baseline[0],bus.channel[0],N*sizeof(float));memcpy(baseline[1],bus.channel[1],N*sizeof(float));
 unsigned slot;struct am_synth_handle h;assert(am_synth_track_slot(70,10,&slot)&&am_synth_instance_owned_on(slot,60,100,&h));
 unsigned first=fx_processed;live_fixture();run_live();assert(fx_processed>=first+3&&mixer_live_synth_channels_ready(s));assert(mixer_live_bus_view(s,0,&bus));float difference=0;for(unsigned i=0;i<N;++i)difference+=fabsf(bus.channel[0][i]-baseline[0][i]);assert(difference>.001f);
 /* UI edit protocol: factory failure precedes Store; stale Store refuses the
  * already prepared bank. Neither changes project state or active sound. */
 struct am_synth_channel edit=synth_channels[0];edit.fx.stage[0].parameter[0]=.8f;edit.solo=1;unsigned calls=store_calls;
 fail_factory=1;assert(!mixer_live_synth_channel_set(s,&edit,10,store_receipt)&&store_calls==calls&&synth_channels[0].fx.stage[0].parameter[0]==.5f);fail_factory=0;
 reject_store=1;assert(!mixer_live_synth_channel_set(s,&edit,10,store_receipt)&&store_calls==calls+1&&!synth_channels[0].solo);reject_store=0;
 assert(mixer_live_synth_channel_set(s,&edit,10,store_receipt)&&synth_channels[0].solo&&!mixer_live_synth_channels_ready(s));
 for(unsigned i=0;i<8;++i){live_fixture();run_live();mixer_live_collect(s);}assert(mixer_live_synth_channels_ready(s));
 assert(mixer_live_bus_view(s,0,&bus));struct am_synth_scope scope;assert(am_synth_scope_read(slot,&scope));for(unsigned i=0;i<scope.count;++i){unsigned at=i*(N-1)/(scope.count-1);assert(fabsf(bus.channel[0][at]-scope.sample[i]*.8f)<.00001f);}
 assert(mixer_live_bus_view(s,1,&bus));for(unsigned i=0;i<N;++i)assert(fabsf(bus.channel[0][i])<.00001f&&fabsf(bus.channel[1][i])<.00001f);
 synth_channels[0].solo=0;unsigned creations_after_edit=fx_created;
 synth_channels[0].mute=1;assert(mixer_live_synth_prepare(s));for(unsigned i=0;i<8;++i){live_fixture();run_live();mixer_live_collect(s);}assert(fx_created==creations_after_edit&&mixer_live_synth_channels_ready(s));
 assert(mixer_live_bus_view(s,0,&bus));for(unsigned i=0;i<N;++i){assert(fabsf(bus.channel[0][i]-baseline[0][i])<.00001f&&fabsf(bus.channel[1][i]-baseline[1][i])<.00001f);}
 /* Keep three independent synth voices active across repeated FX bank swaps.
  * The wrapped allocators in the live fixture reject audio-thread allocation. */
 unsigned extra[2];struct am_synth_handle notes[2];
 for(unsigned i=0;i<2;++i)assert(am_synth_track_slot(71+i,10,&extra[i])&&am_synth_instance_owned_on(extra[i],64+3*i,100,&notes[i]));
 unsigned swaps=fx_created;
 for(unsigned cycle=0;cycle<64;++cycle){
  unsigned channel=cycle%3;
  edit=synth_channels[channel];edit.mute=0;edit.solo=0;
  edit.fx.stage[0].parameter[0]=.2f+.1f*(cycle%6);
  assert(mixer_live_synth_channel_set(s,&edit,10,store_receipt));
  for(unsigned j=0;j<16;++j){
   live_fixture();run_live();mixer_live_collect(s);
   for(unsigned k=0;k<3;++k){
    assert(mixer_live_bus_view(s,k,&bus));
    for(unsigned n=0;n<N;++n)assert(isfinite(bus.channel[0][n])&&isfinite(bus.channel[1][n]));
   }
  }
  assert(mixer_live_synth_channels_ready(s)&&fx_created-fx_deleted==3);
 }
 assert(fx_created>swaps);
 for(unsigned i=0;i<2;++i)assert(am_synth_instance_owned_off(extra[i],notes[i]));
 puts("PASS 3 synth channels, 64 edits, 1024 blocks, finite PCM, no accumulating FX instances");
 assert(am_synth_instance_owned_off(slot,h));assert(mixer_live_native_attach(NULL)&&mixer_live_native_take_retired()==s);mixer_live_destroy(s);am_synth_tracks_clear();release_collections();assert(fx_created==fx_deleted&&audio_blocks>10);
 puts("PASS installed native Synth channel bridge: actual engine callback, three independent prepared FX, Store refresh, transactional edit factory/Store rejection, shared-bus global Solo excludes native pads and Arrange audio (explicit/legacy Out), post-FX mute restores pad baseline, no audio allocations or destruction");return 0;
}
