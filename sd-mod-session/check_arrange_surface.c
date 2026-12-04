#define _GNU_SOURCE
/* Production keyboard ownership when the Arrange recorder survives navigation. */
#define PHONE_RGB_TEST 1
#define MPC_MIXER_LIVE 1
#define MPC_MIXER_ARCHIVE 1
#define MPC_SONG_UI 1
#define MPC_MULTI_INPUT_STAGE3 1
#define MPC_MULTI_INPUT_STAGE4 1
#define MPC_PATTERN_TOOLS_TRIAL 1
#include "src/rear_native.h"
#include "src/phone_native.c"
#include <assert.h>
static int record_visible,arranging,song_visible,keys,minimized,record_type=1,source_synth=1;
static int pads_source;
int sample_record_ui_pads_source(void){return pads_source;}
int rear_mic_screen_visible(void){return record_visible;}
int sample_record_ui_minimized(void){return minimized;}
unsigned am_synth_record_mode_get(void){return (unsigned)record_type;}
int sample_record_ui_arranging(void){return arranging;}
int sample_record_ui_active(void){return record_visible||arranging;}
unsigned sample_record_ui_synth_enabled(void){return source_synth;}
int song_ui_active(void){return song_visible;}
int song_ui_arrange_retained(void){return arranging;}
unsigned step_native_transport_state(void){return 3;}
int am_synth_keys_get(void){return keys;}
void am_synth_keys_set(int on){keys=on;}
int mixer_control_synth_input(void){return source_synth;}
static int stock_entry_calls,stock_entry_allowed;
static int stock_entry(void*self){assert(self==(void*)0x1234);++stock_entry_calls;return stock_entry_allowed;}
int main(void){
 mixer_publish_arrange_context(MIXER_READY,2);assert(!phone_native_arrange_mixer());
 mixer_publish_arrange_context(MIXER_OPEN,0);assert(!phone_native_arrange_mixer());
 mixer_publish_arrange_context(MIXER_OPEN,1);assert(!phone_native_arrange_mixer());
 mixer_publish_arrange_context(MIXER_OPEN,2);assert(phone_native_arrange_mixer());
 mixer_publish_arrange_context(0,2);assert(!phone_native_arrange_mixer());
 puts("PASS Mixer transport context: open Song origin only; closed, Sample and Seq origins remain native");
 record_visible=1;assert(sample_synth_surface());assert(!synth_keys_on_screen());
 keys=1;assert(synth_keys_on_screen());
 atomic_store(&mixer_route,MIXER_OPEN);assert(!sample_synth_surface());
 assert(!synth_keys_on_screen()&&!keys); /* Mixer owns pads and Levels */
 atomic_store(&mixer_route,0);record_visible=0;arranging=1;song_visible=0;
 keys=1;assert(!sample_synth_surface()&&!synth_keys_on_screen());
 atomic_store(&song_enter_hooked,1);song_visible=1;assert(!mixer_song_playing());assert(sample_synth_surface());assert(!synth_keys_on_screen()&&!keys);
 keys=1;assert(synth_keys_on_screen());
 source_synth=0;assert(!synth_keys_on_screen());
 record_type=0;assert(synth_keys_on_screen()); /* MIDI Synth monitors on the real Arrange overlay without the native Mic screen. */
 minimized=1;assert(sample_synth_surface()&&synth_keys_on_screen()&&keys); /* MIDI timeline preserves held-key ownership. */
 record_type=1;assert(!sample_synth_surface()&&!synth_keys_on_screen()&&!keys);record_type=0;minimized=0;
 song_visible=0;assert(!synth_keys_on_screen()&&!keys);
 record_visible=0;arranging=0;song_visible=1;assert(!sample_synth_surface()&&!mixer_song_playing());
 assert(!synth_keys_on_screen());arranging=1;record_type=0;minimized=0;
 synth_keys_toggle_on_screen();assert(keys&&synth_keys_on_screen()); /* First press after entry survives the LED refresh. */
 synth_keys_toggle_on_screen();assert(!keys&&!synth_keys_on_screen());
 pads_source=1;assert(sample_pads_surface()&&!sample_synth_input());pads_source=0;arranging=0;
 atomic_store(&song_enter_hooked,0);assert(mixer_song_playing());
 base=(uintptr_t)stock_entry-0x1523ec0;
 atomic_store(&song_enter_until,0);stock_entry_allowed=0;arranging=0;
 assert(!song_can_enter((void*)0x1234)&&stock_entry_calls==1);
 arranging=1;assert(song_can_enter((void*)0x1234)&&stock_entry_calls==1);
 arranging=0;assert(!song_can_enter((void*)0x1234)&&stock_entry_calls==2);
 stock_entry_allowed=1;assert(song_can_enter((void*)0x1234)&&stock_entry_calls==3);
 stock_entry_allowed=0;atomic_store(&song_enter_until,now_ms()+1000);
 assert(song_can_enter((void*)0x1234)&&stock_entry_calls==3);
 atomic_store(&song_enter_until,now_ms()-1);assert(!song_can_enter((void*)0x1234)&&stock_entry_calls==4);
 puts("PASS retained Arrange entry: native running refusal bypassed only for a retained session or Mixer return window; ordinary Song preserves stock entry check");
 puts("PASS Arrange surface: hidden recorder cannot own Sample or Mixer pads/Levels; keyboard resets at transitions and remains available on the visible recorder and minimized MIDI timeline");return 0;
}
