/* Speech-band emulation, no radio receiver/network. Three independently
 * filtered voices crossfade on Mode changes; one voice runs at steady state.
 * Nonlinearity runs at 2x with shared fourth-order anti-imaging/alias filters. */
#include "fx_radio.h"
struct radio_voice {struct gtr_bq band[4],up[2],down[2];float dc_x,dc_y;};
struct fx_radio {
 uint32_t id;double rate;float p[6],target[6],weight[3];unsigned remaining,tick,dirty;
 struct radio_voice voice[3];float drive,trim,level,mix,noise,pole,mode_pole;uint32_t rng;float configured_tone;
};
static void radio_config(struct fx_radio*s){
 float tone=s->p[1];s->drive=gtr_lin(30.f*s->p[2]);s->level=gtr_lin(-18.f+24.f*s->p[5]);
 s->trim=1.f/sqrtf(s->drive);
 s->mix=s->p[4];s->noise=s->p[3]<=0.f?0.f:gtr_lin(-78.f+54.f*s->p[3]);
 if(tone==s->configured_tone)return;
 s->configured_tone=tone;
 const float lo[3]={600.f-300.f*tone,500.f-150.f*tone,400.f-240.f*tone};
 const float hi[3]={1800.f+2400.f*tone,1600.f+2000.f*tone,2600.f+3400.f*tone};
 for(unsigned m=0;m<3;++m){struct radio_voice*v=s->voice+m;
  for(unsigned k=0;k<2;++k){gtr_set(v->band+k,GTR_HP,lo[m],.7071,0,s->rate);gtr_set(v->band+2+k,GTR_LP,hi[m],.7071,0,s->rate);}
 }
}
static void*radio_create(double rate,const float*p){
 struct fx_radio*s=calloc(1,sizeof *s);if(!s)return NULL;s->id=FX_OWN_RADIO;s->rate=rate;s->rng=0x6d706372u;
 for(unsigned i=0;i<6;++i)s->p[i]=s->target[i]=fx_guitar_clamp(p[i]);
 s->weight[fx_radio_mode(s->p[0])]=1;s->pole=expf((float)(-TAU*20./rate));s->mode_pole=gtr_pole(rate,5.f);
 for(unsigned m=0;m<3;++m)for(unsigned k=0;k<2;++k){
  double q=k?1.3066:.5412;
  gtr_set(s->voice[m].up+k,GTR_LP,rate*.46,q,0,rate*2);
  gtr_set(s->voice[m].down+k,GTR_LP,rate*.46,q,0,rate*2);
 }
 s->configured_tone=-1.f;radio_config(s);return s;
}
static void radio_update(void*object,const float*p){struct fx_radio*s=object;
 for(unsigned i=0;i<6;++i)s->target[i]=fx_guitar_clamp(p[i]);
 s->remaining=(unsigned)(s->rate*.02);
}
static float radio_clip(unsigned mode,float x){
 if(mode==1){float y=fmaxf(-1.f,fminf(1.f,x));return y*(1.5f-.5f*y*y);} /* harder transmitter knee */
 if(mode==2)return tanhf(x+.12f)-.1194273f; /* asymmetrical AM-like saturation */
 return tanhf(x);
}
static float radio_process(void*object,float*x,size_t frames){struct fx_radio*s=object;
 const unsigned mode=fx_radio_mode(s->target[0]);
 for(size_t j=0;j<frames;++j){
  if(s->remaining){for(unsigned i=0;i<6;++i)s->p[i]+=(s->target[i]-s->p[i])/s->remaining;--s->remaining;s->dirty=1;}
  if(!s->tick){if(s->dirty){radio_config(s);s->dirty=0;}s->tick=16;}--s->tick;
  float dry[2]={x[2*j],x[2*j+1]},mono=(dry[0]+dry[1])*.5f;
  s->rng^=s->rng<<13;s->rng^=s->rng>>17;s->rng^=s->rng<<5;
  float noise=((float)(s->rng>>8)/8388608.f-1.f)*s->noise,wet=0,sum=0;

  for(unsigned m=0;m<3;++m){float target=m==mode?1.f:0.f;
   if(m!=mode&&s->weight[m]==0)continue;
   s->weight[m]=target+s->mode_pole*(s->weight[m]-target);
   if(s->weight[m]<1e-6f&&target==0){s->weight[m]=0;continue;}
   struct radio_voice*v=s->voice+m;float in=gtr_tick(v->band+1,gtr_tick(v->band,mono+noise,0),0)*s->drive;
   float a=radio_clip(m,gtr_tick(v->up+1,gtr_tick(v->up,2.f*in,0),0));
   float b=radio_clip(m,gtr_tick(v->up+1,gtr_tick(v->up,0,0),0));
   gtr_tick(v->down+1,gtr_tick(v->down,a,0),0);
   float y=gtr_tick(v->down+1,gtr_tick(v->down,b,0),0);
   float dc=flush(y-v->dc_x+s->pole*v->dc_y);v->dc_x=y;v->dc_y=dc;
   y=gtr_tick(v->band+3,gtr_tick(v->band+2,dc,0),0)*s->trim;
   wet+=s->weight[m]*y;sum+=s->weight[m];
  }
  if(sum>0)wet/=sum;
  for(unsigned c=0;c<2;++c)x[2*j+c]=(dry[c]*(1.f-s->mix)+wet*s->mix)*s->level;
 }
 return 1.f;
}
