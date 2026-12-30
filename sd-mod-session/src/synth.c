#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <time.h>
#include "synth.h"
#include "external_plugin_runtime.h"
#include "arrange_playback_live.h"
#include "synth_values.h"
#pragma weak pt_arr_auto_target_values
extern int am_synth_track_follows_input(uint64_t) __attribute__((weak));
extern uint64_t am_synth_track_slot_id(unsigned) __attribute__((weak));
extern int am_synth_slot_sleeping(unsigned) __attribute__((weak));
extern void am_synth_slot_quiet(unsigned,unsigned,int) __attribute__((weak));
static int legacy_instance(void);
#ifdef MPC_MULTI_INPUT_STAGE1
extern unsigned music_fx_mode_active(void);
static int source_autoselect(void){return legacy_instance()&&!music_fx_mode_active();}
#else
static int source_autoselect(void){return legacy_instance();}
#endif
#include "music_settings.h"
extern unsigned input_fx_mode(void) __attribute__((weak));
extern void input_fx_set_mode(unsigned) __attribute__((weak));
extern int rear_native_use_synth(void) __attribute__((weak));
#include <math.h>
#include <stdatomic.h>
#include <string.h>
#include <stdlib.h>
#if ATOMIC_INT_LOCK_FREE != 2
#error Synth scope requires lock-free 32-bit atomics
#endif
_Static_assert(sizeof(unsigned)==4 && sizeof(float)==4,"Synth scope scalar sizes");
#define VOICES 8
#define RATE 44100.0f
enum { ENV_OFF, ENV_ATTACK, ENV_DECAY, ENV_SUSTAIN, ENV_RELEASE };
struct voice { unsigned note,env,fst;float phase[4],phase2[4],subph,fl,inc,ginc,level,velocity,lp[2],svf_low[2],svf_band[2];unsigned long age;
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
 struct am_synth_handle owner;
 uint64_t arrange_clip;
#endif
};
/* Trial: UI, MIDI and native music worker can produce concurrently. The
 * audio consumer never waits for a producer which has reserved a slot. */
#define QUEUE 64u
struct synth_command {unsigned value;
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
 unsigned epoch;uint64_t owner,arrange_clip;
#endif
};
struct synth_queue_slot {_Atomic unsigned sequence;struct synth_command command;};
struct synth_instance {
 unsigned noise_state;float last_inc;struct voice voices[VOICES];
 _Atomic int hold_note;unsigned char held_voice[VOICES];unsigned long clock_age;
 _Atomic unsigned parameters[AM_SYNTH_PARAMS],activity;_Atomic int used,active_voices;
 _Atomic unsigned scope_version,scope_count,scope_bits[AM_SYNTH_SCOPE_POINTS];
 unsigned scope_elapsed,scope_was_active,played;
 _Atomic float st_peak,st_env_level,st_bend,st_mod;_Atomic unsigned st_env_stage,st_voices,st_notes[4];
 float lfo2_phase,bend_semitones,mod_depth,lfo_phase;
 _Atomic unsigned event_head,event_tail,hard_reset;
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
 struct synth_queue_slot event_queue[QUEUE];_Atomic unsigned forced_off[4],owned_epoch,preview_epoch;_Atomic uint64_t owned_serial;
#else
 _Atomic unsigned event_queue[QUEUE];
#endif
 _Atomic unsigned long long last_note_ms;
 _Atomic unsigned cfg_root,cfg_transpose,cfg_layout,cfg_scale,cfg_octave;
 unsigned char cfg_cols[6];_Atomic int keys_on;_Atomic unsigned pad_mask;unsigned char pad_note[16];
};
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
#define Q8(n) {n,{0}},{n+1,{0}},{n+2,{0}},{n+3,{0}},{n+4,{0}},{n+5,{0}},{n+6,{0}},{n+7,{0}}
#define INSTANCE_QUEUE .event_queue={Q8(0),Q8(8),Q8(16),Q8(24),Q8(32),Q8(40),Q8(48),Q8(56)},.owned_epoch=1,.preview_epoch=1,
#else
#define INSTANCE_QUEUE
#endif
#define INSTANCE_INIT {INSTANCE_QUEUE .noise_state=22222u,.hold_note=-1,.parameters={0,100,2,40,90,40,100,15,0,0,1,0,0,0,40,0,0,0,30,64,0,127,0,0,64,0,0,0,64,21,2,40,90,40,0,0},.cfg_transpose=24,.cfg_layout=2,.cfg_octave=3,.cfg_cols={5,1,10,4,8,3}}
static struct synth_instance instances[AM_SYNTH_INSTANCES]={INSTANCE_INIT,INSTANCE_INIT,INSTANCE_INIT,INSTANCE_INIT,INSTANCE_INIT,INSTANCE_INIT,INSTANCE_INIT,INSTANCE_INIT,INSTANCE_INIT};
static _Thread_local struct synth_instance*instance_scope;
static _Thread_local unsigned offline_scope;
static _Thread_local unsigned sleep_bypass;
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
static _Thread_local unsigned preview_command;
static _Thread_local uint64_t arrange_clip_command;
uint64_t am_synth_arrange_clip_scope(uint64_t clip){uint64_t old=arrange_clip_command;arrange_clip_command=clip;return old;}
#endif
static struct synth_instance*state(void){return instance_scope?instance_scope:instances;}
static int legacy_instance(void){return state()==instances;}
#undef INSTANCE_INIT
#undef INSTANCE_QUEUE
#undef Q8
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
void am_synth_force_note_off(unsigned note){if(note<128)atomic_fetch_or_explicit(&state()->forced_off[note/32],1u<<(note%32),memory_order_release);}

static int try_push_command(struct synth_command command,unsigned reserve){
 unsigned h=atomic_load_explicit(&state()->event_head,memory_order_relaxed);
 for(unsigned attempts=0;attempts<64;++attempts){
  if(h-atomic_load_explicit(&state()->event_tail,memory_order_acquire)>=QUEUE-reserve)return 0;
  struct synth_queue_slot*s=state()->event_queue+h%QUEUE;
  if(atomic_load_explicit(&s->sequence,memory_order_acquire)!=h){h=atomic_load_explicit(&state()->event_head,memory_order_relaxed);continue;}
  if(!atomic_compare_exchange_weak_explicit(&state()->event_head,&h,h+1,memory_order_relaxed,memory_order_relaxed))continue;
  s->command=command;atomic_store_explicit(&s->sequence,h+1,memory_order_release);return 1;
 }
 return 0;
}
static int pop_command(struct synth_command*out){
 unsigned t=atomic_load_explicit(&state()->event_tail,memory_order_relaxed);struct synth_queue_slot*s=state()->event_queue+t%QUEUE;
 if(atomic_load_explicit(&s->sequence,memory_order_acquire)!=t+1)return 0;
 *out=s->command;atomic_store_explicit(&s->sequence,t+QUEUE,memory_order_release);
 atomic_store_explicit(&state()->event_tail,t+1,memory_order_release);return 1;
}
static int try_push(unsigned value,unsigned reserve){struct synth_command command={0};command.value=value;return try_push_command(command,reserve);}
#else
static int try_push(unsigned value,unsigned reserve){unsigned h=atomic_load_explicit(&state()->event_head,memory_order_relaxed);
 if(h-atomic_load_explicit(&state()->event_tail,memory_order_acquire)>=QUEUE-reserve)return 0;
 atomic_store_explicit(&state()->event_queue[h%QUEUE],value,memory_order_relaxed);atomic_store_explicit(&state()->event_head,h+1,memory_order_release);return 1;}
