#define _POSIX_C_SOURCE 200809L
#include "synth_tracks.h"
#ifdef MPC_SAMPLE_LIVE_TUNER
#include "sample_live_tuner.h"
#endif
#include "audio_dsp_profile.h"
#include <stdatomic.h>
#include <string.h>
#include <math.h>
extern uint64_t pt_epoch(void) __attribute__((weak));
extern uint64_t am_synth_archive_generation(void) __attribute__((weak));
extern int am_synth_archive_loading(void) __attribute__((weak));
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
struct route { _Atomic uint64_t id,serial;_Atomic unsigned carrier,output,follow_input;_Atomic float gain_left,gain_right; };
#if ATOMIC_LLONG_LOCK_FREE!=2 || ATOMIC_INT_LOCK_FREE!=2 || ATOMIC_CHAR_LOCK_FREE!=2
#error Synth track publication requires lock-free atomics
#endif
static struct route routes[AM_TRACK_SYNTHS];
#pragma weak am_synth_instance_has_notes
#pragma weak am_synth_instance_ready
#pragma weak am_synth_instance_activity
#pragma weak am_synth_instance_unplayed
extern int pt_arr_synth_frozen(uint64_t,uint64_t) __attribute__((weak));
extern int pt_arr_synth_muted(uint64_t,uint64_t) __attribute__((weak));
extern int am_external_instrument_pending(unsigned) __attribute__((weak));
extern int am_external_instrument_active(unsigned) __attribute__((weak));
static _Atomic unsigned live_slot=AM_SYNTH_INSTANCES;
/* A silent external DSP retains its instance/state while stopped. Pending
 * MIDI and control changes wake it before the current audio buffer. */
/* Keep the established tail window: long delay repeats can contain gaps. */
#define IDLE_FRAMES (44100u*30)
static int idle_pinned(unsigned slot){return !(am_external_instrument_active&&am_external_instrument_active(slot))&&(slot==atomic_load_explicit(&live_slot,memory_order_acquire)||(am_synth_instance_ready&&am_synth_instance_ready(slot)));}
static struct {uint64_t id,epoch,generation;unsigned quiet,activity;} sleep_state[AM_SYNTH_INSTANCES];
void am_synth_tracks_live_slot(unsigned slot){atomic_store_explicit(&live_slot,slot,memory_order_release);}

static _Atomic unsigned char program_key[128];
static _Atomic uint64_t version,project_epoch,project_generation;
static uint64_t next_serial=2;
static _Atomic unsigned exporting;
static atomic_flag render_busy=ATOMIC_FLAG_INIT;
/* Audio owner. Cache only a stable pass that made no parameter changes.
 * Concurrent UI/MIDI edits then invalidate on the following callback. */
