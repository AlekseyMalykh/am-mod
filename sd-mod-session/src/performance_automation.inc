/* Audio owner captures values; only the UI drain enters the Store mutex.
 * No UI/component pointer crosses the queue. Effect identities are compared
 * as integers and are dereferenced only in their current native callback. */
#include "arrange_automation.h"
#include "arrange_playback_live.h"
#pragma weak pt_arr_auto_armed
#pragma weak pt_arr_auto_plugin_record
#pragma weak pt_arr_auto_target_values
#pragma weak pt_arr_auto_abort
#pragma weak pt_arr_auto_plugin_count
#pragma weak pt_arr_auto_plugin_info
extern uint64_t pt_epoch(void) __attribute__((weak));
extern unsigned music_fx_mode_active(void) __attribute__((weak));
extern void song_ui_toast(const char*) __attribute__((weak));
struct performance_change {uint64_t epoch,lap;int64_t tick;unsigned effect,parameter;float value,base;};
enum { PERFORMANCE_QUEUE=1024,PERFORMANCE_PARAMETERS=96 };
static struct performance_change performance_changes[PERFORMANCE_QUEUE];
static _Atomic unsigned performance_read,performance_write,performance_overflow;
struct performance_values {uintptr_t identity;uint64_t epoch;unsigned count;float base[PERFORMANCE_PARAMETERS],written[PERFORMANCE_PARAMETERS];unsigned char active[PERFORMANCE_PARAMETERS];};
static struct performance_values performance_values[2];
static void*performance_ptr(const void*p,unsigned off){void*v;memcpy(&v,(const char*)p+off,sizeof v);return v;}
static unsigned performance_word(const void*p,unsigned off){unsigned v;memcpy(&v,(const char*)p+off,4);return v;}
static float performance_get(void*p){void**v=performance_ptr(p,0);return ((float(*)(void*))v[2])(p);}
static void performance_set(void*p,float value){void**v=performance_ptr(p,0);((void(*)(void*,float))v[3])(p,value);}
static unsigned performance_parameter(unsigned effect,unsigned parameter){return effect==2?128+parameter:parameter>=51&&parameter<67?parameter-16:parameter;}
static void performance_capture(unsigned effect,unsigned parameter,float base,float value,uint64_t epoch,int64_t tick,uint64_t lap){
 unsigned w=atomic_load_explicit(&performance_write,memory_order_relaxed),r=atomic_load_explicit(&performance_read,memory_order_acquire);
 if(w-r==PERFORMANCE_QUEUE){atomic_store(&performance_overflow,1);return;}
 performance_changes[w%PERFORMANCE_QUEUE]=(struct performance_change){epoch,lap,tick,effect,performance_parameter(effect,parameter),value,base};
 atomic_store_explicit(&performance_write,w+1,memory_order_release);
}
void am_performance_apply(void*effect,unsigned which){
 if(which<1||which>2||!effect||!pt_epoch)return;
 unsigned count=performance_word(effect,284);void**parameters=performance_ptr(effect,272);
 if(!count||count>PERFORMANCE_PARAMETERS||!parameters)return;
 uint64_t epoch=pt_epoch(),clock_epoch=0,lap=0;long double tick=0;
 unsigned(*mode_fn)(void)=music_fx_mode_active;
 int eligible=!mode_fn||mode_fn()==1;
 int playing=eligible&&am_arrange_playback_automation_position&&am_arrange_playback_automation_position(&clock_epoch,&tick)&&clock_epoch==epoch;
 struct performance_values*s=performance_values+which-1;
 int fresh=s->identity!=(uintptr_t)effect||s->epoch!=epoch||s->count!=count;
 if(fresh){memset(s,0,sizeof *s);s->identity=(uintptr_t)effect;s->epoch=epoch;s->count=count;}
 struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
 unsigned n=playing&&pt_arr_auto_target_values?pt_arr_auto_target_values(epoch,AM_AUTO_PERFORMANCE,which,tick,values):0;
 uint64_t stamp_epoch=0;int64_t stamp=-1;
 if(playing&&pt_arr_auto_armed&&pt_arr_auto_armed()&&am_arrange_playback_automation_stamp){
  if(!am_arrange_playback_automation_stamp(&stamp_epoch,&stamp,&lap))stamp=-1;
 }
 for(unsigned i=0;i<count;++i){
  if((which==1&&(i==1||i>=67))||(which==2&&i>=80)||!parameters[i])continue;
  float current=performance_get(parameters[i]);if(!isfinite(current)||current<0||current>1)continue;
  if(fresh){s->base[i]=s->written[i]=current;}
  else if(fabsf(current-s->written[i])>1e-6f){
   if(stamp>=0&&stamp_epoch==epoch&&!atomic_load(&performance_overflow))performance_capture(which,i,s->base[i],current,epoch,stamp,lap);
   s->base[i]=current;
  }
  float next=s->base[i];unsigned active=0,key=which==2?128+i:i;
  for(unsigned j=0;j<n;++j)if(values[j].parameter==key){next=values[j].value;active=1;break;}
  /* Momentary Flex pads are replayed through their paired gate (35..50).
   * Never retrigger a one-shot each buffer, and close automated gates on Stop. */
  if(!active&&s->active[i]&&which==1&&i>=35&&i<67){next=0;s->base[i]=0;}
  if(fabsf(current-next)>1e-6f)performance_set(parameters[i],next);
  s->written[i]=next;s->active[i]=(unsigned char)active;
 }
 if(!eligible)memset(s,0,sizeof *s);
}
static void performance_cancel(const char*message){
 if(pt_arr_auto_abort)pt_arr_auto_abort();
 if(song_ui_toast)song_ui_toast(message);
 fprintf(stderr,"PERFORMANCE_AUTOMATION %s\n",message);
}
void am_performance_automation_drain(void){
 unsigned r=atomic_load_explicit(&performance_read,memory_order_relaxed),w=atomic_load_explicit(&performance_write,memory_order_acquire);
 if(atomic_exchange(&performance_overflow,0)){
  atomic_store_explicit(&performance_read,w,memory_order_release);
  performance_cancel("Automation overflow / take cancelled");return;
 }
 for(;r!=w;++r){const struct performance_change*e=performance_changes+r%PERFORMANCE_QUEUE;
  if(!pt_epoch||e->epoch!=pt_epoch()||!pt_arr_auto_armed||!pt_arr_auto_armed()||!pt_arr_auto_plugin_record)continue;
  struct am_auto_plugin_target target={.instance=e->effect,.parameter=e->parameter,.kind=AM_AUTO_PERFORMANCE};
  if(e->effect==1){unsigned p=e->parameter;
   if(!p)snprintf(target.label,sizeof target.label,"Flex Beat Mix");
   else if(p==2)snprintf(target.label,sizeof target.label,"Flex Beat Latch");
   else snprintf(target.label,sizeof target.label,"Flex Beat %s %u",p>=35?"Gate":p>=19?"Mode":"Pattern",p>=35?p-34:p>=19?p-18:p>=3?p-2:0);
  }else snprintf(target.label,sizeof target.label,"Pad FX %02u %s %u",(e->parameter-128)/5+1,(e->parameter-128)%5==1?"Enable":"Parameter",(e->parameter-128)%5);
  unsigned found=0;
  if(pt_arr_auto_plugin_count&&pt_arr_auto_plugin_info){
   unsigned n=pt_arr_auto_plugin_count();
   for(unsigned i=0;i<n;++i){struct am_auto_plugin_target old;
    if(pt_arr_auto_plugin_info(i,&old)&&old.kind==target.kind&&old.instance==target.instance&&old.parameter==target.parameter){found=1;break;}
   }
  }
  if(!found&&e->tick>0&&pt_arr_auto_plugin_record(&target,e->base,e->epoch,0,e->lap)<=0){performance_cancel("Automation limit / take cancelled");break;}
  if(!found&&e->tick>1&&!am_auto_target_step(target.kind,target.parameter)&&
     pt_arr_auto_plugin_record(&target,e->base,e->epoch,e->tick-1,e->lap)<=0){performance_cancel("Automation limit / take cancelled");break;}
  if(pt_arr_auto_plugin_record(&target,e->value,e->epoch,e->tick,e->lap)<=0){performance_cancel("Automation limit / take cancelled");break;}
 }
 atomic_store_explicit(&performance_read,w,memory_order_release);
}