static int pop_command(struct synth_command*out){unsigned t=atomic_load_explicit(&state()->event_tail,memory_order_relaxed);
 if(t==atomic_load_explicit(&state()->event_head,memory_order_acquire))return 0;
 out->value=atomic_load_explicit(&state()->event_queue[t%QUEUE],memory_order_relaxed);atomic_store_explicit(&state()->event_tail,t+1,memory_order_release);return 1;}
#endif
static void push(unsigned value){(void)try_push(value,0);}
static unsigned long long now_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (unsigned long long)t.tv_sec*1000ull+(unsigned long long)t.tv_nsec/1000000ull;}
void am_synth_hold_set(int note){if(note< -1||note>127)return;if(note>=0){if(source_autoselect()&&input_fx_mode&&input_fx_set_mode&&input_fx_mode()!=2)input_fx_set_mode(2);atomic_store(&state()->used,1);atomic_store(&state()->last_note_ms,now_ms());}atomic_store_explicit(&state()->hold_note,note,memory_order_release);}
int am_synth_hold_get(void){return atomic_load_explicit(&state()->hold_note,memory_order_acquire);}
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
int am_synth_owned_on(unsigned note,unsigned velocity,struct am_synth_handle*out){
 if(!out||note>127||!velocity||velocity>127)return 0;
 uint64_t serial=atomic_load_explicit(&state()->owned_serial,memory_order_relaxed);
 unsigned claimed=0;
 for(unsigned attempt=0;attempt<64;++attempt){
  if(serial>=((UINT64_C(1)<<59)-1))return 0;
  if(atomic_compare_exchange_weak_explicit(&state()->owned_serial,&serial,serial+1,memory_order_relaxed,memory_order_relaxed)){claimed=1;break;}
 }
 if(!claimed)return 0;
 struct synth_command command={1u<<16|velocity<<8|note,atomic_load_explicit(preview_command?&state()->preview_epoch:&state()->owned_epoch,memory_order_acquire),(serial+1)|(preview_command?(UINT64_C(1)<<59):0)|((uint64_t)(state()-instances)<<60),arrange_clip_command};
 if(!try_push_command(command,16))return 0;
 struct am_synth_handle handle={command.owner,command.epoch};*out=handle;
 if(source_autoselect()&&input_fx_set_mode&&input_fx_mode&&input_fx_mode()!=2)input_fx_set_mode(2);
 atomic_store(&state()->used,1);atomic_store(&state()->last_note_ms,now_ms());return 1;
}
int am_synth_owned_off(struct am_synth_handle handle){
 if(!handle.id||!handle.epoch||(handle.id>>60)!=(unsigned)(state()-instances))return 0;
 unsigned epoch=atomic_load_explicit((handle.id&(UINT64_C(1)<<59))?&state()->preview_epoch:&state()->owned_epoch,memory_order_acquire);
 if(handle.epoch<epoch)return 1; /* Reset already revoked this ownership. */
 if(handle.epoch!=epoch)return 0;
 struct synth_command command={0,handle.epoch,handle.id,0};return try_push_command(command,0);
}
int am_synth_owned_reset(void){
 unsigned epoch=atomic_load_explicit(&state()->owned_epoch,memory_order_relaxed);
 for(unsigned attempt=0;attempt<64;++attempt){
  if(epoch==UINT32_MAX)return 0;
  if(atomic_compare_exchange_weak_explicit(&state()->owned_epoch,&epoch,epoch+1,memory_order_acq_rel,memory_order_relaxed))return 1;
 }
 return 0;
}
#endif
int am_synth_try_note(unsigned note,unsigned velocity,int on){
 if(note>127||velocity>127)return 0;
 unsigned down=on&&velocity;
 if(!try_push((down?1u:0u)<<16|(velocity&127)<<8|note,down?16u:0u))return 0;
 if(down){if(source_autoselect()&&input_fx_set_mode&&input_fx_mode&&input_fx_mode()!=2)input_fx_set_mode(2);atomic_store(&state()->used,1);atomic_store(&state()->last_note_ms,now_ms());}
 return 1;
}
void am_synth_note(unsigned note,unsigned velocity,int on){if(note>127)return;if(on&&velocity){if(source_autoselect()&&input_fx_set_mode&&input_fx_mode&&input_fx_mode()!=2)input_fx_set_mode(2); /* legacy autoselect outside the independent-source trial */atomic_store(&state()->used,1);atomic_store(&state()->last_note_ms,now_ms());}
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
 if(!try_push((on&&velocity?1u:0u)<<16|(velocity&127)<<8|note,0)&&!(on&&velocity))am_synth_force_note_off(note);
#else
 push((on&&velocity?1u:0u)<<16|(velocity&127)<<8|note);
#endif
}
void am_synth_cc(unsigned cc,unsigned value){push(2u<<16|(value&127)<<8|(cc&127));}
void am_synth_midi(const unsigned char *d,unsigned n){
 if(!d||n<2||(d[0]&0x0f)!=atomic_load(&state()->parameters[7]))return;
 switch(d[0]&0xf0){
  case 0x90:am_synth_note(d[1],n>2?d[2]:0,n>2&&d[2]);break;
  case 0x80:am_synth_note(d[1],0,0);break;
  case 0xb0:if(n>2)am_synth_cc(d[1],d[2]);break;
  case 0xe0:if(n>2)push(3u<<16|(d[2]&127u)<<8|(d[1]&127u));break;
 }
}
void am_synth_key(const unsigned char *d,unsigned n){
 if(!d||n<3)return;
 switch(d[0]&0xf0){case 0x90:am_synth_note(d[1],d[2],d[2]!=0);break;case 0x80:am_synth_note(d[1],0,0);break;
  case 0xb0:if(d[1]==1)am_synth_cc(1,d[2]);break;
  case 0xe0:push(3u<<16|(d[2]&127u)<<8|(d[1]&127u));break;}
}
int am_synth_active(void){return (am_external_instrument_active&&am_external_instrument_active((unsigned)(state()-instances)))||atomic_load_explicit(&state()->hold_note,memory_order_acquire)>=0||atomic_load_explicit(&state()->active_voices,memory_order_acquire)>0||atomic_load_explicit(&state()->event_head,memory_order_acquire)!=atomic_load_explicit(&state()->event_tail,memory_order_acquire);}
static float freq(unsigned note){return 440.0f*powf(2.0f,((float)note-69.0f)/12.0f);}
static struct voice*start(unsigned note,unsigned velocity,const struct synth_command*command){
 struct voice *pick=&state()->voices[0];
 for(unsigned i=0;i<VOICES;++i){struct voice *v=&state()->voices[i];if(v->env==ENV_OFF){pick=v;break;}if(v->age<pick->age)pick=v;}
 state()->held_voice[pick-state()->voices]=0;memset(pick,0,sizeof *pick);pick->note=note;pick->env=ENV_ATTACK;pick->inc=freq(note)/RATE;pick->ginc=(atomic_load(&state()->parameters[20])&&state()->last_inc>0.0f)?state()->last_inc:pick->inc;state()->last_inc=pick->inc;
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
 pick->owner=(struct am_synth_handle){command->owner,command->epoch};
 pick->arrange_clip=command->arrange_clip;
#else
 (void)command;
#endif
 for(unsigned k=0;k<4;++k){pick->phase[k]=(float)k*0.173f;pick->phase2[k]=(float)k*0.173f+0.31f;} /* spread the unison phases */
pick->fst=ENV_ATTACK;
pick->velocity=(float)velocity/127.0f;pick->age=++state()->clock_age;return pick;
}
static void stop(unsigned note){for(unsigned i=0;i<VOICES;++i)if(!state()->held_voice[i]&&state()->voices[i].env!=ENV_OFF&&state()->voices[i].env!=ENV_RELEASE&&state()->voices[i].note==note
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
 &&!state()->voices[i].owner.id
#endif
 )state()->voices[i].env=ENV_RELEASE;}
