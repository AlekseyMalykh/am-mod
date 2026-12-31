#define _POSIX_C_SOURCE 200809L
#include "shift_badge.h"
#include "repeat_toolbar.h"
#include "chords_ui.h"
#include "repeat_gesture.h"
#include "voice_guard.h"
#include "chords.h"
#include "music_lighting.h"
#include "music_settings.h"
#include "note_native.h"
#include "music_ui.h"
#include "control_takeover.h"
static struct am_control_takeover chord_knobs[3];
#include "workflow_ui.h"
#include "step_native.h"
#include "poly_record.h"
#include "synth.h"
extern int64_t song_ui_arrange_repeat_clock(void) __attribute__((weak));
extern int song_ui_arrange_pads_monitoring(void) __attribute__((weak));
extern unsigned sample_record_ui_pad_layout_mode(void) __attribute__((weak));
extern int phone_native_chords_history(void*) __attribute__((weak));
extern int workflow_synth_chords_available(void) __attribute__((weak));
extern int workflow_synth_chords_error(void) __attribute__((weak));
extern int workflow_synth_chords_arp_notes(int*,unsigned,float*) __attribute__((weak));
extern int workflow_synth_chords_arp_emit(int,int,float) __attribute__((weak));
extern void workflow_synth_chords_arp_gate(int,int) __attribute__((weak));
#pragma weak am_synth_pad_info
#pragma weak am_synth_keys_set
#pragma weak am_synth_keys_get_cfg
#include <math.h>
#ifdef MPC_FAST_RESAMPLE
#include "resample_fault.h"
#endif
#ifdef MPC_RESAMPLE_TRIAL
#include "resample_ui.h"
#endif
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static int chord_backend_notes(int*out,unsigned n,float*v){return chords_scope()?workflow_synth_chords_arp_notes?workflow_synth_chords_arp_notes(out,n,v):0:poly_record_arp_notes(out,n,v);}
static int chord_backend_emit(int note,int on,float velocity){return chords_scope()?workflow_synth_chords_arp_emit?workflow_synth_chords_arp_emit(note,on,velocity):0:poly_record_arp_emit(note,on,velocity);}
static void chord_backend_gate(int on,int enabled){if(chords_scope()){if(workflow_synth_chords_arp_gate)workflow_synth_chords_arp_gate(on,enabled);}else if(poly_record_arp_gate)poly_record_arp_gate(on,enabled);}
static uintptr_t base;
static _Atomic unsigned ready,owned[112];
static unsigned enable_pending;
#pragma weak music_lighting_levels_tune_toggle
static unsigned source=~0u;
static int focus;
static int release_warning;
static int poly_pending;
static int repeat_rate_chosen=-1;
static uint64_t repeat_gesture,repeat_session;
static int repeat_button_rate(unsigned column,int shifted){
 return (int)am_repeat_toolbar_choice(column,shifted);
}
/* Chords owns Shift while open (native never sees it), so track it here. */
static _Atomic int shift_held;
/* While Chords is open it owns Shift, so the native/music_ui state goes
 * stale; outside it that state is the truth (our copy may have missed a
 * release routed to another window). */
static int shift_active(void){return chords_active()?atomic_load(&shift_held)!=0:music_ui_shift_active();}
static struct timespec poly_requested;
static uint64_t painted;
static _Atomic unsigned arp_visual;
/* Timer, paint and poll all belong to the UI owner. Keep exact relative
 * pitches as well as pitch classes so separate octaves animate separately. */
static int arp_visual_notes[CHORD_POOL_NOTES];static unsigned arp_visual_count;
static uint64_t arp_visual_serial;
static void arp_visual_clear(void){if(arp_visual_count||atomic_load(&arp_visual)){arp_visual_count=0;atomic_store(&arp_visual,0);++arp_visual_serial;}}
static void *previous_instrument;
static int arp_context_live;
static unsigned reported_active,reports;
#define F(p,o,T) (*(T*)((char*)(p)+(o)))
#define FN(o,T) ((T)(base+(o)))
void chords_ui_init(uintptr_t b){base=b;}
/* ---- Arpeggiator scheduler (JUCE message thread) ----------------------
 * Native MpcPlayHead::getCurrentPosition13ad070 (same owner chain as
 * fx_native_context_capture) gives the tempo. While the transport runs the
 * steps follow the engine tick grid, extrapolated from the native transport
 * timer; when stopped they run from the first held root. */
