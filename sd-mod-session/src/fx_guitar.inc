/* Am MOD guitar pedals: AM Hush (gate), Squeeze (compressor), Lift (clean boost).
 * Textual include for fx_own.c. create/update/destroy: control owner; process: audio owner,
 * no allocation. First member is the id, like every other own effect. */
#include "fx_guitar.h"
#define GTR_PARAMS 8u
struct gtr_bq {float b0,b1,b2,a1,a2,z1[2],z2[2];};
enum {GTR_HP,GTR_LOW_SHELF,GTR_HIGH_SHELF,GTR_PEAK,GTR_LP};
struct fx_guitar {
 uint32_t id;double rate;float p[GTR_PARAMS],target[GTR_PARAMS];unsigned remaining;
 struct gtr_bq f[5];
 /* Hush */
 float detector,det_release,gain,open_lin,close_lin,floor_lin,attack,release;unsigned hold,hold_left;int open,key;
 /* Squeeze */
 float env,env_attack,env_release,threshold,slope,makeup,blend,level;
 /* Lift */
 float boost;int fat;
 /* Copper / Gravel / Wool: 2x oversampled clipper, DC blocker, input gate */
 struct gtr_bq up[2],down[2],post[4];
 float drive,mix,bias,tone,dc_x[2],dc_y[2],dc_pole,gate_open,gate_env,gate_gain,gate_attack,gate_release;int gated;
};
static void gtr_set(struct gtr_bq*b,int kind,double hz,double q,double db,double rate){
 hz=fmax(10.0,fmin(hz,rate*.45));q=fmax(.1,q);
 double w=TAU*hz/rate,c=cos(w),s=sin(w),A=pow(10.0,db/40.0),b0,b1,b2,a0,a1,a2;
 if(kind==GTR_HP){double a=s/(2*q);b0=b2=(1+c)*.5;b1=-(1+c);a0=1+a;a1=-2*c;a2=1-a;}
 else if(kind==GTR_LP){double a=s/(2*q);b0=b2=(1-c)*.5;b1=1-c;a0=1+a;a1=-2*c;a2=1-a;}
 else if(kind==GTR_PEAK){double a=s/(2*q);b0=1+a*A;b1=-2*c;b2=1-a*A;a0=1+a/A;a1=-2*c;a2=1-a/A;}
 else {double r=2*sqrt(A)*s*.70710678118654752;
  if(kind==GTR_LOW_SHELF){b0=A*((A+1)-(A-1)*c+r);b1=2*A*((A-1)-(A+1)*c);b2=A*((A+1)-(A-1)*c-r);
   a0=(A+1)+(A-1)*c+r;a1=-2*((A-1)+(A+1)*c);a2=(A+1)+(A-1)*c-r;}
  else {b0=A*((A+1)+(A-1)*c+r);b1=-2*A*((A-1)+(A+1)*c);b2=A*((A+1)+(A-1)*c-r);
   a0=(A+1)-(A-1)*c+r;a1=2*((A-1)-(A+1)*c);a2=(A+1)-(A-1)*c-r;}}
 b->b0=(float)(b0/a0);b->b1=(float)(b1/a0);b->b2=(float)(b2/a0);b->a1=(float)(a1/a0);b->a2=(float)(a2/a0);
}
static float gtr_tick(struct gtr_bq*b,float in,unsigned c){
 float y=b->b0*in+b->z1[c];
 if(!isfinite(y)){b->z1[c]=b->z2[c]=0;return 0;}
 b->z1[c]=flush(b->b1*in-b->a1*y+b->z2[c]);b->z2[c]=flush(b->b2*in-b->a2*y);return y;
}
static float gtr_pole(double rate,float ms){return expf(-1000.f/((float)rate*fmaxf(ms,.01f)));}
static float gtr_lin(float db){return powf(10.f,db*.05f);}
static void gtr_dirt_config(struct fx_guitar*s,const float*v);
static void gtr_config(struct fx_guitar*s){
 const uint32_t id=s->id;float v[GTR_PARAMS];
 for(unsigned i=0;i<6;++i)v[i]=fx_guitar_value(id,i,s->p[i]);
 if(id==FX_OWN_GTR_HUSH){
  s->open_lin=gtr_lin(v[0]);s->close_lin=gtr_lin(v[0]-4.f); /* 4 dB hysteresis */
  s->release=gtr_pole(s->rate,v[1]);s->floor_lin=gtr_lin(-v[2]);s->attack=gtr_pole(s->rate,v[3]);
  s->hold=(unsigned)(v[4]*.001f*(float)s->rate);s->det_release=gtr_pole(s->rate,15.f);
  s->key=v[5]>0.f;if(s->key)gtr_set(s->f,GTR_HP,v[5],.7071,0,s->rate);
 }else if(id==FX_OWN_GTR_SQUEEZE){
  float sustain=v[0]*.01f;
  s->threshold=-6.f-34.f*sustain;s->slope=1.f-1.f/(2.f+8.f*sustain);
  s->makeup=gtr_lin(-s->threshold*s->slope*.5f+v[2]); /* half the static reduction back, plus Level */
  s->env_attack=gtr_pole(s->rate,v[1]);s->env_release=gtr_pole(s->rate,v[4]);
  s->blend=v[3]*.01f;s->level=gtr_lin(v[2]);
  gtr_set(s->f,GTR_HIGH_SHELF,3000,.7071,v[5],s->rate);
 }else if(id==FX_OWN_GTR_COPPER||id==FX_OWN_GTR_GRAVEL||id==FX_OWN_GTR_WOOL){
  gtr_dirt_config(s,v);
 }else {
  s->boost=gtr_lin(v[0]);s->level=gtr_lin(v[2]);s->fat=v[5]>0.f;
  gtr_set(s->f+0,GTR_LOW_SHELF,120,.7071,v[3],s->rate);
  gtr_set(s->f+1,GTR_HIGH_SHELF,4000,.7071,v[4],s->rate);
  gtr_set(s->f+2,GTR_LOW_SHELF,300,.7071,-v[1]*.5f,s->rate);
  gtr_set(s->f+3,GTR_HIGH_SHELF,1500,.7071,v[1]*.5f,s->rate);
  gtr_set(s->f+4,GTR_PEAK,250,.8,s->fat?3.0:0.0,s->rate);
 }
}
static void gtr_destroy(void*object){free(object);}
#include "fx_guitar_dirt.inc"
static void*gtr_create(uint32_t id,double rate,const float*p){
 struct fx_guitar*s=calloc(1,sizeof *s);if(!s)return NULL;
 s->id=id;s->rate=rate;s->gain=1;
 for(unsigned i=0;i<GTR_PARAMS;++i)s->p[i]=s->target[i]=fx_guitar_clamp(p[i]);
 gtr_config(s); /* gate starts open: no swallowed first note, closes after Hold */
 if(id==FX_OWN_GTR_COPPER||id==FX_OWN_GTR_GRAVEL||id==FX_OWN_GTR_WOOL)gtr_dirt_prime(s);
 return s;
}
static void gtr_update(void*object,const float*p){struct fx_guitar*s=object;
 for(unsigned i=0;i<GTR_PARAMS;++i)s->target[i]=fx_guitar_clamp(p[i]);
 s->remaining=(unsigned)(s->rate*.02);
}
static float gtr_hush(struct fx_guitar*s,float*x,size_t n){
 float lowest=1;
 for(size_t j=0;j<n;++j){float*o=x+j*2,peak=0;
  for(unsigned c=0;c<2;++c){float d=s->key?gtr_tick(s->f,o[c],c):o[c];peak=fmaxf(peak,fabsf(d));}
  s->detector=peak>s->detector?peak:flush(s->detector*s->det_release);
  if(s->detector>=s->open_lin){s->open=1;s->hold_left=s->hold;}
  else if(s->detector<s->close_lin){if(s->hold_left)--s->hold_left;else s->open=0;}
  float target=s->open?1.f:s->floor_lin;
  s->gain=target+(target>s->gain?s->attack:s->release)*(s->gain-target);
  o[0]*=s->gain;o[1]*=s->gain;lowest=fminf(lowest,s->gain);
 }return lowest;
}
static float gtr_squeeze(struct fx_guitar*s,float*x,size_t n){
 float lowest=1;
 for(size_t j=0;j<n;++j){float*o=x+j*2,peak=fmaxf(fabsf(o[0]),fabsf(o[1]));
  s->env=flush(peak+(peak>s->env?s->env_attack:s->env_release)*(s->env-peak));
  float over=20.f*log10f(fmaxf(s->env,1e-9f))-s->threshold,reduction=0;
  if(over>3.f)reduction=over*s->slope;
  else if(over>-3.f){float d=over+3.f;reduction=s->slope*d*d/12.f;} /* 6 dB soft knee */
  float g=gtr_lin(-reduction);lowest=fminf(lowest,g);
  for(unsigned c=0;c<2;++c){float wet=gtr_tick(s->f,o[c]*g*s->makeup,c);
   o[c]=o[c]*(1.f-s->blend)*s->level+wet*s->blend;}
 }return lowest;
}
static void gtr_lift(struct fx_guitar*s,float*x,size_t n){
 for(size_t j=0;j<n;++j)for(unsigned c=0;c<2;++c){
  float y=x[j*2+c]*s->boost;
  for(unsigned k=0;k<4;++k)y=gtr_tick(s->f+k,y,c);
  if(s->fat){y=gtr_tick(s->f+4,y,c);y=tanhf(y*1.2f)/1.2f;}
  x[j*2+c]=y*s->level;
 }
}
static float gtr_process(void*object,float*x,size_t frames){
 struct fx_guitar*s=object;float lowest=1;
 for(size_t at=0;at<frames;){size_t n=frames-at;if(n>32)n=32;
  if(s->remaining){if(n>s->remaining)n=s->remaining;float step=(float)n/s->remaining;
   for(unsigned i=0;i<GTR_PARAMS;++i)s->p[i]+=(s->target[i]-s->p[i])*step;
   s->remaining-=(unsigned)n;gtr_config(s);}
  float*b=x+at*2;
  if(s->id==FX_OWN_GTR_HUSH)lowest=fminf(lowest,gtr_hush(s,b,n));
  else if(s->id==FX_OWN_GTR_SQUEEZE)lowest=fminf(lowest,gtr_squeeze(s,b,n));
  else if(s->id==FX_OWN_GTR_LIFT)gtr_lift(s,b,n);
  else gtr_dirt(s,b,n);
  at+=n;
 }return lowest;
}
