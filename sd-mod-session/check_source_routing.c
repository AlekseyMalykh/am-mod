#include "src/source_mixer.h"
#include "src/source_channel.h"
#include "src/source_input.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned audio,calls,created,destroyed,test_pad,external_off,shared_test;
void*__real_malloc(size_t);void*__real_calloc(size_t,size_t);void*__real_realloc(void*,size_t);void __real_free(void*);
void*__wrap_malloc(size_t n){assert(!audio);return __real_malloc(n);}void*__wrap_calloc(size_t n,size_t m){assert(!audio);return __real_calloc(n,m);}void*__wrap_realloc(void*p,size_t n){assert(!audio);return __real_realloc(p,n);}void __wrap_free(void*p){assert(!audio);__real_free(p);}
static void*create(void*u,uint32_t id,double rate,const float*params){(void)u;(void)params;assert(id==12345&&rate==48000);++created;return malloc(1);}
static void destroy(void*u,void*p){(void)u;++destroyed;free(p);}
static void process(void*u,void*p,float*pcm,size_t n){(void)u;(void)p;++calls;for(size_t i=0;i<n*2;++i)pcm[i]*=pcm[i];}
static const struct fx_backend backend={NULL,create,destroy,process};
#define N 512u
static float synth[2][N],rear[2][N];
static void block(struct source_mixer*s,struct mixer_buses*d,int live){
 assert(source_monitor_begin(N));source_monitor_external_monitor(!external_off);source_monitor_accumulate(SOURCE_SYNTH,synth[0],synth[1],N,48000);source_monitor_accumulate(SOURCE_REAR_STEREO,rear[0],rear[1],N,48000);
 audio=1;source_mixer_shared_begin(s,N);if(shared_test)assert(source_mixer_shared_add(s,rear[0],rear[1],N));assert(mixer_buses_begin(d,N)==MIXER_BUS_OK);if(test_pad)assert(mixer_buses_accumulate(d,0,synth[0],synth[1],2,0)==MIXER_BUS_OK);assert(source_mixer_render(s,d,N,live));assert(mixer_buses_finish(d,NULL,0)==MIXER_BUS_OK);if(live)assert(source_monitor_complete(N));audio=0;assert(source_monitor_end()==live);
}
static void codec(void){
 struct mixer_project p,q,unchanged;mixer_defaults(&p);char payload[MIXER_PAYLOAD_BYTES],legacy[MIXER_PAYLOAD_BYTES];size_t n,old;
 assert(mixer_encode(&p,legacy,sizeof legacy,&old)==MIXER_OK&&legacy[5]=='0'&&legacy[6]=='1');
 p.source_split=1;p.source_output[0]=3;p.source[0].mix.level_db=-9;p.source[2].mix.pan=-.6f;p.source_monitor[3]=0;
 p.source[0].fx.count=1;p.source[0].fx.stage[0].kind=FX_STAGE_EQ;p.source[0].fx.stage[0].eq.output_db=6;
 assert(mixer_encode(&p,payload,sizeof payload,&n)==MIXER_OK&&payload[6]=='5');assert(mixer_decode(payload,n,&q)==MIXER_OK&&!memcmp(&p,&q,sizeof p));
 assert(mixer_decode(legacy,old,&q)==MIXER_OK&&!q.source_split&&q.source_monitor[3]&&q.source_output[0]==0);
 unchanged=q;for(size_t i=0;i<n;++i){assert(mixer_decode(payload,i,&q)!=MIXER_OK);assert(!memcmp(&q,&unchanged,sizeof q));}
 p.source_output[2]=9;assert(!mixer_project_valid(&p));p.source_output[2]=0;p.source[0].mix.solo=2;assert(!mixer_project_valid(&p));p.source[0].mix.solo=1;
 assert(mixer_encode(&p,payload,sizeof payload,&n)==MIXER_OK&&mixer_decode(payload,n,&q)==MIXER_OK&&q.source[0].mix.solo);
 puts("PASS source codec v5: settings/FX/routes/Stereo-Split round trip, old versions default sources, truncation transaction and validation");
}
int main(void){
 float adc[4]={1,2,3,4};float*pcm[4]={adc,adc+1,adc+2,adc+3};const float*l,*r;
 for(int input=0;input<8;++input){source_input_pair(input,pcm,4,&l,&r);if(input==0||input==1)assert(l==pcm[0]&&r==pcm[1]);else if(input>=5)assert(l==pcm[2]&&r==pcm[3]);else assert(!l&&!r);}
 source_input_pair(5,pcm,2,&l,&r);assert(!l&&!r);source_input_pair(0,pcm,1,&l,&r);assert(l==pcm[0]&&!r);
 codec();for(unsigned n=0;n<N;++n){synth[0][n]=.1f;synth[1][n]=.15f;rear[0][n]=.2f;rear[1][n]=-.1f;}
 struct mixer_project p;mixer_defaults(&p);p.source_output[0]=p.source_output[1]=1;
 p.source[0].fx.count=1;p.source[0].fx.stage[0].kind=FX_STAGE_EQ;p.source[0].fx.stage[0].eq.output_db=6.0206;
 p.track[0].fx.count=1;p.track[0].fx.stage[0].kind=FX_STAGE_NATIVE;p.track[0].fx.stage[0].native_id=12345;
 enum mixer_bus_result error;struct source_mixer*s=source_mixer_prepare(&p,48000,N,&backend,&error);assert(s);
 struct mixer_buses*d=mixer_buses_prepare(&p,0,48000,N,&backend,&error);assert(d);block(s,d,1);struct mixer_pcm_view v;assert(mixer_buses_view(d,0,&v));
 assert(fabsf(v.channel[0][N-1]-.16f)<1e-5f&&fabsf(v.channel[1][N-1]-.04f)<1e-5f&&calls>0&&created==1);
 puts("PASS Synth FX before common nonlinear Track FX: sources add before ONE shared processor");
 assert(source_mixer_ready_audio(s));struct fx_chain_config configs[9];source_mixer_configs(&p,configs);
 struct mixer_project bad=p;bad.source[0].fx.stage[0].kind=FX_STAGE_NATIVE;bad.source[0].fx.stage[0].native_id=12345;
 assert(!source_mixer_update_prepare(&bad,48000,1,NULL,configs,&error)&&error==MIXER_BUS_FX_ERROR&&source_mixer_ready_audio(s));
 p.source_output[0]=2;p.source_output[1]=0;
 struct source_mixer_update*u=source_mixer_update_prepare(&p,48000,1,&backend,configs,&error);assert(u&&source_mixer_publish(s,u)==MIXER_BUS_OK);
 block(s,d,1);source_mixer_collect(s);block(s,d,1);assert(source_mixer_applied_revision(s)==1);
 assert(mixer_buses_view(d,1,&v)&&fabsf(v.channel[0][N-1]-.2f)<1e-5f);assert(mixer_buses_view(d,8,&v)&&fabsf(v.channel[0][N-1]-.2f)<1e-5f);
 block(s,d,0);assert(mixer_buses_view(d,9,&v));for(unsigned n=0;n<N;++n)assert(v.channel[0][n]==0&&v.channel[1][n]==0);
 source_mixer_destroy(s);mixer_buses_destroy(d);
 for(unsigned output=0;output<=8;++output){mixer_defaults(&p);p.source_split=1;p.source[0].mix.mute=1;p.source_output[2]=(unsigned char)output;p.source_output[3]=(unsigned char)output;p.source[2].mix.pan=-1;p.source[3].mix.pan=1;
  s=source_mixer_prepare(&p,48000,N,NULL,&error);d=mixer_buses_prepare(&p,0,48000,N,NULL,&error);assert(s&&d);block(s,d,1);
  assert(mixer_buses_view(d,output?output-1:8,&v));assert(fabsf(v.channel[0][N-1]-.2f)<1e-5f&&fabsf(v.channel[1][N-1]+.1f)<1e-5f);
  source_mixer_destroy(s);mixer_buses_destroy(d);
 }
 for(unsigned output=0;output<=8;++output){mixer_defaults(&p);p.source_output[0]=(unsigned char)output;p.output[0]=(unsigned char)output;p.source[0].mix.solo=1;p.source[0].mix.mute=1;
  s=source_mixer_prepare(&p,48000,N,NULL,&error);d=mixer_buses_prepare(&p,0,48000,N,NULL,&error);assert(s&&d);test_pad=1;block(s,d,1);test_pad=0;
  assert(mixer_buses_view(d,9,&v)&&fabsf(v.channel[0][N-1]-.1f)<1e-5f&&fabsf(v.channel[1][N-1]-.15f)<1e-5f);
  source_mixer_destroy(s);mixer_buses_destroy(d);
 }
 /* Explicit Synth input suppresses physical monitor while preserving Synth. */
 mixer_defaults(&p);s=source_mixer_prepare(&p,48000,N,NULL,&error);d=mixer_buses_prepare(&p,0,48000,N,NULL,&error);assert(s&&d);external_off=1;
 for(unsigned pass=0;pass<4;++pass)block(s,d,1);
 assert(mixer_buses_view(d,9,&v));assert(fabsf(v.channel[0][N-1]-.1f)<1e-5f&&fabsf(v.channel[1][N-1]-.15f)<1e-5f);
 external_off=0;for(unsigned pass=0;pass<4;++pass)block(s,d,1);
 assert(mixer_buses_view(d,9,&v));assert(fabsf(v.channel[0][N-1]-.3f)<1e-5f&&fabsf(v.channel[1][N-1]-.05f)<1e-5f);
 source_mixer_destroy(s);mixer_buses_destroy(d);
 /* Live keyboard + Arrange common Synth must meet BEFORE nonlinear Source FX. */
 mixer_defaults(&p);p.source[1].mix.mute=1;p.source[0].fx.count=1;p.source[0].fx.stage[0].kind=FX_STAGE_NATIVE;p.source[0].fx.stage[0].native_id=12345;
 s=source_mixer_prepare(&p,48000,N,&backend,&error);d=mixer_buses_prepare(&p,0,48000,N,&backend,&error);assert(s&&d);shared_test=1;block(s,d,1);
 assert(mixer_buses_view(d,9,&v));assert(fabsf(v.channel[0][N-1]-.09f)<1e-5f&&fabsf(v.channel[1][N-1]-.0025f)<1e-5f);
 block(s,d,0);assert(mixer_buses_view(d,9,&v)&&fabsf(v.channel[0][N-1]-.04f)<1e-5f&&fabsf(v.channel[1][N-1]-.01f)<1e-5f);
 shared_test=0;block(s,d,1);assert(mixer_buses_view(d,9,&v)&&fabsf(v.channel[0][N-1]-.01f)<1e-5f&&fabsf(v.channel[1][N-1]-.0225f)<1e-5f);
 source_mixer_destroy(s);mixer_buses_destroy(d);
 assert(created==destroyed);puts("PASS Master/A-H source routes, source Solo isolates pads sharing destination and other inputs, Mic/Rear/USB physical pair selection, smooth update, equal-power Split, no offline leakage or render allocation");return 0;
}
