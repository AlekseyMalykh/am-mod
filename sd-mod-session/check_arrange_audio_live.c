/* Real installed engine/route, controlled native playhead. */
#define MIXER_LIVE_PROOF_MAIN unused_source_clock_main
#include "check_mixer_live_native.c"
#include "src/source_channel.h"
#include "src/arrange_audio_player.h"
static uint64_t audio_block=1;
static int64_t audio_frame;
static unsigned audio_calls;
static double audio_tick;
int __wrap_mixer_live_native_position(uint64_t epoch,void*out,uint64_t*block){
 assert(epoch==11);memset(out,0,88);double bpm=128,ppq=round(audio_frame*(128./(60.*48000.))*960.)/960.;
 memcpy(out,&bpm,8);memcpy((char*)out+16,&audio_frame,8);memcpy((char*)out+40,&ppq,8);((unsigned char*)out)[56]=1;*block=audio_block;return 1;
}
int arrange_audio_player_render(double tick,double step,unsigned frames,arrange_audio_emit emit,void*user){
 (void)emit;(void)user;assert(frames==N&&fabs(step-128.*960./(60.*48000.))<128.*960./(60.*48000.)*0.02);audio_tick=tick;++audio_calls;return 1;
}
int main(int argc,char**argv){
 assert(argc==2);setbuf(stdout,NULL);load(argv[1]);assert(mixer_live_native_install(base));ops=mixer_live_native_ops()->route;collection_checks();
 service(0x220a4a0,reset_engine);service(0x2226d10,events);service(0x18c6990,render_list);service(0x221ee10,voice_chunk);service(0x2760ae0,native_source);
 assert(pad_eq_native_install(base));use_voice_pcm=1;live_fixture();pad_eq_native_program(program);
 struct mixer_project p;mixer_defaults(&p);enum mixer_bus_result error;
 struct mixer_live*s=mixer_live_prepare(&p,0,48000,N,11,engine_owner,program,mixer_live_native_ops(),NULL,&error);assert(s&&mixer_live_native_attach(s));
 double step=128.*960./(60.*48000.);
 for(unsigned i=0;i<24;++i){
  if(i&&i%3==0){++audio_block;audio_frame=(int64_t)i*N;}
  live_fixture();run_live();assert(audio_calls==i+1&&fabs(audio_tick-i*N*step)<1.0);
 }
 ++audio_block;audio_frame=0;live_fixture();run_live();assert(audio_tick==0);
 assert(mixer_live_native_attach(NULL));assert(mixer_live_native_take_retired()==s);mixer_live_destroy(s);release_collections();
 puts("PASS actual native Mixer -> Arrange clock bridge: cached PPQ within host block, rounded PPQ between blocks, continuous PCM cursor and seek reset");return 0;
}