static double arp_bpm(void){
 void*application=F((void*)base,0x71e3dc8,void*);
 if(!application||F(application,0,uintptr_t)!=base+0x6e07288)return 0;
 void*audio=F(application,0xd8,void*);if(!audio||F(audio,0,uintptr_t)!=base+0x6e0c430)return 0;
 void*core=F(audio,0x148,void*);if(!core||F(core,0,uintptr_t)!=base+0x6e0cf38)return 0;
 void*playhead=F(core,0x490,void*);if(!playhead||F(playhead,0,uintptr_t)!=base+0x6d8a418)return 0;
 _Alignas(8) unsigned char position[88]={0};
 if(!FN(0x13ad070,int(*)(void*,void*))(playhead,position))return 0;
 double bpm=F(position,0,double);return isfinite(bpm)&&bpm>=20&&bpm<=999?bpm:0;
}
static uint64_t monotonic_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;}
int chords_ui_enable(int enabled){
 if(!enabled){enable_pending=0;chords_close();return 1;}
 if(workflow_synth_chords_available&&workflow_synth_chords_available()){
  /* Entry can arrive before the first poll after Sample -> Mixer Synth.
   * Retire the previous context before opening, not on the following tick. */
  enable_pending=0;chords_ui_tick(1);
  chords_scope_set(1);if(am_synth_keys_set)am_synth_keys_set(1);music_ui_repeat_host_cancel();note_native_button_requested(0x0b,0);focus=release_warning=0;atomic_store(&shift_held,0);chords_open();return 1;
 }
 chords_scope_set(0);
 if(!atomic_load(&ready)){
  unsigned pad,on,mode,origin;
  if(!note_native_pad_index(&pad)||!music_lighting_levels_tune_toggle)return 0;
  music_lighting_levels_state(&on,&mode,&origin);
  if((!on||mode!=1)&&!music_lighting_levels_tune_toggle())return 0;
  enable_pending=8;return 1;
 }
 enable_pending=0;
 focus=release_warning=0;atomic_store(&shift_held,0);
 poly_pending=note_native_request_poly()==2;
 if(poly_pending)clock_gettime(CLOCK_MONOTONIC,&poly_requested);
 chords_open();return 1;
}
static struct {
 int sounding[CHORD_NOTES*2],sounding_count;float velocity;
 unsigned step,seed;int64_t last_slot;uint64_t start_ms,off_ms;
 uint64_t anchor_serial;int64_t anchor_tick;uint64_t anchor_ms;int running;
 int pool[CHORD_POOL_NOTES],pool_count,pattern,range;
} arp_run={.last_slot=-1,.seed=0x2545f491u};
static void arp_silence(void){
 for(int i=0;i<arp_run.sounding_count;++i)chord_backend_emit(arp_run.sounding[i],0,1.f);
 arp_run.sounding_count=0;
}
static int arp_tick(void){
 struct chord_config c;chords_get(&c);int notes[16];float velocity=1.f;
 /* Only while root pads are physically held: a lost key-up can never
  * leave the arpeggiator playing by itself. */
 int pattern=chords_arp_pattern(&c),rate=chords_arp_rate(&c);
 int n=c.enabled&&pattern!=ARP_OFF&&c.held_roots?chord_backend_notes(notes,16,&velocity):0;
 uint64_t now=monotonic_ms();
 if(!n){if(arp_run.sounding_count)arp_silence();arp_run.last_slot=-1;arp_run.step=0;arp_run.start_ms=0;arp_run.pool_count=0;arp_visual_clear();return 0;}
 double bpm=arp_bpm();if(bpm<=0)bpm=120;
 unsigned ticks=chords_arp_rate_ticks[rate>=0&&rate<ARP_RATES?rate:3];
 double tick_ms=60000.0/(bpm*960.0);
 uint64_t serial;unsigned running;int64_t tick=step_native_clock_ticks(&serial,&running);
 int64_t own=song_ui_arrange_repeat_clock?song_ui_arrange_repeat_clock():-1;if(own>=0){tick=own;running=1;serial=(uint64_t)own;}
 int64_t slot;
 if(running){
  if(serial!=arp_run.anchor_serial||!arp_run.running){arp_run.anchor_serial=serial;arp_run.anchor_tick=tick;arp_run.anchor_ms=now;}
  double position=(double)arp_run.anchor_tick+(double)(now-arp_run.anchor_ms)/tick_ms;
  slot=(int64_t)floor(position/(double)ticks);
 }else{
  if(!arp_run.start_ms||arp_run.running)arp_run.start_ms=now,arp_run.last_slot=-1;
  slot=(int64_t)floor((double)(now-arp_run.start_ms)/(tick_ms*(double)ticks));
 }
 if(arp_run.pool_count!=n||memcmp(arp_run.pool,notes,(size_t)n*sizeof(int))||arp_run.pattern!=pattern||arp_run.range!=c.arp_range){
  memcpy(arp_run.pool,notes,(size_t)n*sizeof(int));arp_run.pool_count=n;arp_run.pattern=pattern;arp_run.range=c.arp_range;arp_run.last_slot=-1;
 }
 arp_run.running=(int)running;
 if(arp_run.sounding_count&&now>=arp_run.off_ms)arp_silence(); /* 50% gate */
 if(slot!=arp_run.last_slot){
  arp_run.last_slot=slot;arp_silence();
  int out[CHORD_NOTES*2],k=chords_arp_step(pattern,c.arp_range,notes,n,&arp_run.step,&arp_run.seed,out);
  int previous_visual[CHORD_POOL_NOTES];unsigned previous_count=arp_visual_count;memcpy(previous_visual,arp_visual_notes,previous_count*sizeof(int));
  unsigned visual=0;arp_visual_count=0;
  for(int i=0;i<k;++i)if(chord_backend_emit(out[i],1,velocity)){
   arp_run.sounding[arp_run.sounding_count++]=out[i];arp_visual_notes[arp_visual_count++]=out[i];int pc=(c.root+c.semi+out[i])%12;if(pc<0)pc+=12;visual|=1u<<pc;
  }
  /* Keep the step highlighted through its short Gate; a 5% note must still
   * be visible at the display refresh rate. Clear when the arp stops. */
  atomic_store(&arp_visual,visual);if(previous_count!=arp_visual_count||memcmp(previous_visual,arp_visual_notes,arp_visual_count*sizeof(int)))++arp_visual_serial;
  {static unsigned reports;if(reports<24){++reports;fprintf(stderr,"CHORDS ARP step=%u slot=%lld notes=%d first=%d pattern=%d rate=%d running=%u bpm=%.1f\n",arp_run.step,(long long)slot,k,k?out[0]:0,c.arp,c.arp_rate,running,bpm);}}
  uint64_t gate=(uint64_t)(tick_ms*(double)ticks*(double)chords_gate_percent(&c)/100.0);
  arp_run.off_ms=now+(gate?gate:1);
 }
 return 1;
}
/* A private JUCE Timer (same native Timer as the naming keypad) at 4 ms,
 * only while notes are held with an arp pattern. */
