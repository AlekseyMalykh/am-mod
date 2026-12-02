#include "src/fx_advanced.h"
#include "src/fx_catalog.h"
#include "src/fx_chain.h"
#include "src/mixer_buses.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define RATE 48000
#define PI2 6.283185307179586
static int audio_owner;
void *__real_malloc(size_t);void *__real_calloc(size_t,size_t);void *__real_realloc(void*,size_t);void __real_free(void*);
void *__wrap_malloc(size_t n){assert(!audio_owner);return __real_malloc(n);}
void *__wrap_calloc(size_t a,size_t b){assert(!audio_owner);return __real_calloc(a,b);}
void *__wrap_realloc(void*p,size_t n){assert(!audio_owner);return __real_realloc(p,n);}
void __wrap_free(void*p){assert(!audio_owner);__real_free(p);}
static float pcm[RATE*2*4];
static const struct fx_catalog_entry*entry(uint32_t id){
 for(unsigned i=0;i<fx_mixer_catalog_count();++i){const struct fx_catalog_entry*e=fx_mixer_catalog_at(i);if(e->id==id)return e;}
 assert(0);return NULL;
}
static void run(void*s,float*x,size_t n,unsigned block){
 audio_owner=1;for(size_t at=0;at<n;){size_t m=n-at;if(m>block)m=block;float g=fx_own_process(s,x+at*2,m);assert(isfinite(g)&&g>=0&&g<=1.00001f);at+=m;}
 audio_owner=0;for(size_t i=0;i<n*2;++i)assert(isfinite(x[i])&&fabsf(x[i])<100000);
}
static void tone(unsigned frames,double hz,float amplitude,double second,float second_amp,int opposite){
 for(unsigned i=0;i<frames;++i){float v=amplitude*sinf((float)(PI2*hz*i/RATE))+second_amp*sinf((float)(PI2*second*i/RATE));pcm[i*2]=v;pcm[i*2+1]=opposite?-v:v;}
}
static double magnitude(const float*x,unsigned frames,double hz){
 double re=0,im=0;unsigned from=frames/2;
 for(unsigned i=from;i<frames;++i){re+=x[i*2]*cos(PI2*hz*i/RATE);im+=x[i*2]*sin(PI2*hz*i/RATE);}
 return 2*hypot(re,im)/(frames-from);
}
static double gain_db(uint32_t id,const float*p,double hz,float amp,unsigned block,int opposite){
 tone(RATE,hz,amp,0,0,opposite);void*s=fx_own_create(id,RATE,p);assert(s);run(s,pcm,RATE,block);
 double result=20*log10(magnitude(pcm,RATE,hz)/amp);fx_own_destroy(s);return result;
}
static void dynamic_eq(void){
 float p[32];memcpy(p,entry(FX_OWN_DYNAMIC_EQ)->defaults,sizeof p);
 for(unsigned b=0;b<3;++b)p[b*6+2]=1;
 p[0]=(float)(log(1000./20)/log(1000.));
 assert(fabs(gain_db(FX_OWN_DYNAMIC_EQ,p,1000,.25f,73,0))<.02);
 p[1]=.75f;assert(fabs(gain_db(FX_OWN_DYNAMIC_EQ,p,1000,.1f,256,0)-6)<.08);
 p[1]=.5f;p[2]=.5f;
 double loud=gain_db(FX_OWN_DYNAMIC_EQ,p,1000,.5f,128,1),quiet=gain_db(FX_OWN_DYNAMIC_EQ,p,1000,.001f,73,0);
 float gr[3];assert(fx_own_meter(gr)==FX_OWN_DYNAMIC_EQ&&gr[1]<.001&&gr[2]<.001);
 assert(loud< -5.7&&loud> -6.1&&fabs(quiet)<.02);
 puts("PASS Dynamic EQ: static peaking response, level-dependent band-only cut, quiet transparency and opposite-phase stereo detection");
}
static void multiband(void){
 float p[32];memcpy(p,entry(FX_OWN_MULTIBAND)->defaults,sizeof p);
 for(unsigned b=0;b<3;++b){p[b*6+1]=0;p[b*6+2]=0;}
 const double hz[]={80,250,1000,4000,10000};
 for(unsigned i=0;i<5;++i){double g=gain_db(FX_OWN_MULTIBAND,p,hz[i],.1f,73,0);if(fabs(g)>.05)fprintf(stderr,"LR4 %.0f Hz: %.3f dB\n",hz[i],g);assert(fabs(g)<.05);}
 p[0]=.25f;p[1]=3.f/11;
 double low=gain_db(FX_OWN_MULTIBAND,p,80,.5f,256,1),mid=gain_db(FX_OWN_MULTIBAND,p,1000,.2f,128,0);
 assert(low< -8&&fabs(mid)<.4);
 float gr[3];assert(fx_own_meter(gr)==FX_OWN_MULTIBAND&&gr[1]<.001&&gr[2]<.001);
 assert(fabs(gain_db(FX_OWN_MULTIBAND,p,80,.001f,73,0))<.05);
 puts("PASS Multiband: phase-compensated LR4 unity sum, crossover response, independent band compression and quiet transparency");
}
static void deesser(void){
 float p[32];memcpy(p,entry(FX_OWN_DEESSER)->defaults,sizeof p);
 assert(gain_db(FX_OWN_DEESSER,p,6500,.5f,73,1)< -5.7);
 assert(fabs(gain_db(FX_OWN_DEESSER,p,200,.5f,256,0))<.03);
 double low[2];
 for(unsigned mode=0;mode<2;++mode){p[6]=(float)mode;tone(RATE,200,.2f,6500,.25f,1);void*s=fx_own_create(FX_OWN_DEESSER,RATE,p);assert(s);run(s,pcm,RATE,73);low[mode]=magnitude(pcm,RATE,200);float gr[3];assert(fx_own_meter(gr)==FX_OWN_DEESSER&&gr[0]>5.5f&&gr[0]<6.01f);fx_own_destroy(s);}
 assert(low[0]>.195&&low[1]<.105);
 p[2]=0;assert(fabs(gain_db(FX_OWN_DEESSER,p,6500,.5f,128,0))<.01);
 puts("PASS De-esser: detector-band attenuation, Split protects low content, Wideband attenuates full signal, GR cap and Range=0 transparency");
}
static double energy(unsigned first,unsigned last){double e=0;for(unsigned i=first*2;i<last*2;++i)e+=(double)pcm[i]*pcm[i];return e;}
static void reverb(void){
 float p[32];memcpy(p,entry(FX_OWN_SPACE_VERB)->defaults,sizeof p);p[2]=1;p[0]=0;
 double signature[3];
 for(unsigned mode=0;mode<3;++mode){p[6]=mode*.5f;memset(pcm,0,sizeof pcm);pcm[0]=pcm[1]=1;void*s=fx_own_create(FX_OWN_SPACE_VERB,RATE,p);assert(s);run(s,pcm,RATE*3,73);
  assert(energy(0,1000)==0&&energy(1200,RATE)>.001);assert(energy(RATE*2,RATE*3)<energy(1200,RATE)*.001);
  signature[mode]=energy(2000,6000);fx_own_destroy(s);}
 assert(fabs(signature[0]-signature[1])>.0001&&fabs(signature[0]-signature[2])>.000001);
 /* Shimmer must produce octave-shifted audio, beyond merely another tail. */
 double octave[2];p[0]=.27f;p[3]=p[5]=0;
 for(unsigned mode=0;mode<2;++mode){p[6]=(float)mode;tone(RATE*3,200,.2f,0,0,0);void*v=fx_own_create(FX_OWN_SPACE_VERB,RATE,p);assert(v);run(v,pcm,RATE*3,256);octave[mode]=magnitude(pcm,RATE*3,400);fx_own_destroy(v);}
 fprintf(stderr,"Space octave: Hall %.6f / Shimmer %.6f\n",octave[0],octave[1]);assert(octave[1]>octave[0]*2&&octave[1]>.0001);
 p[2]=0;tone(RATE,440,.25f,0,0,1);float original=pcm[271];void*s=fx_own_create(FX_OWN_SPACE_VERB,RATE,p);assert(s);run(s,pcm,RATE,128);assert(pcm[271]==original&&fabs(magnitude(pcm,RATE,440)-.25)<.00001);fx_own_destroy(s);
 puts("PASS Space Verb: Hall/Plate/Shimmer have distinct wet tails, predelay, short decay settles and Mix=0 preserves stereo dry samples exactly");
}
static void lifecycle(void){
 const double rates[]={8000,44100,48000,96000,192000};
 for(uint32_t id=FX_OWN_DYNAMIC_EQ;id<=FX_OWN_DEESSER;++id){const struct fx_catalog_entry*e=entry(id);assert(!fx_own_retired(id));
  for(unsigned r=0;r<5;++r){void*s=fx_own_create(id,rates[r],e->defaults);assert(s);float p[32];
   for(unsigned step=0;step<12;++step){for(unsigned i=0;i<32;++i)p[i]=(step&1)?1.f:0.f;tone(1024,500,.2f,0,0,0);
    audio_owner=1;fx_own_update(s,p);audio_owner=0;run(s,pcm,1024,73);}
   fx_own_destroy(s);
  }
  struct fx_chain_config c={0};struct fx_stage stage={0};stage.kind=FX_STAGE_NATIVE;stage.native_id=id;stage.bypass=1;memcpy(stage.parameter,e->defaults,sizeof stage.parameter);
  assert(fx_chain_add(&c,&stage,RATE)==FX_OK);struct fx_program*program=fx_program_prepare(&c,RATE,NULL);assert(program);
  tone(1024,300,.2f,0,0,1);float dry[2048];memcpy(dry,pcm,sizeof dry);audio_owner=1;fx_program_process(program,pcm,1024);audio_owner=0;assert(!memcmp(dry,pcm,sizeof dry));fx_program_destroy(program);
  struct mixer_project project,decoded;mixer_defaults(&project);project.track[0].fx=c;
  size_t bytes;assert(mixer_encode(&project,NULL,0,&bytes)==MIXER_OK);char*saved=malloc(bytes+1);assert(saved);
  assert(mixer_encode(&project,saved,bytes+1,NULL)==MIXER_OK&&mixer_decode(saved,bytes,&decoded)==MIXER_OK);
  assert(decoded.track[0].fx.stage[0].native_id==id&&!memcmp(decoded.track[0].fx.stage[0].parameter,e->defaults,sizeof stage.parameter));free(saved);
 }
 puts("PASS all four: prepared lifetime, normalized automation at 8..192 kHz, finite output, exact chain bypass and no audio-owner allocation/free");
}
static void monitor_packet(void){
 struct mixer_project project;mixer_defaults(&project);project.output[0]=1;
 struct fx_stage stage={0};stage.kind=FX_STAGE_NATIVE;stage.native_id=FX_OWN_MULTIBAND;memcpy(stage.parameter,entry(stage.native_id)->defaults,sizeof stage.parameter);
 assert(fx_chain_add(&project.track[0].fx,&stage,RATE)==FX_OK);
 enum mixer_bus_result error;struct mixer_buses*b=mixer_buses_prepare(&project,0,RATE,128,NULL,&error);assert(b&&error==MIXER_BUS_OK);
 mixer_buses_monitor(b,0,0);float l[128],r[128];struct mixer_fx_monitor packet;int got=0;
 for(unsigned block=0;block<400;++block){for(unsigned i=0;i<128;++i){l[i]=.6f*sinf((float)(PI2*80*(block*128+i)/RATE));r[i]=-l[i];}
  audio_owner=1;assert(mixer_buses_begin(b,128)==MIXER_BUS_OK);assert(mixer_buses_accumulate(b,0,l,r,2,0)==MIXER_BUS_OK);assert(mixer_buses_finish(b,NULL,1)==MIXER_BUS_OK);audio_owner=0;
  if(mixer_buses_take_monitor(b,&packet)){++got;assert(packet.processor_id==FX_OWN_MULTIBAND&&packet.stereo);}
 }
 assert(got>4&&packet.band_reduction_db[0]>5&&packet.band_reduction_db[0]>packet.band_reduction_db[1]);
 assert(packet.input_peak>.5f&&packet.output_peak<packet.input_peak);mixer_buses_destroy(b);
 puts("PASS real Mixer monitor packet: opposite-phase stereo PCM, processor identity and actual per-band GR cross the audio/UI handoff");
}
int main(void){clock_t start=clock();dynamic_eq();multiband();deesser();reverb();lifecycle();monitor_packet();printf("PASS advanced FX audio checks, CPU %.3fs\n",(double)(clock()-start)/CLOCKS_PER_SEC);return 0;}