static void drain(void){
 if(atomic_exchange_explicit(&state()->hard_reset,0,memory_order_acq_rel)){memset(state()->voices,0,sizeof state()->voices);memset(state()->held_voice,0,sizeof state()->held_voice);state()->played=0;state()->last_inc=0;state()->lfo_phase=state()->lfo2_phase=state()->bend_semitones=state()->mod_depth=0;}

 struct synth_command command;unsigned budget=QUEUE;
 while(budget--&&pop_command(&command)){unsigned e=command.value,kind=e>>16,b=(e>>8)&127,a=e&127;
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
  if(command.owner){
   if(command.epoch!=atomic_load_explicit((command.owner&(UINT64_C(1)<<59))?&state()->preview_epoch:&state()->owned_epoch,memory_order_acquire))continue;
   if(kind==1)start(a,b,&command);
   else if(kind==0)for(unsigned i=0;i<VOICES;++i)if(state()->voices[i].owner.id==command.owner&&state()->voices[i].owner.epoch==command.epoch&&state()->voices[i].env!=ENV_OFF)state()->voices[i].env=ENV_RELEASE;
   continue;
  }
#endif
  if(kind==1)start(a,b,&command);else if(kind==0)stop(a);
  else if(kind==3)state()->bend_semitones=((float)((b<<7)|a)-8192.0f)/8192.0f*2.0f;
  else switch(a){case 70:am_synth_param_set(0,b%4);break;case 71:am_synth_param_set(1,b);break;case 72:am_synth_param_set(5,b);break;
   case 73:am_synth_param_set(2,b);break;case 75:am_synth_param_set(3,b);break;case 76:am_synth_param_set(4,b);break;case 7:am_synth_param_set(6,b);break;
   case 1:state()->mod_depth=(float)b/127.0f;break;
   case 123:case 120:atomic_store(&state()->hold_note,-1);for(unsigned i=0;i<VOICES;++i)if(state()->voices[i].env!=ENV_OFF)state()->voices[i].env=ENV_RELEASE;break;}
 }
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
 unsigned epoch=atomic_load_explicit(&state()->owned_epoch,memory_order_acquire);
 for(unsigned i=0;i<VOICES;++i)if(state()->voices[i].owner.id&&state()->voices[i].owner.epoch!=((state()->voices[i].owner.id&(UINT64_C(1)<<59))?atomic_load(&state()->preview_epoch):epoch)&&state()->voices[i].env!=ENV_OFF)state()->voices[i].env=ENV_RELEASE;
 for(unsigned word=0;word<4;++word){unsigned mask=atomic_exchange_explicit(&state()->forced_off[word],0,memory_order_acq_rel);
  for(unsigned bit=0;bit<32;++bit)if(mask&(1u<<bit))stop(word*32+bit);
  /* Keep a failed Off armed until all earlier reserved commands have been
   * drained, including an On behind a temporarily unpublished producer. */
  if(mask&&atomic_load_explicit(&state()->event_head,memory_order_acquire)!=atomic_load_explicit(&state()->event_tail,memory_order_acquire))
   atomic_fetch_or_explicit(&state()->forced_off[word],mask,memory_order_release);
 }
#endif
 int desired=atomic_load_explicit(&state()->hold_note,memory_order_acquire);struct voice*held=NULL;
 for(unsigned i=0;i<VOICES;++i)if(state()->held_voice[i]&&state()->voices[i].env!=ENV_OFF&&state()->voices[i].env!=ENV_RELEASE){if((int)state()->voices[i].note==desired)held=state()->voices+i;else state()->voices[i].env=ENV_RELEASE;}
 if(desired>=0&&!held){
  for(unsigned i=0;i<VOICES;++i)if(!state()->held_voice[i]&&(int)state()->voices[i].note==desired&&state()->voices[i].env!=ENV_OFF&&state()->voices[i].env!=ENV_RELEASE
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
      &&!state()->voices[i].owner.id
#endif
      ){held=state()->voices+i;break;}
  if(!held){struct synth_command command={0};held=start((unsigned)desired,100,&command);}
  state()->held_voice[held-state()->voices]=1;
 }
}
static float lfo_wave(unsigned shape,float x){x-=floorf(x);return shape==0?sinf(6.2831853f*x):shape==1?(x<0.5f?4.0f*x-1.0f:3.0f-4.0f*x):shape==2?(x<0.5f?1.0f:-1.0f):1.0f-2.0f*x;}
static float osc_wave(unsigned w,float ph){return w==0?sinf(6.2831853f*ph):w==1?2.0f*ph-1.0f:w==2?(ph<0.5f?1.0f:-1.0f):(ph<0.5f?4.0f*ph-1.0f:3.0f-4.0f*ph);}
static float seconds(unsigned cc,float low,float high){float x=(float)cc/127.0f;return low*powf(high/low,x);}
struct synth_automation {
 uint64_t mask;
 unsigned value[AM_SYNTH_PARAMS];
};
static inline unsigned render_param(const struct synth_automation*profile,unsigned index){
 return (profile->mask&(UINT64_C(1)<<index))?profile->value[index]:atomic_load(&state()->parameters[index]);
}
static void synth_automation_at(struct synth_automation*profile){
 if(offline_scope||!pt_arr_auto_target_values||!am_arrange_playback_automation_position)return;
 uint64_t epoch;long double tick;
 if(!am_arrange_playback_automation_position(&epoch,&tick))return;
 unsigned slot=(unsigned)(state()-instances);
 uint64_t id=slot&&am_synth_track_slot_id?am_synth_track_slot_id(slot):0;
 if(slot&&!id)return;
 int shared=!slot||(am_synth_track_follows_input&&am_synth_track_follows_input(id));
 struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
 unsigned count=pt_arr_auto_target_values(epoch,shared?AM_AUTO_SYNTH:AM_AUTO_SYNTH_INSTANCE,shared?1:id,tick,values);
 for(unsigned i=0;i<count;++i){
  unsigned index=values[i].parameter;
  if(!am_synth_auto_parameter(index))continue;
  profile->value[index]=(unsigned)lroundf(values[i].value*am_synth_parameter_max(index));
  profile->mask|=UINT64_C(1)<<index;
 }
}
void am_synth_render_add(float *left,float *right,unsigned frames){
 if(!left||!frames)return;
 struct synth_automation profile={0};
 synth_automation_at(&profile);
 if(!offline_scope&&!sleep_bypass&&am_synth_slot_sleeping&&am_synth_slot_sleeping((unsigned)(state()-instances))){
  float rate=.1f*powf(200.f,(float)render_param(&profile,14)/127.f);
  state()->lfo2_phase=fmodf(state()->lfo2_phase+frames*rate/RATE,1.f);
  state()->lfo_phase=fmodf(state()->lfo_phase+frames*5.5f/RATE,1.f);return;
 }
 /* Subtract pre-existing bus audio: the scope belongs only to this synth.
  * Keep one real channel, never an L+R downmix that can cancel in stereo. */
 unsigned scope_count=frames<AM_SYNTH_SCOPE_POINTS?frames:AM_SYNTH_SCOPE_POINTS;
 float scope_l[AM_SYNTH_SCOPE_POINTS],scope_r[AM_SYNTH_SCOPE_POINTS];
 drain();
 for(unsigned i=0;i<VOICES;++i)if(state()->voices[i].env!=ENV_OFF){state()->played=1;break;}
 if(!offline_scope&&am_external_instrument_render){
  unsigned slot=(unsigned)(state()-instances),notes[VOICES],velocities[VOICES],n=0;uint64_t tokens[VOICES];
  for(unsigned i=0;i<VOICES;++i){struct voice*v=state()->voices+i;if(v->env!=ENV_OFF&&v->env!=ENV_RELEASE){notes[n]=v->note;velocities[n]=(unsigned)lroundf(v->velocity*127);tokens[n++]=v->age;}}
  uint64_t id=slot&&am_synth_track_slot_id?am_synth_track_slot_id(slot):0;
  if(am_external_instrument_render(slot,id,left,right,frames,notes,velocities,tokens,n,state()->bend_semitones,state()->mod_depth)){
   for(unsigned i=0;i<VOICES;++i)if(state()->voices[i].env==ENV_RELEASE)state()->voices[i].env=ENV_OFF;
   atomic_store_explicit(&state()->active_voices,n,memory_order_release);atomic_store(&state()->st_voices,n);
   atomic_fetch_add(&state()->scope_version,1);unsigned total=frames<AM_SYNTH_SCOPE_POINTS?frames:AM_SYNTH_SCOPE_POINTS;
   for(unsigned i=0;i<total;++i){uint32_t bits;float v=left[(unsigned)((uint64_t)i*frames/total)];memcpy(&bits,&v,4);atomic_store(state()->scope_bits+i,bits);}
   atomic_store(&state()->scope_count,total);atomic_fetch_add(&state()->scope_version,1);return;
  }
 }

 /* SYNTH-OPT5: keep command processing and free-running
  * modulation alive, but avoid voice DSP setup when idle. */
 int alive=0;
 float lrate=0.1f*powf(
     200.0f,
     (float)render_param(&profile,14)/127.0f);

 unsigned has_voice=0;
 for(unsigned i=0;i<VOICES;++i){
  if(state()->voices[i].env!=ENV_OFF){
   has_voice=1;
   break;
  }
 }

 /* SYNTH-OPT6: sample-based Scope publication cadence.
  * Audio generation and command processing remain unchanged. */
 const unsigned scope_period=1470u;
 unsigned scope_due=
     !atomic_load(&state()->scope_version)||
     atomic_load(&state()->scope_count)!=scope_count||
     state()->scope_was_active!=has_voice||
     state()->scope_elapsed>=scope_period||
     frames>=scope_period-state()->scope_elapsed;

 if(scope_due){
  state()->scope_elapsed=0;
  state()->scope_was_active=has_voice;
  for(unsigned i=0;i<scope_count;++i){
   unsigned at=scope_count>1?
       (unsigned)((uint64_t)i*(frames-1)/(scope_count-1)):0;
   scope_l[i]=left[at];
   scope_r[i]=right?right[at]:0;
  }
 }else{
  state()->scope_elapsed+=frames;
 }

 if(!has_voice)goto publish_render_state;

 unsigned w=render_param(&profile,0);
 float att=1.0f/(RATE*seconds(render_param(&profile,2),0.002f,2.0f)),dec=1.0f/(RATE*seconds(render_param(&profile,3),0.01f,3.0f));
 float rel=1.0f/(RATE*seconds(render_param(&profile,5),0.01f,4.0f)),sus=(float)render_param(&profile,4)/127.0f;
 float cut=render_param(&profile,1)/127.0f,out=(float)render_param(&profile,6)/127.0f*0.25f;
 unsigned ftype=render_param(&profile,11)%3;float res=(float)render_param(&profile,12)/127.0f,eamt=(float)render_param(&profile,13)/127.0f;
 float ldepth=(float)render_param(&profile,15)/127.0f;unsigned ltarget=render_param(&profile,16)%3;
 unsigned nuni=render_param(&profile,17)%4+1;float det=(float)render_param(&profile,18)/127.0f*50.0f,spr=(float)render_param(&profile,19)/127.0f;
 unsigned gl=render_param(&profile,20);float gcoef=gl?1.0f/(RATE*seconds(gl,0.005f,1.0f)*0.35f):1.0f;float vs=(float)render_param(&profile,21)/127.0f;
 unsigned w2=render_param(&profile,22)%4;float mix2=(float)render_param(&profile,23)/127.0f,subl=(float)render_param(&profile,25)/127.0f*0.8f,noisel=(float)render_param(&profile,26)/127.0f*0.5f;
 float r2=powf(2.0f,((float)(((int)render_param(&profile,24)*24+63)/127-12)+((float)render_param(&profile,28)-64.0f)*50.0f/64.0f/100.0f)/12.0f);
 float dr=(float)render_param(&profile,27)/127.0f,gdr=1.0f+dr*8.0f,invg=1.0f/sqrtf(gdr);
 float brange=(float)((render_param(&profile,29)*12u+63u)/127u);
 float fatt=1.0f/(RATE*seconds(render_param(&profile,30),0.002f,2.0f)),fdec=1.0f/(RATE*seconds(render_param(&profile,31),0.01f,3.0f)),frel=1.0f/(RATE*seconds(render_param(&profile,33),0.01f,4.0f)),fsus=(float)render_param(&profile,32)/127.0f;
 float kt=(float)render_param(&profile,34)/127.0f;unsigned lshape=render_param(&profile,35)%4;
 float unorm=1.0f/sqrtf((float)nuni);float uo[4],gL[4],gR[4];
 for(unsigned k=0;k<nuni;++k){float t=nuni>1?((float)k/(float)(nuni-1))*2.0f-1.0f:0.0f;uo[k]=powf(2.0f,t*det/1200.0f);
  float pan=t*spr;float ang=(pan+1.0f)*0.78539816f;gL[k]=cosf(ang)*1.41421356f;gR[k]=sinf(ang)*1.41421356f;}
 float lfo_ph=state()->lfo2_phase;
 float bend=powf(2.0f,state()->bend_semitones*0.5f*brange/12.0f);
 /* OPT1/OPT2/OPT4: shared filter coefficients. */
 const int simple_lp=ftype==0&&res<=0.0f;
 const float q=2.0f-1.6f*res;
 const float rcomp=1.0f/(1.0f+1.2f*res);

 const int static_cutoff=
    !simple_lp && eamt==0.0f && kt==0.0f &&
    (ltarget!=1 || ldepth==0.0f);

 float static_g=0.0f;
 if(static_cutoff){
    float cm=cut;
    if(cm<0.0f)cm=0.0f;
    if(cm>1.0f)cm=1.0f;
    float fc=40.0f*powf(250.0f,cm);
    if(fc>RATE*0.2f)fc=RATE*0.2f;
    static_g=2.0f*sinf(3.14159265f*fc/RATE);
 }

 /* Shared modulation cache. */
 /* The device commonly renders 256/512 frames. Reuse identical modulation
  * across voices there too; larger blocks retain the exact fallback. */
 enum {MOD_CACHE_FRAMES=512};
 float mod_vib[MOD_CACHE_FRAMES],mod_lv[MOD_CACHE_FRAMES],mod_pm[MOD_CACHE_FRAMES];
 unsigned mod_cached=0;
 for(unsigned i=0;i<VOICES;++i){struct voice *v=&state()->voices[i];if(v->env==ENV_OFF)continue;alive=1;
  for(unsigned f=0;f<frames;++f){
   switch(v->env){
    case ENV_ATTACK:v->level+=att;if(v->level>=1.0f){v->level=1.0f;v->env=ENV_DECAY;}break;
    case ENV_DECAY:v->level-=dec;if(v->level<=sus){v->level=sus;v->env=ENV_SUSTAIN;}break;
    case ENV_RELEASE:v->level-=rel;if(v->level<=0.0f){v->level=0.0f;v->env=ENV_OFF;}break;
    default:break;
   }
   if(v->env==ENV_OFF)break;
   if(v->env==ENV_RELEASE)v->fst=ENV_RELEASE;
   switch(v->fst){
    case ENV_ATTACK:v->fl+=fatt;if(v->fl>=1.0f){v->fl=1.0f;v->fst=ENV_DECAY;}break;
    case ENV_DECAY:v->fl-=fdec;if(v->fl<=fsus){v->fl=fsus;v->fst=ENV_SUSTAIN;}break;
    case ENV_RELEASE:v->fl-=frel;if(v->fl<0.0f)v->fl=0.0f;break;
    default:break;
   }
    float vib,lv,pm;
    if(frames<=MOD_CACHE_FRAMES&&f<mod_cached){
     vib=mod_vib[f];
     lv=mod_lv[f];
     pm=mod_pm[f];
    }else{
     vib=state()->mod_depth>0.0f?state()->mod_depth*0.03f*sinf(6.2831853f*(state()->lfo_phase+(float)f*5.5f/RATE)):0.0f;
     lv=ldepth>0.0f?lfo_wave(lshape,lfo_ph+(float)f*lrate/RATE):0.0f;
     pm=ltarget==0&&ldepth>0.0f?powf(2.0f,lv*ldepth*2.0f/12.0f):1.0f;
     if(frames<=MOD_CACHE_FRAMES){
      mod_vib[f]=vib;
      mod_lv[f]=lv;
      mod_pm[f]=pm;
      mod_cached=f+1;
     }
    }
    v->ginc+=(v->inc-v->ginc)*gcoef;
   float s=0.0f,sl=0.0f,sr=0.0f;
   for(unsigned k=0;k<nuni;++k){
    v->phase[k]+=v->ginc*bend*pm*uo[k]*(1.0f+vib);if(v->phase[k]>=1.0f)v->phase[k]-=1.0f;
    float ph=v->phase[k];
    float o=osc_wave(w,ph);
    if(mix2>0.0f){v->phase2[k]+=v->ginc*bend*pm*uo[k]*r2*(1.0f+vib);if(v->phase2[k]>=1.0f)v->phase2[k]-=(float)(int)v->phase2[k];o=(o+mix2*osc_wave(w2,v->phase2[k]))/(1.0f+mix2);}
    s+=o*unorm;sl+=o*unorm*gL[k];sr+=o*unorm*gR[k];}
   if(subl>0.0f||noisel>0.0f){
    float sb=0.0f,nz=0.0f;
    if(subl>0.0f){v->subph+=v->ginc*bend*pm*0.5f*(1.0f+vib);if(v->subph>=1.0f)v->subph-=1.0f;sb=sinf(6.2831853f*v->subph)*subl;}
    if(noisel>0.0f){state()->noise_state=state()->noise_state*1664525u+1013904223u;nz=((float)(int)state()->noise_state/2147483648.0f)*noisel;}
    sl+=sb+nz;sr+=sb+nz;}
   float cm=cut+eamt*v->fl*(1.0f-cut)+kt*((float)v->note-60.0f)/60.0f*0.5f;if(ltarget==1)cm+=lv*ldepth*0.5f;if(cm<0.0f)cm=0.0f;if(cm>1.0f)cm=1.0f;
   float in2[2]={sl,sr},o2[2];
   float coefficient=0.02f+0.98f*cm*cm;
   float g=0.0f;
   if(static_cutoff){
    g=static_g;
   }else if(!simple_lp){
    float fc=40.0f*powf(250.0f,cm);
    if(fc>RATE*0.2f)fc=RATE*0.2f;
    g=2.0f*sinf(3.14159265f*fc/RATE);
   }
    /* resonance is capped and level-compensated */
   for(unsigned ch=0;ch<2;++ch){
    if(simple_lp){v->lp[ch]+=coefficient*(in2[ch]-v->lp[ch]);o2[ch]=v->lp[ch];}
    else{
     v->svf_low[ch]+=g*v->svf_band[ch];float high=in2[ch]-v->svf_low[ch]-q*v->svf_band[ch];v->svf_band[ch]+=g*high;
     if(!(fabsf(v->svf_low[ch])<8.0f&&fabsf(v->svf_band[ch])<8.0f))v->svf_low[ch]=v->svf_band[ch]=0.0f;
     o2[ch]=rcomp*(ftype==0?v->svf_low[ch]:ftype==1?high:v->svf_band[ch]*(0.5f+res));}
   }
   float fl=o2[0],fr=o2[1];(void)s;
   if(dr>0.0f){fl=tanhf(fl*gdr)*invg;fr=tanhf(fr*gdr)*invg;}
   float amp=ltarget==2&&ldepth>0.0f?1.0f-ldepth*(0.5f+0.5f*lv):1.0f;
   float vel=1.0f-vs+vs*v->velocity;
   float gain_v=v->level*vel*out*amp;
   if(right){left[f]+=fl*gain_v;right[f]+=fr*gain_v;}else left[f]+=0.5f*(fl+fr)*gain_v;
  }
 }
publish_render_state:
 if(scope_due){float power_l=0,power_r=0;
  for(unsigned i=0;i<scope_count;++i){unsigned at=scope_count>1?(unsigned)((uint64_t)i*(frames-1)/(scope_count-1)):0;scope_l[i]=left[at]-scope_l[i];scope_r[i]=right?right[at]-scope_r[i]:0;power_l+=scope_l[i]*scope_l[i];power_r+=scope_r[i]*scope_r[i];}
  atomic_fetch_add(&state()->scope_version,1);
  for(unsigned i=0;i<scope_count;++i){uint32_t bits;float v=power_r>power_l?scope_r[i]:scope_l[i];memcpy(&bits,&v,4);atomic_store(&state()->scope_bits[i],bits);}
  atomic_store(&state()->scope_count,scope_count);atomic_fetch_add(&state()->scope_version,1);
 }
 {float pk=0.0f,el=0.0f;unsigned es=0,vc=0;unsigned long newest=0;uint32_t nb[4]={0,0,0,0};
  for(unsigned f=0;f<frames;++f){float x=left[f]<0?-left[f]:left[f];if(x>pk)pk=x;}
  for(unsigned i=0;i<VOICES;++i){struct voice *v=&state()->voices[i];if(v->env==ENV_OFF)continue;++vc;if(v->env!=ENV_RELEASE)nb[v->note>>5]|=1u<<(v->note&31);if(v->age>=newest){newest=v->age;el=v->level;es=v->env;}}
  float old=atomic_load(&state()->st_peak);atomic_store(&state()->st_peak,pk>old*0.9f?pk:old*0.9f);
  atomic_store(&state()->st_env_level,el);atomic_store(&state()->st_env_stage,es);atomic_store(&state()->st_voices,vc);
  atomic_store(&state()->st_bend,state()->bend_semitones);atomic_store(&state()->st_mod,state()->mod_depth);
  for(unsigned i=0;i<4;++i)atomic_store(&state()->st_notes[i],nb[i]);}
 state()->lfo2_phase+=(float)frames*lrate/RATE;state()->lfo2_phase-=(float)(int)state()->lfo2_phase;
 state()->lfo_phase+=(float)frames*5.5f/RATE;if(state()->lfo_phase>=1.0f)state()->lfo_phase-=(float)(int)state()->lfo_phase;
 atomic_store_explicit(&state()->active_voices,alive,memory_order_release);
 if(!offline_scope&&legacy_instance()&&am_synth_slot_quiet)am_synth_slot_quiet(0,frames,!has_voice);
}
unsigned am_synth_param_get(unsigned index){return index<AM_SYNTH_PARAMS?atomic_load(&state()->parameters[index]):0;}
static unsigned param_value(unsigned index,unsigned value){return index==0?value%4:index==7?value%16:index==8?value%2:index==9?value%3:index==10?value%2:index==11||index==16?value%3:index==17?value%4:index==22||index==35?value%4:value>127?127:value;}
int am_synth_param_value_valid(unsigned index,unsigned value){return index<AM_SYNTH_PARAMS&&value==param_value(index,value);}
void am_synth_param_set(unsigned index,unsigned value){
 if(index>=AM_SYNTH_PARAMS)return;
 value=param_value(index,value);
 /* Common Arrange follows the same 36 values every audio buffer. Avoid a
  * cache-line write/RMW for an unchanged parameter; real changes still use
  * the original atomic exchange and activity publication. */
 if(atomic_load(&state()->parameters[index])!=value&&atomic_exchange(&state()->parameters[index],value)!=value)atomic_fetch_add(&state()->activity,1);
}
int am_synth_direct_out(void){return atomic_load(&state()->parameters[10])!=0;}