static struct {uint64_t version,id;unsigned source,target,valid;} follow_cache[AM_TRACK_SYNTHS];
static void follow_parameters(unsigned i,uint64_t version,uint64_t id){
 unsigned source=am_synth_instance_activity?am_synth_instance_activity(0):0,target=am_synth_instance_activity?am_synth_instance_activity(i+1):0;
 if(am_synth_instance_activity&&follow_cache[i].valid&&follow_cache[i].version==version&&follow_cache[i].id==id&&follow_cache[i].source==source&&follow_cache[i].target==target)return;
 for(unsigned p=0;p<AM_SYNTH_PARAMS;++p)(void)am_synth_instance_param_set(i+1,p,am_synth_instance_param_get(0,p));
 follow_cache[i].valid=am_synth_instance_activity&&source==am_synth_instance_activity(0)&&target==am_synth_instance_activity(i+1);
 follow_cache[i].version=version;follow_cache[i].id=id;follow_cache[i].source=source;follow_cache[i].target=target;
}
static float left[8192],right[8192];
static int current(void){return (!am_synth_archive_loading||!am_synth_archive_loading())&&(!am_synth_archive_generation||am_synth_archive_generation()==atomic_load_explicit(&project_generation,memory_order_acquire))&&(!pt_epoch||pt_epoch()==atomic_load_explicit(&project_epoch,memory_order_acquire));}
uint64_t am_synth_track_slot_id(unsigned slot){if(!slot||slot>8||!current())return 0;uint64_t v=atomic_load_explicit(&version,memory_order_acquire);if(v&1)return 0;uint64_t id=atomic_load(&routes[slot-1].id);return v==atomic_load_explicit(&version,memory_order_acquire)?id:0;}
static _Atomic unsigned sleep_mode[AM_SYNTH_INSTANCES];
/* Last decision per audio slot. Readers never inspect audio-owned voices. */
unsigned am_synth_sleep_mask(unsigned mode){
 unsigned mask=0;
 for(unsigned i=0;i<AM_SYNTH_INSTANCES;++i)
  if(atomic_load_explicit(sleep_mode+i,memory_order_relaxed)==mode)mask|=1u<<i;
 return mask;
}
static unsigned slot_sleep_mode(unsigned slot){
 if(!am_synth_instance_has_notes)return 0;
 uint64_t id=slot?am_synth_track_slot_id(slot):1,epoch=pt_epoch?pt_epoch():0,generation=am_synth_archive_generation?am_synth_archive_generation():0;
 unsigned activity=am_synth_instance_activity?am_synth_instance_activity(slot):0;
 /* A loaded all-Freeze arrangement has never played these MIDI sources.
  * There is no tail to drain; prepared plugins need not process 30 seconds
  * of empty buffers. Pending control changes and queued first notes bypass this. */
 if(id&&!idle_pinned(slot)&&!(am_external_instrument_pending&&am_external_instrument_pending(slot))&&pt_arr_synth_muted&&pt_arr_synth_muted(slot?id:0,epoch)&&am_synth_instance_unplayed&&am_synth_instance_unplayed(slot))return 1;
 if(!id||sleep_state[slot].id!=id||sleep_state[slot].epoch!=epoch||sleep_state[slot].generation!=generation||sleep_state[slot].activity!=activity||idle_pinned(slot)||am_synth_instance_has_notes(slot)||(am_external_instrument_pending&&am_external_instrument_pending(slot))){
  sleep_state[slot].id=id;sleep_state[slot].epoch=epoch;sleep_state[slot].generation=generation;sleep_state[slot].activity=activity;sleep_state[slot].quiet=0;return 0;
 }
 if(sleep_state[slot].quiet>=IDLE_FRAMES)return 1;
 /* Only private, fully frozen external instruments have a rendered tail
  * in the WAV. Never shorten the shared input or ordinary mute window. */
 return slot&&sleep_state[slot].quiet>=44100u*8&&
        !atomic_load(&routes[slot-1].follow_input)&&
        am_external_instrument_active&&am_external_instrument_active(slot)&&
        pt_arr_synth_frozen&&pt_arr_synth_frozen(id,epoch)&&
        pt_arr_synth_muted&&pt_arr_synth_muted(id,epoch)?2u:0u;
}
int am_synth_slot_sleeping(unsigned slot){
 if(slot>=AM_SYNTH_INSTANCES)return 0;
 unsigned mode=slot_sleep_mode(slot);
 atomic_store_explicit(sleep_mode+slot,mode,memory_order_relaxed);
 return mode!=0;
}
void am_synth_slot_quiet(unsigned slot,unsigned frames,int silent){
 if(slot>=AM_SYNTH_INSTANCES)return;
 (void)am_synth_slot_sleeping(slot);
 if(!silent||idle_pinned(slot)||!am_synth_instance_has_notes||am_synth_instance_has_notes(slot))sleep_state[slot].quiet=0;
 else if(sleep_state[slot].quiet<IDLE_FRAMES){unsigned remaining=IDLE_FRAMES-sleep_state[slot].quiet;sleep_state[slot].quiet+=frames<remaining?frames:remaining;}
}
void am_synth_track_wake(uint64_t epoch,uint64_t id){
 if(!current()||epoch!=atomic_load(&project_epoch))return;
 for(unsigned i=0;i<AM_TRACK_SYNTHS;++i)if(atomic_load(&routes[i].id)==id)sleep_state[i+1].quiet=0;
}
int am_synth_track_sleeping(uint64_t epoch,uint64_t id){
 if(!current()||epoch!=atomic_load(&project_epoch))return 0;
 for(unsigned i=0;i<AM_TRACK_SYNTHS;++i)if(atomic_load(&routes[i].id)==id)return am_synth_slot_sleeping(i+1);
 return 0;
}
void am_synth_track_quiet(uint64_t epoch,uint64_t id,unsigned frames,int silent){
 if(!current()||epoch!=atomic_load(&project_epoch))return;
 for(unsigned i=0;i<AM_TRACK_SYNTHS;++i)if(atomic_load(&routes[i].id)==id){
  am_synth_slot_quiet(i+1,frames,silent);
  return;
 }
}
void am_synth_tracks_stop(void){for(unsigned slot=1;slot<AM_SYNTH_INSTANCES;++slot)(void)am_synth_instance_owned_reset(slot);}
void am_synth_tracks_clear(void){
 atomic_fetch_add_explicit(&version,1,memory_order_acq_rel);
 for(unsigned i=0;i<AM_TRACK_SYNTHS;++i){atomic_store(&routes[i].id,0);(void)am_synth_instance_clear(i+1);}
 atomic_store(&project_epoch,0);atomic_store(&project_generation,0);atomic_store(&exporting,0);
 atomic_fetch_add_explicit(&version,1,memory_order_release);
}
int am_synth_tracks_publish(const char*key,uint64_t epoch,uint64_t generation,const struct am_track_synth*values,unsigned count){
 if(!key||!key[0]||strnlen(key,128)>=128||!epoch||!generation||count>AM_TRACK_SYNTHS||(!values&&count))return 0;
 for(unsigned i=0;i<count;++i){if(!values[i].id||values[i].carrier>=128||values[i].output>8||values[i].level< -600||values[i].level>60||values[i].pan< -50||values[i].pan>50)return 0;
  for(unsigned j=0;j<i;++j)if(values[i].id==values[j].id||values[i].carrier==values[j].carrier)return 0;
  for(unsigned p=0;p<AM_SYNTH_PARAMS;++p)if(!am_synth_param_value_valid(p,values[i].parameters[p]))return 0;}
 if(next_serial>UINT64_MAX-2*AM_TRACK_SYNTHS)return 0;
 if(atomic_load(&project_epoch)&&atomic_load(&project_epoch)!=epoch&&!am_synth_project_clear())return 0;
 unsigned slots[AM_TRACK_SYNTHS],used=0;int same_project=atomic_load(&project_epoch)==epoch&&atomic_load(&project_generation)==generation;
 if(same_project){for(unsigned n=0;n<128;++n){unsigned char c=atomic_load(program_key+n);if(c!=(unsigned char)key[n]){same_project=0;break;}if(!c)break;}}
 for(unsigned i=0;i<count;++i){slots[i]=AM_TRACK_SYNTHS;if(same_project)for(unsigned j=0;j<AM_TRACK_SYNTHS;++j)if(atomic_load(&routes[j].id)==values[i].id){slots[i]=j;used|=1u<<j;break;}}
 for(unsigned i=0;i<count;++i)if(slots[i]==AM_TRACK_SYNTHS)for(unsigned j=0;j<AM_TRACK_SYNTHS;++j)if(!(used&(1u<<j))){slots[i]=j;used|=1u<<j;break;}
 atomic_fetch_add_explicit(&version,1,memory_order_acq_rel);
 for(unsigned j=0;j<AM_TRACK_SYNTHS;++j)if(!(used&(1u<<j))){atomic_store(&routes[j].id,0);(void)am_synth_instance_clear(j+1);}
 for(unsigned i=0;i<count;++i){unsigned slot=slots[i];struct route*r=routes+slot;
  int replaced=!same_project||atomic_load(&r->id)!=values[i].id||atomic_load(&r->carrier)!=values[i].carrier;
  if(replaced){(void)am_synth_instance_clear(slot+1);atomic_store(&r->serial,next_serial);next_serial+=2;}
  for(unsigned p=0;p<AM_SYNTH_PARAMS;++p)(void)am_synth_instance_param_set(slot+1,p,values[i].parameters[p]);
  float gain=values[i].level<=-600?0.f:powf(10.f,values[i].level/200.f),angle=(values[i].pan/50.f+1.f)*.7853981634f;atomic_store(&r->gain_left,gain*cosf(angle)*1.4142135624f);atomic_store(&r->gain_right,gain*sinf(angle)*1.4142135624f);
  atomic_store(&r->follow_input,values[i].follow_input!=0);atomic_store(&r->carrier,values[i].carrier);atomic_store(&r->output,values[i].output);atomic_store(&r->id,values[i].id);
 }
 unsigned end=0;for(unsigned i=0;i<128;++i){unsigned char c=end?0:(unsigned char)key[i];end|=!c;atomic_store(program_key+i,c);}
 atomic_store(&project_epoch,epoch);atomic_store(&project_generation,generation);
 atomic_fetch_add_explicit(&version,1,memory_order_release);return 1;
}
int am_synth_track_follows_input(uint64_t id){if(!id||!current())return 0;for(unsigned i=0;i<AM_TRACK_SYNTHS;++i)if(atomic_load(&routes[i].id)==id)return atomic_load(&routes[i].follow_input)!=0;return 0;}
int am_synth_track_binding(uint64_t id,uint64_t epoch,unsigned*out){
 if(!id||!epoch||!out||atomic_load(&project_epoch)!=epoch||!current())return 0;
 for(unsigned i=0;i<AM_TRACK_SYNTHS;++i)if(atomic_load(&routes[i].id)==id){*out=atomic_load(&routes[i].carrier);return 1;}
 return 0;
}
int am_synth_track_identity(uint64_t epoch,uint64_t id,struct am_track_synth_route*out){
 if(!epoch||!id||!out)return 0;
 for(unsigned n=0;n<4;++n){uint64_t v=atomic_load_explicit(&version,memory_order_acquire);if(v&1)continue;
  if(atomic_load(&project_epoch)!=epoch||!current())return 0;
  struct am_track_synth_route r={0};
  for(unsigned i=0;i<8;++i)if(atomic_load(&routes[i].id)==id){r.id=id;r.serial=atomic_load(&routes[i].serial);r.slot=i+1;r.carrier=atomic_load(&routes[i].carrier);r.output=atomic_load(&routes[i].output);break;}
  if(v!=atomic_load_explicit(&version,memory_order_acquire)||!current())continue;
  if(!r.id)return 0;
  *out=r;return 1;
 }return 0;
}
int am_synth_track_slot(uint64_t id,uint64_t epoch,unsigned*out){
 if(!id||!epoch||!out||atomic_load(&project_epoch)!=epoch||!current())return 0;
 for(unsigned i=0;i<AM_TRACK_SYNTHS;++i)if(atomic_load(&routes[i].id)==id){*out=i+1;return 1;}
 return 0;
}
int am_synth_track_route(uint64_t generation,const char*key,unsigned carrier,struct am_track_synth_route*out){
 if(!key||!out||!generation||carrier>=128||!current())return 0;
 for(unsigned attempt=0;attempt<4;++attempt){uint64_t before=atomic_load_explicit(&version,memory_order_acquire);if(before&1)continue;
  if(atomic_load(&project_generation)!=generation)return 0;
  unsigned n=0;for(;n<128;++n){unsigned char c=atomic_load(program_key+n);if(c!=(unsigned char)key[n])return 0;if(!c)break;}if(n==128)return 0;
  struct am_track_synth_route result={0};for(unsigned i=0;i<AM_TRACK_SYNTHS;++i){uint64_t id=atomic_load(&routes[i].id);if(id&&atomic_load(&routes[i].carrier)==carrier){result.id=id;result.slot=i+1;result.serial=atomic_load(&routes[i].serial);result.carrier=carrier;result.output=atomic_load(&routes[i].output);break;}}
  atomic_thread_fence(memory_order_seq_cst);if(before!=atomic_load_explicit(&version,memory_order_acquire)||!current())continue;if(!result.id)return 0;*out=result;return 1;
 }return 0;
}
void am_synth_tracks_export_enabled(int on){unsigned value=on!=0;if(atomic_exchange_explicit(&exporting,value,memory_order_acq_rel)==value)return;for(unsigned i=0;i<8;++i)if(atomic_load(&routes[i].id))(void)am_synth_instance_clear(i+1);}
extern int am_arrange_synth_render(unsigned,float*,float*,unsigned) __attribute__((weak));
static int render_at(unsigned frames,int offline,am_synth_track_emit emit,am_synth_channel_emit channel,void*user){
 if(!frames||frames>8192||(!emit&&!channel))return 0;
 if(!offline&&atomic_load_explicit(&exporting,memory_order_acquire))return 1;
 if(atomic_flag_test_and_set_explicit(&render_busy,memory_order_acquire))return 0;
 int ok=1;
 if(current())for(unsigned i=0;i<AM_TRACK_SYNTHS;++i){uint64_t before=atomic_load_explicit(&version,memory_order_acquire);if(before&1)break;
  uint64_t id=atomic_load(&routes[i].id);unsigned output=atomic_load(&routes[i].output);float gl=atomic_load(&routes[i].gain_left),gr=atomic_load(&routes[i].gain_right);if(!id)continue;
  if(atomic_load(&routes[i].follow_input))follow_parameters(i,before,id);
  memset(left,0,frames*sizeof(float));memset(right,0,frames*sizeof(float));uint64_t dsp_start=offline?0:am_dsp_begin();
  if(offline)am_synth_instance_render_offline(i+1,left,right,frames);
  else if(!am_arrange_synth_render||!am_arrange_synth_render(i+1,left,right,frames))am_synth_instance_render(i+1,left,right,frames);
  am_dsp_end(AM_DSP_SYNTH_GEN,dsp_start);
  if(before!=atomic_load_explicit(&version,memory_order_acquire)||!current()||(!offline&&atomic_load(&exporting)))continue;
#ifdef MPC_SAMPLE_LIVE_TUNER
  if(!offline)sample_live_tuner_push(TUNER_SYNTH_SOURCE,i+1,left,right,frames,44100);
#endif
  if(channel){if(!channel(user,atomic_load(&project_epoch),id,left,right,frames)){ok=0;break;}}
  else{for(unsigned f=0;f<frames;++f){left[f]*=gl;right[f]*=gr;}
   if(!emit(user,output,left,right,frames)){ok=0;break;}}
 }
 atomic_flag_clear_explicit(&render_busy,memory_order_release);return ok;
}

