/* Keep the real workflow ownership predicate, including Sample's broad
 * observer-active flag. Unrelated native paths are link-GC'd, not executed. */
#include "src/workflow_ui.c"
#include "src/chords.h"
#include "src/chords_ui.h"
#include <assert.h>
static int sample_visible=1,render_dialog,render_busy,level_on=1,level_type=1;
static unsigned repaints,synth_visible,synth_keys,arrange_monitor,arrange_layout;
int song_ui_arrange_pads_monitoring(void){return arrange_monitor!=0;}
unsigned sample_record_ui_pad_layout_mode(void){return arrange_layout;}
int workflow_synth_chords_available(void){return synth_visible&&synth_keys;}
void am_synth_keys_set(int on){synth_keys=(unsigned)(on!=0);}
uint64_t am_synth_pad_info(unsigned pad,unsigned*out){assert(pad==0);if(out)*out=60;return 0;}
void am_synth_keys_get_cfg(unsigned*a,unsigned*b,unsigned*c,unsigned*d,unsigned*e,unsigned*f){if(a)*a=synth_keys;if(b)*b=0;if(c)*c=1;if(d)*d=0;if(e)*e=0;if(f)*f=0;}
int music_ui_chords_available(void){return arrange_monitor?arrange_layout==1:sample_visible;}
int music_ui_knob_fx_active(void){return 0;}
int music_ui_shift_active(void){return 0;}
/* Arpeggiator/playback seams: no sequence playback or held arp notes here. */
int step_native_playback_pitches(int*o,int m){(void)o;(void)m;return 0;}
int64_t step_native_clock_ticks(uint64_t*s,unsigned*r){if(s)*s=0;if(r)*r=0;return 0;}
int poly_record_arp_notes(int*n,int m,float*v){(void)n;(void)m;(void)v;return 0;}
int poly_record_arp_emit(int p,int on,float v){(void)p;(void)on;(void)v;return 0;}
void voice_guard_lock(void){}
int music_ui_repeat_rate(void){return -1;}
void music_ui_repeat_host_cancel(void){}
void note_native_button_requested(unsigned code,unsigned down){assert(code==0x0b&&!down);}
unsigned phone_native_button_light(unsigned c){(void)c;return 1;}
void voice_guard_unlock(void){}
int resample_ui_tick(int blocked){(void)blocked;return 1;} /* Ready for Shift+pad11. */
int resample_ui_active(void){return render_dialog;}
int resample_ui_shutdown_busy(void){return render_busy;}
void *note_native_context(void){return NULL;}
int note_native_request_poly(void){return 0;}
int note_native_pad_index(unsigned*p){*p=12;return 1;}
void note_native_repaint_sample(void){++repaints;}
int music_lighting_levels_state(unsigned*on,unsigned*mode,unsigned*origin){*on=(unsigned)level_on;*mode=(unsigned)level_type;*origin=3;return 1;}
static int press(unsigned code,int down){unsigned char e[16]={0};e[8]=(unsigned char)code;e[9]=(unsigned char)down;return chords_ui_button(e);}
static void opens(void){chords_ui_poll(0);assert(chords_ui_button_owns(0x4b));assert(press(0x4b,1)&&press(0x4b,0)&&chords_active());chords_close();}
static void blocked(void){chords_ui_poll(0);assert(!chords_ui_button_owns(0x4b));assert(!press(0x4b,1)&&!chords_active());}
int main(void){
 chords_ui_init(0);
 atomic_store(&active,1); /* Sample is observed for native Chop actions. */
 assert(workflow_active()&&!workflow_blocks_sample_controls());
 assert(resample_ui_tick(0)&&!resample_ui_active()&&!resample_ui_shutdown_busy());
 assert(!(music_ui_chords_available()&&!workflow_active()&&!resample_ui_tick(0))); /* r24's false block reproduced. */
 opens();
 atomic_store(&button_routes,2);blocked(); /* Native browser is an actual modal. */
 atomic_store(&button_routes,1);blocked(); /* Native Copy is an actual modal. */
 atomic_store(&button_routes,0);atomic_store(&custom,1);blocked(); /* Batch/Mono. */
 atomic_store(&custom,0);batch_job=1;blocked();batch_job=0;batch_leaving=1;blocked();batch_leaving=0;
 atomic_store(&split_forwarded,1);blocked();atomic_store(&split_forwarded,0);
 render_dialog=1;blocked();render_dialog=0;render_busy=1;blocked();render_busy=0;
 sample_visible=0;blocked();sample_visible=1;
 chords_ui_poll(1);assert(!chords_ui_button_owns(0x4b)); /* Naming or Steps. */
 level_on=0;blocked();level_on=1;level_type=8;blocked();level_type=1;opens();
 /* Arrange Pads: a background native Tune layer alone does not grant Chords. */
 arrange_monitor=1;arrange_layout=0;blocked();
 arrange_layout=1;opens();chords_ui_poll(0);arrange_layout=0;
 assert(!chords_ui_button_owns(0x4b)&&!press(0x4b,1)&&!press(0x4b,0)&&!chords_active());
 arrange_layout=8;blocked();arrange_layout=1;opens();arrange_monitor=0;
 puts("PASS Arrange Pads: Chop outside active Tune remains free for native slices, including stale availability");
 sample_visible=0;synth_visible=1;level_on=0;blocked();
 synth_keys=1;opens();
 /* Chop immediately after exiting 16 Levels must not use cached readiness. */
 chords_ui_poll(0);synth_keys=0;assert(!chords_ui_button_owns(0x4b)&&!press(0x4b,1)&&!press(0x4b,0)&&!chords_active());
 synth_keys=1;opens();assert(chords_scope()==1&&synth_keys);struct chord_config config;chords_get(&config);assert(!config.latch);assert(chords_ui_enable(1));assert(chords_active()&&chords_scope()==1);chords_close();
 assert(repaints);
 puts("PASS r24 entry regression: real Sample observer active + Resample entry ready allow Chords; browser/Copy/Batch/Mono/render/Steps/naming remain blocked");
 return 0;
}