/* The microphone is muted only while the synth is being played (10 s after the last note), so the mic works again by itself. */
int am_synth_mic_muted(void){return source_autoselect()&&atomic_load_explicit(&state()->used,memory_order_acquire)&&!atomic_load_explicit(&state()->parameters[8],memory_order_acquire)&&(am_synth_active()||now_ms()-atomic_load(&state()->last_note_ms)<10000ull);}

extern void music_get_key(int*,int*) __attribute__((weak));
extern uint64_t music_light_snapshot(const struct music_sample*,int) __attribute__((weak));
extern int music_layout_pad_pitch(uint64_t,unsigned,int,int*) __attribute__((weak));
extern uint64_t music_pitch_light(uint64_t,int,int*) __attribute__((weak));
extern uint32_t music_light_colour_rgb(unsigned) __attribute__((weak));
/* 16 Levels of the synth = the project's own engine (music_settings.c): same colours, roles, layouts.
 * Key (tonic) and scale stay; Transpose moves the pads along the notes (Degrees: scale steps, others: semitones)
 * and the lights follow the notes. layout 0 Mono 1 Piano 2 Scale 3 Degrees; scale 0 Project, 1..8 = project scales. */
uint64_t am_synth_pad_info(unsigned pad,unsigned*note_out){
 if(pad>=16||!music_light_snapshot)return 0;
 unsigned lay=atomic_load(&state()->cfg_layout)%4,rr=atomic_load(&state()->cfg_root)%13,sc=atomic_load(&state()->cfg_scale)%9,tr=atomic_load(&state()->cfg_transpose);
 int pt=0,ps=0;if(music_get_key)music_get_key(&pt,&ps);
 if(pt<0||pt>11)pt=0;
 if(ps<0||ps>7)ps=0;
 int root=rr?(int)rr-1:pt;
 struct music_sample m;memset(&m,0,sizeof m);
 m.root=root;m.mode=lay==0?MUSIC_MONO:lay==1?MUSIC_PIANO:lay==2?MUSIC_SCALE:MUSIC_DEGREES;
 m.transpose=(int)(tr>48?24:tr)-24;m.tonic=root;m.scale=sc?(int)sc-1:ps;
 for(unsigned i=0;i<3;++i)m.colour[i]=state()->cfg_cols[i];
 m.original_colour=state()->cfg_cols[3];m.fifth_colour=state()->cfg_cols[4];m.fourth_colour=state()->cfg_cols[5];
 uint64_t v=music_light_snapshot(&m,0);
 int pitch=(int)pad;
 if(v&&music_layout_pad_pitch)music_layout_pad_pitch(v,pad,0,&pitch);
 int n=12*(int)(atomic_load(&state()->cfg_octave)+1)+root+pitch;n=n<0?0:n>127?127:n;
 if(note_out)*note_out=(unsigned)n;
 if(!v)return 0;
 int rep=0;uint64_t l=lay&&music_pitch_light?music_pitch_light(v,pitch,&rep):0;
 if(!rep&&music_light_colour_rgb){ /* Monochrome: only the original pad is marked */
  float b=pitch==0?.75f:.10f;uint32_t bits;memcpy(&bits,&b,sizeof bits);
  l=(uint64_t)(music_light_colour_rgb(state()->cfg_cols[3])&0xffffffu)|((uint64_t)bits<<32);
 }
 return l;
}
/* Physical fader on the Mixer synth page: Off / Mod wheel / Pitch wheel (param "Fader"). */
void am_synth_fader(unsigned value){
 unsigned mode=atomic_load(&state()->parameters[9]);value&=127u;
 if(mode==1)am_synth_cc(1,value);
 else if(mode==2){unsigned v14=value*16383u/127u;push(3u<<16|((v14>>7)&127u)<<8|(v14&127u));}
}

