/* Stereo converter with a common clock, input slew, sample-and-hold and
 * reconstruction filter. No per-block allocation or random noise floor. */
struct drum_values {float clock,drive,mix,tone,level,steps;};
struct drum_color {
 uint32_t id;float rate,phase;
 struct drum_values now,target;
 float pre[2],held[2],post[2];
 unsigned ramp;
};
static void drum_update(void*ptr,const float*parameters){
 struct drum_color*s=ptr;float p[6];
 for(unsigned i=0;i<6;i++)p[i]=fminf(1,fmaxf(0,parameters[i]));
 s->target=(struct drum_values){fminf(1,(8000+36100*p[3])/s->rate),1+5*p[1]*p[1],
   p[2],p[4],powf(10.f,(24*p[5]-18)/20),p[0]<.25f?127:p[0]<.75f?2047:32767};
 s->ramp=(unsigned)(s->rate*.008f);
}
static void*drum_create(double rate,const float*p){
 struct drum_color*s=calloc(1,sizeof *s);if(!s)return NULL;
 s->id=FX_OWN_DRUM_COLOR;s->rate=(float)rate;drum_update(s,p);
 s->now=s->target;s->ramp=0;s->phase=1-s->now.clock;return s;
}
static float drum_process(void*ptr,float*pcm,size_t n){
 struct drum_color*s=ptr;struct drum_values*v=&s->now;
 for(size_t j=0;j<n;++j){
  if(s->ramp){
   float a=1.f/s->ramp;
#define DRUM_SMOOTH(k) v->k+=(s->target.k-v->k)*a
   DRUM_SMOOTH(clock);DRUM_SMOOTH(drive);DRUM_SMOOTH(mix);DRUM_SMOOTH(level);DRUM_SMOOTH(tone);
#undef DRUM_SMOOTH
   v->steps=s->target.steps;if(!--s->ramp)*v=s->target;
  }
  s->phase+=v->clock;int latch=s->phase>=1;if(latch)s->phase-=1;
  float input=.2f+.79f*v->clock;
  float output=(.13f+.86f*v->tone)*(.4f+.6f*v->clock);
  for(unsigned c=0;c<2;++c){
   float dry=pcm[2*j+c];if(!isfinite(dry))dry=0;
   s->pre[c]=flush(s->pre[c]+input*(dry-s->pre[c]));
   if(latch){
    float x=fminf(1.5f,fmaxf(-1.5f,s->pre[c]*v->drive));
    float shaped=x*(1.f-(4.f/27.f)*x*x);
    s->held[c]=roundf(shaped*v->steps)/v->steps;
   }
   s->post[c]=flush(s->post[c]+output*(s->held[c]-s->post[c]));
   pcm[2*j+c]=(dry+(s->post[c]-dry)*v->mix)*v->level;
  }
 }
 return 1;
}