uint64_t am_synth_tracks_audio_epoch(int offline){return current()&&(offline||!atomic_load(&exporting))?atomic_load(&project_epoch):0;}
int am_synth_tracks_render_channels(unsigned n,int o,am_synth_channel_emit e,void*p){return render_at(n,o,NULL,e,p);}
int am_synth_tracks_render_at(unsigned n,int o,am_synth_track_emit e,void*p){return render_at(n,o,e,NULL,p);}
int am_synth_tracks_render(unsigned n,am_synth_track_emit e,void*p){return am_synth_tracks_render_at(n,0,e,p);}
#else
int am_synth_track_follows_input(uint64_t id){(void)id;return 0;}
void am_synth_tracks_live_slot(unsigned s){(void)s;}
int am_synth_slot_sleeping(unsigned s){(void)s;return 0;}
void am_synth_slot_quiet(unsigned s,unsigned f,int q){(void)s;(void)f;(void)q;}
void am_synth_track_wake(uint64_t e,uint64_t i){(void)e;(void)i;}
int am_synth_track_sleeping(uint64_t e,uint64_t i){(void)e;(void)i;return 0;}
void am_synth_track_quiet(uint64_t e,uint64_t i,unsigned f,int q){(void)e;(void)i;(void)f;(void)q;}
uint64_t am_synth_track_slot_id(unsigned s){(void)s;return 0;}
uint64_t am_synth_tracks_audio_epoch(int o){(void)o;return 0;}
int am_synth_tracks_render_channels(unsigned n,int o,am_synth_channel_emit e,void*p){(void)n;(void)o;(void)e;(void)p;return 1;}
int am_synth_tracks_publish(const char*k,uint64_t e,uint64_t g,const struct am_track_synth*v,unsigned n){(void)k;(void)e;(void)g;(void)v;return !n;}
void am_synth_tracks_clear(void){}void am_synth_tracks_stop(void){}
void am_synth_tracks_export_enabled(int on){(void)on;}
int am_synth_track_binding(uint64_t i,uint64_t e,unsigned*p){(void)i;(void)e;(void)p;return 0;}
int am_synth_track_identity(uint64_t e,uint64_t i,struct am_track_synth_route*p){(void)e;(void)i;(void)p;return 0;}
int am_synth_track_slot(uint64_t i,uint64_t e,unsigned*p){(void)i;(void)e;(void)p;return 0;}
int am_synth_track_route(uint64_t g,const char*k,unsigned c,struct am_track_synth_route*p){(void)g;(void)k;(void)c;(void)p;return 0;}
int am_synth_tracks_render(unsigned n,am_synth_track_emit e,void*p){(void)n;(void)e;(void)p;return 1;}
int am_synth_tracks_render_at(unsigned n,int o,am_synth_track_emit e,void*p){(void)o;return am_synth_tracks_render(n,e,p);}
#endif