int am_synth_scope_read(unsigned slot,struct am_synth_scope*out){
 if(slot>=AM_SYNTH_INSTANCES||!out)return 0;
 struct synth_instance*s=instances+slot;struct am_synth_scope result={0};
 for(unsigned attempt=0;attempt<3;++attempt){unsigned before=atomic_load(&s->scope_version);if(!before||(before&1))continue;
  result.count=atomic_load(&s->scope_count);if(!result.count||result.count>AM_SYNTH_SCOPE_POINTS)return 0;
  for(unsigned i=0;i<result.count;++i){uint32_t bits=atomic_load(&s->scope_bits[i]);memcpy(result.sample+i,&bits,4);}
  if(before==atomic_load(&s->scope_version)){*out=result;return 1;}
 }
 return 0;
}
int am_synth_peek(struct am_synth_state*out){
 if(!out)return 0;
 memset(out,0,sizeof *out);
 if(!am_synth_active())return 0;
 out->peak=atomic_load(&state()->st_peak);out->env_level=atomic_load(&state()->st_env_level);out->bend=atomic_load(&state()->st_bend);out->mod=atomic_load(&state()->st_mod);
 out->env_stage=atomic_load(&state()->st_env_stage);out->voices=atomic_load(&state()->st_voices);
 for(unsigned i=0;i<4;++i)out->notes[i]=atomic_load(&state()->st_notes[i]);
 return 1;
}