struct native_timer {uintptr_t *vtable;int64_t id;int32_t interval;int32_t padding;};
static struct native_timer arp_timer;static uintptr_t arp_vtable[3];static int arp_timer_created,arp_timer_running;
static void arp_noop(void*p){(void)p;}
static void arp_timer_callback(void*p){(void)p;voice_guard_lock();int more=arp_tick();voice_guard_unlock();if(!more&&arp_timer_running){FN(0xff99b0,void(*)(void*,int))(&arp_timer,0);arp_timer_running=0;}}
static void arp_wake(void){
 if(!arp_timer_created){FN(0xff1a00,void(*)(void*))(&arp_timer);arp_vtable[0]=arp_vtable[1]=(uintptr_t)arp_noop;arp_vtable[2]=(uintptr_t)arp_timer_callback;arp_timer.vtable=arp_vtable;arp_timer_created=1;}
 if(!arp_timer_running){FN(0xff9370,void(*)(void*,int))(&arp_timer,4);arp_timer_running=1;}
}
void chords_ui_poll(int naming_or_steps){
#ifdef MPC_FAST_RESAMPLE
 /* Install the fault/abort backtrace once the app has set its own handlers
  * (first UI tick), so ours chains to them instead of being replaced. */
 static int fault_ready;if(!fault_ready){fault_ready=1;if(!resample_fault_install(base))fprintf(stderr,"FAULT_DIAGNOSTIC_UNAVAILABLE\n");}
#endif
 unsigned blocked=(naming_or_steps?1u:0u)|(!(music_ui_chords_available()||(workflow_synth_chords_available&&workflow_synth_chords_available()))?2u:0u)|
                  (workflow_blocks_sample_controls()?4u:0u);
#ifdef MPC_RESAMPLE_TRIAL
 if(resample_ui_active()||resample_ui_shutdown_busy())blocked|=8u;
#endif
 static unsigned previous=~0u,count;
 if(blocked!=previous){previous=blocked;if(count++<48)fprintf(stderr,"CHORDS_ENTRY blocked=%u (input=1 screen=2 workflow=4 render=8)\n",blocked);}
 chords_ui_tick(!blocked);
}
void chords_ui_tick(int available){
 unsigned enabled=0,mode=0,origin=0,pad=~0u;
 int synth=available&&workflow_synth_chords_available&&workflow_synth_chords_available();
 music_lighting_levels_state(&enabled,&mode,&origin);
 available=available&&(synth||(enabled&&mode==1&&note_native_pad_index(&pad)));
 if(synth)pad=128;
 int context_changed=!available||(source!=~0u&&source!=pad);
 if(context_changed){if(arp_context_live||arp_run.sounding_count){voice_guard_lock();arp_silence();chord_backend_gate(0,-1);voice_guard_unlock();arp_context_live=0;}chords_close();}
 if(available)chords_scope_set(synth!=0);
 atomic_store(&ready,(unsigned)available);
 if(enable_pending){if(available)chords_ui_enable(1);else --enable_pending;}
 source=available?pad:~0u;
 uint64_t v=music_published();void*t=synth?NULL:note_native_context(),*instrument=t?F(t,0x668,void*):NULL;
 if(!synth&&previous_instrument&&previous_instrument!=instrument){chords_close();context_changed=1;}
 if(context_changed&&arp_context_live){voice_guard_lock();chord_backend_gate(0,-1);voice_guard_unlock();arp_context_live=0;}
 previous_instrument=instrument;
 if(synth){unsigned note=48,l=0,r=0,sc=0,o=0,tr=0;if(am_synth_pad_info)am_synth_pad_info(0,&note);if(am_synth_keys_get_cfg)am_synth_keys_get_cfg(&l,&r,&sc,&o,&tr,NULL);int scale=sc?(int)sc-1:(int)((v>>24)&7);chords_context((int)(note%12),(int)(note%12),scale,0,available);poly_pending=0;}
 else{
  if(poly_pending&&instrument&&F(instrument,0x1690,int)==0)poly_pending=0;
  if(poly_pending){struct timespec now;clock_gettime(CLOCK_MONOTONIC,&now);if(now.tv_sec-poly_requested.tv_sec>=10)poly_pending=0;}
  chords_context((int)(v&15)-1,(int)((v>>20)&15),(int)((v>>24)&7),(int)((v>>12)&255)-96,available&&v&&(v&15)&&instrument&&F(instrument,0x1690,int)==0);
 }
 struct chord_config config;chords_get(&config);if(!config.held_roots)release_warning=0;
 if((unsigned)config.enabled!=reported_active){reported_active=(unsigned)config.enabled;
  if(reports++<64)fprintf(stderr,"CHORDS active=%d source=%u orig=%d tonic=%d scale=%d semi=%d valid=%d\n",
      config.enabled,source,config.root,config.tonic,config.scale,config.semi,config.valid);}
 if((config.enabled||arp_context_live||arp_run.sounding_count)){voice_guard_lock();
  if(config.enabled&&!synth&&poly_record_chords_refresh)poly_record_chords_refresh();
  if(arp_run.sounding_count&&(!config.enabled||!config.repeat))arp_silence();
  chord_backend_gate(chords_arp_pattern(&config)!=ARP_OFF,config.enabled);voice_guard_unlock();arp_context_live=config.enabled;}
 if(config.enabled&&chords_arp_pattern(&config)!=ARP_OFF){int held[16];if(chord_backend_notes(held,16,NULL))arp_wake();}
 else if(arp_run.sounding_count){voice_guard_lock();arp_silence();voice_guard_unlock();arp_run.last_slot=-1;}
 {static int shift_seen=-1;int s=shift_active();if(config.enabled&&s!=shift_seen){shift_seen=s;note_native_repaint_sample();}}
 if(!config.enabled||chords_arp_pattern(&config)==ARP_OFF||!config.held_roots)arp_visual_clear();
 static uint64_t visual_seen;
 if(chords_generation()!=painted||visual_seen!=arp_visual_serial){painted=chords_generation();visual_seen=arp_visual_serial;note_native_repaint_sample();}
}
/* Input thread, before queueing: a mode/screen button leaves Chords at once,
 * so pads pressed right after it (Seq selects sequences) never reach the
 * chord path while the UI queue is still catching up. */
