/* Tide / Orbit / Echo / Coil. Uses the shared biquads above; all delay storage
 * is allocated on create. Audio/update never allocate or access files/clocks.
 * The fixed 16-frame coefficient cadence is independent of host block size. */
struct fx_pedal_time {
 uint32_t id;double rate,phase;float p[6],target[6],v[6];unsigned remaining,tick,dirty;
 float *line;unsigned mask,w;
 struct gtr_bq tone[2];
 float allpass[2][6],coefficient[6],feedback[2];
 float spring[2][6][172];unsigned spring_pos[6],spring_size[6];
 float delay,delay_next,requested,fade,level,orbit_scale;unsigned fading;float coil_gain[2];
};
static float pedal_read(const struct fx_pedal_time*s,unsigned c,float delay){
 delay=fmaxf(1.f,fminf((float)s->mask-1.f,delay));
 unsigned whole=(unsigned)delay;float fraction=delay-whole;
 const float*b=s->line+(size_t)c*(s->mask+1u);
 float a=b[(s->w-whole)&s->mask],b1=b[(s->w-whole-1u)&s->mask];
 return a+(b1-a)*fraction;
}
static void pedal_orbit_coeff(struct fx_pedal_time*s){
 for(unsigned k=0;k<6;++k){
  double hz=s->v[4]*pow(2.0,(s->v[1]*.022*sin(s->phase))+(k-2.5)*.24);
  double t=tan(TAU*.5*fmax(30.,fmin(hz,s->rate*.35))/s->rate);
  s->coefficient[k]=(float)((1.-t)/(1.+t));
 }
}
static void pedal_config(struct fx_pedal_time*s){
 for(unsigned i=0;i<6;++i)s->v[i]=fx_guitar_value(s->id,i,s->p[i]);
 s->level=gtr_lin(s->v[5]);s->orbit_scale=sqrtf(1.f-s->p[3]*s->p[3]*.5625f);
 if(s->id==FX_OWN_GTR_ECHO||s->id==FX_OWN_GTR_COIL){
  unsigned i=s->id==FX_OWN_GTR_ECHO?3:1;
  gtr_set(s->tone,GTR_LP,s->v[i],.7071,0,s->rate);
  gtr_set(s->tone+1,GTR_HP,s->id==FX_OWN_GTR_COIL?140:35,.7071,0,s->rate);
 }
 if(s->id==FX_OWN_GTR_COIL){
  s->coil_gain[0]=expf(-6.907755f*.0413f/s->v[0]);
  s->coil_gain[1]=expf(-6.907755f*.0537f/s->v[0]);
 }
 if(s->id==FX_OWN_GTR_ORBIT)pedal_orbit_coeff(s);
}
static void pedal_destroy(void*object){struct fx_pedal_time*s=object;if(s){free(s->line);free(s);}}
static void*pedal_create(uint32_t id,double rate,const float*p){
 struct fx_pedal_time*s=calloc(1,sizeof *s);if(!s)return NULL;
 s->id=id;s->rate=rate;
 for(unsigned i=0;i<6;++i)s->p[i]=s->target[i]=fx_guitar_clamp(p[i]);
 if(id!=FX_OWN_GTR_ORBIT){
  double seconds=id==FX_OWN_GTR_ECHO?1.51:id==FX_OWN_GTR_TIDE?.06:.12;
  unsigned size=2;while(size<(unsigned)(seconds*rate)+4)size*=2;
  s->mask=size-1;s->line=calloc((size_t)size*2,sizeof(float));
  if(!s->line){pedal_destroy(s);return NULL;}
 }
 static const unsigned primes[6]={3,5,11,17,29,43};
 for(unsigned i=0;i<6;++i){unsigned n=(unsigned)lround(primes[i]*rate/48000.);s->spring_size[i]=n?n:1;}
 pedal_config(s);s->delay=s->requested=s->v[0]*(float)rate*.001f;return s;
}
static void pedal_update(void*object,const float*p){struct fx_pedal_time*s=object;
 for(unsigned i=0;i<6;++i)s->target[i]=fx_guitar_clamp(p[i]);
 if(s->id==FX_OWN_GTR_ECHO)s->requested=fx_guitar_value(s->id,0,s->target[0])*(float)s->rate*.001f;
 s->remaining=(unsigned)(s->rate*.02);
}
static float pedal_spring(struct fx_pedal_time*s,float in,unsigned c){
 float y=in;
 for(unsigned k=0;k<6;++k){unsigned at=s->spring_pos[k];float*b=s->spring[c][k];
  float g=.35f+.32f*s->v[3]*.01f,delayed=b[at];
  float out=delayed-g*y;b[at]=flush(y+g*out);y=out;
 }
 return y;
}
static float pedal_process(void*object,float*x,size_t frames){
 struct fx_pedal_time*s=object;
 for(size_t j=0;j<frames;++j){
  if(s->remaining){for(unsigned i=0;i<6;++i)s->p[i]+=(s->target[i]-s->p[i])/s->remaining;--s->remaining;s->dirty=1;}
  if(!s->tick){if(s->dirty){pedal_config(s);s->dirty=0;}else if(s->id==FX_OWN_GTR_ORBIT)pedal_orbit_coeff(s);s->tick=16;}--s->tick;
  float dry[2]={x[2*j],x[2*j+1]},wet[2]={0,0};
  float mix=s->v[2]*.01f,level=s->level;
  if(s->id==FX_OWN_GTR_TIDE){
   float base=s->v[3]*(float)s->rate*.001f;
   for(unsigned c=0;c<2;++c){float lfo=(float)sin(s->phase+c*s->v[4]*.01*TAU*.25);
    wet[c]=pedal_read(s,c,base*(1.f+.45f*s->v[1]*.01f*lfo));
    s->line[(size_t)c*(s->mask+1u)+s->w]=dry[c];}
  }else if(s->id==FX_OWN_GTR_ORBIT){
   float fb=s->v[3]*.01f;
   for(unsigned c=0;c<2;++c){float y=dry[c]*s->orbit_scale+s->feedback[c]*fb;
    for(unsigned k=0;k<6;++k){float a=s->coefficient[k],out=s->allpass[c][k]-a*y;
     s->allpass[c][k]=flush(y+a*out);y=out;}
    s->feedback[c]=flush(y);wet[c]=y;
   }
  }else if(s->id==FX_OWN_GTR_ECHO){
   /* Time changes crossfade two read heads, preserving repeats without an
    * abrupt pointer jump or continually resetting the fade during a knob turn. */
   float requested=s->requested;
   if(!s->fading&&fabsf(requested-s->delay)>.1f){s->delay_next=requested;s->fade=0;s->fading=1;}
   for(unsigned c=0;c<2;++c){float a=pedal_read(s,c,s->delay);
    wet[c]=s->fading?a+(pedal_read(s,c,s->delay_next)-a)*s->fade:a;
    wet[c]=gtr_tick(s->tone,gtr_tick(s->tone+1,wet[c],c),c);}
   float width=s->v[4]*.01f,fb=s->v[1]*.01f;
   for(unsigned c=0;c<2;++c)s->line[(size_t)c*(s->mask+1u)+s->w]=flush(dry[c]+fb*(wet[c]*(1.f-width)+wet[1-c]*width));
   if(s->fading){s->fade+=1.f/(float)(s->rate*.06);if(s->fade>=1){s->delay=s->delay_next;s->fading=0;}}
  }else{
   /* Two coupled, incommensurate spring lines and six short allpasses per
    * channel: frequency-dependent group delay gives the metallic dispersion.
    * Feedback is a damped orthogonal rotation, not an unstable cross-sum. */
   wet[0]=pedal_read(s,0,(float)s->rate*.0413f);
   wet[1]=pedal_read(s,1,(float)s->rate*.0537f);
   float tank[2]={(wet[0]+wet[1])*.70710678f,(wet[1]-wet[0])*.70710678f};
   for(unsigned c=0;c<2;++c){float y=pedal_spring(s,.3f*dry[c]+tank[c]*s->coil_gain[c],c);
    s->line[(size_t)c*(s->mask+1u)+s->w]=flush(gtr_tick(s->tone,gtr_tick(s->tone+1,y,c),c));}
   float mid=(wet[0]+wet[1])*.5f,side=(wet[0]-wet[1])*.5f*s->v[4]*.01f;
   wet[0]=mid+side;wet[1]=mid-side;
   for(unsigned k=0;k<6;++k)if(++s->spring_pos[k]>=s->spring_size[k])s->spring_pos[k]=0;
  }
  for(unsigned c=0;c<2;++c)x[2*j+c]=(dry[c]*(1.f-mix)+wet[c]*mix)*level;
  if(s->line)s->w=(s->w+1u)&s->mask;
  if(s->id==FX_OWN_GTR_TIDE||s->id==FX_OWN_GTR_ORBIT){s->phase+=TAU*s->v[0]/s->rate;if(s->phase>=TAU)s->phase-=TAU;}
 }
 return 1.f;
}