/* Pad keyboard outside the Mixer (Sample Record screen): 16 Levels layout for the synth. */
void am_synth_keys_get_cfg(unsigned*l,unsigned*r,unsigned*sc,unsigned*o,unsigned*t,unsigned char*cols){if(l)*l=atomic_load(&state()->cfg_layout);if(r)*r=atomic_load(&state()->cfg_root);if(sc)*sc=atomic_load(&state()->cfg_scale);if(o)*o=atomic_load(&state()->cfg_octave);if(t)*t=atomic_load(&state()->cfg_transpose);if(cols)memcpy(cols,state()->cfg_cols,6);}
void am_synth_keys_cfg(unsigned layout,unsigned root,unsigned scale,unsigned octave,unsigned transpose,const unsigned char*cols){if(cols)memcpy(state()->cfg_cols,cols,6);atomic_store(&state()->cfg_transpose,transpose);atomic_store(&state()->cfg_layout,layout);atomic_store(&state()->cfg_root,root);atomic_store(&state()->cfg_scale,scale);atomic_store(&state()->cfg_octave,octave);}
int am_synth_keys_get(void){return atomic_load(&state()->keys_on);}
void am_synth_pad(unsigned pad,int down){
 if(pad>=16)return;
 unsigned bit=1u<<pad;
 if(down){
  if(atomic_load(&state()->pad_mask)&bit)am_synth_note(state()->pad_note[pad],0,0);
  unsigned n=60;am_synth_pad_info(pad,&n);
  state()->pad_note[pad]=(unsigned char)n;
  atomic_fetch_or(&state()->pad_mask,bit);
  am_synth_note(n,100,1);
 }else if(atomic_load(&state()->pad_mask)&bit){
  atomic_fetch_and(&state()->pad_mask,~bit);
  am_synth_note(state()->pad_note[pad],0,0);
 }
}
void am_synth_keys_set(int on){
 atomic_store(&state()->keys_on,on?1:0);
 if(on&&source_autoselect()&&input_fx_mode&&input_fx_mode()!=2){ /* legacy selected-input keyboard */
  if(rear_native_use_synth)rear_native_use_synth();else if(input_fx_set_mode)input_fx_set_mode(2);}
 if(!on){
  for(unsigned i=0;i<16;++i){if(atomic_load(&state()->pad_mask)&(1u<<i))am_synth_pad(i,0);}
 }
}

