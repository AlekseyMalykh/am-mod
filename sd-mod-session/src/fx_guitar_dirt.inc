/* Copper (overdrive), Gravel (distortion), Wool (fuzz): shared 2x oversampled clipper.
 * Textual include for fx_guitar.inc. Pre filters in f[], tone stack in post[]. */
#define GTR_DIRT_TRIM .35f
static void gtr_dirt_config(struct fx_guitar*s,const float*v){
 const uint32_t id=s->id;const double r=s->rate,r2=s->rate*2;
 gtr_set(s->up+0,GTR_LP,r*.46,.5412,0,r2);gtr_set(s->up+1,GTR_LP,r*.46,1.3066,0,r2);
 gtr_set(s->down+0,GTR_LP,r*.46,.5412,0,r2);gtr_set(s->down+1,GTR_LP,r*.46,1.3066,0,r2);
 s->dc_pole=(float)(1.0-TAU*10.0/r);s->level=gtr_lin(v[2]);s->drive=gtr_lin(v[0]);
 s->gate_attack=gtr_pole(r,1.f);s->gate_release=gtr_pole(r,30.f);
 if(id==FX_OWN_GTR_COPPER){
  gtr_set(s->f+0,GTR_HP,v[4],.7071,0,r);gtr_set(s->f+1,GTR_PEAK,800,.7,v[3],r);
  gtr_set(s->post+0,GTR_LP,v[1],.7071,0,r);
  s->mix=v[5]*.01f;s->gated=0;
 }else if(id==FX_OWN_GTR_GRAVEL){
  gtr_set(s->f+0,GTR_HP,80,.7071,0,r);gtr_set(s->f+1,GTR_PEAK,1000,.7,0,r);
  gtr_set(s->post+0,GTR_LP,v[1],.7071,0,r);
  gtr_set(s->post+1,GTR_LOW_SHELF,100,.7071,v[3],r);gtr_set(s->post+2,GTR_HIGH_SHELF,3000,.7071,v[4],r);
  s->mix=1;s->gated=v[5]>-100.f;s->gate_open=gtr_lin(v[5]);
 }else {
  gtr_set(s->f+0,GTR_HP,40,.7071,0,r);gtr_set(s->f+1,GTR_PEAK,1000,.7,0,r);
  gtr_set(s->post+0,GTR_LP,700,.7071,0,r);gtr_set(s->post+1,GTR_HP,600,.7071,0,r);
  gtr_set(s->post+2,GTR_LP,9000,.7071,0,r);
  s->tone=v[1]*.01f;s->bias=v[3]*.01f;s->gated=v[4]>-100.f;s->gate_open=gtr_lin(v[4]);s->mix=v[5]*.01f;
 }
}
static float gtr_clip(const struct fx_guitar*s,float x){
 if(s->id==FX_OWN_GTR_COPPER)return tanhf(x+.1f)-.09966799f;            /* soft, slightly asymmetric */
 if(s->id==FX_OWN_GTR_GRAVEL){float h=fmaxf(-1.f,fminf(1.f,x));return 1.5f*h-.5f*h*h*h;} /* harder knee */
 float y=tanhf(3.f*(x-.6f*s->bias));                                    /* fuzz: starved bias clips */
 return fmaxf(y,-(1.f-.7f*s->bias));                                    /* the lower half early */
}
static void gtr_dirt(struct fx_guitar*s,float*x,size_t n){
 for(size_t j=0;j<n;++j){float*o=x+j*2;
  if(s->gated){float peak=fmaxf(fabsf(o[0]),fabsf(o[1]));
   s->gate_env=peak>s->gate_env?peak:flush(s->gate_env*s->gate_release);
   float target=s->gate_env>=s->gate_open?1.f:0.f;
   s->gate_gain=target+(target>s->gate_gain?s->gate_attack:s->gate_release)*(s->gate_gain-target);}
  else s->gate_gain=1;
  for(unsigned c=0;c<2;++c){float dry=o[c];
   float in=gtr_tick(s->f+1,gtr_tick(s->f+0,dry*s->gate_gain,c),c)*s->drive;
   float a=gtr_clip(s,gtr_tick(s->up+1,gtr_tick(s->up+0,2.f*in,c),c));
   float b=gtr_clip(s,gtr_tick(s->up+1,gtr_tick(s->up+0,0.f,c),c));
   gtr_tick(s->down+1,gtr_tick(s->down+0,a,c),c);
   float y=gtr_tick(s->down+1,gtr_tick(s->down+0,b,c),c);
   float d=y-s->dc_x[c]+s->dc_pole*s->dc_y[c];s->dc_x[c]=y;s->dc_y[c]=d=flush(d);y=d;
   if(s->id==FX_OWN_GTR_WOOL){float lo=gtr_tick(s->post+0,y,c),hi=gtr_tick(s->post+1,y,c);
    y=gtr_tick(s->post+2,lo*(1.f-s->tone)+hi*s->tone*1.4f,c);}
   else {y=gtr_tick(s->post+0,y,c);if(s->id==FX_OWN_GTR_GRAVEL)y=gtr_tick(s->post+2,gtr_tick(s->post+1,y,c),c);}
   o[c]=(dry*(1.f-s->mix)+y*GTR_DIRT_TRIM*s->mix)*s->level;
  }
 }
}
/* Silence in = silence out from the first sample: the clipper's idle output (fuzz bias)
 * is preloaded as the steady state of the down-sampler and the DC blocker. */
static void gtr_dirt_prime(struct fx_guitar*s){
 float u=gtr_clip(s,0.f);
 for(unsigned c=0;c<2;++c){
  for(unsigned k=0;k<2;++k){struct gtr_bq*b=s->down+k;b->z1[c]=u*(1.f-b->b0);b->z2[c]=u*(b->b2-b->a2);}
  s->dc_x[c]=u;s->dc_y[c]=0;
 }
}
