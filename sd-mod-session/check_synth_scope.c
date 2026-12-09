#include "src/synth.h"
#include "src/mixer_view.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
extern void mixer_view_synth(const struct mixer_view_state*,const struct resample_painter*);
unsigned music_fx_mode_active(void){return 1;}
static unsigned selected_slot,amber;
static uint64_t shape;
unsigned workflow_synth_live_slot(void){return selected_slot;}
static void rectangle(void*u,int x,int y,int w,int h,uint32_t ink){
 (void)u;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240);
 if(x>=6&&x<136&&y>=32&&y<140&&w==2){shape=(shape^(unsigned)(y*257+h))*UINT64_C(1099511628211);if(ink==0xffffc247u)++amber;}
}
static void label(void*u,const char*t,int x,int y,int w,int h,unsigned n,uint32_t c,int a){(void)u;(void)t;(void)x;(void)y;(void)w;(void)h;(void)n;(void)c;(void)a;}
static uint64_t paint(void){static struct mixer_project project;struct mixer_view_state view={0};view.project=&project;view.synth_page=view.synth_keys=1;view.now_ms=1000;view.synth_keys_setup=1;struct resample_painter p={NULL,rectangle,label};shape=0;amber=0;mixer_view_synth(&view,&p);return shape;}
/* SCOPE_CADENCE_TEST */
static unsigned elapsed[AM_SYNTH_INSTANCES];
static unsigned published[AM_SYNTH_INSTANCES];
static unsigned retained[AM_SYNTH_INSTANCES];

static void render(unsigned slot,unsigned frames,struct am_synth_scope*out){
 float l[512],r[512];
 struct am_synth_scope previous={0};
 int had=am_synth_scope_read(slot,&previous);
 assert(frames<=512);

 for(unsigned i=0;i<frames;++i){
  l[i]=.125f;
  r[i]=-.25f;
 }

 am_synth_instance_render(slot,l,r,frames);
 assert(am_synth_scope_read(slot,out));
 assert(out->count==(frames<128?frames:128));

 double power_l=0,power_r=0;
 for(unsigned i=0;i<out->count;++i){
  unsigned at=out->count>1?i*(frames-1)/(out->count-1):0;
  power_l+=(l[at]-.125f)*(l[at]-.125f);
  power_r+=(r[at]+.25f)*(r[at]+.25f);
 }

 unsigned matches=1;
 for(unsigned i=0;i<out->count;++i){
  unsigned at=out->count>1?i*(frames-1)/(out->count-1):0;
  float expected=power_r>power_l?r[at]+.25f:l[at]-.125f;
  assert(isfinite(out->sample[i]));
  if(out->sample[i]!=expected)matches=0;
 }

 elapsed[slot]+=frames;

 unsigned unchanged=had&&previous.count==out->count&&
  !memcmp(previous.sample,out->sample,
          out->count*sizeof(out->sample[0]));

 if(!had||previous.count!=out->count||
    elapsed[slot]>=1470u){
  assert(matches);
  elapsed[slot]=0;
  ++published[slot];
 }else if(!unchanged){
  assert(matches);
  elapsed[slot]=0;
  ++published[slot];
 }else{
  ++retained[slot];
 }
}
int main(void){
 struct am_synth_scope scope={0},before;scope.count=99;before=scope;
 assert(!am_synth_scope_read(AM_SYNTH_INSTANCES,&scope)&&!memcmp(&scope,&before,sizeof scope));
 assert(!am_synth_scope_read(1,&scope)&&!memcmp(&scope,&before,sizeof scope));
 unsigned slot=2;selected_slot=slot;for(unsigned p=0;p<AM_SYNTH_PARAMS;++p)assert(am_synth_instance_param_set(slot,p,am_synth_param_get(p)));
 assert(am_synth_instance_param_set(slot,2,0)&&am_synth_instance_param_set(slot,4,127)&&am_synth_instance_param_set(slot,5,0));
 uint64_t idle=paint();assert(!amber);
 struct am_synth_handle note;assert(am_synth_instance_preview_on(slot,48,100,&note));
 render(slot,512,&scope);uint64_t playing=paint();assert(amber&&playing!=idle);
 struct am_synth_state primary;assert(!am_synth_peek(&primary));
 assert(am_synth_instance_owned_off(slot,note));for(unsigned i=0;i<30;++i)render(slot,512,&scope);assert(!am_synth_instance_active(slot));
 assert(paint()==idle&&!amber);
 assert(am_synth_instance_preview_on(slot,84,100,&note));render(slot,512,&scope);assert(paint()!=playing&&amber);
 assert(am_synth_instance_owned_off(slot,note));for(unsigned i=0;i<30;++i)render(slot,512,&scope);
 render(slot,1,&scope);assert(scope.count==1&&scope.sample[0]==0);render(slot,63,&scope);render(slot,128,&scope);
 assert(published[slot]>0);
 assert(retained[slot]>0);
 printf("Scope cadence: published=%u retained=%u\\n",
        published[slot],retained[slot]);
 selected_slot=0;assert(paint()==idle&&!amber);
 puts("PASS Synth scope: actual per-instance PCM, additive bus isolation, bounded tiny/large blocks, selected nonzero instance while primary idle, pitch response with 16 Levels and K setup, release/idle, invalid read preserves output");
 return 0;
}
