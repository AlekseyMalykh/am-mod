/* Guitar pedals: catalog/layout/labels, response, gate, compression, RT allocation. */
#include "src/fx_guitar.h"
#include "src/fx_catalog.h"
#include "src/fx_chain.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define RATE 48000
#define PI2 6.283185307179586
static int audio_owner;
void *__real_malloc(size_t);void *__real_calloc(size_t,size_t);void *__real_realloc(void*,size_t);void __real_free(void*);
void *__wrap_malloc(size_t n){assert(!audio_owner);return __real_malloc(n);}
void *__wrap_calloc(size_t a,size_t b){assert(!audio_owner);return __real_calloc(a,b);}
void *__wrap_realloc(void*p,size_t n){assert(!audio_owner);return __real_realloc(p,n);}
void __wrap_free(void*p){assert(!audio_owner);__real_free(p);}
static float pcm[RATE*2*2];
static const struct fx_catalog_entry*entry(uint32_t id){
 for(unsigned i=0;i<fx_mixer_catalog_count();++i){const struct fx_catalog_entry*e=fx_mixer_catalog_at(i);if(e->id==id)return e;}
 assert(0);return NULL;
}
static float run(void*s,float*x,size_t n,unsigned block){
 float lowest=1;audio_owner=1;
 for(size_t at=0;at<n;){size_t m=n-at;if(m>block)m=block;float g=fx_own_process(s,x+at*2,m);assert(isfinite(g)&&g>=0&&g<=1.00001f);if(g<lowest)lowest=g;at+=m;}
 audio_owner=0;for(size_t i=0;i<n*2;++i)assert(isfinite(x[i])&&fabsf(x[i])<1000);return lowest;
}
static void tone(unsigned frames,double hz,float amp){for(unsigned i=0;i<frames;++i)pcm[i*2]=pcm[i*2+1]=amp*sinf((float)(PI2*hz*i/RATE));}
static double magnitude(unsigned frames,double hz){
 double re=0,im=0;unsigned from=frames/2;
 for(unsigned i=from;i<frames;++i){re+=pcm[i*2]*cos(PI2*hz*i/RATE);im+=pcm[i*2]*sin(PI2*hz*i/RATE);}
 return 2*hypot(re,im)/(frames-from);
}
static double gain_db(uint32_t id,const float*p,double hz,float amp,unsigned block,float*lowest){
 tone(RATE,hz,amp);void*s=fx_own_create(id,RATE,p);assert(s);float g=run(s,pcm,RATE,block);if(lowest)*lowest=g;
 double r=20*log10(magnitude(RATE,hz)/amp);fx_own_destroy(s);return r;
}
static void params(uint32_t id,float*p){memset(p,0,sizeof(float)*FX_CHAIN_PARAMETERS);memcpy(p,entry(id)->defaults,sizeof(float)*6);}
#define NEAR(a,b,t) do{double _a=(a),_b=(b);if(fabs(_a-_b)>(t)){fprintf(stderr,"%s:%d %s=%.3f want %.3f\n",__FILE__,__LINE__,#a,_a,_b);abort();}}while(0)
static void catalog(void){
 static const uint32_t ids[6]={FX_OWN_GTR_HUSH,FX_OWN_GTR_SQUEEZE,FX_OWN_GTR_LIFT,FX_OWN_GTR_COPPER,FX_OWN_GTR_GRAVEL,FX_OWN_GTR_WOOL};
 static const char*const names[6]={"AM Hush","Squeeze","Lift","Copper","Gravel","Wool"};
 for(unsigned k=0;k<6;++k){const struct fx_catalog_entry*e=fx_catalog_find(ids[k]);
  assert(e&&e->id==ids[k]&&!strcmp(e->name,names[k])&&!strcmp(e->category,"Guitar")&&e->count==6);
  assert(entry(ids[k])==e&&fx_own_is(ids[k])&&fx_guitar_is(ids[k])&&!fx_own_retired(ids[k]));
  assert(fx_catalog_page_count(e)==1&&fx_catalog_shift_layer(e,0));
  for(unsigned i=0;i<6;++i)assert(fx_catalog_parameter_index(e,i)==(int)i&&!strcmp(fx_catalog_parameter_label(e,i),e->parameter[i]));}
 const struct fx_catalog_entry*lift=fx_catalog_find(FX_OWN_GTR_LIFT);
 assert(!strcmp(fx_catalog_parameter_label(lift,5),"Mode"));
 assert(fx_catalog_choice_count(lift,5)==2&&!strcmp(fx_catalog_choice_name(lift,5,0),"Clean")&&!strcmp(fx_catalog_choice_name(lift,5,1),"Fat"));
 assert(fx_catalog_find(FX_OWN_DEESSER)&&!strcmp(fx_catalog_find(FX_OWN_DEESSER)->name,"De-esser"));
 unsigned seen=0;for(unsigned f=0;f<fx_mixer_category_count();++f)seen|=!strcmp(fx_mixer_category_name(f),"Guitar");
 assert(seen&&fx_mixer_filtered_count(0)>=3);
 char t[24];
 fx_guitar_text(FX_OWN_GTR_HUSH,0,.5f,t,sizeof t);assert(!strcmp(t,"-50 dB"));
 fx_guitar_text(FX_OWN_GTR_HUSH,2,.75f,t,sizeof t);assert(!strcmp(t,"-60 dB"));
 fx_guitar_text(FX_OWN_GTR_HUSH,5,0,t,sizeof t);assert(!strcmp(t,"Off"));
 fx_guitar_text(FX_OWN_GTR_SQUEEZE,2,.5f,t,sizeof t);assert(!strcmp(t,"+0.0 dB"));
 fx_guitar_text(FX_OWN_GTR_LIFT,0,.3f,t,sizeof t);assert(!strcmp(t,"+6.0 dB"));
 fx_guitar_text(FX_OWN_GTR_LIFT,2,.7692308f,t,sizeof t);assert(!strcmp(t,"+0.0 dB")||!strcmp(t,"-0.0 dB"));
 fx_guitar_text(FX_OWN_GTR_LIFT,5,1,t,sizeof t);assert(!strcmp(t,"Fat"));
 fx_guitar_text(FX_OWN_GTR_COPPER,1,0,t,sizeof t);assert(!strcmp(t,"1.0 kHz"));
 fx_guitar_text(FX_OWN_GTR_COPPER,5,1,t,sizeof t);assert(!strcmp(t,"100%"));
 fx_guitar_text(FX_OWN_GTR_GRAVEL,1,1,t,sizeof t);assert(!strcmp(t,"500 Hz"));
 fx_guitar_text(FX_OWN_GTR_GRAVEL,5,0,t,sizeof t);assert(!strcmp(t,"Off"));
 fx_guitar_text(FX_OWN_GTR_WOOL,4,1,t,sizeof t);assert(!strcmp(t,"-30 dB"));
 fx_guitar_text(FX_OWN_GTR_WOOL,0,.6f,t,sizeof t);assert(!strcmp(t,"+30.0 dB"));
 assert(!strcmp(fx_catalog_parameter_label(fx_catalog_find(FX_OWN_GTR_COPPER),4),"Bass Cut"));
}
static void hush(void){
 float p[FX_CHAIN_PARAMETERS],lowest;params(FX_OWN_GTR_HUSH,p);
 NEAR(gain_db(FX_OWN_GTR_HUSH,p,440,.1f,64,&lowest),0,.1);            /* -20 dBFS: open */
 NEAR(gain_db(FX_OWN_GTR_HUSH,p,440,.0003f,64,&lowest),-60,1);        /* -70 dBFS: Range 60 dB */
 assert(lowest<.002f);
 p[2]=.25f;NEAR(gain_db(FX_OWN_GTR_HUSH,p,440,.0003f,256,0),-20,1);   /* Range 20 dB */
 p[2]=.75f;p[5]=.6f;                                                    /* Key ~400 Hz: low rumble stays closed */
 NEAR(gain_db(FX_OWN_GTR_HUSH,p,60,.01f,64,0),-60,1);
 NEAR(gain_db(FX_OWN_GTR_HUSH,p,2000,.01f,64,0),0,.1);
}
static void squeeze(void){
 float p[FX_CHAIN_PARAMETERS],lowest;params(FX_OWN_GTR_SQUEEZE,p);
 p[3]=1;double loud=gain_db(FX_OWN_GTR_SQUEEZE,p,1000,.9f,128,&lowest),quiet=gain_db(FX_OWN_GTR_SQUEEZE,p,1000,.01f,128,0);
 assert(lowest<.5f&&quiet-loud>8);                                      /* evens the level out */
 p[3]=0;NEAR(gain_db(FX_OWN_GTR_SQUEEZE,p,1000,.9f,128,0),0,.05);       /* Blend 0 = dry */
 p[2]=1;NEAR(gain_db(FX_OWN_GTR_SQUEEZE,p,1000,.9f,128,0),12,.05);      /* Level +12 dB */
 params(FX_OWN_GTR_SQUEEZE,p);p[0]=0;p[3]=1;p[5]=1;
 double hi=gain_db(FX_OWN_GTR_SQUEEZE,p,12000,.001f,128,0),mid=gain_db(FX_OWN_GTR_SQUEEZE,p,500,.001f,128,0);
 NEAR(hi-mid,6,.8);                                                     /* Tone +6 dB shelf */
}
static void lift(void){
 float p[FX_CHAIN_PARAMETERS];params(FX_OWN_GTR_LIFT,p);
 NEAR(gain_db(FX_OWN_GTR_LIFT,p,1000,.01f,32,0),6,.2);
 p[0]=1;NEAR(gain_db(FX_OWN_GTR_LIFT,p,1000,.01f,32,0),20,.3);
 params(FX_OWN_GTR_LIFT,p);p[3]=1;NEAR(gain_db(FX_OWN_GTR_LIFT,p,30,.01f,32,0),18,.8);   /* Bass +12 */
 params(FX_OWN_GTR_LIFT,p);p[4]=0;NEAR(gain_db(FX_OWN_GTR_LIFT,p,16000,.01f,32,0),-6,.8);/* Treble -12 */
 params(FX_OWN_GTR_LIFT,p);p[5]=1;double fat=gain_db(FX_OWN_GTR_LIFT,p,250,.01f,32,0);assert(fat>8&&fat<10);
 p[0]=1;p[2]=1;tone(RATE,200,.9f);void*s=fx_own_create(FX_OWN_GTR_LIFT,RATE,p);run(s,pcm,RATE,512);fx_own_destroy(s);
}
static double harmonic(uint32_t id,float*p,double hz,float amp,unsigned k){
 tone(RATE,hz,amp);void*s=fx_own_create(id,RATE,p);assert(s);run(s,pcm,RATE,256);fx_own_destroy(s);
 return 20*log10(magnitude(RATE,hz*k)/magnitude(RATE,hz));
}
static void dirt(void){
 float p[FX_CHAIN_PARAMETERS];
 params(FX_OWN_GTR_COPPER,p);p[5]=0;NEAR(gain_db(FX_OWN_GTR_COPPER,p,1000,.3f,64,0),0,.05);  /* Mix 0 = dry */
 params(FX_OWN_GTR_COPPER,p);p[0]=0;p[1]=1;p[3]=.5f;p[4]=0;
 NEAR(gain_db(FX_OWN_GTR_COPPER,p,1000,.001f,64,0),-9.3,.6);                                /* clean at Drive 0 */
 double soft=harmonic(FX_OWN_GTR_COPPER,p,200,.01f,3);p[0]=1;double hot=harmonic(FX_OWN_GTR_COPPER,p,200,.3f,3);
 assert(soft<-50&&hot>-30);
 for(uint32_t id=FX_OWN_GTR_COPPER;id<=FX_OWN_GTR_WOOL;++id){params(id,p);p[0]=1;p[2]=1;if(id==FX_OWN_GTR_WOOL)p[3]=1;
  tone(RATE,110,1);void*s=fx_own_create(id,RATE,p);run(s,pcm,RATE,333);fx_own_destroy(s);
  double peak=0,mean=0;for(unsigned i=RATE/2;i<RATE;++i){peak=fmax(peak,fabs(pcm[i*2]));mean+=pcm[i*2];}
  mean/=RATE/2;assert(peak<1.5&&fabs(mean)<.01&&peak>.1);}
 params(FX_OWN_GTR_GRAVEL,p);p[5]=.6f;
 tone(RATE,440,.0003f);void*s=fx_own_create(FX_OWN_GTR_GRAVEL,RATE,p);run(s,pcm,RATE,64);fx_own_destroy(s);
 assert(magnitude(RATE,440)<1e-5);                                                          /* Gate closed */
 assert(gain_db(FX_OWN_GTR_GRAVEL,p,440,.1f,64,0)>-20);                                     /* playing opens it */
 params(FX_OWN_GTR_WOOL,p);p[1]=0;double dark=harmonic(FX_OWN_GTR_WOOL,p,200,.3f,15);
 p[1]=1;double bright=harmonic(FX_OWN_GTR_WOOL,p,200,.3f,15);assert(bright-dark>10);          /* Tone */
}
static void smoothing(void){
 float p[FX_CHAIN_PARAMETERS],q[FX_CHAIN_PARAMETERS];params(FX_OWN_GTR_LIFT,p);memcpy(q,p,sizeof q);q[0]=1;
 tone(RATE,1000,.01f);void*s=fx_own_create(FX_OWN_GTR_LIFT,RATE,p);assert(fx_own_can_update(FX_OWN_GTR_LIFT,p,q));
 run(s,pcm,RATE/2,64);fx_own_update(s,q);run(s,pcm+RATE,RATE/2,64);
 for(unsigned i=RATE/2+1;i<RATE/2+RATE/50;++i)assert(fabsf(pcm[i*2]-pcm[i*2-2])<.2f); /* no jump */
 fx_own_destroy(s);
 for(unsigned id=FX_OWN_GTR_HUSH;id<=FX_OWN_GTR_WOOL;++id){params(id,p);float z[FX_CHAIN_PARAMETERS];memset(z,0,sizeof z);
  void*a=fx_own_create(id,44100,p),*b=fx_own_create(id,96000,z);assert(a&&b);
  memset(pcm,0,sizeof pcm);run(a,pcm,4096,1);run(b,pcm,4096,7);for(unsigned i=0;i<8192;++i)assert(id>=FX_OWN_GTR_COPPER?fabsf(pcm[i])<1e-4f:pcm[i]==0); /* no thump on insert */
  fx_own_destroy(a);fx_own_destroy(b);}
}
int main(void){catalog();hush();squeeze();lift();dirt();smoothing();puts("PASS guitar pedals");return 0;}
