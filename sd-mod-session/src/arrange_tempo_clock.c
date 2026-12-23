#include "arrange_tempo_clock.h"
#include "arrange_tempo_runtime.h"
#include <math.h>
#include <stdatomic.h>
#include <string.h>

/* 2142f90 is the stock music-clock BPM setter, NOT the UI getter. It updates
 * double BPS properties and the underlying native pulse generator. All calls
 * remain on the same music executor that normally owns that clock. */
#define SET_BPM 0x2142f90u
static uintptr_t identity;
static uint64_t project_epoch;
static double baseline,last_applied;
static unsigned attached,applying;
static _Atomic unsigned updated,restored,unchanged,rejected;
void am_arrange_tempo_clock_project(uint64_t epoch){
 if(!epoch)return;
 if(project_epoch&&epoch!=project_epoch){attached=0;identity=0;}
 project_epoch=epoch;
}
int am_arrange_tempo_clock_supported(uintptr_t image){
 static const uint32_t setter[]={0xd503233f,0xa9bd7bfd,0xd2e809c1,0x9e670021};
 static const uint32_t property[]={0xd503233f,0xd101c3ff,0xf00280e1,0xf941cc21};
 return image&&!memcmp((void*)(image+SET_BPM),setter,sizeof setter)&&
  !memcmp((void*)(image+0x2145420),property,sizeof property);
}
void am_arrange_tempo_clock_tick(uintptr_t image,void*clock,int active){
 if(applying||(!active&&!attached))return;
 if(!image||!clock){attached=0;identity=0;return;}
 double bps;memcpy(&bps,(char*)clock+0x158,8);double current=bps*60.;
 if(!isfinite(current)||current<20||current>999){
  atomic_fetch_add_explicit(&rejected,1,memory_order_relaxed);attached=0;identity=0;return;
 }
 double target=active?am_arrange_tempo_override(NAN):NAN;
 if(!isfinite(target))active=0;
 if(identity!=(uintptr_t)clock){attached=0;identity=(uintptr_t)clock;}
 if(!attached){
  if(!active)return;
  baseline=current;last_applied=current;attached=1;
 }else if(fabs(current-last_applied)>1e-5){
  /* A native tempo edit/project handoff supersedes the saved baseline.
   * Never overwrite that new external setting when Arrange stops. */
  baseline=current;
 }
 if(!active)target=baseline;
 if(fabs(current-target)>1e-5){
  applying=1;((void(*)(void*,double))(image+SET_BPM))(clock,target);applying=0;
  double actual;memcpy(&actual,(char*)clock+0x158,8);actual*=60.;
  if(!isfinite(actual)||fabs(actual-target)>1e-4){atomic_fetch_add_explicit(&rejected,1,memory_order_relaxed);return;}
  atomic_fetch_add_explicit(active?&updated:&restored,1,memory_order_relaxed);
 }else atomic_fetch_add_explicit(&unchanged,1,memory_order_relaxed);
 last_applied=target;if(!active)attached=0;
}
void am_arrange_tempo_clock_stats(unsigned out[4]){
 out[0]=atomic_load_explicit(&updated,memory_order_relaxed);
 out[1]=atomic_load_explicit(&restored,memory_order_relaxed);
 out[2]=atomic_load_explicit(&unchanged,memory_order_relaxed);
 out[3]=atomic_load_explicit(&rejected,memory_order_relaxed);
}
