#define MIXER_LIVE_PROOF_MAIN unused_live_main
#include "check_mixer_live_native.c"
static unsigned private_scope,captures;static float captured[2][N];
int am_pad_freeze_native_active(void){return private_scope;}
int am_pad_freeze_native_mix(const float*l,const float*r,unsigned frames,int clear,int valid){
 if(!private_scope)return 0;assert(l&&r&&frames==N&&valid);++captures;
 for(unsigned n=0;n<N;++n){captured[0][n]=clear?0:l[n];captured[1][n]=clear?0:r[n];}return 1;
}
int main(int argc,char**argv){
 assert(!unused_live_main(argc,argv));collection_registrations=0;collection_checks();
 struct mixer_project p;mixer_defaults(&p);p.output[0]=1;p.output[1]=2;p.master.mix.level_db=-6.0206f;
 enum mixer_bus_result error;struct mixer_live*s=mixer_live_prepare(&p,0,48000,N,11,(void*)1,(void*)1,mixer_live_native_ops(),NULL,&error);assert(s);
 live_fixture();run_live();float expected[2][N];memcpy(expected,root_pcm,sizeof expected);assert(!captures);
 live_fixture();mixer_live_rebind(s,engine_owner,NULL);private_scope=1;
 assert(mixer_live_render_offline(s,engine_owner,entry_clock,N,F(program,0,uintptr_t)));private_scope=0;
 assert(captures==1);compare_pcm(captured[0],expected[0],1);compare_pcm(captured[1],expected[1],1);
 compare_pcm(root_pcm[0],captured[0],.5f);compare_pcm(root_pcm[1],captured[1],.5f);
 mixer_live_destroy(s);release_collections();puts("PASS Pads Freeze Mixer tap: real native Engine/Program sum and mod routing, captured post-Track/pre-Master PCM; live render isolated, Master gain applied once; oscillator/downstream fixtures");
}