/* Explicit contexts never change a global UI selection or another thread's owner. */
unsigned am_synth_instance_param_get(unsigned slot,unsigned index){return slot<AM_SYNTH_INSTANCES&&index<AM_SYNTH_PARAMS?atomic_load(&instances[slot].parameters[index]):0;}
int am_synth_instance_param_set(unsigned slot,unsigned index,unsigned value){
 if(slot>=AM_SYNTH_INSTANCES||!am_synth_param_value_valid(index,value))return 0;
 if(atomic_load(&instances[slot].parameters[index])!=value&&atomic_exchange(&instances[slot].parameters[index],value)!=value)atomic_fetch_add(&instances[slot].activity,1);
 return 1;
}
void am_synth_instance_render(unsigned slot,float*l,float*r,unsigned frames){if(slot>=AM_SYNTH_INSTANCES||!l)return;struct synth_instance*old=instance_scope;instance_scope=instances+slot;am_synth_render_add(l,r,frames);instance_scope=old;}
void am_synth_instance_render_offline(unsigned slot,float*l,float*r,unsigned frames){unsigned old=sleep_bypass;sleep_bypass=1;am_synth_instance_render(slot,l,r,frames);sleep_bypass=old;}
int am_synth_instance_active(unsigned slot){if(slot>=AM_SYNTH_INSTANCES)return 0;struct synth_instance*old=instance_scope;instance_scope=instances+slot;int result=am_synth_active();instance_scope=old;return result;}
int am_synth_instance_peek(unsigned slot,struct am_synth_state*out){if(slot>=AM_SYNTH_INSTANCES)return 0;struct synth_instance*old=instance_scope;instance_scope=instances+slot;int result=am_synth_peek(out);instance_scope=old;return result;}
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
int am_synth_instance_owned_on(unsigned slot,unsigned note,unsigned velocity,struct am_synth_handle*out){if(slot>=AM_SYNTH_INSTANCES)return 0;struct synth_instance*old=instance_scope;instance_scope=instances+slot;int result=am_synth_owned_on(note,velocity,out);instance_scope=old;return result;}
/* Serialized music/render owner only. Include release envelopes, whose logical
 * Note Off has already retired from the Arrange adapter. Manual/preview voices
 * carry clip 0 and retain their independent ownership. */
