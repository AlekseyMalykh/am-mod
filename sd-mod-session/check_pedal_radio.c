/* Actual DSP: response, delay timing, decaying tails, mode transitions,
 * chunk independence, dry/bypass and RT lifetime. No native DSP fixtures. */
#include "src/fx_guitar.h"
#include "src/fx_radio.h"
#include "src/fx_catalog.h"
#include "src/fx_chain.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define RATE 48000u
#define FRAMES (RATE*5u)
#define TAU 6.283185307179586
static float pcm[FRAMES*2],reference[FRAMES*2];
static int audio_owner;
void *__real_malloc(size_t);void *__real_calloc(size_t,size_t);void *__real_realloc(void*,size_t);void __real_free(void*);
void *__wrap_malloc(size_t n){assert(!audio_owner);return __real_malloc(n);}
void *__wrap_calloc(size_t a,size_t b){assert(!audio_owner);return __real_calloc(a,b);}
void *__wrap_realloc(void*p,size_t n){assert(!audio_owner);return __real_realloc(p,n);}
void __wrap_free(void*p){assert(!audio_owner);__real_free(p);}
static void defaults(uint32_t id,float*p){const struct fx_catalog_entry*e=fx_catalog_find(id);assert(e);memcpy(p,e->defaults,sizeof e->defaults);}
static void run(void*s,float*x,unsigned n,unsigned block){
 audio_owner=1;
 for(unsigned at=0;at<n;){unsigned m=n-at;if(m>block)m=block;assert(fx_own_process(s,x+at*2,m)==1.f);at+=m;}
 audio_owner=0;
 for(unsigned i=0;i<n*2;++i)assert(isfinite(x[i])&&fabsf(x[i])<32);
}
static void signal(unsigned n,double hz){for(unsigned i=0;i<n;++i){pcm[2*i]=.05f*sinf((float)(TAU*hz*i/RATE));pcm[2*i+1]=.03f*cosf((float)(TAU*hz*i/RATE));}}
static double energy(unsigned start,unsigned end){double e=0;for(unsigned i=start*2;i<end*2;++i)e+=(double)pcm[i]*pcm[i];return e;}
static double response(uint32_t id,float*p,double hz){
 signal(RATE,hz);for(unsigned i=0;i<RATE;++i)pcm[2*i+1]=pcm[2*i];
 void*s=fx_own_create(id,RATE,p);assert(s);run(s,pcm,RATE,73);fx_own_destroy(s);
 double re=0,im=0;for(unsigned i=RATE/2;i<RATE;++i){re+=pcm[i*2]*cos(TAU*hz*i/RATE);im+=pcm[i*2]*sin(TAU*hz*i/RATE);}
 return 20*log10(fmax(1e-15,2*hypot(re,im)/(RATE/2)/.05));
}
static void catalog(void){
 for(uint32_t id=FX_OWN_GTR_TIDE;id<=FX_OWN_RADIO;++id){
  const struct fx_catalog_entry*e=fx_catalog_find(id);assert(e&&e->id==id&&e->count==6&&fx_own_is(id));
  assert(fx_catalog_page_count(e)==1);
  for(unsigned i=0;i<6;++i){assert(fx_catalog_parameter_index(e,i)==(int)i);assert(*fx_catalog_parameter_label(e,i));}
  assert(!strcmp(e->category,id==FX_OWN_RADIO?"Emulator":"Guitar"));
 }
 assert(fx_catalog_choice_count(fx_catalog_find(FX_OWN_RADIO),0)==3);
 assert(!strcmp(fx_catalog_choice_name(fx_catalog_find(FX_OWN_RADIO),0,0),"Telephone"));
 assert(!strcmp(fx_catalog_choice_name(fx_catalog_find(FX_OWN_RADIO),0,.5f),"Walkie"));
 assert(!strcmp(fx_catalog_choice_name(fx_catalog_find(FX_OWN_RADIO),0,1),"Radio"));
 char text[32];fx_radio_text(3,0,text,sizeof text);assert(!strcmp(text,"Off"));
 puts("PASS catalog: five persistent IDs, all knob mappings, receiver modes");
}
static void chorus(void){float p[32];defaults(FX_OWN_GTR_TIDE,p);p[2]=1;
 memset(pcm,0,sizeof pcm);pcm[0]=pcm[1]=1;void*s=fx_own_create(FX_OWN_GTR_TIDE,RATE,p);run(s,pcm,RATE,17);fx_own_destroy(s);
 assert(energy(0,200)==0&&energy(200,1500)>.01);
 double different=0;for(unsigned i=0;i<1500;++i)different+=fabs(pcm[2*i]-pcm[2*i+1]);assert(different>.5);
 defaults(FX_OWN_GTR_TIDE,p);p[1]=0;p[4]=0;
 s=fx_own_create(FX_OWN_GTR_TIDE,RATE,p);signal(RATE,1000);for(unsigned i=0;i<RATE;++i)pcm[2*i+1]=pcm[2*i];run(s,pcm,RATE,128);
 for(unsigned i=0;i<RATE;++i)assert(pcm[2*i]==pcm[2*i+1]);
 fx_own_destroy(s);
 puts("PASS Tide: fractional stereo delay, width and mono agreement");
}
static void phaser(void){float p[32];defaults(FX_OWN_GTR_ORBIT,p);p[1]=p[3]=0;
 double min=0,max=-100;
 for(unsigned n=0;n<18;++n){double db=response(FX_OWN_GTR_ORBIT,p,100*pow(1.3,n));min=fmin(min,db);max=fmax(max,db);}
 assert(min< -16&&max> -1);
 printf("PASS Orbit: measured allpass cancellation %.1f dB; passband %.1f dB\n",min,max);
}
static void echo(void){float p[32];defaults(FX_OWN_GTR_ECHO,p);p[0]=.4f;p[2]=1;p[4]=0;
 unsigned delay=(unsigned)(fx_guitar_value(FX_OWN_GTR_ECHO,0,p[0])*RATE*.001f);
 memset(pcm,0,sizeof pcm);pcm[0]=1;void*s=fx_own_create(FX_OWN_GTR_ECHO,RATE,p);run(s,pcm,RATE*3,73);fx_own_destroy(s);
 assert(energy(0,delay-1)==0&&energy(delay,delay+80)>.01);
 double first=energy(delay,delay+200),second=energy(delay*2,delay*2+200);assert(second>0&&second<first*.4);
 for(unsigned i=0;i<RATE*3;++i)assert(pcm[i*2+1]==0);
 p[4]=1;memset(pcm,0,sizeof pcm);pcm[0]=1;s=fx_own_create(FX_OWN_GTR_ECHO,RATE,p);run(s,pcm,RATE,128);fx_own_destroy(s);
 double right=0;for(unsigned i=delay*2;i<delay*2+200;++i)right+=fabs(pcm[i*2+1]);assert(right>.01);
 printf("PASS Echo: first return at %u frames, decaying repeats and ping-pong routing\n",delay);
}
static void spring(void){float p[32];defaults(FX_OWN_GTR_COIL,p);p[2]=1;
 memset(pcm,0,sizeof pcm);pcm[0]=pcm[1]=1;void*s=fx_own_create(FX_OWN_GTR_COIL,RATE,p);run(s,pcm,FRAMES,128);fx_own_destroy(s);
 double first=energy(0,RATE),last=energy(RATE*4,RATE*5);assert(first>.001&&last<first*1e-5);
 assert(energy(0,1000)==0&&energy(1000,RATE)>.001);
 printf("PASS Coil: dispersed wet tail energy %.6g, last second %.6g\n",first,last);
}
static void radio(void){float p[32];defaults(FX_OWN_RADIO,p);p[2]=0;
 double mid[3];
 for(unsigned mode=0;mode<3;++mode){p[0]=mode*.5f;
  mid[mode]=response(FX_OWN_RADIO,p,1000);double low=response(FX_OWN_RADIO,p,80),high=response(FX_OWN_RADIO,p,10000);
  assert(mid[mode]>-6&&low<mid[mode]-35&&high<mid[mode]-30);
  printf("PASS %s: 80/1000/10000 Hz = %.1f / %.1f / %.1f dB\n",fx_radio_name(mode),low,mid[mode],high);
 }
 p[0]=0;double phone=response(FX_OWN_RADIO,p,3500);p[0]=1;double am=response(FX_OWN_RADIO,p,3500);assert(am-phone>3);
 defaults(FX_OWN_RADIO,p);memset(pcm,0,sizeof pcm);void*s=fx_own_create(FX_OWN_RADIO,RATE,p);run(s,pcm,RATE,1);assert(energy(0,RATE)==0);
 p[3]=1;audio_owner=1;fx_own_update(s,p);audio_owner=0;run(s,pcm,RATE,17);assert(energy(0,RATE)>.00001);fx_own_destroy(s);
 defaults(FX_OWN_RADIO,p);s=fx_own_create(FX_OWN_RADIO,RATE,p);signal(RATE,1000);run(s,pcm,RATE/2,128);p[0]=1;
 audio_owner=1;fx_own_update(s,p);audio_owner=0;run(s,pcm+RATE,RATE/2,128);
 double jump=0;for(unsigned i=RATE/2;i<RATE/2+RATE/20;++i)jump=fmax(jump,fabs(pcm[i*2]-pcm[i*2-2]));assert(jump<.04);
 for(unsigned i=0;i<RATE;++i)assert(pcm[2*i]==pcm[2*i+1]);
 fx_own_destroy(s);
 puts("PASS receiver: default silence, optional noise, mono wet and smoothed Mode change");
}
static void chunk_and_limits(void){
 for(uint32_t id=FX_OWN_GTR_TIDE;id<=FX_OWN_RADIO;++id){float p[32],q[32];defaults(id,p);memcpy(q,p,sizeof q);q[0]=1;q[1]=.9f;q[2]=.7f;
  signal(RATE,441);memcpy(reference,pcm,RATE*2*sizeof(float));void*a=fx_own_create(id,RATE,p),*b=fx_own_create(id,RATE,p);assert(a&&b);
  run(a,reference,RATE/2,1);run(b,pcm,RATE/2,137);
  audio_owner=1;assert(fx_own_can_update(id,p,q));fx_own_update(a,q);fx_own_update(b,q);audio_owner=0;
  run(a,reference+RATE,RATE/2,7);run(b,pcm+RATE,RATE/2,333);
  for(unsigned i=0;i<RATE*2;++i)assert(fabsf(reference[i]-pcm[i])<1e-7f);
  fx_own_destroy(a);fx_own_destroy(b);
  defaults(id,p);p[id==FX_OWN_RADIO?4:2]=0;
  signal(RATE,1000);memcpy(reference,pcm,RATE*2*sizeof(float));a=fx_own_create(id,RATE,p);run(a,pcm,RATE,128);assert(!memcmp(reference,pcm,RATE*2*sizeof(float)));fx_own_destroy(a);
  const unsigned rates[]={8000,44100,48000,96000,192000};
  for(unsigned r=0;r<5;++r)for(unsigned extreme=0;extreme<3;++extreme){
   defaults(id,p);if(extreme<2)for(unsigned k=0;k<6;++k)p[k]=(float)extreme;
   a=fx_own_create(id,rates[r],p);assert(a);memset(pcm,0,8192*sizeof(float));run(a,pcm,4096,73);
   /* AM-like asymmetric clipping has only rounding-level DC at idle. */
   if(id!=FX_OWN_RADIO||p[3]==0)assert(energy(0,4096)<1e-10);
   for(unsigned k=0;k<4096;++k)pcm[2*k]=pcm[2*k+1]=(k&1)?.8f:-.8f;
   run(a,pcm,4096,128);fx_own_destroy(a);
  }
 }
 puts("PASS all five: chunk-independent updates, exact dry Mix, silence and parameter corners at 8–192 kHz; no RT allocation");
}
static void chain(void){
 for(uint32_t id=FX_OWN_GTR_TIDE;id<=FX_OWN_RADIO;++id){struct fx_chain_config c={0};
  c.count=1;c.stage[0].kind=FX_STAGE_NATIVE;c.stage[0].native_id=id;defaults(id,c.stage[0].parameter);c.stage[0].bypass=1;
  struct fx_program*p=fx_program_prepare(&c,RATE,NULL);assert(p);signal(4096,440);memcpy(reference,pcm,8192*sizeof(float));
  audio_owner=1;fx_program_process(p,pcm,4096);audio_owner=0;assert(!memcmp(reference,pcm,8192*sizeof(float)));fx_program_destroy(p);
 }
 puts("PASS production FX chain: every new stage prepares and bypass is bit-exact");
}
static void bench(void){
 for(uint32_t id=FX_OWN_GTR_TIDE;id<=FX_OWN_RADIO;++id){float p[32];defaults(id,p);void*s=fx_own_create(id,RATE,p);signal(RATE,440);
  clock_t start=clock();run(s,pcm,RATE,128);double ms=1000.*(clock()-start)/CLOCKS_PER_SEC;
  printf("BENCH %s: %.2f ms CPU per 1 s stereo, host/QEMU measurement only\n",fx_catalog_find(id)->name,ms);fx_own_destroy(s);
 }
}
int main(void){catalog();chorus();phaser();echo();spring();radio();chunk_and_limits();chain();bench();puts("PASS pedal and receiver DSP");return 0;}
