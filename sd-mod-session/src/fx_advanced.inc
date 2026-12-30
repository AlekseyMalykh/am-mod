/* Original Am MOD DSP. Included after the existing fractional pitch reader.
 * Objects/large delay storage are prepared off RT. Audio owns every state. */
#include "fx_advanced.h"
struct adv_bq {double b0,b1,b2,a1,a2,z1[2],z2[2];};
static void adv_coeff(struct adv_bq*b,int kind,double hz,double q,double db,double rate){
 hz=fmax(10,fmin(hz,rate*.45));q=fmax(.1,q);
 double w=TAU*hz/rate,c=cos(w),s=sin(w),a=s/(2*q),A=pow(10,db/40),a0=1+a;
 double b0,b1,b2,a1=-2*c,a2=1-a;
 if(kind==0){b0=b2=(1-c)*.5;b1=1-c;}
 else if(kind==1){b0=b2=(1+c)*.5;b1=-(1+c);}
 else if(kind==2){b0=a;b1=0;b2=-a;}
 else {b0=1+a*A;b1=-2*c;b2=1-a*A;a0=1+a/A;a2=1-a/A;}
 b->b0=b0/a0;b->b1=b1/a0;b->b2=b2/a0;b->a1=a1/a0;b->a2=a2/a0;
}
static float adv_tick(struct adv_bq*b,float in,unsigned c){
 double y=b->b0*in+b->z1[c];b->z1[c]=b->b1*in-b->a1*y+b->z2[c];b->z2[c]=b->b2*in-b->a2*y;
 if(!isfinite(y)){b->z1[c]=b->z2[c]=0;return 0;}
 if(fabs(b->z1[c])<1e-25)b->z1[c]=0;
 if(fabs(b->z2[c])<1e-25)b->z2[c]=0;
 return (float)y;
}
static float adv_db(float v){return 20.f*log10f(fmaxf(v,1e-12f));}
static float adv_pole(double rate,float ms){return expf(-1000.f/((float)rate*ms));}
static float adv_envelope(float old,float input,float attack,float release){return input+(input>old?attack:release)*(old-input);}
static float adv_compression(float level,float threshold,float ratio,float knee){
 float over=level-threshold,slope=1-1/ratio;
 if(knee>0&&over> -knee*.5f&&over<knee*.5f){float d=over+knee*.5f;return slope*d*d/(2*knee);}
 return over>0?over*slope:0;
}
struct fx_advanced {
 uint32_t id;double rate;float p[32],target[32];unsigned remaining;
 struct adv_bq detector[3],eq[3],split[12];
 float envelope[3],gain[3],gr[3],attack[3],release[3],desired[3],makeup[3];
 /* Physical values are refreshed on creation and every smoothing step.
  * Envelope followers and filter memories remain per instance and band. */
 float frequency[3],quality[3],threshold[3],range[3],base_db[3],ratio[3],knee[3];
 float output,gr_pole;
 /* Eight modulated FDN delays, stereo pre-delay, four input diffusers. */
 float *line[8],*pre,*diff[4];unsigned capacity,pos[8],pre_capacity,pre_pos,diff_len[4],diff_pos[4];
 float delay[8],delay_target[8],feedback[8],lp[8],damping,phase,modulation,mix,pre_delay,shimmer_mix;
 struct pitchc shimmer;
};
static _Thread_local uint32_t adv_meter_id;
static _Thread_local float adv_meter_bands[3];
void fx_own_meter_reset(void){adv_meter_id=0;memset(adv_meter_bands,0,sizeof adv_meter_bands);}
uint32_t fx_own_meter(float bands[3]){memcpy(bands,adv_meter_bands,sizeof adv_meter_bands);return adv_meter_id;}
static void adv_destroy(void*object){
 struct fx_advanced*s=object;if(!s)return;
 for(unsigned i=0;i<8;++i)free(s->line[i]);
 for(unsigned i=0;i<4;++i)free(s->diff[i]);
 free(s->pre);free(s->shimmer.buf);free(s);
}
static void adv_config(struct fx_advanced*s,int parameters_changed){
 if(parameters_changed)
  s->gr_pole=adv_pole(s->rate,2);
 if(s->id==FX_OWN_DYNAMIC_EQ){
  for(unsigned b=0;b<3;++b){
   if(parameters_changed){
    unsigned i=b*6;
    s->frequency[b]=fx_advanced_value(s->id,i,s->p[i]);
    s->quality[b]=fx_advanced_value(s->id,i+4,s->p[i+4]);
    s->attack[b]=adv_pole(s->rate,5);
    s->release[b]=adv_pole(s->rate,fx_advanced_value(s->id,i+5,s->p[i+5]));
    s->threshold[b]=fx_advanced_value(s->id,i+3,s->p[i+3]);
    s->range[b]=fx_advanced_value(s->id,i+2,s->p[i+2]);
    s->base_db[b]=fx_advanced_value(s->id,i+1,s->p[i+1]);
    adv_coeff(s->detector+b,2,s->frequency[b],s->quality[b],0,s->rate);
   }
   float reduction=-s->range[b]*fmaxf(0,fminf(1,(adv_db(s->envelope[b])-s->threshold[b])/12));
   if(parameters_changed||reduction!=s->desired[b])
    adv_coeff(s->eq+b,3,s->frequency[b],s->quality[b],s->base_db[b]-reduction,s->rate);
   s->desired[b]=reduction;
  }
 }else if(s->id==FX_OWN_MULTIBAND){
  if(parameters_changed){
   float lo=fx_advanced_value(s->id,18,s->p[18]),hi=fx_advanced_value(s->id,19,s->p[19]);
   /* LR4 sections share coefficients, never the two delay registers. */
   for(unsigned i=0;i<12;++i){
    unsigned first=(i<4?0u:4u)+(i&2u);
    if(i==first)adv_coeff(s->split+i,(i&2u)!=0,i<4?lo:hi,.7071067811865476,0,s->rate);
    else{
     struct adv_bq*dst=s->split+i,*src=s->split+first;
     dst->b0=src->b0;dst->b1=src->b1;dst->b2=src->b2;dst->a1=src->a1;dst->a2=src->a2;
    }
   }
   for(unsigned b=0;b<3;++b){unsigned i=b*6;
    s->threshold[b]=fx_advanced_value(s->id,i,s->p[i]);
    s->ratio[b]=fx_advanced_value(s->id,i+1,s->p[i+1]);
    s->makeup[b]=powf(10,fx_advanced_value(s->id,i+2,s->p[i+2])*.05f);
    s->attack[b]=adv_pole(s->rate,fx_advanced_value(s->id,i+3,s->p[i+3]));
    s->release[b]=adv_pole(s->rate,fx_advanced_value(s->id,i+4,s->p[i+4]));
    s->knee[b]=fx_advanced_value(s->id,i+5,s->p[i+5]);
   }
   s->output=powf(10,fx_advanced_value(s->id,20,s->p[20])*.05f);
  }
  for(unsigned b=0;b<3;++b){
   float db=adv_compression(adv_db(s->envelope[b]),s->threshold[b],s->ratio[b],s->knee[b]);
   s->desired[b]=db==0?1.f:powf(10,-db*.05f);
  }
 }else if(s->id==FX_OWN_DEESSER){
  if(parameters_changed){
   float width=fx_advanced_value(s->id,3,s->p[3]),q=1/(2*sinhf(.34657359028f*width));
   adv_coeff(s->detector,2,fx_advanced_value(s->id,0,s->p[0]),q,0,s->rate);
   s->attack[0]=adv_pole(s->rate,fx_advanced_value(s->id,4,s->p[4]));
   s->release[0]=adv_pole(s->rate,fx_advanced_value(s->id,5,s->p[5]));
   s->threshold[0]=fx_advanced_value(s->id,1,s->p[1]);
   s->range[0]=fx_advanced_value(s->id,2,s->p[2]);
  }
  float gr=fminf(s->range[0],fmaxf(0,adv_db(s->envelope[0])-s->threshold[0]));
  s->desired[0]=gr==0?1.f:powf(10,-gr*.05f);
 }else {
  static const float times[8]={.0311f,.0437f,.0479f,.0593f,.0617f,.0731f,.0797f,.0899f};
  float size=(fx_advanced_value(s->id,1,s->p[1])-10)/90,decay=fx_advanced_value(s->id,0,s->p[0]);
  int plate=fx_advanced_value(s->id,6,s->p[6])==1;
  for(unsigned i=0;i<8;++i){s->delay_target[i]=times[i]*(.45f+1.25f*size)*(plate?.73f:1.f)*(float)s->rate;
   s->feedback[i]=powf(10,-3*s->delay_target[i]/((float)s->rate*decay));}
  s->damping=1-expf((float)(-TAU)*fminf(fx_advanced_value(s->id,4,s->p[4]),(float)s->rate*.45f)/(float)s->rate);
  s->shimmer_mix=fx_advanced_value(s->id,6,s->p[6])==2?.15f:0;
  s->modulation=s->p[5]*5;s->mix=s->p[2];s->pre_delay=fx_advanced_value(s->id,3,s->p[3])*(float)s->rate*.001f;
 }
}
static void*adv_create(uint32_t id,double rate,const float*p){
 struct fx_advanced*s=calloc(1,sizeof *s);if(!s)return NULL;s->id=id;s->rate=rate;
 for(unsigned i=0;i<32;++i)s->p[i]=s->target[i]=fmaxf(0,fminf(1,isfinite(p[i])?p[i]:0));
 for(unsigned i=0;i<3;++i)s->gain[i]=1;
 adv_config(s,1);
 if(id==FX_OWN_SPACE_VERB){int ok=1;s->capacity=(unsigned)(rate*.20)+16;s->pre_capacity=(unsigned)(rate*.201)+2;
  s->pre=calloc((size_t)s->pre_capacity*2,sizeof(float));ok&=s->pre!=NULL;
  for(unsigned i=0;i<8;++i){s->line[i]=calloc(s->capacity,sizeof(float));ok&=s->line[i]!=NULL;s->delay[i]=s->delay_target[i];}
  static const float lengths[4]={.0047f,.0091f,.0061f,.0113f};
  for(unsigned i=0;i<4;++i){s->diff_len[i]=(unsigned)(rate*lengths[i])+1;s->diff[i]=calloc(s->diff_len[i],sizeof(float));ok&=s->diff[i]!=NULL;}
  ok&=pitch_init(&s->shimmer,(unsigned)(rate*.12));if(!ok){adv_destroy(s);return NULL;}
 }return s;
}
static void adv_update(void*object,const float*p){struct fx_advanced*s=object;
 for(unsigned i=0;i<32;++i)s->target[i]=fmaxf(0,fminf(1,isfinite(p[i])?p[i]:0));
 s->remaining=(unsigned)(s->rate*.02);
}
/* FX-OPT2E: bounded ring increment without division. */
static inline unsigned adv_ring_next(unsigned pos,unsigned capacity){
 unsigned next=pos+1;
 return next==capacity?0:next;
}
static float adv_read(const float*line,unsigned capacity,unsigned pos,float delay){
 float at=(float)pos-fmaxf(1,delay);while(at<0)at+=capacity;unsigned i=(unsigned)at;float f=at-i;
 /* Adding capacity to a tiny negative fraction can round up to capacity. */
 if(i==capacity)i=0;
 return line[i]*(1-f)+line[adv_ring_next(i,capacity)]*f;
}
static float adv_diffuse(struct fx_advanced*s,unsigned i,float in){
 unsigned at=s->diff_pos[i];float old=s->diff[i][at],out=old-.65f*in;
 s->diff[i][at]=flush(in+.65f*out);s->diff_pos[i]=adv_ring_next(at,s->diff_len[i]);return out;
}
static void adv_verb_tick(struct fx_advanced*s,float*x){
 float in[2]={x[0],x[1]},wet_in[2];
 unsigned d=(unsigned)s->pre_delay;
 /* Pre-delay is at most 200 ms, capacity exceeds 201 ms. */
 unsigned at=s->pre_pos>=d?s->pre_pos-d:s->pre_pos+s->pre_capacity-d;
 for(unsigned c=0;c<2;++c){
  s->pre[s->pre_pos*2+c]=in[c];wet_in[c]=s->pre[at*2+c];wet_in[c]=adv_diffuse(s,c*2,wet_in[c]);wet_in[c]=adv_diffuse(s,c*2+1,wet_in[c]);}
 s->pre_pos=adv_ring_next(s->pre_pos,s->pre_capacity);s->phase+=(float)(.13/s->rate);if(s->phase>=1)s->phase-=1;
 float taps[8],feedback[8],mono=0,l=0,r=0;
 for(unsigned i=0;i<8;++i){s->delay[i]+=(s->delay_target[i]-s->delay[i])*.001f;
  float mod=s->modulation==0.0f?0.0f:
      sinf((float)TAU*(s->phase+i*.1237f))*s->modulation;
  taps[i]=adv_read(s->line[i],s->capacity,s->pos[i],s->delay[i]+mod);
  s->lp[i]=flush(s->lp[i]+s->damping*(taps[i]-s->lp[i]));feedback[i]=s->lp[i];mono+=s->lp[i]*.35355339059f;
  l+=taps[i]*(i&1?-.35355339059f:.35355339059f);r+=taps[i]*(i&2?-.35355339059f:.35355339059f);
 }
 for(unsigned stride=1;stride<8;stride*=2)for(unsigned at=0;at<8;at+=stride*2)for(unsigned j=0;j<stride;++j){float a=feedback[at+j],b=feedback[at+j+stride];feedback[at+j]=a+b;feedback[at+j+stride]=a-b;}
 float shimmer=s->shimmer_mix,octave=0;
 if(shimmer)octave=pitch_tick(&s->shimmer,mono,2,s->rate*.04);
 else{
  /* Keep the history warm for live mode changes, omit unused read heads. */
  struct pitchc *p=&s->shimmer;
  pitch_advance(p,2,s->rate*.04);
  p->buf[p->w]=mono;p->w=(p->w+1)&p->mask;
 }
 for(unsigned i=0;i<8;++i){float f=feedback[i]*.35355339059f;
  f=(1-shimmer)*f+shimmer*octave*.35355339059f;
  float injection=(i&1?wet_in[1]:wet_in[0])*.25f;
  s->line[i][s->pos[i]]=flush(injection+s->feedback[i]*f);s->pos[i]=adv_ring_next(s->pos[i],s->capacity);
 }x[0]=in[0]*(1-s->mix)+l*s->mix;x[1]=in[1]*(1-s->mix)+r*s->mix;
}
static float adv_process(void*object,float*x,size_t frames){
 struct fx_advanced*s=object;float max_reduction=0,meters[3]={0};
 float minimum_gain[3]={1,1,1};
 for(size_t at=0;at<frames;){size_t n=frames-at;if(n>32)n=32;
  const int parameters_changed=s->remaining!=0;
  const int configure=parameters_changed||s->id!=FX_OWN_SPACE_VERB;
  if(s->remaining){if(n>s->remaining)n=s->remaining;float step=(float)n/s->remaining;
   for(unsigned i=0;i<32;++i)s->p[i]+=(s->target[i]-s->p[i])*step;
   s->remaining-=(unsigned)n;}
  if(configure)adv_config(s,parameters_changed);
  for(size_t j=0;j<n;++j){float*sample=x+(at+j)*2;
   if(s->id==FX_OWN_SPACE_VERB){adv_verb_tick(s,sample);continue;}
   float original[2]={sample[0],sample[1]};
   if(s->id==FX_OWN_DYNAMIC_EQ){
    for(unsigned b=0;b<3;++b){float peak=0;for(unsigned c=0;c<2;++c){float detected=adv_tick(s->detector+b,original[c],c);peak=fmaxf(peak,fabsf(detected));sample[c]=adv_tick(s->eq+b,sample[c],c);}
     s->envelope[b]=adv_envelope(s->envelope[b],peak,s->attack[b],s->release[b]);meters[b]=fmaxf(meters[b],s->desired[b]);}
   }else if(s->id==FX_OWN_MULTIBAND){float bands[3][2];
    for(unsigned c=0;c<2;++c){float lo=adv_tick(s->split+1,adv_tick(s->split,original[c],c),c),rest=adv_tick(s->split+3,adv_tick(s->split+2,original[c],c),c);
     /* Phase-compensate Low at the upper LR4 split: flat unity sum. */
     bands[0][c]=adv_tick(s->split+5,adv_tick(s->split+4,lo,c),c)+adv_tick(s->split+7,adv_tick(s->split+6,lo,c),c);
     bands[1][c]=adv_tick(s->split+9,adv_tick(s->split+8,rest,c),c);bands[2][c]=adv_tick(s->split+11,adv_tick(s->split+10,rest,c),c);sample[c]=0;}
    for(unsigned b=0;b<3;++b){s->envelope[b]=adv_envelope(s->envelope[b],fmaxf(fabsf(bands[b][0]),fabsf(bands[b][1])),s->attack[b],s->release[b]);
     s->gain[b]=s->desired[b]+s->gr_pole*(s->gain[b]-s->desired[b]);minimum_gain[b]=fminf(minimum_gain[b],s->gain[b]);
     for(unsigned c=0;c<2;++c)sample[c]+=bands[b][c]*s->gain[b]*s->makeup[b]*s->output;}
   }else {float band[2],peak=0;for(unsigned c=0;c<2;++c){band[c]=adv_tick(s->detector,original[c],c);peak=fmaxf(peak,fabsf(band[c]));}
    s->envelope[0]=adv_envelope(s->envelope[0],peak,s->attack[0],s->release[0]);s->gain[0]=s->desired[0]+s->gr_pole*(s->gain[0]-s->desired[0]);minimum_gain[0]=fminf(minimum_gain[0],s->gain[0]);
    for(unsigned c=0;c<2;++c)sample[c]=s->p[6]<.5f?original[c]+(s->gain[0]-1)*band[c]:original[c]*s->gain[0];
   }
  }at+=n;
 }
 /* Peak reduction is monotone in minimum gain. Convert once per block. */
 if(s->id==FX_OWN_DEESSER)meters[0]=fmaxf(0.f,-adv_db(minimum_gain[0]));
 if(s->id==FX_OWN_MULTIBAND)
  for(unsigned b=0;b<3;++b)
   meters[b]=fmaxf(0.0f,-adv_db(minimum_gain[b]));
 for(unsigned b=0;b<3;++b){adv_meter_bands[b]=meters[b];max_reduction=fmaxf(max_reduction,meters[b]);}
 /* Largest reduction in dB gives the smallest linear gain. */
 adv_meter_id=s->id;return max_reduction>0?powf(10,-max_reduction*.05f):1.f;
}