void am_synth_instance_arrange_gate(unsigned slot,int(*audible)(void*,uint64_t),void*user){
 if(slot>=AM_SYNTH_INSTANCES||!audible)return;
 for(unsigned i=0;i<VOICES;++i){struct voice*v=instances[slot].voices+i;
  if(v->arrange_clip&&v->env!=ENV_OFF&&!audible(user,v->arrange_clip)){v->env=ENV_OFF;v->level=0;}
 }
}
int am_synth_instance_preview_on(unsigned slot,unsigned note,unsigned velocity,struct am_synth_handle*out){unsigned old=preview_command;preview_command=1;int result=am_synth_instance_owned_on(slot,note,velocity,out);preview_command=old;return result;}
int am_synth_instance_owned_off(unsigned slot,struct am_synth_handle handle){if(slot>=AM_SYNTH_INSTANCES)return 0;struct synth_instance*old=instance_scope;instance_scope=instances+slot;int result=am_synth_owned_off(handle);instance_scope=old;return result;}
int am_synth_instance_owned_reset(unsigned slot){if(slot>=AM_SYNTH_INSTANCES)return 0;struct synth_instance*old=instance_scope;instance_scope=instances+slot;int result=am_synth_owned_reset();instance_scope=old;return result;}
int am_synth_instance_preview_reset(unsigned slot){if(slot>=AM_SYNTH_INSTANCES)return 0;unsigned epoch=atomic_load(&instances[slot].preview_epoch);for(unsigned n=0;n<64;++n){if(epoch==UINT32_MAX)return 0;if(atomic_compare_exchange_weak(&instances[slot].preview_epoch,&epoch,epoch+1))return 1;}return 0;}
/* A new project drops all live and Arrange voices at the same audio boundary. */
int am_synth_project_clear(void){
 if(!am_synth_instance_owned_reset(0)||!am_synth_instance_preview_reset(0))return 0;
 atomic_store(&instances[0].hold_note,-1);atomic_store(&instances[0].hard_reset,1);return 1;
}
int am_synth_instance_clear(unsigned slot){if(!slot||slot>=AM_SYNTH_INSTANCES||!am_synth_instance_owned_reset(slot))return 0;if(atomic_load(&instances[slot].preview_epoch)==UINT32_MAX)return 0;atomic_fetch_add(&instances[slot].preview_epoch,1);atomic_store(&instances[slot].hard_reset,1);return 1;}
#endif

struct offline_synth {struct synth_instance synth;uint64_t tokens[VOICES];};
void*am_synth_offline_create(const unsigned char parameters[AM_SYNTH_PARAMS]){
 if(!parameters)return NULL;
 for(unsigned i=0;i<AM_SYNTH_PARAMS;++i)if(!am_synth_param_value_valid(i,parameters[i]))return NULL;
 struct offline_synth*p=calloc(1,sizeof *p);if(!p)return NULL;
 p->synth.noise_state=22222u;atomic_init(&p->synth.hold_note,-1);
 for(unsigned i=0;i<AM_SYNTH_PARAMS;++i)atomic_init(p->synth.parameters+i,parameters[i]);
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
 for(unsigned i=0;i<QUEUE;++i)atomic_init(&p->synth.event_queue[i].sequence,i);
 atomic_init(&p->synth.owned_epoch,1);atomic_init(&p->synth.preview_epoch,1);
#endif
 return p;
}
void am_synth_offline_destroy(void*p){free(p);}
int am_synth_offline_note(void*context,uint64_t token,unsigned pitch,unsigned velocity,int on){
 if(!context||!token||pitch>127||velocity>127)return 0;
 struct offline_synth*p=context;struct synth_instance*old=instance_scope;instance_scope=&p->synth;
 if(on&&velocity){struct synth_command command={0};struct voice*v=start(pitch,velocity,&command);p->tokens[v-p->synth.voices]=token;}
 else for(unsigned i=0;i<VOICES;++i)if(p->tokens[i]==token){p->synth.voices[i].env=ENV_RELEASE;p->tokens[i]=0;}
 instance_scope=old;return 1;
}
void am_synth_offline_render(void*context,float*l,float*r,unsigned frames){
 if(!context||!l||!r)return;
 struct offline_synth*p=context;struct synth_instance*old=instance_scope;unsigned previous=offline_scope;
 instance_scope=&p->synth;offline_scope=1;am_synth_render_add(l,r,frames);offline_scope=previous;instance_scope=old;
}
int am_synth_instance_has_notes(unsigned slot){
 if(slot>=AM_SYNTH_INSTANCES)return 1;
 struct synth_instance*s=instances+slot;
 if(atomic_load(&s->hard_reset)||atomic_load(&s->hold_note)>=0||atomic_load(&s->event_head)!=atomic_load(&s->event_tail))return 1;
 for(unsigned i=0;i<VOICES;++i)if(s->voices[i].env!=ENV_OFF)return 1;
 return 0;
}
int am_synth_instance_ready(unsigned slot){return slot<AM_SYNTH_INSTANCES&&atomic_load(&instances[slot].keys_on);}
unsigned am_synth_instance_activity(unsigned slot){return slot<AM_SYNTH_INSTANCES?atomic_load(&instances[slot].activity):0;}
int am_synth_instance_unplayed(unsigned slot){if(slot>=AM_SYNTH_INSTANCES)return 0;struct synth_instance*s=instances+slot;if(atomic_load(&s->hold_note)>=0||atomic_load(&s->event_head)!=atomic_load(&s->event_tail))return 0;if(atomic_load(&s->hard_reset))return 1;if(s->played)return 0;for(unsigned i=0;i<VOICES;++i)if(s->voices[i].env!=ENV_OFF)return 0;return 1;}