void chords_ui_button_input(unsigned code,int down){
 if(!down||code>=112||!chords_active())return;
 if(am_repeat_button_column(code)>=0){struct chord_config c;chords_get(&c);if(c.repeat)return;}
 if(code==0x36||code==0x37)return; /* History is dispatched on the UI owner with captured Shift. */
 if(code==0x00||code==0x0b||code==0x0d||code==0x0e||code==0x6f||code==0x31||code==0x35||code==0x50||code==0x51||code==0x52||code==0x4b||code==0x23)return;
 /* Held chord keys still finish through the release path after close. */
 chords_close();
}
/* Availability is polled, but 16 Levels can be switched off before the next tick. */
static int chord_entry_ready(void){
 if(!atomic_load(&ready))return 0;
 if(chords_scope())return workflow_synth_chords_available&&workflow_synth_chords_available();
 if(song_ui_arrange_pads_monitoring&&song_ui_arrange_pads_monitoring()&&
    (!sample_record_ui_pad_layout_mode||sample_record_ui_pad_layout_mode()!=1))return 0;
 unsigned enabled=0,mode=0,origin=0;
 music_lighting_levels_state(&enabled,&mode,&origin);
 return enabled&&mode==1;
}
/* Mixer channel and insert pages retain their controls and display.
 * The instrument editor continues to offer the full Chords panel. */
extern int phone_native_mixer_chord_pads(void) __attribute__((weak));
static int mixer_chord_pads(void){
 return chords_scope()==1&&phone_native_mixer_chord_pads&&phone_native_mixer_chord_pads();
}
/* Mixer pages forward Shift to the global handler. The Chords overlay
 * owns it locally, in FIFO order, including latched Note Repeat. */
int chords_ui_repeat_shift(void){
 return mixer_chord_pads()?music_ui_shift_active():shift_active();
}
static int chord_rate_key(unsigned code){
 if(am_repeat_button_column(code)<0||!chords_active())return 0;
 struct chord_config c;chords_get(&c);return c.repeat;
}
int chords_ui_button_owns(unsigned code){
 if(chord_rate_key(code))return 1;
 if(code<112&&mixer_chord_pads()&&code!=0x4b&&code!=0x0b)return atomic_load(&owned[code])!=0;
 if(code==0x23)return 0; /* Native hold-bank picker remains available. */
 return code<112&&(atomic_load(&owned[code])||
   (chords_active()&&code!=0x50&&code!=0x51&&code!=0x52&&code!=0x35&&code!=0x00)||
   (code==0x4b&&chord_entry_ready()&&!music_ui_shift_active()));
}
int chords_ui_button(void*event){return chords_ui_button_at(event,monotonic_ms());}
int chords_ui_button_at(void*event,uint64_t when){
 unsigned code=F(event,8,unsigned char),down=F(event,9,unsigned char)!=0;
 if(code>=112)return 0;
 if(mixer_chord_pads()&&code!=0x4b&&code!=0x0b&&!chord_rate_key(code)&&!atomic_load(&owned[code]))return 0;
 if(code==0x31)atomic_store(&shift_held,down?1:0);
 /* Physical event times survive UI queue delay. Tap latches; hold/release closes. */
 if(code==0x0b&&chords_active()){
  struct chord_config config;chords_get(&config);uint64_t serial=chords_session();
  if(serial!=repeat_session){repeat_session=serial;repeat_gesture=config.repeat?1u:0u;}
  if(down){if(atomic_exchange(&owned[code],1))return 1;int rate=music_ui_repeat_rate();if(rate<0)rate=repeat_rate_chosen;chords_set(CHORD_REPEAT_RATE,rate>=0?rate:3);}
  else if(!atomic_exchange(&owned[code],0))return 1;
  repeat_gesture=am_repeat_gesture_edge(repeat_gesture,down,when?when:monotonic_ms());
  chords_set(CHORD_REPEAT,(int)(repeat_gesture&1u));note_native_repaint_sample();return 1;
 }
 if(code==0x0b&&!down)atomic_store(&owned[code],0);
 if(atomic_load(&owned[code])){if(!down)atomic_store(&owned[code],0);return 1;}
 if(!down)return 0;
 if(chords_active()&&shift_active()&&(code==0x36||code==0x37)&&phone_native_chords_history&&phone_native_chords_history(event)){atomic_store(&owned[code],1);return 1;}
 struct chord_config config;chords_get(&config);
 if(chords_active()&&!shift_active()&&(code==0x36||code==0x37)){
  int both=atomic_load(&owned[code==0x36?0x37:0x36]);
  chords_set(CHORD_OCTAVE,both?0:config.octave+(code==0x36?1:-1));
  atomic_store(&owned[code],1);note_native_repaint_sample();return 1;
 }
 if(chords_active()&&config.repeat&&am_repeat_button_column(code)>=0){
  unsigned column=(unsigned)am_repeat_button_column(code);
  repeat_rate_chosen=repeat_button_rate(column,chords_ui_repeat_shift());
  chords_set(CHORD_REPEAT_RATE,repeat_rate_chosen);
  atomic_store(&owned[code],1);note_native_repaint_sample();return 1;
 }
 /* Back/Chop leave this overlay over the same native Tune input object.
  * Its physical key-up callback remains alive and finishes held notes. */
 if(chords_active()&&config.held_roots&&code!=0x0c&&code!=0x4b&&code!=0x51&&code!=0x52&&code!=0x50&&code!=0x35&&code!=0x0b&&code!=0x00&&code!=0x31&&code!=0x0d&&code!=0x0e&&code!=0x6f){
  release_warning=1;note_native_repaint_sample();atomic_store(&owned[code],1);return 1;
 }
 if(code==0x4b&&chord_entry_ready()&&!music_ui_shift_active()){
  if(chords_active())chords_close();else{focus=release_warning=0;
   atomic_store(&shift_held,0); /* opened by CHOP without Shift */
   if(chords_scope()){if(am_synth_keys_set)am_synth_keys_set(1);music_ui_repeat_host_cancel();note_native_button_requested(0x0b,0);poly_pending=0;}
   else{poly_pending=note_native_request_poly()==2;if(poly_pending)clock_gettime(CLOCK_MONOTONIC,&poly_requested);}
   chords_open();}
  atomic_store(&owned[code],1);return 1;
 }
 if(!chords_active())return 0;
 if(code==0x0c)chords_close();
 else if(code==0x0d)chords_reset();
 else if(code==0x0e){struct chord_config c;chords_get(&c);chords_set(CHORD_LATCH,!c.latch);}
 else if(code==0x6f){focus=(focus+1)%3;note_native_repaint_sample();}
 else if(code==0x51||code==0x52||code==0x50||code==0x35||code==0x00)return 0; /* transport, Tap Tempo, Knob FX */
 else if(code==0x31){atomic_store(&owned[code],1);return 1;}
 else{chords_close();return 0;} /* Other screen/mode buttons retain stock behavior. */
 atomic_store(&owned[code],1);return 1;
}
/* Knob FX (LED lit) takes K1-K3 for its own overlay. */
extern unsigned phone_native_button_light(unsigned code);
static int knob_fx(void){return music_ui_knob_fx_active();}
int chords_ui_owns(unsigned cc){return chords_active()&&!mixer_chord_pads()&&!knob_fx()&&(cc==0x10||cc==0x11||cc==0x12||cc==0x64);}
int chords_ui_control(void*event){
 unsigned cc=F(event,8,unsigned char),value=F(event,9,unsigned char);
 if(!chords_ui_owns(cc))return 0;
 if(cc==0x64&&(value==64||!value))return 1;
 struct chord_config c;chords_get(&c);int k=cc==0x64?focus:(int)cc-0x10,shift=shift_active();
 if(shift&&k==1){unsigned setting=0;int current=(int)music_performance(chords_scope(),setting),next=current;
  int lo=setting?1:0,hi=setting?ARP_PATTERNS-1:1;
  if(cc==0x64)next=current+(value>64?(int)value-128:(int)value);
  else if(!am_control_takeover_input(chord_knobs+k,am_control_takeover_mode(base,cc),100+setting,value,current,lo,hi,&next))return 1;
  if(next<lo)next=lo;
  if(next>hi)next=hi;
  music_set_performance(chords_scope(),setting,(unsigned)next);note_native_repaint_sample();return 1;
 }
 /* K1 Octave (Shift: Arp range), K2 Inversion, K3 Arp pattern (Shift: Gate).
  * Latch stays on B3 only. */
 int field=k==0?(shift?CHORD_ARP_RANGE:CHORD_OCTAVE):k==1?CHORD_INVERSION:(shift?CHORD_ARP_GATE:CHORD_ARP);
 int current=field==CHORD_OCTAVE?c.octave:field==CHORD_INVERSION?c.inversion:field==CHORD_ARP?c.arp:field==CHORD_ARP_RATE?c.arp_rate:field==CHORD_REPEAT_RATE?c.repeat_rate:field==CHORD_ARP_GATE?chords_gate_percent(&c):c.arp_range;
 int lo=field==CHORD_OCTAVE?-2:field==CHORD_INVERSION?-3:field==CHORD_ARP_RANGE?1:field==CHORD_ARP_GATE?5:0;
 int hi=field==CHORD_OCTAVE?2:field==CHORD_INVERSION?3:field==CHORD_ARP?ARP_PATTERNS-1:(field==CHORD_ARP_RATE||field==CHORD_REPEAT_RATE)?ARP_RATES-1:field==CHORD_ARP_GATE?95:2;
 int next=current;
 if(cc==0x64)next=current+(value>64?(int)value-128:(int)value);
 else if(!am_control_takeover_input(chord_knobs+k,am_control_takeover_mode(base,cc),((uint64_t)(unsigned)c.root<<16)|(unsigned)field,value,current,lo,hi,&next))return 1;
 chords_set(field,next);if(field==CHORD_REPEAT_RATE){chords_get(&c);repeat_rate_chosen=c.repeat_rate;}return 1;
}
int chords_ui_reset_knob(unsigned column,unsigned shifted){
 if(!chords_active()||mixer_chord_pads()||column>2||knob_fx())return 0;
 if(shifted&&column==1){music_set_performance(chords_scope(),0,0);note_native_repaint_sample();return 1;}
 int field=column==0?(shifted?CHORD_ARP_RANGE:CHORD_OCTAVE):column==1?CHORD_INVERSION:(shifted?CHORD_ARP_GATE:CHORD_ARP);
 chords_set(field,field==CHORD_ARP_RANGE?1:field==CHORD_ARP_GATE?50:0);focus=(int)column;note_native_repaint_sample();return 1;
}
static void colour(void*g,uint32_t c){FN(0x102d5e0,void(*)(void*,uint32_t))(g,c);}
static void rect(void*g,int x,int y,int w,int h){FN(0x102e000,void(*)(void*,int,int,int,int))(g,x,y,w,h);}
static void text(void*g,const char*s,int x,int y,int w,int h,float height){
 uint64_t string=0,font=0;FN(0xf535c0,void(*)(uint64_t*,const char*))(&string,s);
 FN(0x1082810,void(*)(uint64_t*,int,float))(&font,0,height);FN(0x102dca0,void(*)(void*,const uint64_t*))(g,&font);
 FN(0x10817b0,void(*)(void*,const uint64_t*,int,int,int,int,int,int,float))(g,&string,x,y,w,h,0x24,1,.7f);
 FN(0x1070d60,void(*)(uint64_t*))(&font);FN(0xf0a290,void(*)(uint64_t*))(&string);
}
static void shift_badge(void *g,int bx,int top,int on)
{
    colour(g,on ? 0xffff4747 : 0xffffffff);
    SHIFT_BADGE_RECTS(rect,g,bx,top);
}
static void chord_rect(void*g,int x,int y,int w,int h,uint32_t ink){colour(g,ink);rect(g,x,y,w,h);}
static void chord_text(void*g,const char*s,int x,int y,int w,int h,unsigned size,uint32_t ink,int centre){
 (void)centre;colour(g,ink);text(g,s,x,y,w,h,size);
}
int chords_ui_repeat_paint(void*g){
 if(!chords_active())return 0;
 struct chord_config c;chords_get(&c);if(!c.repeat)return 0;
 struct resample_painter painter={g,chord_rect,chord_text};
 am_repeat_toolbar_draw(&painter,chords_ui_repeat_shift(),32,chords_arp_rate_ticks[(unsigned)c.repeat_rate<ARP_RATES?c.repeat_rate:3]);
 return 1;
}
int chords_ui_paint(void*root,void*g){
 if(!chords_active()||mixer_chord_pads())return 0;
 struct chord_config c;chords_get(&c);char line[128],name[MUSIC_NAME_BYTES]={0};
 int fx=knob_fx(); /* Knob FX overlay keeps the footer */
 colour(g,0xff000000);rect(g,0,5,320,fx?193:235);
 /* Header: B1-B3 in blocks, like the other mod windows. */
 const char*heads[3]={"Back","Reset",c.latch?"Latch On":"Latch Off"};
 if(!c.repeat)for(int i=0;i<3;++i){int x=am_ui_x(i)+2,w=am_ui_w(i)-4;colour(g,AM_UI_PANEL);rect(g,x,2,w,26);
  colour(g,i==2&&c.latch?AM_UI_ACCENT:0xffffffffu);text(g,heads[i],x,2,w,25,13);}
 /* Info block: chord, its notes, then sample and key (or a warning). */
 unsigned roots=c.held_roots?c.held_roots:1u<<(unsigned)c.last_root,held=0;
 for(unsigned i=0;i<8;++i)held+=(roots>>i)&1;
 unsigned columns=held<=1?1:held<=4?2:4,index=0;
 int display_notes[CHORD_POOL_NOTES*2],display_count=0;
 for(unsigned root_index=0;root_index<8;++root_index)if(roots&(1u<<root_index)){
  char title[64]={0};chords_degree_name(&c,root_index,title,sizeof title);
  if(held==1){static const char*const added[4]={"6","7","maj7","9"};size_t at=strlen(title);
   for(int i=0;i<4;++i)if(c.extensions&(1u<<i)){int n=snprintf(title+at,sizeof(title)-at," +%s",added[i]);if(n<0||(size_t)n>=sizeof(title)-at)break;at+=(size_t)n;}}
  colour(g,0xffffffff);int width=150/(int)columns;
  text(g,title,6+(int)(index%columns)*width,35+(held>2?(int)(index/columns)*14:0),width,held>2?13:26,held==1?(c.extensions?18:24):held<=2?17:held<=4?13:11);++index;
  int tones[CHORD_NOTES],n=chords_make(&c,root_index,tones);
  for(int i=0;i<n;++i){int duplicate=0;for(int j=0;j<display_count;++j)duplicate|=display_notes[j]==tones[i];if(!duplicate&&display_count<CHORD_POOL_NOTES)display_notes[display_count++]=tones[i];}
 }
 /* Read the owned pool when available, including both octaves of a root.
  * The model fallback also supplies the last chord preview with no keys held. */
 if(c.held_roots){int pool[CHORD_POOL_NOTES],n=chord_backend_notes(pool,CHORD_POOL_NOTES,NULL);if(n>0&&n<=CHORD_POOL_NOTES){memcpy(display_notes,pool,(size_t)n*sizeof(int));display_count=n;}}
 if(c.repeat&&c.arp_range==2&&chords_arp_pattern(&c)!=ARP_CHORD){int original=display_count;
  for(int i=0;i<original;++i){int note=display_notes[i]+12,duplicate=0;for(int j=0;j<display_count;++j)duplicate|=display_notes[j]==note;if(!duplicate&&display_count<CHORD_POOL_NOTES*2)display_notes[display_count++]=note;}}
 for(int i=1;i<display_count;++i){int note=display_notes[i],j=i;while(j&&display_notes[j-1]>note){display_notes[j]=display_notes[j-1];--j;}display_notes[j]=note;}
 int base_note=60+c.root+c.semi;if(chords_scope()&&am_synth_pad_info){unsigned synth_base=60;am_synth_pad_info(0,&synth_base);base_note=(int)synth_base;}
 unsigned note_columns=display_count<=6?(unsigned)display_count:8;if(!note_columns)note_columns=1;
 int note_width=158/(int)note_columns,note_height=display_count>16?10:13,note_pitch=display_count>16?11:14;
 for(int i=0;i<display_count;++i){
  int x=158+i%(int)note_columns*note_width,y=35+i/(int)note_columns*note_pitch,active=0;
  if(c.repeat)for(unsigned j=0;j<arp_visual_count;++j)active|=arp_visual_notes[j]==display_notes[i];
  int absolute=(int)base_note+display_notes[i],pc=absolute%12;if(pc<0)pc+=12;
  char label[16];snprintf(label,sizeof label,"%s%d",music_note_names[pc],(absolute-pc)/12-1);
  if(active){colour(g,0xffffc247);rect(g,x,y,note_width-1,note_height);}
  colour(g,active?0xff000000:0xff00e060);text(g,label,x,y,note_width-1,note_height,display_count<=6?13:display_count>16?8:9);
 }
 int synth_error=chords_scope()&&workflow_synth_chords_error?workflow_synth_chords_error():0;
 if(!c.valid||release_warning||synth_error){
  void*t=note_native_context(),*instrument=t?F(t,0x668,void*):NULL;
  const char *warning=synth_error==1?"Chord voice limit: release root pads":synth_error==2?"Chord out of range: change octave":release_warning?"Release root pads before exit":
   !instrument?"Select a sample pad and retry":F(instrument,0x1690,int)!=0?
   (poly_pending?"Switching to Poly...":"Could not enable Poly"):"Set Orig Note: Tune + Shift K1";
  colour(g,0xffff4040);text(g,warning,6,64,308,15,12);
 }else{
  if(chords_scope())snprintf(name,sizeof name,"Mixer Synth");else note_native_current(name,sizeof(name));colour(g,0xffffc247);text(g,name,6,64,148,15,12);
  snprintf(line,sizeof(line),"%s %s",music_note_names[c.tonic%12],music_scale_names[c.scale]);
  colour(g,0xff909090);if(display_count<=16)text(g,line,206,64,108,15,12);
 }
 /* Pad grid, laid out like the pads: 13-16 types, 9-12 extensions,
  * 5-8 and 1-4 scale-degree roots. Selected blocks are filled. */
 static const char*const types[4]={"Maj","Min","Dim","Aug"},*const ext[4]={"6","7","maj7","9"};
 for(int row=0;row<4;++row)for(int col=0;col<4;++col){
  unsigned pad=(unsigned)((3-row)*4+col);
  int x=4+col*79,y=82+row*28,w=75,h=25;
  uint32_t family;int on;const char*label;char buf[16];
  if(pad>=12){family=0xffffffff;on=(c.types>>(pad-12))&1;label=types[pad-12];}
  else if(pad>=8){family=0xffffb830;on=(c.extensions>>(pad-8))&1;label=ext[pad-8];}
  else{family=0xff00e060;on=(c.held_roots>>pad)&1;
   char chord[12]={0};chords_degree_name(&c,pad,chord,sizeof chord);
   snprintf(buf,sizeof(buf),"%u %s",pad+1,chord);label=buf;}
  if(on){colour(g,family);rect(g,x,y,w,h);colour(g,0xff000000);}
  else{colour(g,0xff1c1c1c);rect(g,x,y,w,h);colour(g,pad<8&&!c.valid?0xff505050:family);}
  text(g,label,x,y+1,w,h-2,pad<8?14:15);
  if(pad<8&&(int)pad==c.last_root&&!on){colour(g,0xff00e060);
   rect(g,x,y,w,2);rect(g,x,y+h-2,w,2);rect(g,x,y,2,h);rect(g,x+w-2,y,2,h);}
 }
 if(fx){(void)root;return 1;}
 int shift=shift_active();
 for(int i=0;i<3;++i){int x=am_ui_x(i),w=am_ui_w(i);colour(g,i==focus?AM_UI_FOCUS:AM_UI_PANEL);rect(g,x+2,198,w-4,40);colour(g,AM_UI_HINT);
  const char*title=i==0?(shift?"Arp Range":"Octave"):i==1?(shift?"Arp":"Inversion"):(shift?"Gate":"Arp");
  if(i==0&&shift)snprintf(line,sizeof(line),"x%d",c.arp_range);
  else if(i==1&&shift)snprintf(line,sizeof(line),"%s",c.arp!=ARP_OFF?"On":"Off");
  else if(i==2&&shift)snprintf(line,sizeof(line),"%d%%",chords_gate_percent(&c));
  else if(i==2)snprintf(line,sizeof(line),"%s",c.repeat&&c.arp==ARP_OFF?"Chord":chords_arp_names[c.arp]);
  else snprintf(line,sizeof(line),"%+d",i==0?c.octave:c.inversion);
  text(g,title,x+4,200,i==1?w-8:w-22,12,12);colour(g,i==focus?AM_UI_ACCENT:0xffffffffu);text(g,line,x+4,211,w-8,19,16);
  if(i!=1){shift_badge(g,i*106+94,200,shift);colour(g,i==focus?0xffffc247:0xffffffff);}
  if(i==focus)rect(g,x+2,198,w-4,1);
  int count=i==0?(shift?2:5):i==1?(shift?2:7):(shift?10:ARP_PATTERNS);
  int selected=i==0?(shift?c.arp_range-1:c.octave+2):i==1?(shift?(c.arp!=ARP_OFF):c.inversion+3):(shift?(chords_gate_percent(&c)-5)/10:c.arp);
  for(int j=0;j<count;++j){colour(g,j==selected?0xffffc247:0xff404040);rect(g,x+4+j*(w-8)/count,236,(w-8)/count-2,2);}
 }
 if(c.repeat)chords_ui_repeat_paint(g);
 (void)root;return 1;
}
#ifdef MPC_CHORDS_UI_TEST
int chords_ui_test_arp_step(void){arp_run.last_slot=-1;return arp_tick();}
uint64_t chords_ui_test_gate_ms(void){uint64_t now=monotonic_ms();return arp_run.off_ms>now?arp_run.off_ms-now:0;}
unsigned chords_ui_test_visual(void){return atomic_load(&arp_visual);}
#endif
int chords_ui_button_light(unsigned code,unsigned*value){if(!chords_active()||(code!=0x28&&code!=0x4b))return 0;*value=2;return 1;}
