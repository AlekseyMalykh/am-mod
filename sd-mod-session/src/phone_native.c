#define _GNU_SOURCE
#include "record_count_in.h"
#include "external_plugin_runtime.h"
#include "external_plugin_ui.h"
#include "arrange_pad_capture.h"
#include "phone_input.h"
#include "phone_events.h"
#ifdef MPC_MULTI_INPUT_STAGE3
#include "sample_record_ui.h"
#endif
#include "mixer_surface.h"
#ifdef MPC_PATTERN_TOOLS_TRIAL
#include "pattern_tools.h"
#endif
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
#include "synth_archive.h"
#ifdef MPC_SYNTH_NATIVE_PLAYBACK_TRIAL
#include "synth_route.h"
#endif
#endif
#ifdef MPC_SAMPLE_LIVE_TUNER
#include "sample_live_tuner.h"
#endif
#ifdef MPC_MIDI_EVENTS
#include "midi_native.h"
#endif
#ifdef MPC_KNOB_RESET
#include "knob_reset.h"
#endif
#include "phone_hooks.h"
#include "mpc_mix.h"
#include "sample_load_trace.h"
#include "sample_record_repeat_gate.h"
#ifdef MPC_REAR_ROUTING
#include "rear_native.h"
static _Atomic unsigned consumed_rear;
#endif
#ifdef MPC_LOOP_FEEDBACK
#include "sample_playing.h"
#endif
#if defined(MPC_SONG_UI) || defined(MPC_MIXER_ARRANGE_STOP_TEST)
#include "song_ui.h"
#endif
#ifdef MPC_COMPRESSOR
#include "compressor.h"
#endif
#ifdef MPC_FAST_RESAMPLE
#include "resample_fast_native.h"
#ifdef MPC_STOCK_RESAMPLE
#include "resample_stock.h"
#endif
#endif
#include "note_native.h"
#include "music_settings.h"
#include "pad_palette.h"
#include "pad_workflow_colour.h"
#include "music_archive.h"
#ifdef MPC_MIXER_ARCHIVE
#include "mixer_archive.h"
#endif
#ifdef MPC_MIXER_LIVE
#include "mixer_live.h"
#include "mixer_stems.h"
/* Optional in test harnesses that link only part of the Mixer. */
#pragma weak mixer_stems_install
#pragma weak mixer_stems_finished
#pragma weak mixer_stems_failed
#pragma weak mixer_stems_last_folder
#include "mixer_input.h"
#include "mixer_session.h"
#include "mixer_sample_feedback.h"
#include "mixer_leds.h"
#ifdef MPC_MIXER_AUTOBIND
#include "mixer_runtime.h"
#include "mixer_sources.h"
#endif
#endif
#include "music_ui.h"
#include "repeat_toolbar.h"
static void synth_keys_button_refresh(void);
extern uint64_t am_synth_pad_info(unsigned,unsigned*) __attribute__((weak));
extern int am_synth_keys_get(void) __attribute__((weak));
extern void am_synth_keys_set(int) __attribute__((weak));
extern unsigned am_synth_record_mode_get(void) __attribute__((weak));
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
extern int workflow_synth_input_midi(void);
static int sample_synth_keyboard_midi(void){return workflow_synth_input_midi();}
#endif
static int sample_synth_input(void){
#ifdef MPC_MULTI_INPUT_STAGE3
    if(sample_record_ui_pads_source())return 0;
    if(sample_record_ui_active())return (int)sample_record_ui_synth_enabled()||(am_synth_record_mode_get&&!am_synth_record_mode_get());
#endif
#ifdef MPC_MIXER_LIVE
    return mixer_control_synth_input();
#else
    return 0;
#endif
}
#ifdef MPC_PAD_EQ
#include "filter_spectrum.h"
#endif
#include "project_exit.h"
#ifdef MPC_PROJECT_RECOVERY
#include "project_recovery.h"
#endif
#ifdef MPC_STARTUP_SPLASH
#include "startup_splash.h"
#ifdef MPC_STARTUP_METRICS
#include "startup_metrics.h"
#endif
#ifdef MPC_EARLY_STARTUP
#include "startup_project.h"
#endif
#endif
#include "values_bipolar.h"
#ifdef MPC_POWER_BUTTON
#include "power_control.h"
#endif
#ifdef MPC_POLY_RECORD
#include "poly_record.h"
#include "voice_guard.h"
#include "pad_eq.h"
#endif
#include "music_lighting.h"
#if defined(MPC_CHORDS) || defined(MPC_MIXER_ARRANGE_STOP_TEST)
#include "chords.h"
#include "chords_ui.h"
#include "takeover_native.h"
#endif
#include "step_native.h"
#pragma weak step_native_transport_view
#pragma weak step_native_bank_or_last
extern void am_midi_ui_pad_hit(unsigned pad);
#pragma weak am_midi_ui_pad_hit
#include "workflow_ui.h"
#include "batch_copy.h"
#ifdef MPC_RESAMPLE_TRIAL
#include "resample_ui.h"
#endif
#ifdef MPC_PAD_EQ
#include "pad_eq_native.h"
#include "pad_eq_history.h"
#endif
#include <link.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#ifdef PHONE_T4_MUTATION_TRACE
#include "arrange_mutation_trace.inc"
#endif

/* All editor calls run on the thread which paints the naming screen. No audio
 * thread is allowed to touch a Component or the text model. Firmware is pinned
 * by the launcher; the bridge table is additionally checked before activation. */
static uintptr_t base;
static void *editor, *screen;
static pthread_t ui_thread;
static _Atomic int ui_known;
static _Thread_local int internal;
static int timer_created, timer_running;
static struct phone_input state;
static _Atomic unsigned consumed, passed;
static uint64_t palette_pad_pairs[16];
static _Atomic unsigned consumed_step,consumed_workflow;
#if defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
static _Atomic unsigned consumed_song_pattern,paired_song_pattern;
static _Atomic uint64_t song_pattern_pad_ticket[16];
#endif
/* Stock Shift+pad11 destination dialog in the Sequence window: 0 or the start time (ms). */
extern int music_ui_sequence_visible_weak(void) __asm__("music_ui_sequence_visible") __attribute__((weak));
static _Atomic uint64_t seq_resample_dialog_since;
void phone_seq_resample_started(void){atomic_store(&seq_resample_dialog_since,0);}
#ifdef MPC_RESAMPLE_TRIAL
static _Atomic unsigned consumed_resample,resample_sequence_pending;
static _Alignas(8) unsigned char resample_entry_down[40],resample_entry_up[40];
static unsigned resample_entry_mask;
static uint64_t resample_entry_ticket;
static void resample_sequence_tick(void);
static void resample_pad_ui(const struct phone_event*e){
    if(e->pad==10){
        if(e->workflow_ticket!=resample_entry_ticket){resample_entry_mask=0;resample_entry_ticket=e->workflow_ticket;}
        if(e->down){memcpy(resample_entry_down,e->native,16);memcpy(resample_entry_down+16,e->midi,24);resample_entry_mask|=1u;}
        if(e->up){memcpy(resample_entry_up,e->native,16);memcpy(resample_entry_up+16,e->midi,24);resample_entry_mask|=2u;}
    }
    resample_ui_pad(e->pad,(int)e->down,e->workflow_ticket);
}
#endif
static int resample_running(void){
#ifdef MPC_RESAMPLE_TRIAL
    return resample_ui_active();
#else
    return 0;
#endif
}
static _Atomic unsigned shortcut_pads;
static unsigned shortcut_forwarded; /* UI only; pairing survives screen changes. */
static _Atomic unsigned led_enabled, led_numeric, led_uppercase;
static _Atomic unsigned led_pressed;
static uint64_t feedback_until[16]; /* UI only; minimum visible pulse for quick taps. */
#define FEEDBACK_MIN_MS 100
static _Atomic unsigned naming_active, input_fault;
static _Atomic unsigned requested_pads;
static _Atomic unsigned ui_dispatching;
static _Atomic uint64_t generation, consumed_generation[16];
static _Atomic(uintptr_t) editor_identity;
static _Atomic int editor_destroyed;
static _Atomic(uintptr_t) sender;
static _Atomic uint64_t original_lights[16];
static _Atomic unsigned light_mask;
static _Atomic unsigned log_count;
struct native_timer { uintptr_t *vtable; int64_t id; int32_t interval; int32_t padding; };
static struct native_timer timer;
static unsigned process_events(void);
static void start_timer(void);
static void queue_failed(void);
static void send_step_lights(void);
static void send_record_light(void);
static void mixer_button_sync(void);
static _Atomic(uintptr_t) button_sender;
static _Atomic unsigned native_button_lights[128];
/* Native LED state of a button (Knob FX lit = its knob overlay is active). */
unsigned phone_native_button_light(unsigned code){return code<128?atomic_load(&native_button_lights[code]):0;}

#define FN(off,type) ((type)(base + (off)))
#define ORIG(id,type) FN(phone_hooks[id].trampoline, type)
#define FIELD(p,off,type) (*(type *)((char *)(p)+(off)))

#ifdef MPC_MIXER_LIVE
static _Atomic uint32_t last_sent_rgb[16];
static _Atomic unsigned last_sent_mask, rgb_collision, rgb_sending[16];
#endif
static void send_pad_rgb(void *s,uint32_t colour,unsigned pad)
{
#ifdef MPC_MIXER_LIVE
    if(pad<16 && atomic_fetch_add(&rgb_sending[pad],1))atomic_fetch_or(&rgb_collision,1u<<pad);
#endif
    ORIG(H_RGB,void(*)(void*,uint32_t,unsigned))(s,colour,pad);
#ifdef MPC_MIXER_LIVE
    if(pad<16){
        atomic_store(&last_sent_rgb[pad],colour);atomic_fetch_or(&last_sent_mask,1u<<pad);
        atomic_fetch_sub(&rgb_sending[pad],1);
    }
#endif
}

static uint64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000000;
}

static void note(const char *message)
{
    /* Bounded, RAM-only; no names or samples in the diagnostic. */
    if (log_count++ < 64) fprintf(stderr, "PHONE_INPUT %s\n", message);
}

/* Match a native button-down with its native release across a workflow
 * transition. A release is not an action owned by the newly opened window. */
static _Atomic unsigned char native_buttons_down[112],gesture_released[112];
static _Atomic unsigned last_pad_pressed=0xffu; /* Last pad hit, for Mixer focus. */
/* PAD BANK (0x23) held: the native bank picker owns the pads only after a
 * real hold. A short press (bank change) used to flash the picker's green
 * over the Seq/Sample colours (device report). Set by the UI timer. */
static _Atomic unsigned pad_bank_held_long;
#ifdef MPC_KNOB_RESET
static _Atomic unsigned bank_pad_owned;
#endif
static _Atomic unsigned native_shift_requested,native_mute_mode;
static _Atomic unsigned tail_layout,tail_pads,stop_requested;
static unsigned synth_audio_pad_pairs;
int phone_native_stop_held(void){return atomic_load(&stop_requested)!=0;}
extern int song_ui_button_light(unsigned code,unsigned*value) __attribute__((weak));
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
static _Atomic unsigned synth_record_stop_serial,synth_record_disarm_serial;
static unsigned sample_synth_midi_pads;
#endif
static void observe_mute_indicator(unsigned value){
 /* Shift uses the Mute LED as a secondary-function hint. Update on actual
  * LED notifications, never sample a stale hint at the next UI tick. */
 if(!atomic_load(&native_shift_requested)&&!atomic_load(&native_buttons_down[0x31]))
  atomic_store(&native_mute_mode,value>=2);
}
static pthread_mutex_t gesture_mutex=PTHREAD_MUTEX_INITIALIZER;
static unsigned char gesture_down_events[2][16];
#ifdef MPC_POWER_BUTTON
static unsigned char power_stop_template[16];
static unsigned power_stop_ready;
int power_control_operation_busy(void){return workflow_jobs_busy()||resample_ui_shutdown_busy()
#ifdef MPC_REAR_ROUTING
||rear_native_busy()
#endif
;}
#endif
static int on_ui(void);
/* Weak no-op defaults keep host tests that include this file without
 * music_lighting.c / note_native.c linkable; the real units override them. */
__attribute__((weak)) void music_lighting_request_refresh(void){}
__attribute__((weak)) void note_native_mix_shift_tick(void){}
__attribute__((weak)) int workflow_copy_mode_id(void){return -2;}
__attribute__((weak)) int workflow_reset_knob(unsigned column,unsigned shift){(void)column;(void)shift;return 0;}
extern int rear_ui_reset_knob(unsigned column,unsigned shift) __attribute__((weak));
extern int song_ui_reset_knob(unsigned column,unsigned shift) __attribute__((weak));
extern int startup_project_loading(void) __attribute__((weak));
extern int workflow_startup_loading(void) __attribute__((weak));
extern int workflow_browser_shown(void) __attribute__((weak));
extern unsigned workflow_native_muted(void) __attribute__((weak));
extern int workflow_replacement_active(void) __attribute__((weak));
static _Atomic unsigned pad_colour_native_muted;
/* Startup project load (after the app is up): one running pad, left to
 * right and top to bottom (13..16, 9..12, 5..8, 1..4), in the Play
 * position colour, like the Steps playhead. Published by the UI timer; the RGB hook only reads it. */
static _Atomic unsigned startup_pads;
/* Weak declarations (not definitions): some host fixtures include this file
 * and define these themselves, others link without them (address NULL). */
extern int music_set_sequence_colour(unsigned sequence,unsigned colour) __attribute__((weak));
extern int music_sequence_colour(unsigned sequence) __attribute__((weak));
/* Sequence Pad Mutes (seq_mutes.c / music_settings.c): weak so harnesses without them still link. */
extern int seq_mutes_variant(void) __attribute__((weak));
extern void seq_mutes_set_variant(int on) __attribute__((weak));
extern int seq_mutes_toggle(unsigned bank,unsigned pad) __attribute__((weak));
extern int seq_mutes_pad_state(unsigned bank,unsigned pad) __attribute__((weak));
extern int seq_mutes_clear(void) __attribute__((weak));
extern int seq_mutes_current(void) __attribute__((weak));
extern int music_sequence_mutes_get(unsigned,uint64_t[2]) __attribute__((weak));
static int seqmute_badge_active(void){
    int sequence=seq_mutes_current?seq_mutes_current():-1;uint64_t muted[2]={0,0};
    return sequence>=0&&sequence<128&&music_sequence_mutes_get&&music_sequence_mutes_get((unsigned)sequence,muted);
}
extern int music_sequence_mutes_clear(unsigned sequence) __attribute__((weak));
extern int workflow_active(void) __attribute__((weak));
static void seqmute_tick(void);
extern unsigned music_ui_sequence_presence(unsigned bank) __attribute__((weak));
/* Physical STOP press, replayed as a second press so Stop+pad cuts the pad's
 * sounding voice (stock double-Stop all-sounds-off) before its tail plays. */
static pthread_mutex_t stop_template_mutex=PTHREAD_MUTEX_INITIALIZER;
static unsigned char stop_template[16];static int stop_template_ready;
static void forward_buttons(void*event);
static unsigned tail_mode(void){
 if(!music_tail_ms((unsigned)music_mod_setting(MUSIC_SETTING_TAIL)))return 0; /* Preview from end: Off */
 if(!note_native_sample_visible()||!music_ui_chords_available()||music_ui_sequence_visible()
    ||workflow_blocks_sample_controls()||step_native_active()||(step_native_transport_state()&4u)
    ||atomic_load(&naming_active)||atomic_load(&native_mute_mode)||atomic_load(&native_shift_requested))return 0;
#ifdef MPC_COMPRESSOR
 if(compressor_ui_active())return 0;
#endif
#ifdef MPC_CHORDS
 if(chords_active())return 0;
#endif
#ifdef MPC_RESAMPLE_TRIAL
 if(resample_ui_active()||resample_running())return 0;
#endif
 unsigned enabled=0,mode=0,origin=0;
 music_lighting_levels_state(&enabled,&mode,&origin);
 return enabled?(mode==8?2u:0u):1u;
}
static _Atomic unsigned seq_sample_pads;
static _Atomic uint64_t seq_sample_since;
static void forward_controller(void*event){
#ifdef MPC_CHORDS
 takeover_native_forward(event,ORIG(H_CONTROLLER,void(*)(void*)));
#else
 ORIG(H_CONTROLLER,void(*)(void*))(event);
#endif
}
enum { TAP_TEMPO_BUTTON = 0x35 };
static _Atomic unsigned tap_tempo_mod_palette, tap_tempo_hold, step_confirm_forwarded, step_confirm_waiting;
static _Atomic unsigned step_question_pairs;

enum { SAMPLE_MODE_BUTTON = 0x06, SEQ_MODE_BUTTON = 0x07,
       LEVELS_MODE_BUTTON = 0x28, CHOP_MODE_BUTTON = 0x4b };
static void close_levels_for_sample(void *event)
{
    if(atomic_load(&native_buttons_down[SAMPLE_MODE_BUTTON])||
       atomic_load(&native_buttons_down[SEQ_MODE_BUTTON])||
       atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31]))return;
    unsigned enabled,mode,origin;
    if(!music_lighting_levels_state(&enabled,&mode,&origin)||!enabled)return;
    unsigned toggle=mode==8?CHOP_MODE_BUTTON:LEVELS_MODE_BUTTON;
    if(atomic_load(&native_buttons_down[toggle])||FN(0x10f87a0,void*(*)(int))(0))return;
    _Alignas(8) unsigned char exit_event[16];
    memcpy(exit_event,event,sizeof(exit_event));
    exit_event[8]=(unsigned char)toggle;
    exit_event[9]=1;ORIG(H_BUTTONS,void(*)(void*))(exit_event);
    exit_event[9]=0;ORIG(H_BUTTONS,void(*)(void*))(exit_event);
}
static _Atomic unsigned native_count_project_changed;
static unsigned native_count_pending,native_count_replay,native_count_armed,native_count_started;static uint64_t native_count_started_at;
static unsigned char native_count_event[16];
static int native_count_button(void*event){
 if(!on_ui()||native_count_replay||!record_count_in_wait)return 0;
 unsigned code=FIELD(event,8,unsigned char),down=FIELD(event,9,unsigned char)!=0;
 if(down&&(code==0x51||((code==6||code==7)&&record_count_in_active&&(record_count_in_active()==RCI_NATIVE_PLAY||record_count_in_active()==RCI_NATIVE_RECORD)))){native_count_pending=native_count_armed=native_count_started=0;if(record_count_in_cancel)record_count_in_cancel();return 0;}
 if(native_count_pending&&code==native_count_event[8])return 1;
 if(record_count_in_active&&record_count_in_active())return 0; /* custom Arrange/Sample owns its count-in */
 if(code==0x50&&(atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31])))return 0;
 unsigned state=step_native_transport_state();
 if(code==0x50&&down&&!(state&1u))native_count_armed^=1u;
 int capture_wait=0;
#ifdef MPC_MULTI_INPUT_STAGE3
 capture_wait=sample_record_ui_active()&&!sample_record_ui_arranging()&&sample_record_ui_to_seq()&&rear_native_busy();
#endif
 unsigned tag=code==0x50&&(state&1u)&&!(state&4u)?RCI_NATIVE_RECORD:code==0x52&&!(state&1u)&&(native_count_armed||(state&4u)||capture_wait)?RCI_NATIVE_PLAY:0;
 if(!down||!tag||!record_count_in_get||!record_count_in_get())return 0;
 float bpm=record_count_in_tempo?record_count_in_tempo():120.f;
 int wait=record_count_in_wait(tag,bpm);if(wait<0){fprintf(stderr,"COUNT_IN invalid tempo/meter; choose an explicit meter\n");return 1;}if(!wait)return 0;
 memcpy(native_count_event,event,16);native_count_pending=tag;return 1;
}
static void native_count_tick(void){
 if(atomic_exchange(&native_count_project_changed,0)){native_count_pending=native_count_armed=native_count_started=0;if(record_count_in_cancel)record_count_in_cancel();}
 if(native_count_started){if(!record_count_in_active||record_count_in_active()!=native_count_started){native_count_started=0;return;}if((step_native_transport_state()&1u)!=0){record_count_in_finish(native_count_started);native_count_started=0;}
  else if(now_ms()-native_count_started_at>3000){native_count_started=0;record_count_in_cancel();fprintf(stderr,"COUNT_IN native transport did not start\n");}
  return;}
 if(!native_count_pending)return;
 if(!record_count_in_active||record_count_in_active()!=native_count_pending){native_count_pending=0;return;}
 if(!record_count_in_due(native_count_pending))return;
 unsigned tag=native_count_pending;native_count_pending=0;native_count_replay=1;
 native_count_event[9]=1;forward_buttons(native_count_event);native_count_event[9]=0;forward_buttons(native_count_event);
 native_count_replay=0;if(tag==RCI_NATIVE_PLAY&&!(step_native_transport_state()&1u)){native_count_started=tag;native_count_started_at=now_ms();}else record_count_in_finish(tag);
}
static void forward_buttons(void*event){
 if(native_count_button(event))return;
 unsigned code=FIELD(event,8,unsigned char),down=FIELD(event,9,unsigned char)!=0;
 if(code==SAMPLE_MODE_BUTTON&&down)close_levels_for_sample(event);
 if((code==0x51||code==0x52)&&down)workflow_button(event,0);
 if(code<112){
  if(!down&&atomic_exchange(&gesture_released[code],0))return;
  if(down&&(code==0x31||code==0x09)){pthread_mutex_lock(&gesture_mutex);memcpy(gesture_down_events[code==0x31?0:1],event,16);pthread_mutex_unlock(&gesture_mutex);}
  atomic_store(&native_buttons_down[code],(unsigned char)down);
  /* Stock Seq+Sample (both mode keys together): Seq screen with Sample pads.
   * A mode key pressed alone returns to the normal pad layout. */
  if((code==6||code==7)&&down){
   atomic_store(&seq_sample_pads,atomic_load(&native_buttons_down[13-code])?1u:0u);
   atomic_store(&seq_sample_since,now_ms());
  }
 }
 /* The native app handles buttons on its MIDI input thread. Queued buttons
  * reach it from the UI thread instead, which native code tolerates in the
  * same way. Play and Stop are serialised with the render: their voice-list transitions and release-all of
  * Chords voices raced the audio thread (r24f). Holding the render lock
  * across Record/Recall or other native commands risks a deadlock when that command waits
  * for the audio thread, e.g. Shift+REC Recall with the Resample input
  * (r27q device hang). release_all() keeps its own bounded lock. */
#ifdef MPC_CHORDS
 int guard=on_ui()&&(code==0x51||code==0x52);if(guard)voice_guard_lock();
#endif
 /* Latch the pre-press layout before native Tap Tempo can repaint it. */
 if(code==TAP_TEMPO_BUTTON&&down&&atomic_load(&tap_tempo_mod_palette))
     atomic_store(&tap_tempo_hold,1);
 ORIG(H_BUTTONS,void(*)(void*))(event);
 if(code==TAP_TEMPO_BUTTON&&!down&&atomic_exchange(&tap_tempo_hold,0))
     music_lighting_request_refresh();
#ifdef MPC_CHORDS
 if(guard)voice_guard_unlock();
#endif
}
#ifdef MPC_CHORDS
#include "chords_history.inc"
#endif
#ifdef MPC_RESAMPLE_TRIAL
static void resample_sequence_tick(void){
    if(resample_ui_take_sequence())atomic_store(&resample_sequence_pending,1);
    if(!atomic_load(&resample_sequence_pending)||resample_entry_mask!=3u)return;
    /* Replay the exact captured stock Shift+pad11 gesture only after owner
     * cleanup. No invented engine-mode id or record/transport command. */
    unsigned char shift_event[16];int injected=!atomic_load(&native_buttons_down[0x31]);
    if(injected){
        pthread_mutex_lock(&gesture_mutex);memcpy(shift_event,gesture_down_events[0],16);pthread_mutex_unlock(&gesture_mutex);
        if(shift_event[8]!=0x31){note("RESAMPLE_SEQ_MISSING_SHIFT_GESTURE");atomic_store(&resample_sequence_pending,0);resample_entry_mask=0;return;}
        shift_event[9]=1;forward_buttons(shift_event);
    }
    ORIG(H_PAD,void(*)(void*))(resample_entry_down);
    ORIG(H_PAD,void(*)(void*))(resample_entry_up);
    if(injected){shift_event[9]=0;forward_buttons(shift_event);}
    atomic_store(&resample_sequence_pending,0);resample_entry_mask=0;atomic_store(&seq_resample_dialog_since,now_ms()|1);note("RESAMPLE_NATIVE_SEQ_GESTURE_HANDOFF");
}
#endif
/* On B2, hand the entry chord back to native controls immediately. The
 * two native release callbacks retain Copy's modal host until our own Exit. */
void phone_release_copy_gesture(void){
 const unsigned codes[2]={0x31,0x09};
 for(unsigned i=0;i<2;++i)if(atomic_load(&native_buttons_down[codes[i]])){
  unsigned char event[16];pthread_mutex_lock(&gesture_mutex);memcpy(event,gesture_down_events[i],16);pthread_mutex_unlock(&gesture_mutex);
  event[9]=0;forward_buttons(event);atomic_store(&gesture_released[codes[i]],1);
  note_native_button_requested(codes[i],0);step_native_requested(codes[i],0);
 }
 note("BATCH_ENTRY_GESTURE_RELEASED");
}
static void workflow_buttons(void*event,uint64_t ticket){
 unsigned code=FIELD(event,8,unsigned char),down=FIELD(event,9,unsigned char)!=0;
 int handled=workflow_button(event,ticket);
 if(!handled){forward_buttons(event);return;}
 if(!down&&code<112&&atomic_load(&native_buttons_down[code])){
  note(code==0x09?"WORKFLOW_PAIRED_ERASE_RELEASE":"WORKFLOW_PAIRED_NATIVE_RELEASE");
  forward_buttons(event);
 }
}
static void music_buttons(void *event){
 /* A menu may close earlier in this FIFO batch. Its producer-side claim
  * is only a hint: if the UI owner declines, preserve the native click. */
 unsigned code=FIELD(event,8,unsigned char),down=FIELD(event,9,unsigned char)!=0;
 if(!music_ui_button(event)||(!down&&code<112&&atomic_load(&native_buttons_down[code])))
  forward_buttons(event);
}

static int on_ui(void) { return ui_known && pthread_equal(ui_thread, pthread_self()); }

#ifdef MPC_MIXER_LIVE
/* Only the UI owns the session pointer and the gesture state. The input
 * producer carries a binding number and retains ownership until release. */
enum { MIXER_READY = 1, MIXER_OPEN = 2 };
static struct mixer_session *mixer_ui_session;
#ifdef MPC_MULTI_INPUT_STAGE3
#include "sample_record_native.h"
int am_automation_reset_parameter(unsigned lane,const struct am_auto_plugin_target*target){
    return mixer_ui_session&&mixer_session_status(mixer_ui_session)==1&&
        mixer_control_automation_reset(mixer_session_control(mixer_ui_session),lane,target);
}
int sample_record_mix_snapshot(struct mixer_project*p,int*pending){return mixer_ui_session&&mixer_session_status(mixer_ui_session)==1&&mixer_control_source_snapshot(mixer_session_control(mixer_ui_session),p,pending);}
int sample_record_instrument_snapshot(unsigned slot,uint64_t*ref){return mixer_ui_session&&mixer_session_status(mixer_ui_session)==1&&mixer_control_instrument_snapshot(mixer_session_control(mixer_ui_session),slot,ref);}
int sample_record_synth_slots(struct mixer_synth_shortcut slots[MIXER_SYNTH_SHORTCUTS],
                              uint8_t channels[MIXER_SYNTH_SHORTCUTS])
{
    return mixer_ui_session&&mixer_session_status(mixer_ui_session)==1&&
        mixer_control_synth_midi_snapshot(mixer_session_control(mixer_ui_session),slots,channels);
}
int sample_record_instrument_bind(uint64_t id,uint64_t ref){return mixer_ui_session&&mixer_session_status(mixer_ui_session)==1&&mixer_control_instrument_bind(mixer_session_control(mixer_ui_session),id,ref);}
int sample_record_mix_set(unsigned source,unsigned field,float value){return mixer_ui_session&&mixer_session_status(mixer_ui_session)>=0&&mixer_control_source_set(mixer_session_control(mixer_ui_session),source,field,value);}
uint64_t sample_record_mix_generation(void){return mixer_archive_generation();}
#ifdef MPC_MULTI_INPUT_STAGE5
#include "arrange_audio_cache.h"
int arrange_audio_route_copy(unsigned source,unsigned target){struct mixer_control*c=mixer_ui_session?mixer_session_control(mixer_ui_session):NULL;if(!c)return 0;int output=mixer_control_output(c,source);return output>=0&&(mixer_control_output(c,target)==output||mixer_control_set_output(c,target,(unsigned)output));}
int arrange_audio_routes_ready(void){struct mixer_project p;int pending=0;return sample_record_mix_snapshot(&p,&pending)&&!pending;}
#endif
#endif
/* Set by the button hook on a double Stop; the UI owner forwards it to the session. */
static _Atomic unsigned mixer_flush_request;
static struct mixer_entry mixer_entry;
static uint64_t mixer_binding;
static void synth_keys_button_refresh(void);
static _Atomic uint64_t mixer_route, mixer_pending;
static _Atomic unsigned mixer_arrange_origin;
static _Atomic unsigned performance_route; /* main=1, retained=4, Arrange origin=8 */
static void performance_forget(void);
int phone_native_arrange_mixer(void){return atomic_load(&mixer_arrange_origin)!=0||(atomic_load(&performance_route)&8u)!=0;}
static void mixer_publish_arrange_context(unsigned state,int origin){atomic_store(&mixer_arrange_origin,(state&MIXER_OPEN)&&origin==2);}
static _Atomic int mixer_stock_pads; /* Input ROUTE page: pads stay the Sample screen's (stock input + lights) */
static _Atomic unsigned mixer_input_fault, mixer_project_invalidated;
static uint64_t mixer_pad_pairs[16], mixer_button_pairs[112];
static unsigned mixer_native_pads, mixer_mode_forwarded;
static unsigned char mixer_native_buttons[112];
static _Alignas(8) unsigned char mixer_entry_down[40];
/* Where the Mixer was opened from: 0 Sample, 1 Seq, 2 Song (Arrange). B1 goes back there. */
static int mixer_origin,mixer_origin_seen;static uint64_t mixer_origin_at;
static int mixer_song_playing(void);
static unsigned mixer_want_quick;
static unsigned mixer_want_fx;
static unsigned mixer_want_synth_fx;
static uint64_t mixer_want_synth_id;
extern uint64_t am_synth_track_slot_id(unsigned) __attribute__((weak));
extern unsigned workflow_synth_live_slot(void) __attribute__((weak));
#pragma weak workflow_synth_live_slot
#pragma weak note_native_pad_index
/* A detached Quick drawer owns only its controls. Do not publish MIXER_OPEN:
 * the current Sample/Seq/Arrange must retain pad, transport and LED ownership. */
static int mixer_quick_surface=-1; /* UI: 0 Sample, 1 Seq, 2 Arrange, 3 Steps/Events */
static _Atomic uint64_t mixer_quick_route; /* current controller ticket, zero when closed */
static _Atomic unsigned mixer_quick_entry_surface; /* producer snapshot: surface+1 */
static int mixer_current_surface(void)
{
    if(step_native_quick_available())return 3;
#ifdef MPC_SONG_UI
    if(song_ui_active())return 2;
#endif
    if(music_ui_sequence_visible())return 1;
    return note_native_sample_visible()?0:-1;
}
static void mixer_repaint_surface(void)
{
    if(mixer_quick_surface==3)step_native_quick_repaint();
    else if(mixer_quick_surface==1)music_ui_sequence_repaint();
#ifdef MPC_SONG_UI
    else if(mixer_quick_surface==2)song_ui_repaint();
#endif
    else note_native_repaint_sample();
}
static int mixer_quick_button_code(unsigned code)
{
    return code==0||code==0x0c||code==0x0d||code==0x0e||code==0x6f;
}
static int mixer_capture_cc(unsigned cc)
{
    return (cc>=0x10&&cc<=0x12)||cc==0x64||
        (cc==0x14&&!atomic_load(&mixer_quick_route));
}
static _Atomic uint64_t song_enter_until;
static _Atomic int song_enter_hooked;
static _Atomic uint64_t mixer_tempo_peek_until;
static _Atomic unsigned mixer_plugin_editing,mixer_chord_pads;
int phone_native_mixer_chord_pads(void){return atomic_load(&mixer_chord_pads)!=0;}
extern void song_ui_toast(const char*) __attribute__((weak));
extern int song_ui_name_light(unsigned,uint64_t*) __attribute__((weak));
/* Last real pad press/release, the template for the injected Shift+Pad 12 (Song). */
static _Alignas(8) unsigned char pad_template_down[40],pad_template_up[40];static _Atomic int pad_template_ok;

static int mixer_ui_blocked(void)
{
    int visible=note_native_sample_visible();void*modal=FN(0x10f87a0,void*(*)(int))(0);
    if(mixer_quick_surface>=0){
        visible=mixer_current_surface()==mixer_quick_surface;
        if(music_ui_pad_settings_visible()||music_ui_knob_fx_active())visible=0;
#if defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
        if(mixer_quick_surface==2&&!song_ui_quick_available())visible=0;
#endif
#ifdef MPC_RESAMPLE_TRIAL
        if(resample_ui_active())visible=0;
#endif
    }
    uint64_t until=atomic_load(&mixer_tempo_peek_until);
    if(until&&until!=UINT64_MAX&&visible&&!modal){atomic_store(&mixer_tempo_peek_until,0);until=0;}
    int tempo=atomic_load(&mixer_plugin_editing)&&until>now_ms();
    return atomic_load(&mixer_project_invalidated) || ((!visible||modal)&&!tempo) || atomic_load(&naming_active) ||
        workflow_blocks_sample_controls() ||
        (step_native_active() && mixer_quick_surface!=3) || resample_running()
#ifdef MPC_COMPRESSOR
        || compressor_ui_active()
#endif
#if defined(MPC_CHORDS) || defined(MPC_MIXER_ARRANGE_STOP_TEST)
        /* Synth Chords is a child of this Mixer, not an external modal.
         * Closing its owner here also invalidates the next Chords poll. */
        || (chords_active() && !(chords_scope()==1 &&
            mixer_control_synth_state(mixer_session_control(mixer_ui_session),NULL,NULL)))
#endif
#ifdef MPC_POWER_BUTTON
        || power_control_busy()
#endif
        ;
}

static void mixer_close_ui(void)
{
    atomic_store(&mixer_tempo_peek_until,0);atomic_store(&mixer_plugin_editing,0);atomic_store(&mixer_chord_pads,0);
    mixer_publish_arrange_context(0,0);
    mixer_leds_disable();
    struct mixer_control *control = mixer_session_control(mixer_ui_session);
    if (mixer_control_active(control)) {
        mixer_control_close(control);
        mixer_repaint_surface();
    }
    atomic_store(&mixer_quick_route,0);mixer_quick_surface=-1;
    mixer_entry_cancel(&mixer_entry);
}

/* Lab diagnostic: why Mixer is (not) ready, one line per change. */
static unsigned mixer_block_reasons(void)
{
    unsigned r = 0;
    if (atomic_load(&mixer_project_invalidated)) r |= 1;
    if (mixer_current_surface()<0) r |= 2;
    if (FN(0x10f87a0,void*(*)(int))(0)) r |= 4;
    if (atomic_load(&naming_active)) r |= 8;
    if (workflow_blocks_sample_controls()) r |= 16;
    if (step_native_active()) r |= 32;
    if (resample_running()) r |= 64;
#ifdef MPC_COMPRESSOR
    if (compressor_ui_active()) r |= 128;
#endif
#ifdef MPC_CHORDS
    if (chords_active()) r |= 256;
#endif
#ifdef MPC_POWER_BUTTON
    if (power_control_busy()) r |= 512;
#endif
    return r;
}
static _Atomic unsigned mixer_last_reasons=~0u;
static _Atomic unsigned mixer_select_enabled;
static _Atomic uint64_t mixer_select_lights[16];
/* AC50 bank indicators use their own binary LED sender (CC 0x39–0x40).
 * Keep the latest stock state so leaving a track view restores the bank. */
enum { BANK_LED_FIRST=0x39, BANK_LED_COUNT=8 };
static void (*native_bank_light)(void*,unsigned,unsigned);
static pthread_mutex_t bank_light_lock=PTHREAD_MUTEX_INITIALIZER;
static void *bank_light_sender;
static unsigned bank_light_seen,bank_light_values[BANK_LED_COUNT];
static int bank_light_tracks=-1;

static void mixer_bank_light(void *sender,unsigned value,unsigned code)
{
    if(code<BANK_LED_FIRST||code>=BANK_LED_FIRST+BANK_LED_COUNT){
        native_bank_light(sender,value,code);
        return;
    }
    unsigned index=code-BANK_LED_FIRST;
    pthread_mutex_lock(&bank_light_lock);
    int new_sender=bank_light_sender!=sender;
    if(new_sender){bank_light_sender=sender;bank_light_seen=0;}
    bank_light_values[index]=value;
    bank_light_seen|=1u<<index;
    native_bank_light(sender,bank_light_tracks<0?value:(bank_light_tracks>>index)&1u,code);
    if(new_sender&&bank_light_tracks>=0)
        for(unsigned i=0;i<BANK_LED_COUNT;++i)if(i!=index)
            native_bank_light(sender,((unsigned)bank_light_tracks>>i)&1u,BANK_LED_FIRST+i);
    pthread_mutex_unlock(&bank_light_lock);
}
static const uint32_t synth_palette[6]={0xb060ffu,0x4090ffu,0x40d070u,0xffc247u,0xff5050u,0xffffffu};
extern uint64_t am_synth_pad_info(unsigned,unsigned*) __attribute__((weak));
static void mixer_bank_lights_tracks(int tracks)
{
#ifdef MPC_PATTERN_TOOLS_TRIAL
    int pattern_bank=step_pattern_bank();
    if(tracks<0&&pattern_bank>=0&&pattern_bank<8)tracks=1<<pattern_bank;
#endif
    if(!native_bank_light)return;
    pthread_mutex_lock(&bank_light_lock);
    if(bank_light_tracks!=tracks){
        bank_light_tracks=tracks;
        if(bank_light_sender)for(unsigned i=0;i<BANK_LED_COUNT;++i){
            unsigned value=tracks<0?((bank_light_seen&(1u<<i))?bank_light_values[i]:0):
                ((unsigned)tracks>>i)&1u;
            native_bank_light(bank_light_sender,value,BANK_LED_FIRST+i);
        }
    }
    pthread_mutex_unlock(&bank_light_lock);
}
static int mixer_bank_lights_install(void)
{
    const uintptr_t offset=0x23b0d00;
    const uint32_t expected[]={0xd503233f,0xd10103ff,0x90026da3,0xf941cc63};
    void *entry=(void*)(base+offset);
    if(sysconf(_SC_PAGESIZE)!=4096||memcmp(entry,expected,sizeof(expected)))return 0;
    void *trampoline=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(trampoline==MAP_FAILED)return 0;
    /* Relocate ADRP x3 to an absolute literal, preserving the stack guard load. */
    const uint32_t code[]={0xd503245f,0xd503233f,0xd10103ff,0x580000a3,
                           0xf941cc63,0x580000b0,0xd61f0200,0xd503201f};
    memcpy(trampoline,code,sizeof(code));
    FIELD(trampoline,32,uintptr_t)=base+0x7164000;
    FIELD(trampoline,40,uintptr_t)=base+offset+sizeof(expected);
    __builtin___clear_cache(trampoline,(char*)trampoline+48);
    if(mprotect(trampoline,4096,PROT_READ|PROT_EXEC)){munmap(trampoline,4096);return 0;}
    void *page=(void*)((uintptr_t)entry&~(uintptr_t)4095);
    if(mprotect(page,4096,PROT_READ|PROT_WRITE)){munmap(trampoline,4096);return 0;}
    native_bank_light=trampoline;
    const uint32_t jump[]={0x58000050,0xd61f0200};
    memcpy(entry,jump,sizeof(jump));
    FIELD(entry,8,uintptr_t)=(uintptr_t)mixer_bank_light;
    __builtin___clear_cache(entry,(char*)entry+sizeof(expected));
    if(mprotect(page,4096,PROT_READ|PROT_EXEC))_exit(121);
    note("MIXER BANK_LED_INSTALLED");
    return 1;
}

static void mixer_publish_route(void)
{
    atomic_store(&mixer_quick_entry_surface,(unsigned)(mixer_current_surface()+1));
    if (atomic_exchange(&mixer_flush_request, 0) && mixer_ui_session) mixer_session_flush_fx(mixer_ui_session);
    struct mixer_control *control = mixer_session_control(mixer_ui_session);
    if(mixer_quick_surface>=0&&!mixer_control_active(control)){
        mixer_repaint_surface();mixer_quick_surface=-1;atomic_store(&mixer_quick_route,0);
    }
    {
        static unsigned last = ~0u, lines;
        unsigned now = (mixer_session_status(mixer_ui_session) == 1 ? 0u : 0x10000u) | mixer_block_reasons();
        atomic_store(&mixer_last_reasons, now);
        if (now != last && lines < 120) {
            ++lines; last = now;
            char m[80]; snprintf(m,sizeof(m),"MIXER_ROUTE session=%d blocked=0x%x",
                mixer_session_status(mixer_ui_session),now & 0xffffu);
            note(m);
        }
    }
    atomic_store(&mixer_plugin_editing,mixer_control_plugin_editor(control));
    unsigned state = mixer_session_status(mixer_ui_session) == 1 && !mixer_ui_blocked()
        ? MIXER_READY : 0;
    if (state && mixer_control_active(control)) state |= MIXER_OPEN;
    atomic_store(&mixer_quick_route,(state&MIXER_OPEN)&&mixer_quick_surface>=0?mixer_control_ticket(control):0);
    if(mixer_quick_surface>=0)state&=~MIXER_OPEN;
    if((state&MIXER_OPEN)&&!(atomic_load(&mixer_route)&MIXER_OPEN))mixer_origin=mixer_origin_seen;
    atomic_store(&mixer_route, state ? (mixer_binding << 2) | state : 0);
    mixer_publish_arrange_context(state,mixer_origin);
    struct mixer_view_state view = {0};
    mixer_control_view(control,now_ms(),&view);
    /* End the synth gesture before the mixer can consume B1-B3.
     * The input FIFO still owns the matching physical release. */
    static unsigned was_synth;
    unsigned synth = view.synth_page || view.synth_audition;
#ifdef MPC_MULTI_INPUT_STAGE2
    synth |= view.synth_shortcuts;
#endif
    if (was_synth && !synth && music_ui_repeat_host_owned()) {
        music_ui_repeat_host_cancel();
        note_native_button_requested(0x0b,0);
    }
    was_synth = synth;
    atomic_store(&mixer_chord_pads,(state&MIXER_OPEN)&&view.synth_audition);
    atomic_store(&mixer_stock_pads,(state&MIXER_OPEN)&&mixer_surface_stock_pads(&view));
    int tracks=(state&MIXER_OPEN)&&!atomic_load(&mixer_stock_pads)&&!mixer_view_sound_pads(&view)
        ? mixer_surface_track_mask(&view) : -1;
    mixer_bank_lights_tracks(tracks);
    /* Device report: the Sample pad colours stayed lit in the Mixer. Outside
     * Assign/Inspect the pads select Tracks: pads 1-8 = Track A-H in their
     * colours (selected bright), pads 9-12 = FX slots, pad 16 = Master. */
    if ((state & MIXER_OPEN) && view.name_edit) {
        for(unsigned i=0;i<16;++i)atomic_store(&mixer_select_lights[i],mixer_control_name_light(control,i));
        atomic_store(&mixer_select_enabled,1);
    } else if ((state & MIXER_OPEN) && view.plugin_buttons) {
        for(unsigned pad=0;pad<16;++pad){struct am_external_button b={0};uint64_t light=0;
            if(view.plugin_buttons==2){
                unsigned held=(view.plugin_button_held>>pad)&1u,on=(view.builtin_active>>pad)&1u;
                if(view.builtin_label[pad])light=pad_light(held?0xffc247u:0x40d070u,held?.95f:on?.7f:.19f);
            }else if(am_external_ui_button_info&&am_external_ui_button_info(view.plugin_button_ref,view.plugin_button_page*16+pad,&b)){
                int held=(view.plugin_button_held>>pad)&1u,on=b.kind==AM_EXTERNAL_TOGGLE&&(unsigned)lroundf(b.value*(b.steps-1))!=0;
                light=pad_light(held?0xffc247u:b.enabled?0x40d070u:0x555555u,held?.95f:on?.7f:b.enabled?.25f:.12f);
            }
            atomic_store(&mixer_select_lights[pad],light);
        }
        atomic_store(&mixer_select_enabled,1);
    } else if ((state & MIXER_OPEN) && mixer_view_sound_pads(&view)) {
        /* The sound chooser identifies loaded pads by their Sample hues.
         * Assigned pads alternate between the white cursor and their hue. */
        unsigned phase=(unsigned)(now_ms()%1200);
        int cursor_on=phase<400;
        for(unsigned i=0;i<16;++i){
            int cursor=mixer_control_cursor(control,i);
            uint32_t hue=music_pad_rgb((unsigned)(view.bank*16+i));
            uint64_t light=0;
            uint32_t status=mixer_sample_status_rgb(mixer_sample_project_gate(view.project,view.bank*16+i));
            int output=mixer_control_output(control,view.bank*16+i);
            if(view.page==MIXER_ASSIGN&&cursor==1&&output>0)
                light=cursor_on?pad_light(MIXER_MUTE_RGB,.90f):pad_light(hue,.28f);
            else if(cursor==2){
                if(cursor_on)light=pad_light(PAD_SELECT,.95f);
                else light=pad_light(status&&phase<800?status:hue,.70f);
            }
            else if(cursor==1)light=pad_light(hue,.18f);
            atomic_store(&mixer_select_lights[i],light);
        }
        atomic_store(&mixer_select_enabled, 1);
        /* Fall through: the routing palette below still claims the pads (and
         * native fallbacks) underneath; mixer_light shows this cursor first. */
    }
    else if ((state & MIXER_OPEN) && view.project && !mixer_view_sound_pads(&view)) {
        for (unsigned physical=0;physical<16;++physical) {
            unsigned i=physical;
#ifdef MPC_MULTI_INPUT_STAGE2
            i=mixer_surface_light_pad(&view,physical);
#endif
            uint64_t light = 0;
#ifdef MPC_MULTI_INPUT_STAGE1
            if(i>=12&&i<=14&&!view.synth_page&&!view.synth_audition){
                unsigned page=i==12?1:i==13?2:3;
                unsigned id=page==1?0:view.project->source_split?(page==2?2:3):1;
                const struct mixer_channel*source=&view.project->source[id];
                uint32_t colour=i==12?synth_palette[0]:source->colour&0xffffffu;
                uint32_t status=source->mix.solo?MIXER_SOLO_RGB:source->mix.mute?MIXER_MUTE_RGB:0;
                atomic_store(&mixer_select_lights[physical],pad_light(status&&view.now_ms%1000<500?status:colour,view.source_page==page?.90f:.25f));continue;
            }
#endif
            if (view.synth_page && view.synth_pick) { atomic_store(&mixer_select_lights[physical], mixer_view_synth_pad_page(i)>=0 ? pad_light(synth_palette[0], (int)mixer_view_synth_module(view.synth_cursor)==mixer_view_synth_pad_page(i) ? .95f : .35f) : (uint64_t)0); continue; } /* Loop: page pads */
            if (view.synth_audition || (view.synth_page && view.synth_keys)) {
                atomic_store(&mixer_select_lights[physical], am_synth_pad_info?am_synth_pad_info((unsigned)i,0):(uint64_t)0); continue;
            } /* keyboard lights follow the 16 Levels layout and colour roles */
            if (i < 8) {
                int on = tracks>0 && (tracks & (1u<<i));
                const struct mixer_channel *track=view.project->track+i;
                uint32_t status=track->mix.mute?MIXER_MUTE_RGB:track->mix.solo?MIXER_SOLO_RGB:0;
                light=pad_light(status&&view.now_ms%1000<500?status:track->colour,
                                status||on?1.f:.22f);
            } else if(i<8+MIXER_FX_SLOTS) {
                const struct mixer_channel *track=mixer_surface_fx_channel(&view);
                unsigned slot=i-8;
                if(track&&slot<track->fx.count&&track->fx.stage[slot].kind!=FX_STAGE_EMPTY){
                    uint32_t hue=mixer_fx_slot_rgb(slot);
                    int flash=view.now_ms%1000<500;
                    if(track->fx_bypass)light=pad_light(MIXER_MUTE_RGB,.25f); /* Chain Bypass: every effect pad steady dim red */
                    else if(track->fx.stage[slot].bypass)light=flash?pad_light(MIXER_MUTE_RGB,.60f):pad_light(hue,.12f); /* effect Bypass: red flash */
                    else light=pad_light(hue,.90f);
                }else light=pad_light(0x808080u,.22f);
            } else if (i == 12) light = pad_light(synth_palette[0], view.synth_page ? .90f : .40f); /* Synth */
            else if (i == 14) light = pad_light(view.project->input.colour & 0xffffffu, view.master==2 ? .90f : .22f);
            else if (i == 15) light = pad_light(view.project->master.colour & 0xffffffu, view.master==1 ? .90f : .22f);
            atomic_store(&mixer_select_lights[physical], light);
        }
        atomic_store(&mixer_select_enabled, 1);
    } else atomic_store(&mixer_select_enabled, 0);
    if ((state & MIXER_OPEN) && mixer_view_sound_pads(&view)) {
        /* Use the existing shared bank model so native playback indications
         * refer to the same sixteen sounds as the Mixer palette. */
        int bank = step_native_browser_bank(-1);
        if (bank >= 0 && bank < 8 && bank != (int)view.bank) {
            step_native_browser_bank((int)view.bank);
            bank = step_native_browser_bank(-1);
        }
        struct mixer_native_binding binding;
        int observed = mixer_live_native_binding(&binding);
        if (bank == (int)view.bank && observed < 0) return; /* Keep last palette through a busy snapshot. */
        if (bank == (int)view.bank && observed == 1 && binding.epoch == view.epoch) {
            uint32_t rgb[16];
            for (unsigned i=0;i<16;++i) mixer_control_led(control,i,&rgb[i]);
            mixer_leds_publish(binding.program,view.bank,rgb);
            return;
        }
    }
    mixer_leds_disable();
}

enum mixer_sample_gate mixer_phone_sample_gate(unsigned pad)
{
    if(atomic_load(&mixer_project_invalidated)||mixer_session_status(mixer_ui_session)!=1)
        return MIXER_SAMPLE_AUDIBLE;
    struct mixer_view_state view={0};
    mixer_control_view(mixer_session_control(mixer_ui_session),0,&view);
    return mixer_sample_project_gate(view.project,pad);
}

/* UI owner: per-Pad Output from the Sample Mix page (Shift+K1). */
int mixer_phone_pad_output(unsigned sound)
{
    struct mixer_control *control = mixer_session_control(mixer_ui_session);
    return control && mixer_session_status(mixer_ui_session) == 1 ? mixer_control_output(control,sound) : -1;
}
int mixer_phone_set_pad_output(unsigned sound,unsigned output)
{
    struct mixer_control *control = mixer_session_control(mixer_ui_session);
    return on_ui() && control && mixer_session_status(mixer_ui_session) == 1 &&
        mixer_control_set_output(control,sound,output);
}
int mixer_phone_bind_ui(struct mixer_session *session)
{
    if (!on_ui()) return 0;
    if (mixer_ui_session == session) return 1;
    mixer_leds_disable();
    atomic_store(&mixer_route, 0);
    atomic_store(&mixer_pending, 0);
    mixer_close_ui();
    /* Drop only old Mixer ownership. Native replay ups still use their ledger. */
    struct mixer_control *old = mixer_session_control(mixer_ui_session);
    if (old) {
        for (unsigned pad = 0; pad < 16; ++pad)
            mixer_control_pad(old, pad, 0, mixer_control_ticket(old));
        for (unsigned code = 0; code < 112; ++code)
            mixer_input_button(old, code, 0, mixer_control_ticket(old));
    }
    mixer_ui_session = session;
    atomic_store(&mixer_project_invalidated,0);
    ++mixer_binding;
    mixer_entry_init(&mixer_entry, MIXER_ENTRY_HOLD_MS);
    if (session) {
        mixer_control_set_fx_editing(mixer_session_control(session),1);
        start_timer();
    }
    return 1;
}

static void mixer_project_changing(void)
{
    performance_forget();
    mixer_leds_reset();
    atomic_store(&mixer_project_invalidated,1);
    atomic_store(&mixer_route,0);
    atomic_store(&mixer_quick_route,0);
#ifdef MPC_MIXER_AUTOBIND
    mixer_live_native_invalidate();
#endif
}
static void mixer_fail_input(void)
{
    performance_forget();
    atomic_store(&mixer_route, 0);
    atomic_store(&mixer_quick_route,0);
    atomic_store(&mixer_input_fault, 1);
}

static uint64_t mixer_capture_context(uint64_t*quick_ticket)
{
    if(quick_ticket)*quick_ticket=0;
    uint64_t route = atomic_load(&mixer_route);
    if(atomic_load(&mixer_plugin_editing)&&atomic_load(&mixer_tempo_peek_until)>now_ms())return 0; /* Native tempo popup owns its controls. */
    if (atomic_load(&mixer_input_fault)) return 0;
    uint64_t quick=atomic_load(&mixer_quick_route);
    if(quick_ticket)*quick_ticket=quick;
    if(quick)return route>>2;
    return (route & MIXER_OPEN) || (route && atomic_load(&mixer_pending) == route >> 2)
        ? route >> 2 : 0;
}
static uint64_t mixer_capture_route(void){return mixer_capture_context(NULL);}

static int mixer_queue_pair(struct phone_event *e, uint64_t *held)
{
    if (e->down && *held) return 1;
    if (!e->down && !*held) return 0;
    if (!e->down) {
        e->generation = *held;
        *held = 0;
        if (e->generation == UINT64_MAX) return 1;
    }
    if (phone_events_push_pair(e, e->down)) {
        if (e->down) *held = e->generation;
    } else {
        if (e->down) *held = UINT64_MAX;
        mixer_fail_input();
    }
    return 1;
}

static int mixer_queue_pad(void *raw, unsigned pad, int down, int up)
{
    uint64_t route = atomic_load(&mixer_route);
    uint64_t quick_ticket=0,binding=mixer_capture_context(&quick_ticket);
    uint64_t *held = &mixer_pad_pairs[pad];
    if(!*held&&quick_ticket)return 0;
    int navigation=down&&(route&MIXER_OPEN)&&atomic_load(&native_shift_requested)&&pad==11;
    if (!*held && atomic_load(&mixer_stock_pads)&&!navigation) return 0;
    if (!*held && (!down || atomic_load(&mixer_input_fault))) return 0;
    /* Shift+Pad9 is the stock Fader Settings again (device request 07.11);
     * the Mixer opens with PAD FX + KNOB FX. */
    int entry = 0;
    if (down && pad == 8) {
        static unsigned lines;
        if (lines++ < 40) {
            /* Why Shift+Pad9 did not open the Mixer: 0x10000 = session not
             * ready (no live audio match yet), low bits = mixer_block_reasons. */
            struct mixer_native_binding b = {0};
            int bound = mixer_live_native_binding(&b);
            fprintf(stderr,"MIXER_ENTRY_PAD9 route=%llx shift=%u entry=%d held=%d reasons=0x%x binding=%d program=%lx\n",
                (unsigned long long)route,atomic_load(&native_shift_requested),entry,*held!=0,
                atomic_load(&mixer_last_reasons),bound,
                (unsigned long)(uintptr_t)b.program);
        }
    }
    if (!*held && !entry && !binding) return 0;
    if (!down && !up) return 1; /* pressure follows the captured pad */
    int size = FIELD(raw,0x20,int);
    if (down && (size <= 0 || size > 8)) {
        if (!*held) *held = UINT64_MAX;
        mixer_fail_input();
        return 1;
    }
    struct phone_event e = {0};
    e.kind = entry ? PHONE_MIXER_ENTRY : PHONE_MIXER_PAD;
    e.pad = pad;
    e.down = down != 0;
    e.when_ms = now_ms();
    e.generation = entry ? route >> 2 : binding;
    e.workflow_ticket = !!atomic_load(&native_shift_requested);
    memcpy(e.native,raw,16);
    if (size > 0 && size <= 8) {
        memcpy(e.midi,(char*)raw+16,24);
        e.up = up != 0;
    }
    if (entry) atomic_store(&mixer_pending, e.generation);
    return mixer_queue_pair(&e, held);
}

static void mixer_forward_pad(void *raw)
{
#ifdef MPC_CHORDS
    voice_guard_lock();
#endif
    ORIG(H_PAD,void(*)(void*))(raw);
#ifdef MPC_CHORDS
    voice_guard_unlock();
#endif
}

static int mixer_replay_entry(void)
{
    _Alignas(8) unsigned char shift[16];
    int inject = !atomic_load(&native_buttons_down[0x31]);
    if (inject) {
        pthread_mutex_lock(&gesture_mutex);
        memcpy(shift,gesture_down_events[0],sizeof(shift));
        pthread_mutex_unlock(&gesture_mutex);
        if (shift[8] != 0x31) return 0;
        forward_buttons(shift);
    }
    mixer_forward_pad(mixer_entry_down);
    if (inject) {
        shift[9] = 0;
        forward_buttons(shift);
    }
    return 1;
}

static void mixer_fx_combo_tick(void);
static void performance_tick(void);
static unsigned char mixer_entry_template[16];
static uint64_t mixer_open_after; /* UI owner: entry waiting for Sample */
static _Atomic int route_intercept_off; /* set while the mod itself presses Shift+Sample (MIDI In) */
static int mixer_want_input;                   /* UI owner: open on the Input track, ROUTE tab */
static int mixer_focus_sound=-1;               /* UI owner: open on this sound's Track FX */
static void mixer_open_from_entry(struct mixer_control *control);
#if defined(MPC_MIDI_TOOLS) && defined(MPC_MULTI_INPUT_STAGE2) && defined(MPC_PAD_MIDI_RECORDING_TRIAL)
#include "synth_midi_input.h"
extern uint64_t pt_epoch(void) __attribute__((weak));
static void mixer_synth_midi_tick(struct mixer_control*c,int ready)
{
    struct mixer_synth_shortcut slots[MIXER_SYNTH_SHORTCUTS];
    uint8_t channels[MIXER_SYNTH_SHORTCUTS];
    if(ready&&!atomic_load(&mixer_project_invalidated)&&mixer_control_synth_midi_snapshot(c,slots,channels))
        am_synth_midi_configure(am_synth_archive_generation(),pt_epoch?pt_epoch():0,slots,channels);
    else am_synth_midi_configure(0,0,NULL,NULL);
}
#endif
static void mixer_tick_ui(void)
{
    performance_tick();
    static uint64_t shown_presence[2];
    static unsigned shown_pan_automated,shown_plugin_automation;
    static float shown_pan_value;
    mixer_fx_combo_tick();
    if (atomic_exchange(&mixer_input_fault, 0)) {
        mixer_close_ui();
        atomic_store(&mixer_pending, 0);
    }
    if (!mixer_ui_session) {
#if defined(MPC_MIDI_TOOLS) && defined(MPC_MULTI_INPUT_STAGE2) && defined(MPC_PAD_MIDI_RECORDING_TRIAL)
        mixer_synth_midi_tick(NULL,0);
#endif
        return;
    }
    struct mixer_control *control = mixer_session_control(mixer_ui_session);
    struct mixer_view_state before, after;
    int was_open = mixer_control_active(control);
    uint64_t now = now_ms();
    mixer_control_view(control,now,&before);
    mixer_session_ui_tick(mixer_ui_session);
    { /* Remember the screen the Mixer is opened from; Sample shown in between (Knob FX route) does not count for 1.5 s. */
        uint64_t t = now_ms();
        if (!was_open) {
#ifdef MPC_SONG_UI
            if (song_ui_active()) {mixer_origin_seen = 2; mixer_origin_at = t;} else
#endif
            if (music_ui_sequence_visible()) {mixer_origin_seen = 1; mixer_origin_at = t;}
            else if (t - mixer_origin_at > 1500) mixer_origin_seen = 0;
        }
        static int open_before;int open_now = mixer_control_active(control);
        if (open_now && !open_before) {mixer_origin = mixer_origin_seen;fprintf(stderr,"MIXER_ORIGIN %d\n",mixer_origin);}
        open_before = open_now;
    }
    int ready = mixer_session_status(mixer_ui_session) == 1;
#if defined(MPC_MIDI_TOOLS) && defined(MPC_MULTI_INPUT_STAGE2) && defined(MPC_PAD_MIDI_RECORDING_TRIAL)
    mixer_synth_midi_tick(control,ready);
#endif
    int blocked = mixer_ui_blocked();
    if (!ready || blocked) mixer_close_ui();
    if (!phone_events_pending() &&
        mixer_entry_tick(&mixer_entry, now_ms(), mixer_binding, ready, blocked) == MIXER_ENTRY_LONG_DOWN &&
        mixer_replay_entry()) mixer_native_pads |= 1u << 8;
    if (mixer_open_after) {
        if (now_ms() - mixer_open_after > (mixer_want_input ? 4000u : 1500u)) {mixer_open_after = 0;mixer_want_input = 0;mixer_want_quick=0;}
        else if (ready && !blocked && !mixer_control_active(control)) { mixer_open_from_entry(control); was_open = 0; }
    }
    mixer_publish_route();
    if (!was_open) return;
    mixer_control_view(control,now,&after);
    int presence_changed = shown_presence[0] != after.present[0] || shown_presence[1] != after.present[1];
    shown_presence[0] = after.present[0];
    shown_presence[1] = after.present[1];
    /* Track cells and level readouts already repaint with the meters. The
     * selected Pan knob is below that region and needs its own refresh. */
    unsigned pan_automated=0;
    float pan_value=0;
    if(!after.master&&!after.source_page&&!after.synth_page&&after.primary<MIXER_TRACKS&&
       (after.page==MIXER_OVERVIEW||after.page==MIXER_ASSIGN)&&
       (after.automation[after.primary].mask&(1u<<AM_AUTO_PAN))){
        pan_automated=1;pan_value=after.automation[after.primary].value[AM_AUTO_PAN];
    }
    int pan_changed=pan_automated!=shown_pan_automated||(pan_automated&&pan_value!=shown_pan_value);
    shown_pan_automated=pan_automated;shown_pan_value=pan_value;
    unsigned plugin_automation=after.automation_epoch&&(after.synth_page||after.fx_parameters);
    int plugin_automation_ended=shown_plugin_automation&&!plugin_automation;
    shown_plugin_automation=plugin_automation;
    if(mixer_quick_surface>=0){
        mixer_repaint_surface();
        if(!mixer_control_active(control)){atomic_store(&mixer_quick_route,0);mixer_quick_surface=-1;}
    }
    else if (!mixer_control_active(control) || before.revision != after.revision || before.pending != after.pending || presence_changed || pan_changed || plugin_automation_ended)
        note_native_repaint_sample();
    else if (after.quick.open||after.fx_parameters||plugin_automation||
#ifdef MPC_MULTI_INPUT_STAGE2
             after.synth_shortcuts||after.synth_fx_channel||
#endif
             (after.synth_page && after.synth_external && mixer_control_plugin_editor(control) &&
              am_external_ui_author_mode && am_external_ui_author_mode(after.synth_external)))
        note_native_repaint_sample_region(0,0,320,240); /* Author screens may animate below the meters. */
    else
        note_native_repaint_sample_region(0,0,320,198); /* header Master meter + Track cells */
}

static void mixer_pad_ui(const struct phone_event *e, struct mixer_control *control, int suppress)
{
    _Alignas(8) unsigned char raw[40];
    memcpy(raw,e->native,16);
    memcpy(raw+16,e->midi,24);
    unsigned bit = 1u << e->pad;
    int current = control && e->generation == mixer_binding;
    if (!e->down && (mixer_native_pads & bit)) {
        mixer_native_pads &= ~bit;
        if (e->up) mixer_forward_pad(raw);
    }
    if (!current) return;
    if(e->kind==PHONE_MIXER_PAD&&e->down&&(e->workflow_ticket&1u)&&e->pad==11&&!suppress&&mixer_control_active(control)){
        struct mixer_view_state view={0};mixer_control_view(control,now_ms(),&view);
        if(!view.name_edit&&!view.plugin_buttons){
            mixer_close_ui();mixer_origin=0;
            if(e->pad==11)atomic_store(&song_enter_until,now_ms()+1500);
            unsigned shift=atomic_load(&native_buttons_down[0x31]);
            unsigned char key[16]={0};key[8]=0x31;key[9]=1;if(!shift)forward_buttons(key);
            mixer_forward_pad(raw);mixer_native_pads|=bit;
            if(!shift){key[9]=0;forward_buttons(key);}
            return;
        }
    }
    if (e->kind == PHONE_MIXER_ENTRY || (e->pad == 8 && !e->down && mixer_entry.held)) {
        int ready = mixer_session_status(mixer_ui_session) == 1 && !atomic_load(&mixer_input_fault);
        enum mixer_entry_action action = mixer_entry_pad(&mixer_entry,e->pad,e->down,
            e->when_ms,e->generation,1,ready,mixer_ui_blocked());
        if (e->down && action == MIXER_ENTRY_CONSUME) memcpy(mixer_entry_down,raw,sizeof(raw));
        if (action == MIXER_ENTRY_OPEN && mixer_song_playing()) {if (song_ui_toast) song_ui_toast("Stop playback to open the Mixer");}
        else if (action == MIXER_ENTRY_OPEN && mixer_control_open(control,ready,0)) {
            int bank = step_native_browser_bank(-1);
            if (bank >= 0 && bank < 8)
                mixer_control_presence(control,0,0,(unsigned)bank);
            mixer_input_button(control,0x31,atomic_load(&native_buttons_down[0x31]),mixer_control_ticket(control));
        }
        if (action == MIXER_ENTRY_LONG_PAIR && e->up && mixer_replay_entry()) mixer_forward_pad(raw);
        if (!suppress && action == MIXER_ENTRY_PASS && e->down) {
            mixer_forward_pad(raw);
            mixer_native_pads |= bit;
        }
    } else if (!mixer_control_pad_velocity(control,e->pad,e->down,e->midi[2]&127u,mixer_control_ticket(control)) && e->down && !suppress) {
        mixer_forward_pad(raw);
        mixer_native_pads |= bit;
    }
    if (e->pad == 8 && !e->down) {
        mixer_publish_route();
        atomic_store(&mixer_pending,0);
    }
}

/* Ordinary Song still needs the native stopped-entry guard. A retained
 * Arrange returns directly through the verified screen manager route. */
static int mixer_song_playing(void)
{
#ifdef MPC_SONG_UI
    /* 5i lab check: with the gate lifted, B1 from the Mixer called native_show_screen(0x20ac)
     * but the stock kept Sample on screen while the transport ran, so the gate stays. */
    return !atomic_load(&song_enter_hooked) && song_ui_active() && (step_native_transport_state()&1u);
#else
    return 0;
#endif
}
/* Stock screen navigation, as the Shift-pad menu does it: app(+0x71e3dc8)+240 is the
 * navigation controller (vptr 0x6d8bee8, ctor 14add30), its +48 the screen manager;
 * 1c0e5c0(manager,id) shows a screen. SongScreen id 0x20ac (registered 15b111c, shown by
 * the menu lambda 14aa5e0). Validated before use; UI thread only. */
static int native_show_screen(int id)
{
    void *app=FIELD((void*)(base+0x71e3dc8),0,void*); /* global App* (loaded with a null check by the stock code) */
    if(!app||FIELD(app,0,uintptr_t)!=base+0x6e07288){fprintf(stderr,"NATIVE_SCREEN app mismatch app=%p vptr=%#lx\n",app,app?(unsigned long)(FIELD(app,0,uintptr_t)-base):0ul);return 0;}
    void *ctl=FIELD(app,240,void*);
    if(!ctl||FIELD(ctl,0,uintptr_t)!=base+0x6d8bee8){fprintf(stderr,"NATIVE_SCREEN controller mismatch %p\n",ctl);return 0;}
    void *mgr=FIELD(ctl,48,void*);
    if(!mgr){fprintf(stderr,"NATIVE_SCREEN manager missing\n");return 0;}
    fprintf(stderr,"NATIVE_SCREEN show id=%#x current=%#x\n",id,FIELD(mgr,216,unsigned));
    FN(0x1c0e5c0,void(*)(void*,int))(mgr,id);
    return 1;
}
int phone_native_show_song(void){return native_show_screen(0x20ac);}
#include "performance_fx_navigation.inc"
#if defined(MPC_SONG_UI) || defined(MPC_MIXER_ARRANGE_STOP_TEST)
static int mixer_arrange_record_or_stop(struct phone_event *e)
{
    unsigned code=e->native[8];
    if (code != 0x50 && code != 0x51) return 0;
    int shift = e->down ? e->up != 0 : atomic_load(&native_shift_requested) != 0;
    if (!song_ui_owns(PHONE_BUTTON, code, shift, e->down)) return 0;
    return song_ui_button_ticket(e->native, shift, song_ui_ticket());
}
#endif
static void mixer_button_ui(struct phone_event *e, struct mixer_control *control, int suppress)
{
    unsigned code = e->native[8];
    if (!e->down && mixer_native_buttons[code]) {
        mixer_native_buttons[code] = 0;
        forward_buttons(e->native);
        return;
    }
#if defined(MPC_SONG_UI) || defined(MPC_MIXER_ARRANGE_STOP_TEST)
    /* Release the Song-owned edge even if the Mixer closed after Stop down. */
    if (!e->down && mixer_arrange_record_or_stop(e)) return;
#endif
    int mode = code == 6 || code == 7;
    if (!control || e->generation != mixer_binding) {
        if (mode && e->down) {
            mixer_native_buttons[code] = 1;
            forward_buttons(e->native);
        }
        return;
    }
    if (e->down && mode) mixer_entry_cancel(&mixer_entry);
#if defined(MPC_SONG_UI) || defined(MPC_MIXER_ARRANGE_STOP_TEST)
    if (code == 0x50 && e->down && mixer_arrange_record_or_stop(e)) {
        note_native_repaint_sample();return;
    }
#endif
    int was_open = mixer_control_active(control),detached=mixer_quick_surface>=0;
    if(code==1&&e->down&&was_open&&!detached&&music_fx_mode_active()==1&&!atomic_load(&naming_active)){
        /* Physical Pad FX always returns to the overview. Shift opens Assign,
         * preserving the selected channel and the matching release. */
        mixer_control_close(control);
        mixer_control_open(control,1,0);
        if(e->up)mixer_input_button(control,1,1,mixer_control_ticket(control));
        mixer_publish_route();note_native_repaint_sample();return;
    }
    int consumed = mixer_input_button(control,code,e->down,mixer_control_ticket(control));
#if defined(MPC_SONG_UI) || defined(MPC_MIXER_ARRANGE_STOP_TEST)
    /* Mixer Stop also finishes its capture. Give Arrange the transport edge
     * before falling back to the stock sequencer. */
    if (!consumed && e->down && code == 0x51 && mixer_arrange_record_or_stop(e)) return;
#endif
    if (!consumed && e->down && !e->pad && (!suppress || mode)) {
        mixer_native_buttons[code] = 1;
        forward_buttons(e->native);
    }
    if (mixer_control_exit_requested(control)&&!detached) {
        /* B1 on the Mixer page: back to where it was opened (Sample, Seq or Song via Shift+Pad 12). */
        _Alignas(8) unsigned char sample[16];memcpy(sample,e->native,16);
        if (mixer_origin == 2) atomic_store(&song_enter_until, now_ms() + 1500);
        if (mixer_origin == 2 && native_show_screen(0x20ac)) {
            fprintf(stderr,"MIXER_RETURN song (native screen)\n");
        } else if (mixer_origin == 2 && atomic_load(&pad_template_ok)) {
            _Alignas(8) unsigned char down[40],up[40];
            memcpy(down,pad_template_down,40);memcpy(up,pad_template_up,40);down[8]=11;up[8]=11;
            if ((down[16]&0xe0u)==0x80u) down[17]=43; /* MIDI note of PAD 12 */
            if ((up[16]&0xe0u)==0x80u) up[17]=43;
            fprintf(stderr,"MIXER_RETURN song shift+pad12\n");
            sample[8]=0x31;sample[9]=1;forward_buttons(sample);
            mixer_forward_pad(down);mixer_forward_pad(up);
            sample[8]=0x31;sample[9]=0;forward_buttons(sample);
        } else {
            sample[8]=mixer_origin == 1 ? 0x07 : 0x06;
            fprintf(stderr,"MIXER_RETURN %s\n",mixer_origin == 1 ? "seq" : "sample");
            sample[9]=1;forward_buttons(sample);
            sample[9]=0;forward_buttons(sample);
        }
        mixer_origin = 0;
    }
    if(was_open&&!mixer_control_active(control)){
        mixer_repaint_surface();
        if(detached){atomic_store(&mixer_quick_route,0);mixer_quick_surface=-1;}
    }
}

static void mixer_open_from_entry(struct mixer_control *control)
{
    mixer_open_after = 0;
    if (!mixer_control_open(control,1,0)) return;
    int bank = step_native_browser_bank(-1);
    if (bank >= 0 && bank < 8) mixer_control_presence(control,0,0,(unsigned)bank);
    if(mixer_want_synth_fx){mixer_control_focus_synth_fx(control,mixer_want_synth_id);mixer_focus_sound=-1;}
    else if (mixer_focus_sound >= 0) {mixer_control_focus_sound_fx(control,(unsigned)mixer_focus_sound);mixer_focus_sound = -1;}
    else if(mixer_want_fx){
        uint64_t ticket=mixer_control_ticket(control);
        mixer_control_button(control,MIXER_KNOB,1,ticket);
        mixer_control_button(control,MIXER_KNOB,0,ticket);
    }
    mixer_want_fx=0;
    mixer_want_synth_fx=0;mixer_want_synth_id=0;
    if(mixer_want_quick){mixer_want_quick=0;mixer_control_quick_open(control,1);}
    if (mixer_want_input) {mixer_want_input = 0;fprintf(stderr,"ROUTE_MIXER_OPEN input route\n");mixer_control_show_input(control,2);}
    /* The stock KNOB FX overlay (shade over the knobs) must not stay over
     * the Mixer: toggle it closed with one stock KNOB FX press. */
    if (music_ui_knob_fx_active()) {
        _Alignas(8) unsigned char knob[16];memcpy(knob,mixer_entry_template,16);
        knob[8]=0x00;knob[9]=1;forward_buttons(knob);knob[9]=0;forward_buttons(knob);
    }
    note_native_repaint_sample();
}
void phone_native_inject_button(unsigned code,unsigned down);
extern void am_midi_ui_request_midi_in(void) __attribute__((weak));
/* Am MOD: the stock Input Config is replaced by the Mixer Input ROUTE tab. Leave it with its own Back press,
 * then open the Mixer on Sample. */
void phone_native_open_mixer(void){
 mixer_origin_seen=2;mixer_origin_at=now_ms();mixer_open_after=now_ms();
 if(!note_native_sample_visible()){phone_native_inject_button(0x06,1);phone_native_inject_button(0x06,0);}
}
void phone_native_open_input_route(void){
 struct mixer_control*c=mixer_ui_session?mixer_session_control(mixer_ui_session):NULL;
 if(c&&mixer_control_active(c)){mixer_control_show_input(c,2);return;} /* Mixer already open: switch its page */
 mixer_want_input=1;mixer_open_after=now_ms();
 if(note_native_sample_visible())return; /* Sample screen is up: the tick opens the Mixer on it */
 fprintf(stderr,"ROUTE_HANDOVER inject_sample\n");
 phone_native_inject_button(0x31,0); /* the held Shift would make it Shift+Sample (Input Config) */
 phone_native_inject_button(0x06,1);phone_native_inject_button(0x06,0);
}
/* ROUTE row "MIDI In >": close the Mixer and open the stock Input Config (Shift+Sample), which then hosts MIDI In. */
void phone_native_open_midi_in(void){
 if(!am_midi_ui_request_midi_in)return;
 am_midi_ui_request_midi_in();mixer_close_ui();
 atomic_store(&route_intercept_off,1);
 phone_native_inject_button(0x31,1);phone_native_inject_button(0x06,1);phone_native_inject_button(0x06,0);phone_native_inject_button(0x31,0);
 atomic_store(&route_intercept_off,0);
}
static void mixer_takeover_settings(struct mixer_control*c){
 unsigned modes[3]={2,2,2};
 void*app=FIELD((void*)base,0x71e3dc8,void*);
 void*audio=app&&FIELD(app,0,uintptr_t)==base+0x6e07288?FIELD(app,0xd8,void*):NULL;
 void*core=audio&&FIELD(audio,0,uintptr_t)==base+0x6e0c430?FIELD(audio,0x148,void*):NULL;
 void*props=core&&FIELD(core,0,uintptr_t)==base+0x6e0cf38?FIELD(core,0x5a0,void*):NULL;
 if(props)for(unsigned i=0;i<3;++i)modes[i]=FIELD(props,0x1c+i*0x20,unsigned);
 mixer_control_takeover(c,modes[0],modes[1],modes[2]);
}
static int __attribute__((unused)) mixer_reset_ui(struct mixer_control*control,unsigned cc,int shift)
{
    if(!mixer_control_active(control))return 0;
    int done=mixer_control_reset(control,cc,shift,mixer_control_ticket(control));
    /* The periodic meter repaint stops at y198. Reset must refresh the K
     * footer now, while Pad Bank remains held, including layout-only edits. */
    if(done)note_native_repaint_sample();
    return done;
}
static void mixer_open_quick(struct mixer_control*control,const struct phone_event*e,int suppress)
{
    mixer_quick_surface=mixer_current_surface();
    if(control&&!suppress&&e->generation==mixer_binding&&mixer_quick_surface>=0&&
       e->midi[0]==(unsigned)(mixer_quick_surface+1)&&!mixer_ui_blocked()&&
       mixer_control_quick_overlay_open(control,1)){
        mixer_input_button(control,0x31,atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31]),mixer_control_ticket(control));
        mixer_repaint_surface();
    }else mixer_close_ui();
}
static int mixer_dispatch(struct phone_event *e)
{
    if(e->kind==PHONE_PERFORMANCE_BUTTON){performance_ui(e);return 1;}
    if (e->kind < PHONE_MIXER_PAD || e->kind > PHONE_MIXER_CC) return 0;
    struct mixer_control *control = mixer_session_control(mixer_ui_session);
    mixer_control_set_name_pads_default(music_text_input());
    int blocked = control && mixer_ui_blocked();
    if (blocked && mixer_control_active(control)) mixer_fail_input();
    int suppress = atomic_load(&mixer_input_fault) || atomic_load(&mixer_project_invalidated) ||
        mixer_session_status(mixer_ui_session) != 1;
    if (control && (suppress || blocked)) mixer_close_ui();
    /* A captured drawer gesture must never become a native edit, or an edit
     * in a later drawer session after B1/navigation/project replacement. */
    if(e->step_ticket&&(e->kind==PHONE_MIXER_CC||e->kind==PHONE_MIXER_BUTTON)&&
       (!control||e->generation!=mixer_binding||mixer_quick_surface<0||
        !mixer_control_active(control)||e->step_ticket!=mixer_control_ticket(control))){
        mixer_publish_route();return 1;
    }
    if(e->kind==PHONE_MIXER_ENTRY&&e->pad==0xffu&&e->up==2){
        /* Open on the current screen, without native navigation or transport edges. */
        mixer_open_quick(control,e,suppress);
        atomic_store(&mixer_pending,0);mixer_publish_route();return 1;
    }
    /* Device report: Shift did nothing in the Mixer. Shift itself stays a
     * native button (it is never queued to the Mixer). CCs capture Shift at
     * arrival so a quick release cannot change the gesture. Mixer button
     * presses also keep their arrival-time Shift state. */
    if (control) {
        int shift=atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31]);
        if(e->kind==PHONE_MIXER_CC)shift=e->down!=0;
        else if(e->kind==PHONE_MIXER_BUTTON&&e->down)shift=e->up!=0;
        else if(e->kind==PHONE_MIXER_PAD&&e->down)shift=!!(e->workflow_ticket&1);
        mixer_control_button(control,MIXER_SHIFT,shift,mixer_control_ticket(control));
    }
    if (e->kind == PHONE_MIXER_ENTRY && e->pad == 0xffu && mixer_song_playing()) {
        if (song_ui_toast) song_ui_toast("Stop playback to open the Mixer");
        fprintf(stderr,"MIXER_ENTRY refused: Song playing\n");
        atomic_store(&mixer_pending,0);mixer_publish_route();return 1;
    }
    if (e->kind == PHONE_MIXER_ENTRY && e->pad == 0xffu) {
        if(e->up==5&&control&&mixer_quick_surface>=0)mixer_close_ui();
        if(e->up==5&&(atomic_load(&performance_route)&4u)){
            mixer_origin_seen=performance_origin_surface;mixer_origin_at=now_ms();performance_forget();
        }
        /* PAD FX + KNOB FX: open now on Sample; elsewhere press stock Sample
         * first and open on the tick once Sample shows. */
        memcpy(mixer_entry_template,e->native,16);
        mixer_focus_sound = e->up==1 ? (int)e->midi[0] : -1;
        mixer_want_fx=e->up==3;
        mixer_want_synth_fx=mixer_want_fx&&sample_synth_input();mixer_want_synth_id=0;
        if(mixer_want_synth_fx&&workflow_synth_live_slot&&am_synth_track_slot_id){unsigned slot=workflow_synth_live_slot();if(slot)mixer_want_synth_id=am_synth_track_slot_id(slot);}
        if(mixer_want_fx){unsigned sound=128;if(note_native_pad_index&&note_native_pad_index(&sound)&&sound<128)mixer_focus_sound=(int)sound;}
        mixer_want_quick=e->up==2;
        if (control && !atomic_load(&mixer_input_fault) && e->generation == mixer_binding) {
            if (!suppress && !blocked) mixer_open_from_entry(control);
            else if (mixer_session_status(mixer_ui_session) == 1) {
                _Alignas(8) unsigned char sample[16];memcpy(sample,e->native,16);
                sample[8]=0x06;sample[9]=1;forward_buttons(sample);sample[9]=0;forward_buttons(sample);
                mixer_open_after = now_ms();
            }
        }
        atomic_store(&mixer_pending,0);
        mixer_publish_route();
        return 1;
    }
    switch (e->kind) {
    case PHONE_MIXER_ENTRY:
    case PHONE_MIXER_PAD:
        mixer_pad_ui(e,control,suppress);
        break;
    case PHONE_MIXER_BUTTON:
        mixer_button_ui(e,control,suppress);
        break;
    case PHONE_MIXER_CC:
        if(control)mixer_takeover_settings(control);
#ifdef MPC_KNOB_RESET
        if (!suppress && control && e->generation == mixer_binding && e->native[8] == 0x14 &&
            (e->workflow_ticket&2) && mixer_control_active(control)) {
            /* Use arrival-time modifiers, including when Pad Bank was released before dispatch. */
            if(knob_reset_begin(e->workflow_ticket,0x14))mixer_control_reset(control,0x14,!!(e->workflow_ticket&1),mixer_control_ticket(control));
            break;
        }
#endif
        if (!suppress && control && e->generation == mixer_binding &&
            !mixer_control_cc(control,e->native[8],e->native[9],mixer_control_ticket(control)))
            ORIG(H_CONTROLLER,void(*)(void*))(e->native);
        break;
    default:
        return 0;
    }
    mixer_publish_route();
    if (mixer_control_active(control)) mixer_repaint_surface();
    return 1;
}
#endif


static int valid_editor(void *p)
{
    if (!p || FIELD(p,0,uintptr_t) != base + 0x6e18e20) return 0;
    int max = FIELD(p,0x2c8,int);
    uintptr_t begin = FIELD(p,0x2e0,uintptr_t), end = FIELD(p,0x2e8,uintptr_t);
    return max == 128 && begin && end >= begin && end - begin >= 128 * 8;
}

static int visible(void)
{
    if (!on_ui() || !editor || !screen || !valid_editor(editor)) return 0;
    return FN(0x112fd50,int(*)(void*))(editor)
        && !FN(0x112f6b0,int(*)(void*))(editor);
}

static int read_native(void)
{
    int cursor = FIELD(editor,0x2c0,int);
    const char *text = FIELD(editor,0x2d0,const char*);
    if (cursor < 0 || cursor >= 128 || !text || strnlen(text, 513) > 512) return 0;
    return phone_sync(&state, text, (size_t)cursor);
}

static void repaint(void)
{
    if (!screen) return;
    uint64_t size = FIELD(screen,0x28,uint64_t);
    FN(0x1149880,void(*)(void*,uint64_t,uint64_t))(screen,0,size);
}

static void set_cursor(void)
{
    if (!valid_editor(editor)) return;
    size_t caret=state.enabled&&state.pending?state.pending_position+1:state.cursor;
    int pos = caret < 128 ? (int)caret : 127;
    FIELD(editor,0x2c0,int) = pos;
    uintptr_t chars = FIELD(editor,0x2e0,uintptr_t);
    int index = FIELD((void*)chars,(size_t)pos * 8,int);
    FIELD(editor,0x2c4,int) = index >= 0 ? index : 0;
    FIELD(editor,0x2d8,unsigned char) = index >= 0
        ? FIELD((void*)chars,(size_t)pos * 8 + 4,unsigned char) : (unsigned char)state.uppercase;
    int range[2] = {pos,pos + !state.enabled};
    FN(0x11685a0,void(*)(void*,const int*))(editor,range);
}

static void name_input_mode(int enabled)
{
    phone_enable(&state,enabled);
    /* A newly opened native editor still owns its character-selection
     * range. Establish the Pads insertion range before the first frame,
     * just as a cursor move does, without moving or rewriting the name.
     * Switching back to Encoder restores its one-character range. */
    ++internal;set_cursor();--internal;
}

static void write_native(void)
{
    char text[PHONE_MAX_CHARS * 4 + 1];
    uint64_t str = 0;
    phone_utf8(&state,text,sizeof(text));
    ++internal;
    FN(0xf535c0,void(*)(uint64_t*,const char*))(&str,text);
    FN(0x11c4ec0,void(*)(void*,const uint64_t*,int))(editor,&str,1);
    ORIG(H_REBUILD,void(*)(void*))(editor);
    FN(0xf0a290,void(*)(uint64_t*))(&str);
    set_cursor();
    --internal;
}

static void restore_lights(void)
{
    uintptr_t s = atomic_load(&sender);
    unsigned mask = atomic_load(&light_mask);
    if (!s) return;
    for (unsigned i = 0; i < 16; ++i) if (mask & (1u << i)) {
        uint32_t colour = (uint32_t)atomic_load(&original_lights[i]);
        send_pad_rgb((void*)s,colour,i);
    }
}

static unsigned feedback_mask(uint64_t when)
{
    unsigned mask = state.held;
    for (unsigned i=0; i<16; ++i) {
        if (when < feedback_until[i]) mask |= 1u << i;
        else feedback_until[i]=0;
    }
    return mask;
}

static void send_lights(unsigned mask)
{
    uintptr_t s = atomic_load(&sender);
    if (!s) return;
    struct phone_input colours = {0};
    colours.numeric = (int)atomic_load(&led_numeric);
    colours.uppercase = (int)atomic_load(&led_uppercase);
    colours.held = atomic_load(&led_pressed);
    for (unsigned i=0; i<16; ++i) if (mask & (1u<<i)) {
        uint64_t light = phone_light(&colours,i+1);
        uint32_t colour = FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&light);
        send_pad_rgb((void*)s,colour,i);
    }
}

static void feedback_refresh(uint64_t when)
{
    if (!state.enabled) return;
    unsigned pressed = feedback_mask(when);
    unsigned changed = atomic_exchange(&led_pressed,pressed) ^ pressed;
    if (changed) send_lights(changed);
}

static void lights(void)
{
    atomic_store(&led_numeric, (unsigned)state.numeric);
    atomic_store(&led_uppercase, (unsigned)state.uppercase);
    atomic_store(&led_enabled, (unsigned)state.enabled);
    if (!state.enabled) {
        atomic_store(&led_pressed,0);
        memset(feedback_until,0,sizeof(feedback_until));
        restore_lights(); return;
    }
    atomic_store(&led_pressed,feedback_mask(now_ms()));
    send_lights(0xffff);
}

static void stop(void)
{
#ifdef MPC_SONG_UI
    if(song_ui_stems_modal_visible()||song_ui_stems_name_active())song_ui_stems_name_closed();
#endif
    atomic_store(&naming_active,0);
    atomic_store(&requested_pads,0);
    atomic_fetch_add(&generation,1);
    phone_enable(&state,0);
    atomic_store(&led_enabled,0);
    atomic_store(&led_pressed,0);
    memset(feedback_until,0,sizeof(feedback_until));
    atomic_store(&input_fault,0);
    atomic_store(&editor_identity,0);
    restore_lights();
    editor = 0;
    screen = 0;
    /* consumed survives: release of a typing pad must not reach the engine. */
}

static _Atomic unsigned sample_performance_keys;
#if defined(MPC_PAD_MIDI_RECORDING_TRIAL) && defined(MPC_MULTI_INPUT_STAGE4) && defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
/* UI owner publishes only value snapshots; physical input never borrows CurrentThings. */
static _Atomic unsigned arrange_pad_tones[16];
static int arrange_pad_voice_queue(unsigned key,unsigned pad,unsigned velocity,int down){
 return am_arrange_pad_voice(atomic_load_explicit(arrange_pad_tones+key,memory_order_acquire),key,pad,velocity,down,workflow_pads_record_queue,workflow_pads_record_tuned_queue,workflow_pads_record_chopped_queue);
}
#endif
static void levels_state_tick(void)
{
    unsigned enabled=0,mode=0,origin=0;
    int found=music_lighting_levels_state(&enabled,&mode,&origin);
    step_native_levels_state(enabled,mode,origin);
#if defined(MPC_PAD_MIDI_RECORDING_TRIAL) && defined(MPC_MULTI_INPUT_STAGE4) && defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
    unsigned selected=128;int tune=found&&enabled&&mode==1&&origin<16&&note_native_pad_index(&selected)&&selected<128;
    int chop=found&&enabled&&mode==8&&note_native_pad_index(&selected)&&selected<128;
    unsigned slices=chop?note_native_chop_count():0;
#ifdef MPC_CHORDS
    atomic_store(&sample_performance_keys,tune&&music_ui_sample_performance_available()&&!(sample_record_ui_active()&&!sample_record_ui_arranging()));
#endif
    uint64_t layout=music_published();
    for(unsigned key=0;key<16;++key){int semitones=(int)key-(int)origin;if(tune)music_layout_pad_pitch(layout,key,(int)origin,&semitones);
        atomic_store_explicit(arrange_pad_tones+key,tune?am_arrange_pad_tone(selected,semitones):chop?(slices?am_arrange_pad_chops(selected,slices):0x80000u):found&&enabled&&(mode==1||mode==8)?0x20000u:0,memory_order_release);}
#endif
    static unsigned previous=~0u,reports;
    unsigned current=enabled|(mode<<8)|(origin<<16)|((unsigned)found<<24);
    if(current!=previous){previous=current;if(reports++<32)
        fprintf(stderr,"LEVELS_STATE live=%d enabled=%u mode=%u origin=%u\n",found,enabled,mode,origin);}
#ifdef MPC_MULTI_INPUT_STAGE4
    {static unsigned old=~0u;unsigned state=(sample_record_ui_arranging()?1u:0u)|(sample_record_ui_minimized()?2u:0u)|(sample_record_ui_pads_source()?4u:0u)|(sample_record_ui_midi_requested()?8u:0u)|((am_synth_keys_get&&am_synth_keys_get())?16u:0u)|(sample_record_ui_keys_mode()?32u:0u)|(sample_record_ui_pad_keys_mode()?64u:0u);
     if(state!=old){old=state;fprintf(stderr,"PERFORMANCE_KEYS recorder=%s source=%s midi_enabled=%u synth_keys=%u panel=%s native_levels=%u/%u\n",state&1?(state&2?"minimized":"open"):"closed",state&4?"Pads":"Synth",!!(state&8),!!(state&16),state&64?"Sample":state&32?"Synth":"Arrange",enabled,mode);}}
#endif
}
unsigned phone_native_arrange_pad_lights(unsigned bank,uint64_t lights[16]){
#if defined(MPC_PAD_MIDI_RECORDING_TRIAL) && defined(MPC_MULTI_INPUT_STAGE4) && defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
 unsigned source=128,on=0,mode=0,origin=0;music_lighting_levels_state(&on,&mode,&origin);
 if(!on||(mode!=1&&mode!=8))return 0;
 if(!note_native_pad_index(&source))source=128;
 return music_lighting_sample_palette(source,bank,mode==8?note_native_chop_count():0,lights);
#else
 (void)bank;(void)lights;return 0;
#endif
}
void phone_native_levels_changed(void){
    /* Explicit UI toggle publishes before the next physical key, not after
     * the following redraw timer. It never toggles the Synth keyboard. */
    static int chop_return_bank=-1;
#if defined(MPC_PAD_MIDI_RECORDING_TRIAL)
    static uint64_t chop_generation;uint64_t generation=am_synth_archive_generation();
    if(generation!=chop_generation){chop_return_bank=-1;chop_generation=generation;}
#endif
    unsigned on=0,mode=0,origin=0;music_lighting_levels_state(&on,&mode,&origin);
    if(on&&mode==8){if(chop_return_bank<0)chop_return_bank=step_native_browser_bank(-1);step_native_browser_bank(0);}
    else if(chop_return_bank>=0){step_native_browser_bank(chop_return_bank);chop_return_bank=-1;}
    note_native_tick();levels_state_tick();
#if defined(MPC_MULTI_INPUT_STAGE4) && defined(MPC_SONG_UI)
    sample_record_ui_performance_refresh();
#endif
}
#ifdef MPC_SONG_UI
static void activate(void *p,size_t editor_offset);
static void song_name_bind(void)
{
    void *candidate=song_ui_stems_name_editor();
    if(candidate&&(!editor||editor==candidate||!visible())){
        activate(candidate,0);
        if(editor==candidate&&visible()){
            song_ui_stems_name_opened();
            song_ui_stems_input_mode(state.enabled);
            song_ui_stems_name_modal_attach(editor);
        }
    }
}
#endif

/* UI-only: Sample can remain visible behind several native/mod overlays.
 * Keep relation hints separate from the broader playback colour context. */
static int sample_relations_visible(void)
{
    if(!music_pad_lighting_mode())return 0; /* Standard lighting never shows relations. */
    if(!note_native_sample_visible()||!music_ui_chords_available()||music_ui_sequence_visible()
       ||music_ui_knob_fx_active()||music_ui_pad_settings_visible()
       ||workflow_blocks_sample_controls()||workflow_native_pad_colours()
       ||step_native_active()||atomic_load(&naming_active)
       ||atomic_load(&native_mute_mode)||atomic_load(&native_buttons_down[0x09]))return 0;
#ifdef MPC_MIXER_LIVE
    if((atomic_load(&mixer_route)&MIXER_OPEN)&&!atomic_load(&mixer_stock_pads))return 0;
#endif
#ifdef MPC_COMPRESSOR
    if(compressor_ui_active())return 0;
#endif
#ifdef MPC_CHORDS
    if(chords_active())return 0;
#endif
#ifdef MPC_RESAMPLE_TRIAL
    if(resample_ui_active()||resample_running())return 0;
#endif
#ifdef MPC_REAR_ROUTING
    if(rear_ui_pad_owns()||rear_ui_input_config_visible())return 0;
#endif
    unsigned on=0,mode=0,origin=0;
    music_lighting_levels_state(&on,&mode,&origin);
    return !on;
}
/* Tuner window over Sample mode (Stop + Chop): the selected pad's sample pitch, one window look everywhere. */
extern int sample_tuner_original(void) __attribute__((weak));
extern void sample_tuner_request(void) __attribute__((weak));
extern void sample_tuner_poll(void) __attribute__((weak));
extern unsigned sample_tuner_info(float*,unsigned*,char*,unsigned) __attribute__((weak));
static _Atomic unsigned tuner_win,tuner_pad_hits,tuner_apply_req;
static uint64_t tuner_msg_until;static int tuner_msg_note=-1;
static _Atomic unsigned char tuner_eat[112];
#ifdef MPC_SAMPLE_LIVE_TUNER
static _Atomic unsigned tuner_key_mode;
static unsigned tuner_key_serial;
#endif
#ifdef MPC_MIXER_LIVE
static int mixer_synth_open(unsigned*,unsigned*);
#endif
static int tuner_synth_visible(void){
#if defined(MPC_MIXER_LIVE) && defined(MPC_SAMPLE_LIVE_TUNER)
    return (atomic_load(&mixer_route)&MIXER_OPEN)&&mixer_synth_open(NULL,NULL);
#else
    return 0;
#endif
}
static int tuner_button(unsigned code,unsigned down)
{
    if(code>=112)return 0;
    if(!down&&atomic_exchange(&tuner_eat[code],0))return 1;
    if(!down)return 0;
    if(atomic_load(&tuner_win)){
        if(code==0x31||code==0x51)return 0;
#ifdef MPC_SAMPLE_LIVE_TUNER
        if(atomic_load(&tuner_eat[code]))return 1;
        if(code==0x0d||code==0x6c){
            atomic_store(&tuner_key_mode,atomic_load(&tuner_key_mode)?0:++tuner_key_serial);
            atomic_store(&tuner_eat[code],1);return 1;
        }
        if((code==0x0e||code==0x6d)&&atomic_load(&tuner_key_mode)){
            atomic_store(&tuner_key_mode,++tuner_key_serial);
            atomic_store(&tuner_eat[code],1);return 1;
        }
#endif
        /* Leave performance gestures and their releases with the instrument.
         * Navigation must not replace the host underneath this overlay. */
        if(code==0x28||code==0x0b||code==0x52||code==0x36||code==0x37)return 0;
        if(code==0x0c||code==0x6b)atomic_store(&tuner_win,0);
        if((code==0x0e||code==0x6d)&&atomic_load(&tuner_win)==1)atomic_store(&tuner_apply_req,1);
        atomic_store(&tuner_eat[code],1);return 1;
    }
    if(code==0x4b){
        /* Producer-side physical state includes the Stop release already.
         * A recently released Stop is not a chord with a later Chop. */
        int held=atomic_load(&stop_requested)!=0;
        int visible=note_native_sample_visible(),naming=(int)atomic_load(&naming_active),rs=resample_running(),seq=music_ui_sequence_visible();
        int synth=tuner_synth_visible();
        if(held&&sample_tuner_request&&!naming&&!rs&&(synth||(visible&&!seq))){
#ifdef MPC_SAMPLE_LIVE_TUNER
            atomic_store(&tuner_key_mode,0);
#endif
            atomic_store(&tuner_win,synth?2:1);atomic_store(&tuner_eat[code],1);return 1;
        }
    }
    return 0;
}
static int tuner_tick(void)
{
    static uint64_t last_paint,deadline;
    static unsigned pending_pad,was_open;
    static char pending_name[MUSIC_NAME_BYTES];
#ifndef MPC_SAMPLE_LIVE_TUNER
    static uint64_t last_request,again_at;
    static unsigned last_hits;
#endif
    unsigned open=atomic_load(&tuner_win);
    if(open&&!(open==2?tuner_synth_visible():note_native_sample_visible())){atomic_store(&tuner_win,0);open=0;}
#ifdef MPC_SAMPLE_LIVE_TUNER
    void *tuner_things=open==1?note_native_context():NULL;
    void *tuner_program=tuner_things?FIELD(tuner_things,0xb8,void*):NULL;
    unsigned tuner_pad=tuner_things?FIELD(tuner_things,0x5f8,unsigned):128;
    unsigned key_mode=open?atomic_load(&tuner_key_mode):0;
    sample_live_tuner_key_session(key_mode);
#ifdef MPC_MIXER_LIVE
    if(open==2){
        unsigned slot=workflow_synth_live_slot?workflow_synth_live_slot():0;
        sample_live_tuner_target(slot<=8?TUNER_SYNTH_SOURCE:0,slot);
    }else
#endif
    sample_live_tuner_target((uintptr_t)tuner_program,tuner_pad);
#endif
    uint64_t t=now_ms();
    unsigned apply=atomic_exchange(&tuner_apply_req,0);
    int sample_note=open==1;
#ifdef MPC_SAMPLE_LIVE_TUNER
    sample_note=sample_note&&!key_mode;
#endif
    if(!sample_note){deadline=0;tuner_msg_until=0;}
    if(!open){if(was_open){was_open=0;note_native_repaint_sample();}return 0;}
    if(!was_open){
        was_open=1;
#ifndef MPC_SAMPLE_LIVE_TUNER
        last_hits=atomic_load(&tuner_pad_hits);last_request=0;again_at=0;
#endif
    }
    /* Orig note always probes the unpitched layer-0 PCM at the current
     * Trim. The live meter may be transposed by Tune or 16 Levels. */
    if(apply&&sample_note&&!deadline){
        tuner_msg_note=-2;tuner_msg_until=t+1800;
        if(sample_tuner_original&&sample_tuner_info&&note_native_pad_index&&
           note_native_pad_index(&pending_pad)&&pending_pad<128&&
           note_native_current(pending_name,sizeof pending_name)&&pending_name[0]&&
           sample_tuner_original()){
            deadline=t+3000;tuner_msg_note=-4;tuner_msg_until=deadline;
        }
    }
    if(deadline){
        unsigned selected=128,pad=128;float hz=0;
        char name[MUSIC_NAME_BYTES]="",source[MUSIC_NAME_BYTES]="";
        unsigned status=sample_tuner_info(&hz,&pad,source,sizeof source);
        if(t>=deadline||!note_native_pad_index(&selected)||selected!=pending_pad||
           !note_native_current(name,sizeof name)||strcmp(name,pending_name)){
            deadline=0;tuner_msg_note=-2;
        }else if(status!=1){
            deadline=0;tuner_msg_note=-3;
            if(status==2&&pad==selected&&!strcmp(name,source)&&isfinite(hz)&&hz>=20.f){
                int midi=(int)lround(69+12*log2((double)hz/440.0)),pc=((midi%12)+12)%12;
                tuner_msg_note=music_set_sample(name,MUSIC_ROOT,pc)?pc:-2;
            }
        }
        if(!deadline){tuner_msg_until=t+1800;note_native_repaint_sample();}
    }
#ifndef MPC_SAMPLE_LIVE_TUNER
    if(sample_tuner_poll)sample_tuner_poll();
    unsigned hits=atomic_load(&tuner_pad_hits);
    if(!deadline&&hits!=last_hits){last_hits=hits;if(sample_tuner_request)sample_tuner_request();again_at=t+150;last_request=t;}
    else if(!deadline&&again_at&&t>=again_at){again_at=0;if(sample_tuner_request)sample_tuner_request();last_request=t;}
    else if(!deadline&&!last_request){last_request=t;if(sample_tuner_request)sample_tuner_request();}
#endif
    if(t-last_paint>=100){last_paint=t;note_native_repaint_sample();}
    return 1;
}
static void tick(void *unused)
{
    (void)unused;
    if (!on_ui()) { atomic_store(&requested_pads,0); atomic_store(&input_fault,1); return; }
#ifdef MPC_STARTUP_METRICS
    am_startup_metrics_flush();
#endif
#ifdef PHONE_T4_MUTATION_TRACE
    am_t4_trace_dump(base);
#endif
#ifdef MPC_PGM_NATIVE_PROBE
    extern void program_native_probe_tick(uintptr_t);
    program_native_probe_tick(base);
#endif
    if (atomic_exchange(&editor_destroyed,0)) stop();
    /* Publish the page/ownership resulting from a queued action before
     * allowing native input to bypass this batch. Nested ticks count too. */
    atomic_fetch_add(&ui_dispatching,1);
#if defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
    song_ui_prepare_editor(); /* before queued navigation/Step edits consume CurrentThings */
#endif
#ifdef MPC_MIXER_AUTOBIND
    mixer_runtime_ui_tick();
#endif
    native_count_tick();
    music_ui_memory_tick();
    unsigned action_batch=process_events();
    if(!action_batch)atomic_fetch_sub(&ui_dispatching,1);
#ifdef MPC_MIXER_LIVE
    mixer_tick_ui();
#endif
#ifdef MPC_POWER_BUTTON
    if(power_control_take_stop()||music_ui_take_stop()){
        unsigned char e[16];unsigned ready;
        pthread_mutex_lock(&gesture_mutex);memcpy(e,power_stop_template,16);ready=power_stop_ready;pthread_mutex_unlock(&gesture_mutex);
        if(ready){e[8]=0x51;e[9]=1;forward_buttons(e);e[9]=0;forward_buttons(e);}
    }
    power_control_tick();
#endif
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
    {static unsigned disarm_was;unsigned disarm=atomic_load(&synth_record_disarm_serial);
     if(disarm!=disarm_was){workflow_synth_record_disarm();if(am_synth_keys_set)am_synth_keys_set(0);}
     disarm_was=disarm;}
    {static unsigned synth_stop_was;unsigned synth_stop=atomic_load(&synth_record_stop_serial);
     if(synth_stop!=synth_stop_was)workflow_synth_record_stop();
     synth_stop_was=synth_stop;}
#endif
    int note_running=note_native_tick();
    note_native_mix_shift_tick();
    int music_running=music_ui_tick();
    levels_state_tick();
    int tuner_running=tuner_tick();
    int step_running=step_native_tick();
    int workflow_running=workflow_tick();
#ifdef MPC_REAR_ROUTING
    int rear_running=rear_ui_tick();
#endif
#ifdef MPC_COMPRESSOR
    int compressor_running=compressor_ui_tick();
#endif
#ifdef MPC_SONG_UI
#ifdef MPC_MULTI_INPUT_STAGE5
    arrange_audio_cache_tick();
#endif
    song_ui_tick();
    song_name_bind();
#endif
#ifdef MPC_MIXER_LIVE
    if(mixer_stems_failed){
        static unsigned shown_failures;
        unsigned failures=mixer_stems_failed();
        if(failures!=shown_failures){shown_failures=failures;note("STEMS export incomplete");}
    }
    if(mixer_stems_finished){static unsigned shown_stems;unsigned done=mixer_stems_finished();
     if(done!=shown_stems){shown_stems=done;char m[200];snprintf(m,sizeof(m),"STEMS saved %.160s",mixer_stems_last_folder());note(m);}}
#endif
#ifdef MPC_RESAMPLE_TRIAL
    /* music_ui_active is true on the ordinary Sample screen too, so it is
     * not a modal exclusion. Resample owns its controls while open. */
    unsigned transport_state=step_native_transport_state();
    resample_ui_transport(transport_state&1u,transport_state&2u);
    int resample_active=resample_ui_tick(atomic_load(&naming_active)||step_native_active()||workflow_owns(PHONE_PAD,10));
    unsigned char stop_request[16];
    if(resample_ui_take_stop(stop_request)){forward_buttons(stop_request);stop_request[9]=0;forward_buttons(stop_request);}
    resample_sequence_tick();
#else
    int resample_active=0;
#endif
#ifdef MPC_CHORDS
    chords_ui_poll(atomic_load(&naming_active)||step_native_active());
#endif
#ifdef MPC_PAD_EQ
    /* EQ page spectrum: ~15 repaints per second while audio or falling bars. */
    {static uint64_t spectrum_ms;uint64_t t=now_ms();if(t-spectrum_ms>=66&&pad_eq_spectrum_dirty()){spectrum_ms=t;note_native_repaint_sample();}}
#endif
    step_native_relation_context(sample_relations_visible());
    seqmute_tick();
    step_native_native_mute(atomic_load(&native_mute_mode));
    step_native_playback_context(note_native_context(),music_transposition(),
        (note_native_sample_visible()
#ifdef MPC_COMPRESSOR
         ||compressor_running
#endif
         /* Seq+Sample: Seq screen, Sample pads - same pad lights (cursor, colours) as the Sample screen. */
         ||(music_ui_sequence_visible()&&atomic_load(&seq_sample_pads))
        )?1:music_ui_sequence_visible()&&atomic_load(&native_mute_mode)?2:0);
#ifdef MPC_POLY_RECORD
    poly_record_context(note_native_context());
#endif
    unsigned tail=tail_mode();
    atomic_store(&tail_layout,tail);workflow_tail_tick(tail!=0);
    {static int last_synth=-1;int now=sample_synth_input()?1:0;if(now!=last_synth){last_synth=now;synth_keys_button_refresh();}} /* 16 Levels on Sample Record follows Synth */
    send_step_lights();send_record_light();mixer_button_sync();
    music_lighting_tick();
    if(action_batch)atomic_fetch_sub(&ui_dispatching,1);
    if (editor && !visible()) stop();
    if (!editor) {
        if (!note_running && !music_running && !tuner_running && !step_running && !workflow_running && !resample_active && !step_native_active() && !phone_events_pending() && !atomic_load(&step_confirm_waiting)
#ifdef MPC_COMPRESSOR
            && !compressor_running
#endif
#ifdef MPC_REAR_ROUTING
            && !rear_running
#endif
#ifdef MPC_POWER_BUTTON
            && !power_control_busy()
#endif
#ifdef MPC_MIXER_AUTOBIND
            && 0
#elif defined(MPC_MIXER_LIVE)
            && !mixer_ui_session
#endif
#ifdef PHONE_T4_MUTATION_TRACE
            && 0 /* keep the existing UI diagnostic drain running once started */
#endif
            && timer_running) {
            FN(0xff99b0,void(*)(void*,int))(&timer,0);
            timer_running = 0;
        }
        return;
    }
    if (atomic_load(&input_fault) == 1) {
        atomic_store(&input_fault,2);
        atomic_store(&requested_pads,0);
        phone_enable(&state,0); lights(); repaint();
        note("UI_QUEUE_FAILED encoder_fallback");
    }
    if (state.enabled && phone_tick(&state,now_ms())) {
        ++internal; set_cursor(); --internal;
    }
    feedback_refresh(now_ms());
}

static void timer_noop(void *p) { (void)p; }
static uintptr_t timer_vtable[3];

static void start_timer(void)
{
    if (!timer_created) {
        FN(0xff1a00,void(*)(void*))(&timer);
        timer_vtable[0] = (uintptr_t)timer_noop;
        timer_vtable[1] = (uintptr_t)timer_noop;
        timer_vtable[2] = (uintptr_t)tick;
        timer.vtable = timer_vtable;
        timer_created = 1;
    }
    if (!timer_running) {
        FN(0xff9370,void(*)(void*,int))(&timer,50);
        timer_running = 1;
    }
}

#ifdef MPC_POWER_BUTTON
/* The native modal question returns on the JUCE message thread. A screen
 * without custom controls can have stopped our polling timer beforehand. */
int power_control_wake(void)
{
    if (!on_ui()) return 0;
    start_timer();
    return 1;
}
#endif

static void activate(void *p, size_t editor_offset)
{
    void *e = (char*)p + editor_offset;
    if (!valid_editor(e)) return;
    if (!ui_known) { ui_thread = pthread_self(); ui_known = 1; }
    if (!on_ui()) return;
    if (screen != p || editor != e) {
        if (editor) stop();
        screen = p; editor = e;
        atomic_store(&editor_identity,(uintptr_t)e);
        atomic_store(&editor_destroyed,0);
        atomic_fetch_add(&generation,1);
        phone_init(&state,PHONE_MAX_CHARS);
        if (!read_native()) { editor = 0; screen = 0; atomic_store(&editor_identity,0); note("NAMING_TEXT_REJECTED"); return; }
        note("NAMING_READY r10b_UI_FIFO feedback100ms encoder_and_plus_minus_preserved");
        /* Default input is a Mod Setting (Pads unless set to Encoder). The
         * window repaints on its own; K1 still switches at any time. */
        if(music_text_input()&&!atomic_load(&input_fault)&&state.length<=PHONE_MAX_CHARS){
            name_input_mode(1);
            atomic_store(&requested_pads,1); /* same routing flag K1 sets */
            lights();
            note("PADS_ON default");
        }
    }
    if (visible()) { atomic_store(&naming_active,1); start_timer(); }
}

static int note_footer(void *p,void *g)
{
    if (!ui_known) { ui_thread=pthread_self(); ui_known=1; }
    if (!on_ui()) return 0;
#ifdef MPC_KNOB_RESET
    knob_reset_observe(p);
#endif
    int painted=note_native_footer(p,g);
    if (painted) start_timer();
    return painted;
}

static void sample_dtor(void *p)
{
#ifdef MPC_KNOB_RESET
    knob_reset_forget(p);
#endif
#ifdef MPC_RESAMPLE_TRIAL
    resample_ui_destroyed(p);
#endif
    music_ui_destroyed(p);
    workflow_destroyed(p);
    note_native_destroyed(p);
    ORIG(H_SAMPLE_DTOR,void(*)(void*))(p);
}
static void project_dtor(void *p)
{
    music_ui_destroyed(p);
    ORIG(H_PROJECT_DTOR,void(*)(void*))(p);
}
#ifdef MPC_COMPRESSOR
void compressor_phone_wake(void){
    if(!ui_known){ui_thread=pthread_self();ui_known=1;}
    if(on_ui())start_timer();
}
#endif
#ifdef MPC_MIXER_LIVE
extern int stock_icon_draw(uintptr_t,void*,unsigned,int,int,int);
int mixer_stock_icon(void*g,unsigned icon,int x,int y,int size){
 FN(0x102d5e0,void(*)(void*,uint32_t))(g,0xffffffffu);
 return stock_icon_draw(base,g,icon,x,y,size);
}

static void mixer_paint_rect(void *g,int x,int y,int w,int h,uint32_t colour)
{
    FN(0x102d5e0,void(*)(void*,uint32_t))(g,colour);
    FN(0x102e000,void(*)(void*,int,int,int,int))(g,x,y,w,h);
}

static void mixer_paint_text(void *g,const char *text,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre)
{
    uint64_t str = 0, font = 0;
    FN(0xf535c0,void(*)(uint64_t*,const char*))(&str,text);
    FN(0x1082810,void(*)(uint64_t*,int,float))(&font,0,(float)size);
    FN(0x102dca0,void(*)(void*,const uint64_t*))(g,&font);
    FN(0x102d5e0,void(*)(void*,uint32_t))(g,colour);
    FN(0x10817b0,void(*)(void*,const uint64_t*,int,int,int,int,int,int,float))
        (g,&str,x,y,w,h,centre?36:33,1,0.75f);
    FN(0x1070d60,void(*)(void*))(&font);
    FN(0xf0a290,void(*)(void*))(&str);
}
void phone_native_quick_paint(void*g)
{
    if(mixer_quick_surface<0||mixer_ui_blocked())return;
    struct mixer_control*c=mixer_session_control(mixer_ui_session);
    if(!mixer_control_active(c))return;
    struct mixer_view_state view;
    const struct resample_painter painter={g,mixer_paint_rect,mixer_paint_text};
    mixer_control_view(c,now_ms(),&view);
    mixer_view_quick_overlay(&view,&painter);
}
#endif

#if defined(MPC_MIXER_LIVE) && defined(MPC_COMPRESSOR) && defined(MPC_MIXER_SAMPLE_COMP_ROW)
/* The Sample-mode master compressor as a pinned row of the Mixer's Master FX page. */
static int mixer_comp_state(struct mixer_sample_comp*k)
{
    struct comp_config cc;
    k->available=0;
    if(!compressor_ready())return 0;
    compressor_config(&cc);
    k->available=1;k->type=compressor_type()==COMP_OPTO?1u:0u;k->bypass=cc.bypass!=0;k->warm=cc.warm!=0;
    k->threshold=cc.threshold;k->ratio=cc.ratio;k->gain=cc.gain;k->attack=cc.attack;k->release=cc.release;k->knee=cc.knee;
    k->reduction=cc.bypass?0.0f:fabsf(compressor_reduction());
    k->level=compressor_input_level();
    struct comp_meter measured={0};
    if(!k->bypass)compressor_meter_levels(&measured);
    k->input_peak=fmaxf(measured.input[0],measured.input[1]);
    k->output_peak=fmaxf(measured.output[0],measured.output[1]);
    return 1;
}
static void mixer_comp_knob(unsigned shifted,unsigned knob,unsigned value){if(shifted)compressor_shift_knob(knob,value);else compressor_knob(knob,value);}
static void mixer_comp_reset(unsigned shifted,unsigned knob){compressor_reset_knob(knob,shifted);}
static void mixer_comp_type(void){compressor_select(compressor_type()==COMP_OPTO?COMP_DUCK:COMP_OPTO);}
static const struct mixer_comp_ops mixer_comp_ops={mixer_comp_state,mixer_comp_knob,mixer_comp_reset,compressor_bypass,mixer_comp_type,compressor_warm};
#endif
static void music_sample_paint(void *p,void *g)
{
#if defined(MPC_MIXER_LIVE) && defined(MPC_COMPRESSOR) && defined(MPC_MIXER_SAMPLE_COMP_ROW)
    /* The pinned Sample Comp row is hidden for now: the native compressor
     * only exists after Sample's compressor has been opened once. */
    mixer_control_set_comp_ops(&mixer_comp_ops);
#endif
    if (!ui_known) { ui_thread=pthread_self(); ui_known=1; }
    if (!on_ui()) return;
    /* SDK expects SampleModeScreen, not the filename SampleSaveScreen. */
    if(am_mpc_mix_paint)am_mpc_mix_paint(p,g);
    music_ui_sample(p,g); workflow_sample_paint(p,g); note_native_sample_overlay(p,g);
#ifdef MPC_RESAMPLE_TRIAL
    resample_ui_paint(p,g);
#endif
#ifdef MPC_MIXER_LIVE
    struct mixer_control *control = mixer_session_control(mixer_ui_session);
    if (mixer_control_active(control) && !mixer_ui_blocked()) {
        struct mixer_view_state view;
        const struct resample_painter painter = {g,mixer_paint_rect,mixer_paint_text};
        mixer_control_view(control,now_ms(),&view);
        view.fx_illustrated=music_fx_view();
        view.sequence_muted=(unsigned)!!seqmute_badge_active();
        if(mixer_quick_surface>=0)mixer_view_quick_overlay(&view,&painter);
        else mixer_view_paint(&view,&painter);
#ifdef MPC_CHORDS
        /* Mixer is the last full-screen Sample overlay. Paint its Synth
         * Chords here, after the mixer, so the editor cannot cover it. */
        if(view.synth_page&&chords_scope()==1)chords_ui_paint(p,g);
#endif
    }
    unsigned tuner_host=atomic_load(&tuner_win);
    if (tuner_host && (tuner_host==2?tuner_synth_visible():note_native_sample_visible())) {
        const struct resample_painter tuner_painter = {g,mixer_paint_rect,mixer_paint_text};
        float hz=0;unsigned pad=128;char tag[MUSIC_NAME_BYTES+16]="Sample";
#ifdef MPC_SAMPLE_LIVE_TUNER
        unsigned st=sample_live_tuner_info(&hz,&pad)?2u:0u;
        if(pad<128)snprintf(tag,sizeof tag,"Sample %c%02u",'A'+(int)(pad/16),pad%16+1);
#else
        char sample_name[8]="";
        unsigned st=sample_tuner_info?sample_tuner_info(&hz,&pad,sample_name,sizeof sample_name):3u;
        if(st>=2&&pad<128)snprintf(tag,sizeof tag,"Sample %c%02u",'A'+(int)(pad/16),pad%16+1);
#endif
        unsigned selected_pad=128;char selected_name[MUSIC_NAME_BYTES]="";
        if(tuner_host==1&&note_native_pad_index(&selected_pad)&&selected_pad<128&&note_native_current(selected_name,sizeof selected_name))
            snprintf(tag,sizeof tag,"%c%02u  %s",'A'+selected_pad/16,selected_pad%16+1,selected_name);
        static const char*const pc_name[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        char hint[40];
        if(tuner_msg_note>=0&&now_ms()<tuner_msg_until)snprintf(hint,sizeof hint,"Orig: %s",pc_name[tuner_msg_note]);
        else if(tuner_msg_note==-2&&now_ms()<tuner_msg_until)snprintf(hint,sizeof hint,"Cannot set");
        else if(tuner_msg_note==-3&&now_ms()<tuner_msg_until)snprintf(hint,sizeof hint,"No pitch");
        else if(tuner_msg_note==-4&&now_ms()<tuner_msg_until)snprintf(hint,sizeof hint,"Checking...");
        else snprintf(hint,sizeof hint,"Orig note");
#ifdef MPC_SAMPLE_LIVE_TUNER
        if(tuner_host==2){snprintf(tag,sizeof tag,"Synth");hint[0]=0;}
        if(atomic_load(&tuner_key_mode)){
            unsigned frames=0;int key=sample_live_tuner_key(&frames);
            mixer_view_sample_key(&tuner_painter,tag,key,frames);
        }else
#endif
        mixer_view_tuner_ex(&tuner_painter,tag,st==2,hz,st==3?"No pitch found":tuner_host==2?"Play a note":"Play selected pad",hint);
    }
#endif
#ifdef MPC_STARTUP_SPLASH
    if(workflow_startup_loading())startup_splash_draw(base,g);
#ifdef MPC_STARTUP_METRICS
    am_startup_mark(AM_START_PAINT);
    if(!workflow_startup_loading())am_startup_mark(AM_START_UI_READY);
#endif
#endif
#ifdef MPC_POWER_BUTTON
    power_control_paint(p,g);
#endif
#ifdef MPC_MIXER_LIVE
    if(!atomic_load(&mixer_quick_route))
#endif
    {
#ifdef MPC_CHORDS
        if(!chords_ui_repeat_paint(g))
#endif
        music_ui_repeat_toolbar_paint(g);
    }
    start_timer();
}
static void music_project_paint(void *p,void *g)
{
    if (!ui_known) { ui_thread=pthread_self(); ui_known=1; }
    if (!on_ui()) return;
    music_ui_project(p,g);
#ifdef MPC_STARTUP_METRICS
    am_startup_mark(AM_START_PAINT);
    if(!workflow_startup_loading())am_startup_mark(AM_START_UI_READY);
#endif
#ifdef MPC_POWER_BUTTON
    power_control_paint(p,g);
#endif
    start_timer();
}
void rear_ui_wake(void){if(!ui_known){ui_thread=pthread_self();ui_known=1;}if(on_ui())start_timer();}
static void music_tab_paint(void *p,void *g)
{
    if (!ui_known) { ui_thread=pthread_self(); ui_known=1; }
    if (on_ui()) music_ui_tab(p,g);
}
static void step_paint(void *p,void *g)
{
    if (!ui_known) {ui_thread=pthread_self();ui_known=1;}
    if (!on_ui()) return;
    step_native_paint(p,g);
#ifdef MPC_MIXER_LIVE
    if(mixer_quick_surface==3)phone_native_quick_paint(g);
#endif
#ifdef MPC_POWER_BUTTON
    power_control_paint(p,g);
#endif
    start_timer();
}
static void step_dtor(void *p)
{ step_native_destroyed(p);ORIG(H_STEP_DTOR,void(*)(void*))(p); }
static void workflow_files(void*p,void*g){
 if(!ui_known){ui_thread=pthread_self();ui_known=1;}if(on_ui()){workflow_files_paint(p,g);
#ifdef MPC_POWER_BUTTON
 power_control_paint(p,g);
#endif
 start_timer();}
}
static void workflow_copy(void*p,void*g){
 if(!ui_known){ui_thread=pthread_self();ui_known=1;}if(on_ui()){workflow_copy_paint(p,g);
#ifdef MPC_POWER_BUTTON
 power_control_paint(p,g);
#endif
 start_timer();}
}
static void files_dtor(void*p){workflow_destroyed(p);ORIG(H_FILES_DTOR,void(*)(void*))(p);}
static void*files_ctor(void*p,void*services){void*r=ORIG(H_FILES_CTOR,void*(*)(void*,void*))(p,services);workflow_registry_bind(services);workflow_files_constructed(p);return r;}
static void master_volume_ctor(void*p,void*parameter,void*control){ORIG(H_MASTER_VOLUME_CTOR,void(*)(void*,void*,void*))(p,parameter,control);workflow_master_volume_bind(parameter,control);}
static void file_preview(void*p,const int*mode,const void*file){if(mode&&workflow_preview_prepare(p,*mode))ORIG(H_FILE_PREVIEW,void(*)(void*,const int*,const void*))(p,mode,file);}
static int sample_file_copy(const uint64_t*source,const uint64_t*destination){
 uintptr_t caller=(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));
 return sample_load_copy_trace(base,caller,source,destination,ORIG(H_SAMPLE_FILE_COPY,sample_file_copy_fn));
}
static void private_preview_worker(void*payload){
 if(workflow_preview_worker(payload)){ORIG(H_PRIVATE_PREVIEW_WORKER,void(*)(void*))(payload);workflow_preview_played(payload);}
 else{
  /*20bd5d0 normally releases this ref at20bd69c. A cancelled queued play
   * must release exactly once too, without setting playing=true. */
  void*reference=FIELD(payload,0,void*);
  __atomic_fetch_sub((unsigned*)((char*)reference+8),1,__ATOMIC_RELEASE);
 }
}
static void copy_dtor(void*p){workflow_destroyed(p);ORIG(H_COPY_DTOR,void(*)(void*))(p);}
static void copy_context_ctor(void*p,void*a,void*b,void*c){ORIG(H_COPY_CONTEXT_CTOR,void(*)(void*,void*,void*,void*))(p,a,b,c);workflow_copy_context(p,a);
#ifdef MPC_REAR_ROUTING
    rear_native_bind(p,a);
#endif
#ifdef MPC_RESAMPLE_TRIAL
    resample_ui_bind(p);
#endif
#ifdef MPC_MIXER_AUTOBIND
    mixer_sources_bind(base,p);
#endif
}
static void copy_context_dtor(void*p){
#ifdef MPC_REAR_ROUTING
    rear_native_dead(p);
#endif
#ifdef MPC_MIXER_AUTOBIND
    mixer_sources_stop(p);
#endif
#ifdef MPC_RESAMPLE_TRIAL
    resample_ui_context_dead(p);
#endif
    workflow_copy_context_dead(p);ORIG(H_COPY_CONTEXT_DTOR,void(*)(void*))(p);}
static void now_tick(void *p)
{ ORIG(H_NOW_TICK,void(*)(void*))(p);step_native_clock(p);
  music_ui_transport_tick();
}
static void audition_ctor(void*p,void*a,void*b,void*c){ORIG(H_AUDITION_CTOR,void(*)(void*,void*,void*,void*))(p,a,b,c);step_native_audition_created(p);}
static void bank_ctor(void *p,void *a,void *b,void *c,void *d,void *e,void *f,void *g)
{
    ORIG(H_BANK_CTOR,void(*)(void*,void*,void*,void*,void*,void*,void*,void*))(p,a,b,c,d,e,f,g);
    step_native_bank_created(p);
}
static void bank_dtor(void *p)
{step_native_bank_destroyed(p);ORIG(H_BANK_DTOR,void(*)(void*))(p);}
static int sixteen_refresh(void *p,unsigned pad)
{
    void *properties=FIELD(p,0xe8,void*);
    if (properties && (FIELD(properties,0x2f8,unsigned char)&1)
        && FIELD(properties,0x88,int)==1) {
        int replace;
        uint64_t light=music_pad_light(music_published(),pad,FIELD(properties,0x228,int),&replace);
        if (replace) {
            /* Enter through the existing SixteenLevelLighting layer. Other
             * layers (press feedback, mute, Step Edit) retain native priority.
             * This is only called by native lighting refresh, never UI polling. */
            FN(0x1a3ffb0,void(*)(void*,unsigned,uint64_t))(FIELD(p,0x38,void*),pad,light);
            return 1;
        }
    }
    return ORIG(H_SIXTEEN_REFRESH,int(*)(void*,unsigned))(p,pad);
}
static int chop_refresh(void *p,unsigned pad)
{
    /* Native Slice lighting stays intact. Mode state is sampled by the UI
     * owner even when native refresh skips this layer on exit. */
    return ORIG(H_CHOP_REFRESH,int(*)(void*,unsigned))(p,pad);
}
static void *sixteen_ctor(void *p,void *a,void *b,void *properties)
{
    void *result=ORIG(H_SIXTEEN_CTOR,void*(*)(void*,void*,void*,void*))(p,a,b,properties);
    music_lighting_created(p);
    return result;
}
static void sixteen_dtor(void *p)
{
    music_lighting_destroyed(p);
    ORIG(H_SIXTEEN_DTOR,void(*)(void*))(p);
}
static void sixteen_process(void *properties,int pad,void *event)
{
    if(batch_event_preview_override(properties,event))return;
    ORIG(H_SIXTEEN_PROCESS,void(*)(void*,int,void*))(properties,pad,event);
    int original_pad=FIELD(properties,0x228,int),pitch=0;
    /* Transpose16 and the Degrees layout replace native's chromatic pitch.
     * DSP reads one atomic snapshot: no allocation, file I/O or mutex. */
    if (FIELD(properties,0x88,int)==1 && pad>=0 &&
        music_layout_pad_pitch(music_published(),(unsigned)(pad%16),original_pad,&pitch))
        FN(0x27e4400,void(*)(void*,int,int,int))((char*)event+0x14,0,0,pitch);
}
static void music_save_base(void *p,void *a)
{ music_archive_save(p,a,ORIG(H_MUSIC_SAVE,void(*)(void*,void*))); }
static void music_save_mixer(void *p,void *a)
{
#ifdef MPC_MIXER_ARCHIVE
    mixer_archive_save(p,a,music_save_base);
#else
    music_save_base(p,a);
#endif
}
static void music_save_instruments(void *p,void *a)
{
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
    am_synth_archive_save(p,a,music_save_mixer);
#else
    music_save_mixer(p,a);
#endif
}
static void music_save(void*p,void*a){
#ifdef MPC_PATTERN_TOOLS_TRIAL
    pt_archive_save(p,a,music_save_instruments);
#else
    music_save_instruments(p,a);
#endif
}
static void music_load_base(void *p,void *a)
{ music_archive_load(p,a,ORIG(H_MUSIC_LOAD,void(*)(void*,void*))); }
static void music_load_mixer(void *p,void *a)
{
#ifdef MPC_REAR_ROUTING
    rear_native_project_changed();
#endif
#ifdef MPC_MIXER_LIVE
    mixer_project_changing();
#endif
#ifdef MPC_RESAMPLE_TRIAL
    resample_ui_project_changing();
#endif
#ifdef MPC_MIXER_ARCHIVE
    mixer_archive_load(p,a,music_load_base);
#else
    music_load_base(p,a);
#endif
}
static void music_load_instruments(void *p,void *a)
{
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
    am_synth_owned_reset();
    am_synth_archive_load(p,a,music_load_mixer);
#else
    music_load_mixer(p,a);
#endif
}
static void music_load(void*p,void*a){
#ifdef MPC_PATTERN_TOOLS_TRIAL
    pt_archive_load(p,a,music_load_instruments);
#else
    music_load_instruments(p,a);
#endif
}
static int music_read_base(void *p,void *j)
{ return music_archive_read(p,j,ORIG(H_MUSIC_READ,int(*)(void*,void*))); }
static int music_read_mixer(void *p,void *j)
{
#ifdef MPC_REAR_ROUTING
    rear_native_project_changed();
#endif
#ifdef MPC_MIXER_LIVE
    mixer_project_changing();
#endif
#ifdef MPC_RESAMPLE_TRIAL
    resample_ui_project_changing();
#endif
#ifdef MPC_MIXER_ARCHIVE
    int result=mixer_archive_read(p,j,music_read_base);
#else
    int result=music_read_base(p,j);
#endif
    if (result) step_native_project_changed();
    return result;
}
static int music_read_instruments(void *p,void *j)
{
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
    am_synth_owned_reset();
    return am_synth_archive_read(p,j,music_read_mixer);
#else
    return music_read_mixer(p,j);
#endif
}
static int music_read(void*p,void*j){
 atomic_store(&native_count_project_changed,1);
#ifdef MPC_PATTERN_TOOLS_TRIAL
    return pt_archive_read(p,j,music_read_instruments);
#else
    return music_read_instruments(p,j);
#endif
}
static void music_key(void *p,void *a,const void *pair)
{ music_archive_key(p,a,pair,ORIG(H_MUSIC_KEY,void(*)(void*,void*,const void*))); }
static void new_project(void *p,int *choice)
{
 atomic_store(&native_count_project_changed,1);
    int confirmed=choice && *choice==1;
#ifdef MPC_REAR_ROUTING
    if(confirmed){rear_native_project_changed();rear_settings_reset();}
#endif
#ifdef MPC_MIXER_LIVE
    if(confirmed)mixer_project_changing();
#endif
#ifdef MPC_RESAMPLE_TRIAL
    if(confirmed)resample_ui_project_changing();
#endif
    if (confirmed) step_native_project_changed();
    ORIG(H_NEW_PROJECT,void(*)(void*,int*))(p,choice);
#ifdef MPC_EARLY_STARTUP
    if (confirmed) startup_project_changed();
#endif
    if (confirmed) {
        music_reset();
#ifdef MPC_PATTERN_TOOLS_TRIAL
        pt_reset();
#endif
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
        am_synth_owned_reset();
        am_synth_archive_reset();
#endif
#ifdef MPC_MIXER_ARCHIVE
        mixer_archive_reset();
#endif
    }
#ifdef MPC_PROJECT_RECOVERY
    if (confirmed) project_recovery_reset();
#endif
}

#include "pattern_phone_lifecycle.inc"

static void draw_text(void *g, const char *text, int y, int h, float height, uint32_t colour)
{
    uint64_t str = 0, font = 0;
    FN(0xf535c0,void(*)(uint64_t*,const char*))(&str,text);
    FN(0x1082810,void(*)(uint64_t*,int,float))(&font,0,height);
    FN(0x102dca0,void(*)(void*,const uint64_t*))(g,&font);
    FN(0x102d5e0,void(*)(void*,uint32_t))(g,colour);
    FN(0x10817b0,void(*)(void*,const uint64_t*,int,int,int,int,int,int,float))
        (g,&str,3,y,100,h,0x24,1,0.75f);
    FN(0x1070d60,void(*)(uint64_t*))(&font);
    FN(0xf0a290,void(*)(uint64_t*))(&str);
}

static void paint_mode(void *p, void *g, size_t editor_offset)
{
    activate(p,editor_offset);
    if (!editor || screen != p) return;
    draw_text(g,"Input (K1)",199,13,12.0f,0xffffffff);
    draw_text(g,atomic_load(&input_fault) ? "Encoder only" : state.enabled ? (state.numeric ? "Pads: 123" : "Pads: ABC") : "Encoder",
              214,20,15.0f,state.enabled ? 0xff00b8ff : 0xffffffff);
}
static void name_cursor_paint(void*p,void*g){
#ifdef MPC_SONG_UI
    /* TextEditor::paint is shared by all native naming dialogs. For a
     * Stems request, bind the very same encoder/pad bridge used by Sample
     * and Project names, rather than treating Export's parent as the editor. */
    if(on_ui()&&song_ui_stems_name_pending()&&valid_editor(p)
        &&(!editor||editor==p||!visible())){
        activate(p,0);
        if(editor==p){song_ui_stems_name_opened();song_ui_stems_input_mode(state.enabled);}
    }
#endif
    FN(0x1134ad0,void(*)(void*,void*))(p,g);
#ifdef MPC_SONG_UI
    if(on_ui()&&p==editor&&song_ui_stems_modal_visible())
        song_ui_stems_name_modal_attach(p);
#endif
    if(!on_ui()||p!=editor||!visible())return;
    int w=FIELD(p,0x28,int),h=FIELD(p,0x2c,int);
    if(!state.enabled
#ifdef MPC_SONG_UI
        &&!song_ui_stems_modal_visible()
#endif
        )return;
    if(w<24||w>320||h<12||h>100)return;
    float font_h=h*.86f;if(font_h<16.f)font_h=16.f;if(font_h>56.f)font_h=56.f;
    int width=w-14;
    int columns=(int)((float)width/(font_h*.47f));
    if(columns<1)columns=1;
    char display[PHONE_MAX_CHARS*4+8];
    uint64_t str=0,font=0;
    FN(0x1082810,void(*)(uint64_t*,int,float))(&font,0,font_h);
    for(;;){
        phone_view(&state,(size_t)columns,display,sizeof(display));
        FN(0xf535c0,void(*)(uint64_t*,const char*))(&str,display);
        float measured=FN(0x107c6f0,float(*)(const uint64_t*,const uint64_t*))(&font,&str);
        if(measured<=width-1||columns==1)break;
        FN(0xf0a290,void(*)(uint64_t*))(&str);
        --columns;
    }
    FN(0x102d5e0,void(*)(void*,uint32_t))(g,0xff000000);
    /* Own the complete field, including the stock caret's edge pixels.
     * Leaving a 3px rim exposed shows the blinking native caret next to our
     * stable insertion bar before the user has entered the first character. */
    FN(0x102e000,void(*)(void*,int,int,int,int))(g,0,0,w,h);
    FN(0x102dca0,void(*)(void*,const uint64_t*))(g,&font);FN(0x102d5e0,void(*)(void*,uint32_t))(g,0xffffffff);
    FN(0x10817b0,void(*)(void*,const uint64_t*,int,int,int,int,int,int,float))(g,&str,7,2,w-14,h-4,0x21,1,1.f);
    FN(0x1070d60,void(*)(uint64_t*))(&font);FN(0xf0a290,void(*)(uint64_t*))(&str);
}
/* Native SongScreen refuses entry while the transport runs. A retained Arrange
 * owns its existing transport/session, so Sample -> Song must be allowed through
 * this gate as well as through our navigation request. Ordinary Song keeps the
 * stock check; the r32a Mixer return window remains supported. */
static int song_can_enter(void *self)
{
#if defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
    (void)self;return 1; /* Song is the Arrange screen, including during playback. */
#endif
    if(now_ms()<atomic_load(&song_enter_until)){fprintf(stderr,"SONG_ENTER allowed while playing (Mixer return)\n");return 1;}
    return FN(0x1523ec0,int(*)(void*))(self)&0xff;
}
static int install_song_enter(void){
    uintptr_t*slot=(uintptr_t*)(base+0x6d8d060);
    if(*slot!=base+0x1523ec0){fprintf(stderr,"SONG_ENTER slot mismatch\n");return 0;}
    void*page=(void*)((uintptr_t)slot&~(uintptr_t)4095);
    if(mprotect(page,4096,PROT_READ|PROT_WRITE))return 0;
    *slot=(uintptr_t)song_can_enter;
    if(mprotect(page,4096,PROT_READ))_exit(121);
    atomic_store(&song_enter_hooked,1);return 1;
}
static int install_name_cursor(void){
    uintptr_t*slot=(uintptr_t*)(base+0x6e18e20+0xd8);
    if(*slot!=base+0x1134ad0)return 0;
    void*page=(void*)((uintptr_t)slot&~(uintptr_t)4095);
    if(mprotect(page,4096,PROT_READ|PROT_WRITE))return 0;
    *slot=(uintptr_t)name_cursor_paint;
    if(mprotect(page,4096,PROT_READ))_exit(121);
    return 1;
}

static void sample_paint(void *p,void *g)
{
#ifdef MPC_MIXER_LIVE
    /* Complete a deferred navigation before the first Sample frame is
     * composed; the Mixer overlay belongs in that same frame. */
    if(mixer_open_after&&mixer_ui_session){
#ifdef MPC_COMPRESSOR
        compressor_ui_tick();
#endif
        if(mixer_session_status(mixer_ui_session)==1&&!mixer_ui_blocked()){
            mixer_open_from_entry(mixer_session_control(mixer_ui_session));
            mixer_publish_route();
        }
    }
#endif

    ORIG(H_SAMPLE_PAINT,void(*)(void*,void*))(p,g);
    paint_mode(p,g,0xa10);
#ifdef MPC_PROJECT_RECOVERY
    project_recovery_save_paint(base,p,g);
#endif
}
static void project_paint(void *p,void *g)
{
    ORIG(H_PROJECT_PAINT,void(*)(void*,void*))(p,g);
    paint_mode(p,g,0x9f8);
#ifdef MPC_PROJECT_RECOVERY
    project_recovery_save_paint(base,p,g);
#endif
}

static int before_native(void *p)
{
    if (internal || !on_ui() || editor != p || !visible()) return 0;
    if (state.pending) {
        phone_native_boundary(&state);
        ++internal; set_cursor(); --internal;
    } else if (!read_native()) {
        phone_enable(&state,0); queue_failed(); lights(); repaint();
        return 0;
    }
    return 1;
}
static void after_native(int boundary)
{
    if (boundary && editor && !read_native()) {
        phone_enable(&state,0); queue_failed(); lights(); repaint(); note("NATIVE_TEXT_NOT_SUPPORTED");
    }
}

/* Preserve argument registers and call the original exactly once. Wrapping the
 * complete native action, rather than only its inner setText call, keeps cursor
 * movement and character selection in the same order as stock. */
#define WRAP1(name,id) static void name(void *p,int a) { \
    int b=a ? before_native(p) : 0; ++internal; ORIG(id,void(*)(void*,int))(p,a); \
    --internal; after_native(b); }
WRAP1(char_increment,H_CHAR_INCREMENT)
WRAP1(plus_action,H_PLUS)
WRAP1(minus_action,H_MINUS)
WRAP1(scroll_action,H_SCROLL)
WRAP1(right_action,H_RIGHT)
#define WRAP0(name,id) static void name(void *p) { \
    int b=before_native(p); ++internal; ORIG(id,void(*)(void*))(p); \
    --internal; after_native(b); }
/* Shift+Erase empties the whole text in every pad-input window (Search does the same). */
static void clear_all_text(void)
{
    ++internal;phone_move(&state,(int)state.length);while(state.length&&phone_delete(&state,0));--internal;
    write_native();repaint();note("PADS_CLEAR");
}
WRAP0(clear_action,H_CLEAR)
static void erase_action(void *p)
{
#ifdef MPC_SONG_UI
    /* The synthetic B2 that opens Song naming can reach the new editor
     * after its first paint. Physical B2 is handled in buttons_ui. */
    if(valid_editor(p)&&(song_ui_stems_name_pending()||
       (p==editor&&song_ui_stems_modal_visible())))return;
#endif
    int boundary=before_native(p);
    ++internal;
    ORIG(H_ERASE,void(*)(void*))(p);
    --internal;
    after_native(boundary);
}
static void case_change(void *p,int a)
{
    int b=before_native(p); ++internal;
    ORIG(H_CASE,void(*)(void*,int))(p,a);
    --internal; after_native(b);
}
static void move_action(void *p,int a,int restore_case)
{
    int b=before_native(p); ++internal;
    ORIG(H_MOVE,void(*)(void*,int,int))(p,a,restore_case);
    --internal; after_native(b);
}

static void rebuild(void *p)
{
    ORIG(H_REBUILD,void(*)(void*))(p);
    if (!internal && on_ui() && p == editor) {
        state.pending = 0;
        if (!read_native()) { phone_enable(&state,0); queue_failed(); lights(); }
    }
}

static void editor_dtor(void *p)
{
    if ((uintptr_t)p == atomic_load(&editor_identity)) {
        if (on_ui()) stop();
        else {
            atomic_store(&naming_active,0); atomic_store(&requested_pads,0);
            atomic_fetch_add(&generation,1); atomic_store(&editor_identity,0);
            atomic_store(&editor_destroyed,1);
        }
    }
    ORIG(H_DTOR,void(*)(void*))(p);
}
static void editor_delete(void *p)
{
    if ((uintptr_t)p == atomic_load(&editor_identity)) {
        if (on_ui()) stop();
        else {
            atomic_store(&naming_active,0); atomic_store(&requested_pads,0);
            atomic_fetch_add(&generation,1); atomic_store(&editor_identity,0);
            atomic_store(&editor_destroyed,1);
        }
    }
    ORIG(H_DELETE,void(*)(void*))(p);
}

static void controller_ui(void *event,uint64_t route)
{
#ifdef MPC_POWER_BUTTON
    if(power_control_question_active())return;
#endif
    unsigned cc = FIELD(event,8,unsigned char), value = FIELD(event,9,unsigned char);
#ifdef MPC_PROJECT_RECOVERY
    if(on_ui()&&cc==0x12&&project_recovery_save_k3_external(base,screen)){
        /* Save windows are SD-only: any K3 movement means "fully right". */
        FIELD(event,9,unsigned char)=127;
        forward_controller(event);
        project_recovery_save_external(base,screen);
        return;
    }
    if(on_ui()&&project_recovery_save_control(base,screen,cc))return;
#endif
#ifdef MPC_SONG_UI
    if(cc==0x12&&song_ui_stems_modal_visible()&&song_ui_owns(PHONE_CONTROLLER,cc,0,1))return;
#endif
    if (on_ui() && editor && visible()) {
        if (cc == 0x10) {
            before_native(editor);
            int enable = value >= 64;
            if (atomic_load(&input_fault)) enable = 0;
            if (enable != state.enabled) {
                if (!read_native()) { enable = 0; queue_failed(); }
                name_input_mode(enable);
#ifdef MPC_SONG_UI
                song_ui_stems_input_mode(state.enabled);
#endif
                lights(); repaint();
                note(enable ? "PADS_ON" : "PADS_OFF");
                if (enable && !atomic_load(&sender)) note("RGB_SENDER_NOT_CAPTURED");
            }
            return; /* The previously unused K1 selects the input method. */
        }
        if (cc == 0x64 && state.enabled) {
            phone_move(&state,value>64?(int)value-128:(int)value);
            ++internal;set_cursor();--internal;repaint();return;
        }
        if (cc == 0x64) before_native(editor);
        /* A visible native name editor owns every remaining controller.
         * Its parent Sample/Song editor can still be active behind the modal;
         * do not let that background handler consume Encoder DATA. */
        forward_controller(event);
#ifdef MPC_PROJECT_RECOVERY
        if(cc==0x11||cc==0x12)project_recovery_save_external(base,screen);
#endif
        if(cc==0x64)after_native(1);
        return;
    }
#ifdef MPC_REAR_ROUTING
    if(on_ui()&&rear_ui_control(event))return;
#endif
#ifdef MPC_COMPRESSOR
    if(on_ui()&&compressor_ui_owns(PHONE_CONTROLLER,cc)&&compressor_ui_control(event,compressor_ui_ticket()))return;
#endif
#ifdef MPC_CHORDS
    if(on_ui()&&chords_ui_control(event))return;
#endif
    if (on_ui() && step_native_owns(cc) && step_native_control(event,route)) return;
    if (on_ui() && (music_ui_control(event) || note_native_control(event))) return;
    forward_controller(event);
#ifdef MPC_PROJECT_RECOVERY
    if(on_ui()&&(cc==0x11||cc==0x12))project_recovery_save_external(base,screen);
#endif
    if (cc == 0x64 && on_ui() && editor && visible()) after_native(1);
}

static int repeat_buttons_ui_at(void *event,int captured,unsigned shift)
{
    /* Note Repeat owns B1-B3 before recorder, Sample and Chords handlers.
     * Keep native forwarding paired even if Repeat is released first. */
    unsigned repeat_code=FIELD(event,8,unsigned char),repeat_down=FIELD(event,9,unsigned char)!=0;
    if(!atomic_load(&naming_active)&&on_ui()&&(captured?
        music_ui_repeat_button_at(repeat_code,(int)repeat_down,1,shift):
        music_ui_repeat_button(repeat_code,(int)repeat_down))){
        /* The picker publishes the selected native rate directly (or at the
         * popup's first paint). Forwarding this physical B event would select
         * a different native division or lose a captured Shift on FIFO delay. */
        return 1;
    }
    return 0;
}
static int repeat_buttons_ui(void *event){return repeat_buttons_ui_at(event,0,0);}

static void buttons_ui(void *event,uint64_t route)
{
    if(repeat_buttons_ui(event))return;
#ifdef MPC_POWER_BUTTON
    if(power_control_question_active()&&FIELD(event,9,unsigned char))return;
#endif
#ifdef MPC_SONG_UI
    if(on_ui())song_name_bind();
#endif
#ifdef MPC_PROJECT_RECOVERY
    if(on_ui()&&project_recovery_save_button(base,screen,event))return;
#endif
    int naming=on_ui()&&editor&&visible();
#ifdef MPC_REAR_ROUTING
    if(!naming&&on_ui()&&rear_ui_button(event))return;
#endif
    unsigned code=FIELD(event,8,unsigned char),down=FIELD(event,9,unsigned char)!=0;
#ifdef MPC_SONG_UI
    int export_name_cancel=naming&&down&&code==0x0c&&song_ui_stems_modal_visible();
    if(naming)song_ui_stems_name_button(code,(int)down);
#endif
    if(naming&&(code==0x09
#ifdef MPC_SONG_UI
       ||(code==0x0d&&song_ui_stems_modal_visible())
#endif
       )){
        /* Erase deletes in both input modes: before the cursor with pads, the
         * selected character with the encoder. Both edges are consumed. */
        if(down&&state.enabled&&(state.shift||atomic_load(&native_buttons_down[0x31]))){clear_all_text();return;}
        if(down&&(state.enabled||read_native())){
            ++internal;phone_delete(&state,!state.enabled&&state.cursor<state.length);--internal;
            write_native();repaint();
        }
        return;
    }
    if(naming&&state.enabled&&(code==0x36||code==0x37)){
        /* Pads input has one insertion cursor. Native +/- edit their own
         * character-picker cache; mixing that cache with pad/encoder moves
         * can reset the position or replace text. Consume both edges here. */
        if(down){phone_move(&state,code==0x36?1:-1);++internal;set_cursor();--internal;repaint();}
        return;
    }
#ifdef MPC_COMPRESSOR
    if(!naming&&on_ui()&&compressor_ui_owns(PHONE_BUTTON,code)&&compressor_ui_button(event,compressor_ui_ticket()))return;
#endif
#ifdef MPC_CHORDS
    if(!naming&&on_ui()&&chords_ui_button(event))return;
#endif
    if (!naming && on_ui() && step_native_active() && step_native_button(event,route)==1) return;
    if (!naming && on_ui() && note_native_button(event)) return;
    if (!naming && on_ui() && music_ui_button(event)) return;
    int shift_event=FIELD(event,8,unsigned char)==0x31;
    if(naming&&shift_event)state.shift=FIELD(event,9,unsigned char)!=0;
    int boundary = naming && (FIELD(event,9,unsigned char) || shift_event);
    if (boundary && !(shift_event&&state.enabled)) before_native(editor);
    int keep_pad_text=naming&&shift_event&&state.enabled;
    struct phone_input saved_text;
    if(keep_pad_text)saved_text=state;
    forward_buttons(event);
#ifdef MPC_SONG_UI
    if(export_name_cancel){
        /* SongExport keeps its embedded editor alive after Cancel. Retire the
         * phone session before any post-action read of the hidden editor.
         * Reopening the same object must run activate's normal input setup. */
        if(editor)stop();else song_ui_stems_name_closed();
        return;
    }
    if(shift_event&&!down)song_ui_stems_shift_up_forwarded();
#endif
    /* Native Shift also changes naming cursor/case presentation. Rebuild
     * the glyph model from the exact text after BOTH edges, then restore
     * the pad keyboard's cursor. Never run Sample/Lights actions over a
     * visible naming modal. */
    if(naming&&shift_event&&editor&&visible()){
        /* Pad text is authoritative while this keyboard is enabled.
         * Native Shift must not replace it with its character-picker cache. */
        if(keep_pad_text){state=saved_text;write_native();}
        else {++internal;ORIG(H_REBUILD,void(*)(void*))(editor);set_cursor();--internal;}
        repaint();
    }
    if (!naming && on_ui()) { note_native_tick(); music_ui_tick();step_native_tick(); }
    if (boundary && on_ui() && editor && visible()) after_native(1);
}

static void queue_failed(void)
{
#ifdef MPC_REAR_ROUTING
    rear_ui_fault();
#endif
#ifdef MPC_MIXER_LIVE
    if (mixer_capture_route()) mixer_fail_input();
#endif
#ifdef MPC_RESAMPLE_TRIAL
    resample_ui_fault();
#endif
    step_native_queue_fault();workflow_fault();
    atomic_store(&requested_pads,0);
    atomic_store(&input_fault,1);
}

static int queue_native(void *native,unsigned kind)
{
    struct phone_event e = {0};
    e.kind = kind; e.generation = atomic_load(&generation); e.when_ms = now_ms();
    if(kind==PHONE_CONTROLLER)e.down=atomic_load(&native_shift_requested);
    e.step_ticket=step_native_ticket();e.workflow_ticket=workflow_ticket();
    memcpy(e.native,native,sizeof(e.native));
    /* Ownership is numeric producer state. If a queued root-note movement
     * outlives Tune, drop it rather than applying it to the native pitch. */
    int naming=atomic_load(&naming_active)!=0;
    if (kind==PHONE_CONTROLLER&&!naming) {
        unsigned cc=FIELD(native,8,unsigned char);
        e.pad=(unsigned)note_native_owns(cc) | (music_ui_owns(cc) ? 2u : 0u);
        if (!atomic_load(&naming_active) && step_native_owns(cc)) e.pad|=4u;
    }
    if (!naming&&kind==PHONE_BUTTON && music_ui_button_owns(FIELD(native,8,unsigned char))) e.pad=2u;
    if (!naming&&kind==PHONE_BUTTON && step_native_button_owns(FIELD(native,8,unsigned char))) e.pad|=4u;
    if(!naming&&workflow_owns(kind,FIELD(native,8,unsigned char)))e.pad|=8u;
#ifdef MPC_RESAMPLE_TRIAL
    if(!naming&&resample_ui_owns(kind,FIELD(native,8,unsigned char))){e.pad=16u;e.workflow_ticket=resample_ui_ticket();}
#endif
#ifdef MPC_CHORDS
    if(!naming&&kind==PHONE_BUTTON)chords_ui_button_input(FIELD(native,8,unsigned char),FIELD(native,9,unsigned char)!=0);
    if(!naming&&(chords_scope()==1||!(e.pad&24u))&&
       ((kind==PHONE_CONTROLLER&&chords_ui_owns(FIELD(native,8,unsigned char)))||
        (kind==PHONE_BUTTON&&chords_ui_button_owns(FIELD(native,8,unsigned char)))))e.pad=32u;
#endif
#ifdef MPC_COMPRESSOR
    if(!naming&&e.pad!=32u&&compressor_ui_owns(kind,FIELD(native,8,unsigned char))){e.pad=64u;e.workflow_ticket=compressor_ui_ticket();}
#endif
#ifdef MPC_REAR_ROUTING
    if(!naming&&e.pad!=32u&&rear_ui_owns(kind,FIELD(native,8,unsigned char))){
        e.pad=128u;
        if(kind==PHONE_CONTROLLER)e.down=music_ui_shift_active();
    }
#endif
#ifdef MPC_SONG_UI
    int song_shift=atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31]);
    if(!naming&&e.pad!=32u&&song_ui_owns(kind,FIELD(native,8,unsigned char),song_shift,kind!=PHONE_BUTTON||FIELD(native,9,unsigned char)!=0)){
        e.pad=256u;
        e.down=song_shift;
        e.workflow_ticket=song_ui_ticket();
    }
#endif
    if (phone_events_push(&e)) return 1;
    queue_failed();
    if (e.pad) return 1;
    return 0;
}

static int forward_main_volume(void*event)
{
    if(FIELD(event,8,unsigned char)!=0x13)return 0;
    forward_controller(event);return 1;
}
static int forward_knob_fx(void *event){
 unsigned cc=FIELD(event,8,unsigned char);
 if(cc<0x10||cc>0x12||!music_ui_knob_fx_active())return 0;
 /* A stock FX page can remain enabled behind Step Edit or MIDI Tools.
  * Its fast path must not steal controls from the visible custom owner. */
 if(step_native_owns(cc)||music_ui_owns(cc))return 0;
#ifdef MPC_SONG_UI
 if(song_ui_owns(PHONE_CONTROLLER,cc,0,1))return 0;
#endif
 forward_controller(event);return 1;
}
static void close_background_knob_fx(void *event,unsigned owned){
 unsigned code=FIELD(event,8,unsigned char);
 if(!FIELD(event,9,unsigned char)||!music_ui_knob_fx_active()||
    !(((owned&4u)&&code==0)||((owned&2u)&&code==0x0d)))return;
 /* Match the existing Mixer handoff: the native overlay paints after the
  * parent, so merely taking its knobs would still obscure our footer. */
 _Alignas(8) unsigned char native[16];memcpy(native,event,16);
 native[8]=0;native[9]=1;forward_buttons(native);native[9]=0;forward_buttons(native);
}
static unsigned char controller_template[16];static _Atomic int controller_template_ready;
static void controller(void *event)
{
#ifdef MPC_CHORDS
    if(chords_active()&&chords_scope()==1&&chords_ui_owns(FIELD(event,8,unsigned char))&&!atomic_load(&naming_active)){queue_native(event,PHONE_CONTROLLER);return;}
#endif

    if(FIELD(event,8,unsigned char)==0x13&&am_mpc_mix_volume)am_mpc_mix_volume(FIELD(event,9,unsigned char));
#ifdef MPC_POWER_BUTTON
    if(power_control_question_active()){forward_controller(event);return;}
#endif
    {unsigned cc0=FIELD(event,8,unsigned char);
     if(!atomic_load(&controller_template_ready)&&(cc0==0x10||cc0==0x11||cc0==0x12||cc0==0x14||cc0==0x64)){memcpy(controller_template,event,16);atomic_store(&controller_template_ready,1);}}
#ifdef MPC_CHORDS
    { static _Atomic unsigned raw_reports;
      unsigned cc=FIELD(event,8,unsigned char),v=FIELD(event,9,unsigned char);
      if(cc>=0x10&&cc<=0x12&&atomic_fetch_add(&raw_reports,1)<1024)
          fprintf(stderr,"TAKEOVER RAW t=%llu cc=%u value=%u queued=%u replay=%u\n",
              (unsigned long long)now_ms(),cc,v,phone_events_pending(),atomic_load(&ui_dispatching));
    }
#endif
    /* Physical Main Volume is global, including custom search/Batch views.
     * Never queue it behind modal ownership or discard it on a new ticket. */
    if(forward_main_volume(event))return;
    if(!phone_events_pending()&&!atomic_load(&ui_dispatching)&&forward_knob_fx(event))return;
#ifdef MPC_KNOB_RESET
    int reset_sample_fader=0;
#ifdef MPC_MULTI_INPUT_STAGE3
    reset_sample_fader=FIELD(event,8,unsigned char)==0x14&&(knob_reset_ticket()&2)&&sample_record_ui_active();
#endif
    if(!atomic_load(&naming_active)&&(knob_reset_claim(FIELD(event,8,unsigned char))||reset_sample_fader)){
        struct phone_event e={0};e.kind=PHONE_KNOB_RESET;e.when_ms=now_ms();
        e.workflow_ticket=knob_reset_ticket();memcpy(e.native,event,sizeof(e.native));
        if(!phone_events_push(&e))queue_failed();
        return;
    }
#endif
#ifdef MPC_POWER_BUTTON
    if(power_control_busy())return;
#endif
    /* Observing Sample/Seq is not ownership of its native parameter knobs.
     * Keep native K1-K3 on the original input thread, without the UI timer's
     * 50ms batching or coalescing. Custom controls still cross to the UI.
     * An outstanding FIFO action is a barrier (page/Shift/ownership may
     * change there); never let a fresh movement overtake that action. */
    unsigned native_cc=FIELD(event,8,unsigned char);
#ifdef MPC_MIXER_LIVE
    uint64_t quick_ticket=0,mixer_ticket=mixer_capture_context(&quick_ticket);
    if (mixer_ticket && mixer_capture_cc(native_cc)) {
        struct phone_event e = {.kind=PHONE_MIXER_CC,.generation=mixer_ticket,.step_ticket=quick_ticket,
            .down=atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31])};
#ifdef MPC_KNOB_RESET
        e.workflow_ticket=knob_reset_ticket();
#endif
        memcpy(e.native,event,16);
        if (!phone_events_push(&e)) mixer_fail_input();
        return;
    }
#endif
    int custom_owned=atomic_load(&naming_active)||resample_running()||
        note_native_owns(native_cc)||music_ui_owns(native_cc)||
        step_native_owns(native_cc)||workflow_owns(PHONE_CONTROLLER,native_cc)
#ifdef MPC_REAR_ROUTING
        ||rear_ui_owns(PHONE_CONTROLLER,native_cc)
#endif
#ifdef MPC_CHORDS
        ||chords_ui_owns(native_cc)
#endif
#ifdef MPC_COMPRESSOR
        ||compressor_ui_owns(PHONE_CONTROLLER,native_cc)
#endif
#ifdef MPC_SONG_UI
        ||song_ui_owns(PHONE_CONTROLLER,native_cc,0,1)
#endif
        ;
    if(native_cc>=0x10&&native_cc<=0x12&&!custom_owned&&
       !phone_events_pending()&&!atomic_load(&ui_dispatching)){
        forward_controller(event);return;
    }
    if (custom_owned || atomic_load(&ui_dispatching) || atomic_load(&naming_active) || note_native_active() || music_ui_active() || step_native_active() || workflow_active() || resample_running() || phone_events_pending()
#ifdef MPC_COMPRESSOR
        ||compressor_ui_owns(PHONE_CONTROLLER,FIELD(event,8,unsigned char))
#endif
        ) {
        unsigned cc=FIELD(event,8,unsigned char), value=FIELD(event,9,unsigned char);
        /* Route keys immediately after K1 even if its UI event is still queued. */
        if (cc==0x10 && atomic_load(&naming_active))
            atomic_store(&requested_pads,value>=64 && !atomic_load(&input_fault));
        if (queue_native(event,PHONE_CONTROLLER)) return;
    }
    forward_controller(event);
}
/* MIDI controller -> native knob / data encoder: same replay as buttons, value in byte 9. */
void phone_native_inject_controller(unsigned code,unsigned value){
    unsigned char event[16]={0};
    if(code!=0x10&&code!=0x11&&code!=0x12&&code!=0x14&&code!=0x64)return;
    if(atomic_load(&controller_template_ready))memcpy(event,controller_template,16);
    event[8]=(unsigned char)code;event[9]=(unsigned char)(value&127);
    controller(event);
}

#ifdef MPC_MIXER_LIVE
/* Mixer entry (device request 07.11): PAD FX + KNOB FX together. While the
 * Mixer is ready and closed, the first of the two is held back for a short
 * window; the other one within it opens the Mixer and both releases are
 * swallowed. Otherwise the held press reaches the native app unchanged. */
#define MIXER_FX_COMBO_MS 250u
static pthread_mutex_t fx_combo_mutex=PTHREAD_MUTEX_INITIALIZER;
static unsigned char fx_combo_event[16];
static unsigned fx_combo_code=~0u,fx_combo_swallow;
static uint64_t fx_combo_ms;
static int mixer_fx_combo(void *event,unsigned code,unsigned down)
{
    unsigned bit=1u<<code;
    pthread_mutex_lock(&fx_combo_mutex);
    if(!down&&(fx_combo_swallow&bit)){fx_combo_swallow&=~bit;pthread_mutex_unlock(&fx_combo_mutex);return 1;}
    uint64_t route=atomic_load(&mixer_route);
    /* Ready apart from the screen: from Seq (or any page) the entry first
     * switches to Sample, then opens (device request 07.11). */
    unsigned reasons=atomic_load(&mixer_last_reasons);
    int ready=(route&MIXER_READY)||(reasons!=~0u&&!(reasons&~2u));
    if(down&&ready&&!(route&MIXER_OPEN)&&!atomic_load(&mixer_input_fault)){
        /* Partner held back, or already pressed and still held (slower hands:
         * its stock action is undone when the Mixer opens). */
        if(fx_combo_code==(code^1u)||(fx_combo_code==~0u&&atomic_load(&native_buttons_down[code^1u]))){
            int partner_native=fx_combo_code==~0u;
            fx_combo_code=~0u;fx_combo_swallow|=partner_native?bit:3u;pthread_mutex_unlock(&fx_combo_mutex);
            struct phone_event e={.kind=PHONE_MIXER_ENTRY,.pad=0xffu,.down=1,.generation=mixer_binding};
            e.when_ms=now_ms();memcpy(e.native,event,16);
            if(!phone_events_push(&e))mixer_fail_input();
            return 1;
        }
        if(fx_combo_code==~0u){memcpy(fx_combo_event,event,16);fx_combo_code=code;fx_combo_ms=now_ms();
            pthread_mutex_unlock(&fx_combo_mutex);return 1;}
    }
    if(!down&&fx_combo_code==code){
        /* Released before the partner: a normal native press. */
        unsigned char held[16];memcpy(held,fx_combo_event,16);fx_combo_code=~0u;
        pthread_mutex_unlock(&fx_combo_mutex);forward_buttons(held);return 0;
    }
    pthread_mutex_unlock(&fx_combo_mutex);
    return 0;
}
/* Am MOD FX mode: Pad FX opens Mixer/Assign, Shift+Pad FX performance;
 * Knob FX opens the chain, Shift+Knob FX the Quick drawer. */
unsigned music_fx_mode_active(void) __attribute__((weak));
extern unsigned music_pad_colour_source(void) __attribute__((weak));
extern int mixer_session_status(const struct mixer_session*) __attribute__((weak));
extern struct mixer_control*mixer_session_control(struct mixer_session*) __attribute__((weak));
/* Sample window: colour of the Mixer track the pad is assigned to (0 = use the pad colour). UI thread. */
uint32_t music_pad_track_rgb(unsigned pad)
{
    if(!music_pad_colour_source||!music_pad_colour_source()||!music_pad_lighting_mode())return 0;
    if(!music_fx_mode_active||music_fx_mode_active()!=1||!mixer_session_status||!mixer_session_control)return 0;
    if(atomic_load(&mixer_project_invalidated)||mixer_session_status(mixer_ui_session)!=1)return 0;
    struct mixer_view_state view={0};
    mixer_control_view(mixer_session_control(mixer_ui_session),0,&view);
    if(!view.project||pad>=MIXER_PADS)return 0;
    unsigned output=view.project->output[pad];
    if(output==0)return view.project->master.colour&0xffffffu; /* Master Direct: the Master colour */
    return output<=MIXER_TRACKS?view.project->track[output-1].colour&0xffffffu:0;
}
static int mixer_knob_entry(void *event,unsigned code,unsigned down)
{
    static _Atomic unsigned swallow;
    if(code>1)return 0;
    unsigned bit=1u<<code;
    if(!down)return (atomic_fetch_and(&swallow,~bit)&bit)!=0;
    /* In Am MOD, holding Pad FX never exposes the stock Knob FX action. */
    uint64_t route=atomic_load(&mixer_route);
    unsigned reasons=atomic_load(&mixer_last_reasons);
    int ready=(route&MIXER_READY)||(reasons!=~0u&&!(reasons&~2u));
    if((route&MIXER_OPEN)||(!code&&atomic_load(&mixer_quick_route)))return 0; /* owner handles close */
    int shifted=atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31]);
    if(!code&&shifted&&reasons==32u&&step_native_quick_available())ready=1;
    if(!ready||atomic_load(&mixer_input_fault)){atomic_fetch_or(&swallow,bit);return 1;}
    struct phone_event e={.kind=PHONE_MIXER_ENTRY,.pad=0xffu,.down=1,.generation=mixer_binding};
    e.when_ms=now_ms();memcpy(e.native,event,16);
    if(code==1)e.up=5; /* Pad FX: Mixer overview. */
    else if(shifted){e.up=2;e.midi[0]=(unsigned char)atomic_load(&mixer_quick_entry_surface);}
    else e.up=3; /* Full FX for the current channel; Shift retains the drawer. */
    if(!phone_events_push(&e)){mixer_fail_input();atomic_fetch_or(&swallow,bit);return 1;}
    atomic_fetch_or(&swallow,bit);
    return 1;
}
static void mixer_fx_combo_tick(void)
{
    unsigned char held[16];int release=0;
    pthread_mutex_lock(&fx_combo_mutex);
    if(fx_combo_code!=~0u&&now_ms()-fx_combo_ms>=MIXER_FX_COMBO_MS){memcpy(held,fx_combo_event,16);fx_combo_code=~0u;release=1;}
    pthread_mutex_unlock(&fx_combo_mutex);
    if(release)forward_buttons(held);
}
#endif
extern void input_fx_flush(void) __attribute__((weak));
/* ---- Sequence Pad Mutes -------------------------------------------------
 * Inside a Mute session (Mute held or its LED on), MUTE+B3 switches the pads from the native
 * (global) mute to the mute list of the CURRENT sequence; MUTE+B2 clears that list. Not in the
 * Mixer, Sample browser, resample, naming. The variant ends with the Mute session. */
static _Atomic unsigned seqmute_eat,seqmute_pads;
static int seqmute_mute_active(void){return atomic_load(&native_mute_mode)||atomic_load(&native_buttons_down[0x2b]);}
static int seqmute_context_ok(void){
    if(!seq_mutes_variant||atomic_load(&naming_active))return 0;
    if(!note_native_sample_visible()&&!music_ui_sequence_visible())return 0;
#ifdef MPC_SONG_UI
    if(song_ui_active())return 0;
#endif
#ifdef MPC_MIXER_LIVE
    if(atomic_load(&mixer_route)&MIXER_OPEN)return 0;
#endif
#ifdef MPC_RESAMPLE_TRIAL
    if(resample_running()||resample_ui_active())return 0;
#endif
    /* The hidden Sample/Chop root also makes workflow_active() true.
     * Only actual browser, Copy and custom workflow owners block this. */
    return !workflow_blocks_sample_controls();
}
extern void music_ui_sequence_repaint(void) __attribute__((weak));
static void seqmute_tick(void){
    if(seq_mutes_variant&&seq_mutes_set_variant&&seq_mutes_variant()&&!seqmute_mute_active()){
        seq_mutes_set_variant(0);fprintf(stderr,"SEQ_MUTES VARIANT off (Mute released)\n");}
    /* B2/B3 are consumed by this mode, so native button paint cannot be
     * relied on to refresh the labels after a toggle or a Mute release. */
    static unsigned previous;
    unsigned state=seqmute_context_ok()&&seqmute_mute_active()?
        1u+(unsigned)!!seq_mutes_variant()+4u*!!atomic_load(&native_shift_requested):0;
    if(seqmute_badge_active())state|=16u;
    if(state!=previous){previous=state;note_native_repaint_sample();
        if(music_ui_sequence_repaint)music_ui_sequence_repaint();}
}
const char *phone_seqmute_header(unsigned column,int *selected){
    if(column<1||column>2||!selected||!seqmute_context_ok()||!seqmute_mute_active()
       ||atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31]))return NULL;
    *selected=column==2&&seq_mutes_variant();
    return column==1?"Clear Seq":*selected?"Seq: On":"Seq: Off";
}
static int seqmute_active(void){return seqmute_context_ok()&&seq_mutes_variant()&&seqmute_mute_active();}
static int seqmute_button(unsigned code,unsigned down){
    if(!seq_mutes_variant||(code!=0x0d&&code!=0x0e))return 0;
    unsigned bit=code==0x0e?1u:2u;
    if(!down)return (atomic_fetch_and(&seqmute_eat,~bit)&bit)!=0;
    if(!seqmute_mute_active()||atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31])||!seqmute_context_ok())return 0;
    atomic_fetch_or(&seqmute_eat,bit);
    if(code==0x0e){
        int on=!seq_mutes_variant();seq_mutes_set_variant(on);
        fprintf(stderr,"SEQ_MUTES VARIANT %s seq=%d\n",on?"on":"off",seq_mutes_current?seq_mutes_current():-1);
    }else if(seq_mutes_clear){
        fprintf(stderr,"SEQ_MUTES UNMUTE_ALL seq=%d ok=%d\n",seq_mutes_current?seq_mutes_current():-1,seq_mutes_clear());
    }
    return 1;
}
static int seqmute_pad(unsigned pad,int down,int up){
    if(!seq_mutes_variant||pad>=16)return 0;
    unsigned bit=1u<<pad;
    if(atomic_load(&seqmute_pads)&bit){if(up)atomic_fetch_and(&seqmute_pads,~bit);return 1;}
    if(!down||!seqmute_active())return 0;
    int bank=step_native_browser_bank(-1);
    if(bank>=0&&bank<8&&seq_mutes_toggle)
        fprintf(stderr,"SEQ_MUTES PAD bank=%d pad=%u seq=%d state=%d\n",bank,pad,seq_mutes_current?seq_mutes_current():-1,seq_mutes_toggle((unsigned)bank,pad));
    if(!up)atomic_fetch_or(&seqmute_pads,bit);
    return 1;
}
/* Lights in the variant: loaded pads in their own colour, muted-in-sequence red, native (global) mute grey. */
static int seqmute_light(unsigned pad,uint64_t *out){
    if(pad>=16||!seq_mutes_variant||!seq_mutes_pad_state||!seqmute_active())return 0;
    int bank=step_native_browser_bank(-1);if(bank<0||bank>=8)return 0;
    unsigned raw=(unsigned)atomic_load(&original_lights[pad])&0xffffffu;
    if(!raw){*out=0;return 1;}
    if(seq_mutes_pad_state((unsigned)bank,pad)){*out=pad_light(PAD_DANGER,.85f);return 1;}
    if(raw==0xff0000u){*out=pad_light(PAD_MUTED,.32f);return 1;}
    *out=pad_light(music_pad_rgb((unsigned)bank*16+pad),.70f);return 1;
}
#ifdef MPC_MIXER_LIVE
static int mixer_synth_open(unsigned*keys,unsigned*pick){
    struct mixer_control*c=mixer_session_control(mixer_ui_session);
    return c&&mixer_control_synth_state(c,keys,pick);
}
static int mixer_synth_source(void){
    struct mixer_control*c=mixer_session_control(mixer_ui_session);
    return c&&mixer_control_synth_source(c);
}
static int mixer_sample_button(unsigned code,unsigned down){
    /* Loop (Shift: Reverse), Chop (Shift: Note On), 16 Levels. */
    unsigned bit=code==0x4a?1u:code==0x4b?2u:code==0x28?4u:0;
    static _Atomic unsigned swallowed;
    if(!bit)return 0;
    if(!down&&(atomic_fetch_and(&swallowed,~bit)&bit))return 1;
    /* 5i device report: on the Synth source page 16 Levels was swallowed here, so it no longer
     * opened the synth instrument with its keyboard. */
    int plugin_loop=code==0x4a&&mixer_control_plugin_editor(mixer_session_control(mixer_ui_session));
    if(down&&(atomic_load(&mixer_route)&MIXER_OPEN)&&!atomic_load(&native_buttons_down[code])&&!mixer_synth_open(NULL,NULL)&&!(code==0x28&&mixer_synth_source())&&!plugin_loop){
        atomic_fetch_or(&swallowed,bit);return 1;
    }
    return 0;
}
#endif
extern int rear_mic_screen_visible(void) __attribute__((weak));
extern int am_synth_keys_get(void) __attribute__((weak));
extern void am_synth_keys_set(int) __attribute__((weak));
/* Arrange keeps its recorder alive when hidden behind Sample/Mixer. That
 * lifetime does not grant the hidden recorder the Sample pad surface. */
static int sample_pads_surface(void){
#if defined(MPC_MULTI_INPUT_STAGE4) && defined(MPC_SONG_UI)
    return sample_record_ui_pads_source()&&song_ui_active();
#else
    return 0;
#endif
}
static int sample_synth_surface(void){
    int visible=rear_mic_screen_visible&&rear_mic_screen_visible();
#if defined(MPC_MULTI_INPUT_STAGE4) && defined(MPC_SONG_UI)
    /* A visible MIDI take may show its growing block instead of the recorder.
     * Sample/Mixer navigation still fails the Song visibility/route guards. */
    visible|=sample_record_ui_arranging()&&song_ui_active()&&(!sample_record_ui_minimized()||(am_synth_record_mode_get&&!am_synth_record_mode_get()));
#endif
    if(!visible)return 0;
#if defined(MPC_MULTI_INPUT_STAGE3) && defined(MPC_SONG_UI)
    if(sample_record_ui_arranging()&&!song_ui_active())return 0;
#endif
#ifdef MPC_MIXER_LIVE
    if(atomic_load(&mixer_route)&MIXER_OPEN)return 0;
#endif
    return 1;
}
/* The synth keyboard is never on right after Sample Record opens (or closes): it only starts with the 16 Levels button. */
static int synth_keys_on_screen(void){
    static int was_visible;
    if(!am_synth_keys_get||!rear_mic_screen_visible)return 0;
    int visible=sample_synth_surface();
    if(visible!=was_visible){was_visible=visible;if(am_synth_keys_set&&am_synth_keys_get())am_synth_keys_set(0);}
    return visible&&sample_synth_input()&&am_synth_keys_get();
}
/* Sample Record with the synth pad keyboard on: pads show the 16 Levels layout colours. */
static int synth_keys_light(unsigned pad,uint64_t*out){
    if(pad>=16||!synth_keys_on_screen()||!am_synth_pad_info)return 0;
    *out=am_synth_pad_info(pad,0);return 1;
}
#include "performance_pad_light.inc"
static int synth_record_button_light(unsigned code,unsigned*out){
#if defined(MPC_MULTI_INPUT_STAGE3)
 if(code==0x49&&sample_record_ui_mixer_capturing()){*out=2;return 1;}
#endif
 (void)code;(void)out;return 0;
}

static void synth_keys_button_refresh(void);
static void synth_keys_toggle_on_screen(void){
    /* Entry cleanup precedes the explicit press, never the first LED refresh. */
    (void)synth_keys_on_screen();am_synth_keys_set(!am_synth_keys_get());synth_keys_button_refresh();
}
extern void am_synth_pad(unsigned,int) __attribute__((weak));
int workflow_synth_chords_available(void){
#ifdef MPC_MIXER_LIVE
 unsigned keys=0;
 if(mixer_synth_open(&keys,NULL))return keys!=0;
#endif
 return sample_synth_surface()&&sample_synth_input()&&am_synth_keys_get&&am_synth_keys_get();
}
static int synth_repeat_surface(void){
#ifdef MPC_MIXER_LIVE
 if(mixer_synth_open(NULL,NULL))return 1;
#endif
 return synth_keys_on_screen();
}
static unsigned char button_template[16];static _Atomic int button_template_ready;
static _Atomic unsigned synth_levels_pair;
static void buttons(void *event)
{
    /* Freeze NR ownership and Shift at physical Down. UI may see NR Up
     * before it drains this press; reserve the matching B Up in the FIFO. */
    static unsigned repeat_requested,repeat_pairs,repeat_dropped,sample_repeat_pair;
    unsigned nr_code=FIELD(event,8,unsigned char),nr_down=FIELD(event,9,unsigned char)!=0;
    if(music_ui_memory_gate(nr_code,nr_down))return;
    /* Claim B1..B3 and Stop+Chop before Synth/Chords can take Chop.
     * Always drain our own release, even after Back closed the overlay. */
    int tuner_press=nr_down&&(atomic_load(&tuner_win)||(nr_code==0x4b&&atomic_load(&stop_requested)));
#ifdef MPC_POWER_BUTTON
    if(tuner_press&&power_control_busy())tuner_press=0;
#endif
    if(nr_code<112&&(tuner_press||(!nr_down&&atomic_load(&tuner_eat[nr_code])))&&
       tuner_button(nr_code,nr_down))return;
    if(nr_down&&(nr_code==6||nr_code==7))music_ui_repeat_host_cancel();
#ifdef MPC_CHORDS
    static unsigned char synth_chord_buttons[112];
    if(nr_code<112){unsigned char*pair=&synth_chord_buttons[nr_code];int key=nr_code==0x36||nr_code==0x37||nr_code==0x4b||nr_code==0x0b||am_repeat_button_column(nr_code)>=0||nr_code==0x6f||nr_code==0x31;
#ifdef MPC_MIXER_LIVE
     if(nr_code==0x4b&&!chords_active()&&mixer_capture_route()&&mixer_synth_open(NULL,NULL))key=0;
#endif
     if(*pair||(nr_down&&key&&chords_scope()==1&&chords_ui_button_owns(nr_code)&&!atomic_load(&naming_active))){
      struct phone_event e={.kind=PHONE_BUTTON,.pad=32u,.when_ms=now_ms()};memcpy(e.native,event,16);
      if(nr_down){if(!*pair){if(phone_events_push_pair(&e,1))*pair=1;else{*pair=2;queue_failed();}}}
      else{if(*pair==1&&!phone_events_push_pair(&e,0))queue_failed();*pair=0;}return;
     }
    }
    if(chords_scope()==1)chords_ui_button_input(nr_code,(int)nr_down);
#endif

#ifdef MPC_MULTI_INPUT_STAGE3
    static unsigned recorder_repeat_pair;
    if(am_sample_record_repeat_gate(&recorder_repeat_pair,nr_code,nr_down,
       sample_record_ui_active()&&!sample_record_ui_minimized()&&!sample_record_ui_arranging()&&
       !atomic_load(&sample_performance_keys)&&!atomic_load(&naming_active))){
        // Keep the recorder on screen, but publish the same host Repeat gate
        // consumed by the Sample/synth arpeggiator and division toolbar.
        music_ui_repeat_host_requested(nr_down);repeat_requested=(unsigned)music_ui_repeat_host_owned();
        struct phone_event e={.kind=PHONE_REPEAT_STATE,.down=nr_down};
        memcpy(e.native,event,16);if(!phone_events_push(&e))queue_failed();
        return;
    }
#endif
    if(nr_code==0x0b)repeat_requested=nr_down;
    else repeat_requested=(unsigned)(music_ui_repeat_host_owned()||atomic_load(&native_buttons_down[0x0b]));
    if(nr_code==0x0b&&(sample_repeat_pair||music_ui_repeat_host_owned()||(nr_down&&(atomic_load(&sample_performance_keys)||synth_repeat_surface())&&!atomic_load(&naming_active)
#ifdef MPC_CHORDS
        &&!chords_active()
#endif
        ))){
        struct phone_event e={.kind=PHONE_REPEAT_STATE,.down=nr_down};memcpy(e.native,event,16);
        if(nr_down){
            if(!sample_repeat_pair){if(phone_events_push_pair(&e,1))sample_repeat_pair=1;else{sample_repeat_pair=2;queue_failed();}}
        }else{if(sample_repeat_pair==1&&!phone_events_push_pair(&e,0))queue_failed();sample_repeat_pair=0;}
        music_ui_repeat_host_requested(nr_down);repeat_requested=(unsigned)music_ui_repeat_host_owned();note_native_button_requested(0x0b,repeat_requested);
        return; /* Keep native Note Repeat out of our Sample note/voice owner. */
    }
    int nr_column=am_repeat_button_column(nr_code);
    if(nr_column>=0){
        unsigned bit=1u<<nr_column;
        if((repeat_pairs|repeat_dropped)&bit){
            if(!nr_down){
                if(repeat_pairs&bit){struct phone_event e={.kind=PHONE_REPEAT_BUTTON};memcpy(e.native,event,16);if(!phone_events_push_pair(&e,0))queue_failed();}
                repeat_pairs&=~bit;repeat_dropped&=~bit;
            }
            return;
        }
        if(nr_down&&repeat_requested&&!atomic_load(&naming_active)
#ifdef MPC_CHORDS
           &&!chords_active()
#endif
          ){
            struct phone_event e={.kind=PHONE_REPEAT_BUTTON,.down=atomic_load(&native_shift_requested)};memcpy(e.native,event,16);
            if(phone_events_push_pair(&e,1))repeat_pairs|=bit;else{repeat_dropped|=bit;queue_failed();}
            return;
        }
    }
    unsigned native_code=FIELD(event,8,unsigned char),native_down=FIELD(event,9,unsigned char)!=0;
#ifdef MPC_MIXER_LIVE
    if(native_code==TAP_TEMPO_BUTTON&&atomic_load(&mixer_plugin_editing))atomic_store(&mixer_tempo_peek_until,native_down?UINT64_MAX:now_ms()+400);
    if(native_down&&(native_code==6||native_code==7))atomic_store(&mixer_tempo_peek_until,0);
#endif
    if(!atomic_load(&button_template_ready)&&native_code<112){memcpy(button_template,event,16);atomic_store(&button_template_ready,1);}
#ifdef MPC_POWER_BUTTON
    pthread_mutex_lock(&gesture_mutex);memcpy(power_stop_template,event,16);power_stop_ready=1;pthread_mutex_unlock(&gesture_mutex);
    if(power_control_question_button(native_code,(int)native_down)){forward_buttons(event);return;}
    if(power_control_button(native_code,(int)native_down)){
        if(!native_down&&native_code<112&&atomic_load(&native_buttons_down[native_code]))forward_buttons(event);
        return;
    }
#endif

    /* r27q-fix6 diagnostic: physical button codes (Sample/Seq/... are not
     * mapped in the repo yet), with the 16 Levels/Chop state, 300 presses. */
    {static unsigned logged;if(native_down&&logged<300){++logged;unsigned on=0,mode=0,origin=0;music_lighting_levels_state(&on,&mode,&origin);
        fprintf(stderr,"BUTTON_DOWN code=%02x levels=%u/%u\n",native_code,on,mode);}}
    if((native_code==0x0c||native_code==0x0e)&&
#ifdef MPC_MIXER_LIVE
       !atomic_load(&mixer_quick_route)&&!mixer_button_pairs[native_code]&&
#endif
       (step_native_active()||atomic_load(&step_question_pairs)||
        atomic_load(&step_confirm_waiting)||(!native_down&&atomic_load(&step_confirm_forwarded)))){
        step_native_requested(native_code,native_down);
        if(queue_native(event,PHONE_BUTTON))return;
        atomic_store(&step_confirm_forwarded,0);
    }
    if(native_code==0x51)atomic_store(&stop_requested,native_down);
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
    if(native_down&&(native_code==6||native_code==7)){workflow_synth_pad_queue_cancel();atomic_fetch_add(&synth_record_disarm_serial,1);}
    if(native_code==0x51&&native_down){
        workflow_synth_pad_queue_cancel();
        atomic_fetch_add(&synth_record_stop_serial,1);
#ifdef MPC_SYNTH_NATIVE_PLAYBACK_TRIAL
        /* Invalidate accepted input at the request, not a later UI tick
         * that could already belong to the following Play. This does not
         * retire native due entries; only the native drain confirms that. */
        am_synth_route_stop();
#endif
    }
#endif
    /* Pair ownership precedes the CURRENT source/screen. Neither release
     * can become the other keyboard's button after a context change. */
    if(native_code==0x28&&atomic_load(&synth_levels_pair)){
        if(!native_down)atomic_store(&synth_levels_pair,0);
        return;
    }
#ifdef MPC_MIXER_LIVE
    if (native_code==0x28 || native_code==0x4b) {
        uint64_t *held=&mixer_button_pairs[native_code];
        uint64_t ticket=mixer_capture_route();
        unsigned shift=atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31]);
        if (*held || (native_down && ticket && !atomic_load(&native_buttons_down[native_code]) &&
                      mixer_synth_open(NULL,NULL) && (native_code==0x28 || !shift))) {
            /* The Synth owns this gesture before a retained Arrange layout can claim it. */
            struct phone_event e={.kind=PHONE_MIXER_BUTTON,.pad=1,.generation=ticket,
                                  .down=native_down,.up=shift};
            memcpy(e.native,event,16);
            if (mixer_queue_pair(&e,held)) return;
        }
    }
#endif
#if (defined(MPC_MULTI_INPUT_STAGE4) && defined(MPC_SONG_UI)) || defined(MPC_MIXER_ARRANGE_STOP_TEST)
    if((native_code==0x28||native_code==0x4b)&&song_ui_owns(PHONE_BUTTON,native_code,0,0)){
        queue_native(event,PHONE_BUTTON);return;
    }
#endif
#ifdef MPC_MIXER_LIVE
    if(mixer_sample_button(native_code,native_down))return;
#endif
    /* 16 Levels on the Sample Record screen toggles the synth pad keyboard (no MIDI keyboard needed). */
    if(native_code==0x28&&am_synth_keys_set&&am_synth_keys_get&&sample_synth_surface()&&!sample_pads_surface()){
        if(native_down&&sample_synth_input()){
            atomic_store(&synth_levels_pair,1);synth_keys_toggle_on_screen();
#if defined(MPC_MULTI_INPUT_STAGE4) && defined(MPC_SONG_UI)
            if(am_synth_keys_get()&&sample_record_ui_arranging())song_ui_arrange_layout_requested();
#endif
        }
        return; /* without Synth as the source the button does nothing on Sample Record */
    }
#ifdef MPC_MIXER_LIVE
    /* The visible tab owns B2 before a retained tuner or Mute can clear a sequence. */
    if(native_code==0x0d&&performance_input(event,native_code,native_down))return;
#endif

    if(seqmute_button(native_code,native_down))return;
#ifdef MPC_MIXER_LIVE
    /* Stock double Stop = all sounds off: also restart the Mixer's FX (feedback loops, tails). */
    if(native_code==0x51&&native_down){static uint64_t last_stop_ms;uint64_t now=now_ms();
        /* Consume each pair once. A third Stop must not build another
         * full set of delay buffers while the first pair is retiring. */
        if(last_stop_ms&&now-last_stop_ms<1200){last_stop_ms=0;atomic_store(&mixer_flush_request,1);if(input_fx_flush)input_fx_flush();}
        else last_stop_ms=now;}
#endif
    if(native_code==0x51&&native_down){pthread_mutex_lock(&stop_template_mutex);memcpy(stop_template,event,16);stop_template_ready=1;pthread_mutex_unlock(&stop_template_mutex);}
#ifdef MPC_KNOB_RESET
    knob_reset_button(native_code,native_down);
#endif
#ifdef MPC_MIXER_LIVE
    /* Am MOD: Shift+Sample opens the Mixer Input ROUTE page; the stock Input Config is never shown. */
    if(native_code==6&&native_down&&!atomic_load(&mixer_quick_route)&&!atomic_load(&route_intercept_off)&&atomic_load(&native_buttons_down[0x31])&&music_fx_mode_active&&music_fx_mode_active()==1&&
       mixer_ui_session&&mixer_session_status(mixer_ui_session)==1&&!atomic_load(&naming_active)&&!resample_running()&&!atomic_load(&mixer_project_invalidated)
#ifdef MPC_POWER_BUTTON
       &&!power_control_busy()
#endif
       ){
        phone_native_open_input_route();return;
    }
#endif
#ifdef MPC_MIXER_LIVE
    if ((native_code == 6 || native_code == 7) && (mixer_mode_forwarded & (1u << native_code))) {
        if (!native_down) {
            mixer_mode_forwarded &= ~(1u << native_code);
            forward_buttons(event);
        }
        return;
    }
    if (native_code < 112 && mixer_button_pairs[native_code]) {
        struct phone_event e = {.kind=PHONE_MIXER_BUTTON,.down=native_down};
        memcpy(e.native,event,16);
        if (mixer_queue_pair(&e,&mixer_button_pairs[native_code])) return;
    }
#endif
#ifdef MPC_POWER_BUTTON

#endif
    if(native_code==0x31){
        atomic_store(&native_shift_requested,native_down);
#ifdef MPC_SONG_UI
        song_ui_shift_event((int)native_down);
#endif
    }
#ifdef MPC_MIXER_LIVE
    if(native_code!=0x0d&&performance_input(event,native_code,native_down))return;
    /* Capture both edges even if Shift comes up first. Keep the full
     * Mixer blocked on Step Edit, only the detached drawer may open. */
    static unsigned step_quick_held;
    if(!native_code&&step_quick_held){
        if(!native_down){step_quick_held=0;mixer_knob_entry(event,0,0);}
        return;
    }
    if(!native_code&&native_down&&step_native_quick_available()&&
       atomic_load(&native_shift_requested)&&!atomic_load(&mixer_quick_route)&&
       music_fx_mode_active&&music_fx_mode_active()==1){
        step_quick_held=mixer_knob_entry(event,0,1);
        if(step_quick_held)return;
    }
    if (native_code <= 1 && !(native_code==0x00&&step_native_button_owns(native_code)) && ((music_fx_mode_active&&music_fx_mode_active()) ? mixer_knob_entry(event,native_code,native_down)
                                                     : mixer_fx_combo(event,native_code,native_down))) return;
    if (native_code < 112 && native_code != 0x31) {
        uint64_t *held = &mixer_button_pairs[native_code];
        uint64_t quick_ticket=0,ticket=mixer_capture_context(&quick_ticket);
        if (ticket && (!quick_ticket||mixer_quick_button_code(native_code)) &&
            native_down && !atomic_load(&native_buttons_down[native_code]) &&
            (native_code==0x50||mixer_input_action(native_code,NULL))) {
            struct phone_event e = {.kind=PHONE_MIXER_BUTTON,.generation=ticket,.step_ticket=quick_ticket,.down=native_down,
                .up=atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31])};
            memcpy(e.native,event,16);
            if (mixer_queue_pair(&e,held)) {
                if (*held != UINT64_MAX || (native_code != 6 && native_code != 7)) return;
                *held = 0;
                /* Queue fault cancels Mixer edits. Keep both edges of a native
                 * mode key on this path so its release cannot overtake its down. */
                mixer_mode_forwarded |= 1u << native_code;
                forward_buttons(event);
                return;
            }
        }
    }
#endif
    if(native_code==0x09&&native_down)fprintf(stderr,"ERASE_ROUTE naming=%u workflow_active=%d owns=%d\n",atomic_load(&naming_active),workflow_active(),workflow_owns(PHONE_BUTTON,0x09));
#ifdef MPC_RESAMPLE_TRIAL
    resample_ui_requested(native_code,(int)native_down);
    if(resample_running()&&(native_code==0x51||native_code==0x52)){forward_buttons(event);return;}
#endif
    if(native_code<112&&native_down)atomic_store(&gesture_released[native_code],0);
    /* A modal may reject Note Repeat/Erase while notes are held. Do not
     * publish their requested native state until it actually passes them. */
#ifdef MPC_CHORDS
    int chord_owned=chords_ui_button_owns(native_code);
    if(!chord_owned){
#endif
        note_native_button_requested(native_code,native_down);
        music_ui_requested(native_code,native_down);
        step_native_requested(native_code,native_down);
#ifdef MPC_CHORDS
    }
#endif
    if(native_code<112&&!native_down&&atomic_exchange(&gesture_released[native_code],0))return;
    if ((atomic_load(&naming_active) || note_native_active() || music_ui_active() || music_ui_button_owns(native_code) || step_native_active() || workflow_active() || resample_running() || phone_events_pending()
#ifdef MPC_MIXER_LIVE
        || (native_code == 0x31 && mixer_capture_route())
#endif
#ifdef MPC_RESAMPLE_TRIAL
        ||resample_ui_owns(PHONE_BUTTON,native_code)
#endif
#ifdef MPC_CHORDS
        ||chord_owned
#endif
#ifdef MPC_COMPRESSOR
        ||compressor_ui_owns(PHONE_BUTTON,native_code)
#endif
#ifdef MPC_REAR_ROUTING
        ||rear_ui_owns(PHONE_BUTTON,native_code)
#endif
#ifdef MPC_SONG_UI
        ||((native_code==0x0c||native_code==0x0e)&&song_ui_stems_name_pending())
        ||song_ui_owns(PHONE_BUTTON,native_code,(atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31])),(int)native_down)
#endif
        )
        && queue_native(event,PHONE_BUTTON)) return;
    if(!on_ui()&&record_count_in_get&&record_count_in_get()&&(native_code==0x50||native_code==0x51||native_code==0x52)&&queue_native(event,PHONE_BUTTON))return;
    forward_buttons(event);
#ifdef MPC_SONG_UI
    /* In the fast path Shift-UP is not queued, but it still must be
     * delivered to stock BEFORE a Stems naming dialog can be opened. */
    if(native_code==0x31&&!native_down)song_ui_stems_shift_up_forwarded();
#endif
}
/* MIDI controller -> native button: replays a captured stock button event
 * (only code and edge replaced) through the same hook a physical press uses. */
void phone_native_inject_button(unsigned code,unsigned down){
    unsigned char event[16]={0};
    if(code>=112)return;
    if(atomic_load(&button_template_ready))memcpy(event,button_template,16);
    event[8]=(unsigned char)code;event[9]=(unsigned char)(down?1:0);
    buttons(event);
}
/* A Piano Roll locate is acknowledged by the native clock before this call.
 * Continue must then use that position even if physical Shift was released
 * during the seek. Do not synthesize physical/requested Shift state. */
void phone_native_transport_stop(void){
    if(!on_ui())return;
    unsigned char event[16]={0};if(atomic_load(&button_template_ready))memcpy(event,button_template,16);
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
    workflow_synth_pad_queue_cancel();atomic_fetch_add(&synth_record_stop_serial,1);
#ifdef MPC_SYNTH_NATIVE_PLAYBACK_TRIAL
    am_synth_route_stop();
#endif
#endif
    event[8]=0x51;event[9]=1;forward_buttons(event);event[9]=0;forward_buttons(event);
}
void phone_native_play_continue(void){
    unsigned char event[16]={0};
    if(atomic_load(&button_template_ready))memcpy(event,button_template,16);
    unsigned held_shift=atomic_load(&native_buttons_down[0x31]);
    unsigned released_shift=atomic_exchange(&gesture_released[0x31],0);
    if(!held_shift){event[8]=0x31;event[9]=1;forward_buttons(event);}
    event[8]=0x52;event[9]=1;forward_buttons(event);event[9]=0;forward_buttons(event);
    if(!held_shift||!atomic_load(&native_shift_requested)){event[8]=0x31;event[9]=0;forward_buttons(event);}
    if(released_shift)atomic_store(&gesture_released[0x31],released_shift);
}
/* Arrange already renders from its chosen song cursor into native tick zero.
 * A held physical Shift must not turn this delayed Play into stock Continue
 * at the previous native tick (which would add a second, stale offset). */
void phone_native_play_from_start(void){
    unsigned char event[16]={0};
    if(atomic_load(&button_template_ready))memcpy(event,button_template,16);
    unsigned held_shift=atomic_load(&native_buttons_down[0x31]);
    unsigned released_shift=atomic_exchange(&gesture_released[0x31],0);
    if(held_shift){event[8]=0x31;event[9]=0;forward_buttons(event);}
    unsigned replay=native_count_replay;native_count_replay=1;
    event[8]=0x52;event[9]=1;forward_buttons(event);event[9]=0;forward_buttons(event);
    native_count_replay=replay;
    if(held_shift&&atomic_load(&native_shift_requested)){event[8]=0x31;event[9]=1;forward_buttons(event);}
    if(released_shift)atomic_store(&gesture_released[0x31],released_shift);
}

static void pad_event(void *event)
{
    unsigned pad = FIELD(event,8,unsigned char);
    void *msg = (char*)event + 0x10;
    if (pad >= 16) {
#ifdef MPC_POWER_BUTTON
        if (power_control_busy()) return;
#endif
        ORIG(H_PAD,void(*)(void*))(event); return;
    }
    unsigned bit = 1u << pad;
    int down = FN(0xddfed0,int(*)(void*,int))(msg,0);
    if (down) {atomic_store(&last_pad_pressed,pad);atomic_fetch_add(&tuner_pad_hits,1);
        if(am_midi_ui_pad_hit){int mb=step_native_browser_bank(-1);
            if(mb<0&&step_native_bank_or_last)mb=step_native_bank_or_last();
            if(mb>=0&&mb<8)am_midi_ui_pad_hit((unsigned)mb*16+pad);}
#if defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL) && defined(MPC_MULTI_INPUT_STAGE4)
        {int mb=step_native_browser_bank(-1);if(mb<0&&step_native_bank_or_last)mb=step_native_bank_or_last();
         if(mb>=0&&mb<8)song_ui_arrange_pad_hit((unsigned)mb*16+pad);}
#endif
    }
    int up = FN(0xddff20,int(*)(void*,int))(msg,1);
    if (down) memcpy(pad_template_down,event,40);
    if (up) {memcpy(pad_template_up,event,40);atomic_store(&pad_template_ok,1);}
#if defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
    /* Captured Pattern pads own both edges, including release after a UI change. */
    if(atomic_load(&consumed_song_pattern)&bit){
        if(up){
            if(atomic_load(&paired_song_pattern)&bit){struct phone_event e={0};e.kind=PHONE_SONG_PATTERN_PAD;e.pad=pad;e.up=1;e.workflow_ticket=atomic_load(&song_pattern_pad_ticket[pad]);if(!phone_events_push_pair(&e,0))queue_failed();atomic_fetch_and(&paired_song_pattern,~bit);}
            atomic_fetch_and(&consumed_song_pattern,~bit);
        }return;
    }
#endif
#if defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
    if(pad==11&&down&&atomic_load(&native_shift_requested)
#ifdef MPC_MIXER_LIVE
       &&!(atomic_load(&mixer_route)&MIXER_OPEN)
#endif
       &&song_ui_request_arrange_return()){
        atomic_fetch_or(&consumed_song_pattern,bit);
        return;
    }
#endif
#if defined(MPC_CHORDS) && defined(MPC_PAD_MIDI_RECORDING_TRIAL)
    {static unsigned char pairs[16];unsigned char*pair=&pairs[pad];
     if(*pair||(down&&chords_active()&&chords_scope()==1&&!atomic_load(&naming_active))){
      struct phone_event e={.kind=PHONE_SYNTH_CHORD_PAD,.pad=pad,.down=down!=0,.up=(FIELD(msg,2,unsigned char)&127u)?(FIELD(msg,2,unsigned char)&127u):100u,.generation=chords_session()};
      memcpy(e.native,event,16);
      if(down){if(!*pair){if(phone_events_push_pair(&e,1))*pair=1;else{*pair=2;queue_failed();}}}
      else if(up){if(*pair==1&&!phone_events_push_pair(&e,0))queue_failed();*pair=0;}
      return;
     }
    }
#endif
#ifdef MPC_MIXER_LIVE
    if (mixer_pad_pairs[pad] && mixer_queue_pad(event,pad,down,up)) return;
    if(down&&pad==11&&atomic_load(&native_shift_requested)&&(atomic_load(&mixer_route)&MIXER_OPEN)&&mixer_queue_pad(event,pad,down,up))return;
    /* The visible Mixer owns new presses even if native 16 Levels or an
     * Arrange performance layout remains enabled underneath it. Old releases
     * still reach their original owners through the ledgers below. */
    if(down&&(atomic_load(&mixer_route)&MIXER_OPEN)&&!atomic_load(&mixer_stock_pads)&&mixer_queue_pad(event,pad,down,up))return;
#endif
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
#if defined(MPC_MULTI_INPUT_STAGE4) && defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
    /* Only this physical producer records Pads; sequencer events never enter it. */
    {static struct am_arrange_pad_capture capture;
     int active=((song_ui_arrange_pads_monitoring()&&sample_synth_surface())||atomic_load(&sample_performance_keys))&&!song_ui_pattern_pads()&&!synth_keys_on_screen()&&!atomic_load(&naming_active);
     if((capture.owned&bit)||active)
      if(am_arrange_pad_capture(&capture,pad,step_native_browser_bank(-1),down,up,active,FIELD(msg,2,unsigned char)&127u,arrange_pad_voice_queue))return;
    }
#endif
    if(synth_audio_pad_pairs&bit){if(up){if(am_synth_pad)am_synth_pad(pad,0);synth_audio_pad_pairs&=~bit;}return;}
#ifdef MPC_CHORDS
    {static unsigned audio_performance_owned;
     int performance=am_synth_keys_get&&am_synth_keys_get()&&synth_keys_on_screen()&&!sample_synth_keyboard_midi();
     if((audio_performance_owned&bit)||performance){unsigned pitch=60;if(am_synth_pad_info)am_synth_pad_info(pad,&pitch);
      if(down){workflow_synth_audio_pad_queue(pad,pitch,FIELD(msg,2,unsigned char)&127u,1);audio_performance_owned|=bit;}
      if(up){workflow_synth_audio_pad_queue(pad,pitch,0,0);audio_performance_owned&=~bit;}return;
     }
    }
#endif
    /* Capture paired releases even after leaving the keyboard or changing record type. */
    if((sample_synth_midi_pads&bit)||(synth_keys_on_screen()&&sample_synth_keyboard_midi())){
        unsigned pitch=60;if(am_synth_pad_info)am_synth_pad_info(pad,&pitch);
        if(down){unsigned velocity=FIELD(msg,2,unsigned char)&127u;workflow_synth_pad_queue(pad,pitch,velocity?velocity:100,1);sample_synth_midi_pads|=bit;}
        if(up){workflow_synth_pad_queue(pad,pitch,0,0);sample_synth_midi_pads&=~bit;}
        return;
    }
#endif
    /* Sample Record screen: pads play the synth (16 Levels layout) while its keyboard is on. */
    if (am_synth_pad && synth_keys_on_screen()) {
        if (down){am_synth_pad(pad,1);synth_audio_pad_pairs|=bit;}
        if (up){am_synth_pad(pad,0);synth_audio_pad_pairs&=~bit;}
        return;
    }
#ifdef MPC_POWER_BUTTON
    if (power_control_busy()) return;
#endif
    if(seqmute_pad(pad,down,up))return;
    if(atomic_load(&tail_pads)&bit){if(up)atomic_fetch_and(&tail_pads,~bit);return;}
    /* Shift+Pad16 is the stock Knob FX shortcut; it must not open Knob FX
     * over the browser (device request). Swallow that pad's press/release. */
    {static unsigned knob_fx_pad;
     if((knob_fx_pad&bit)||(down&&pad==15&&atomic_load(&native_shift_requested)&&workflow_browser_shown&&workflow_browser_shown()&&!workflow_owns(3,pad))){
        if(down){knob_fx_pad|=bit;}
        if(up){knob_fx_pad&=~bit;}
        return;}}
    if (passed & bit) {
        if (up) passed &= ~bit;
        ORIG(H_PAD,void(*)(void*))(event); return;
    }
    uint64_t palette_ticket=palette_pad_pairs[pad];
    if(palette_ticket||(down&&(palette_ticket=music_ui_palette_ticket()))){
        if(up&&palette_ticket==UINT64_MAX){palette_pad_pairs[pad]=0;return;}
        if((down&&!palette_pad_pairs[pad])||(up&&palette_pad_pairs[pad])){
            struct phone_event e={0};
            e.kind=PHONE_PALETTE_PAD;e.pad=pad;e.down=(unsigned)down;
            e.up=atomic_load(&native_shift_requested);e.when_ms=now_ms();e.workflow_ticket=palette_ticket;
            if(!phone_events_push_pair(&e,down)){
                if(down)palette_pad_pairs[pad]=UINT64_MAX;
                queue_failed();
            }else if(down)palette_pad_pairs[pad]=palette_ticket;
            if(up)palette_pad_pairs[pad]=0;
        }
        return;
    }
#ifdef MPC_KNOB_RESET
    if((atomic_load(&bank_pad_owned)&bit)||(down&&(knob_reset_ticket()&2)&&!atomic_load(&naming_active)&&!workflow_owns(3,pad)
#ifdef MPC_MIXER_LIVE
       &&!(atomic_load(&mixer_route)&MIXER_OPEN)
#endif
#ifdef MPC_RESAMPLE_TRIAL
       &&!resample_ui_active()
#endif
       )){
        if(down)atomic_fetch_or(&bank_pad_owned,bit);
        if(down||up){struct phone_event e={0};e.kind=PHONE_BANK_PAD;e.pad=pad;e.down=down;e.up=up;
            memcpy(e.native,event,16);memcpy(e.midi,msg,24);if(!phone_events_push(&e))queue_failed();}
        if(up)atomic_fetch_and(&bank_pad_owned,~bit);
        return;
    }
#endif
#ifdef MPC_MIXER_LIVE
    unsigned other_pads = atomic_load(&consumed) | atomic_load(&consumed_workflow) | atomic_load(&shortcut_pads);
#ifdef MPC_RESAMPLE_TRIAL
    other_pads |= atomic_load(&consumed_resample);
#endif
    if (!(other_pads & bit) && mixer_queue_pad(event,pad,down,up)) return;
#endif
#ifdef MPC_CHORDS
    if((down||up)&&chords_parameter(pad,down))return;
#endif
#ifdef MPC_REAR_ROUTING
    if((atomic_load(&consumed_rear)&bit)||(!atomic_load(&naming_active)&&rear_ui_pad_owns())){
        if(down)atomic_fetch_or(&consumed_rear,bit);
        if(down||up){struct phone_event e={0};e.kind=PHONE_REAR_PAD;e.pad=pad;e.down=(unsigned)down;e.up=(unsigned)up;if(!phone_events_push(&e))queue_failed();}
        if(up)atomic_fetch_and(&consumed_rear,~bit);
        return;
    }
#endif
    if(music_ui_exit_saving())return;
    /* Native Shift+pad11 in the Sequence window opens the stock resample destination dialog. */
    if(down&&pad==10&&atomic_load(&native_buttons_down[0x31])&&music_ui_sequence_visible_weak&&music_ui_sequence_visible_weak())atomic_store(&seq_resample_dialog_since,now_ms()|1);
#ifdef MPC_RESAMPLE_TRIAL
    if((atomic_load(&consumed_resample)&bit)||resample_ui_claim_pad(pad,down,atomic_load(&naming_active)||step_native_active()||workflow_owns(PHONE_PAD,pad)||atomic_load(&resample_sequence_pending))){
        if(down)atomic_fetch_or(&consumed_resample,bit);
        atomic_store(&seq_resample_dialog_since,0);
        int size=FIELD(msg,0x10,int);
        if((down||up)&&size>0&&size<=8){struct phone_event e={0};e.kind=PHONE_RESAMPLE_PAD;e.pad=pad;e.down=(unsigned)down;e.up=(unsigned)up;e.workflow_ticket=resample_ui_ticket();memcpy(e.native,event,16);memcpy(e.midi,msg,24);if(!phone_events_push(&e))queue_failed();}
        else if(down||up)queue_failed();
        if(up)atomic_fetch_and(&consumed_resample,~bit);
        return;
    }
#endif
    if((atomic_load(&consumed_workflow)&bit)||(!atomic_load(&naming_active)&&workflow_owns(3,pad))){
        if(down)atomic_fetch_or(&consumed_workflow,bit);
        if(down||up){struct phone_event e={0};e.kind=PHONE_WORKFLOW_PAD;e.pad=pad;e.down=(unsigned)down;e.when_ms=now_ms();e.workflow_ticket=workflow_ticket();if(!phone_events_push(&e))queue_failed();}
        if(up)atomic_fetch_and(&consumed_workflow,~bit);
        return;
    }
    unsigned owned = consumed & bit;
#if defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
    if(down&&!owned&&!atomic_load(&naming_active)&&song_ui_pattern_pads()){
        atomic_fetch_or(&consumed_song_pattern,bit);
        struct phone_event e={0};e.kind=PHONE_SONG_PATTERN_PAD;e.pad=pad;
        e.down=atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31]);
        int size=FIELD(msg,0x10,int);if(size>0&&size<=8)memcpy(e.midi,msg,24);
        e.workflow_ticket=song_ui_ticket();if(phone_events_push_pair(&e,1)){atomic_store(&song_pattern_pad_ticket[pad],e.workflow_ticket);atomic_fetch_or(&paired_song_pattern,bit);}else queue_failed();
        return;
    }
    if(down&&!owned&&!atomic_load(&naming_active)&&song_ui_arrange_lane()){ /* not consumed: native still selects the sequence */
        struct phone_event e={0};e.kind=PHONE_SONG_PATTERN_PAD;e.pad=pad;e.down=0;
        e.workflow_ticket=song_ui_ticket();if(!phone_events_push(&e))queue_failed();
    }
#endif
    uint64_t route=step_native_ticket();
    int pad_route=step_native_pad_route(route);
    unsigned tail=atomic_load(&tail_layout);
    if(down&&!owned&&!pad_route&&tail&&atomic_load(&stop_requested)&&!atomic_load(&native_shift_requested)){
        atomic_fetch_or(&tail_pads,bit);
        struct phone_event e={0};e.kind=PHONE_TAIL_PAD;e.pad=pad;e.workflow_ticket=tail;
        if(!phone_events_push(&e))queue_failed();
        return;
    }
    if ((atomic_load(&shortcut_pads)&bit) ||
        (down && !owned && !atomic_load(&naming_active) && (pad_route==2 || pad_route==3))) {
        if (down) atomic_fetch_or(&shortcut_pads,bit);
        int size=FIELD(msg,0x10,int);
        if (size>0 && size<=8) {
            struct phone_event e={0};e.kind=PHONE_STEP_SHORTCUT_PAD;e.pad=pad;
            e.down=(unsigned)down;e.up=(unsigned)up;e.step_ticket=route;
            memcpy(e.native,event,16);memcpy(e.midi,msg,24);
            if (!phone_events_push(&e)) queue_failed();
        } else queue_failed();
        if (up) atomic_fetch_and(&shortcut_pads,~bit);
        return;
    }
    int naming = atomic_load(&naming_active) && atomic_load(&requested_pads);
    int step = !atomic_load(&naming_active) && pad_route==1;
    int active = naming || step;
    if (active || owned) {
        if (down && !owned) {
            atomic_store(&consumed_generation[pad],atomic_load(&generation));
            consumed |= bit;
            if (step) atomic_fetch_or(&consumed_step,bit);
        }
        if ((down||up) && (atomic_load(&consumed_step)&bit) && step) {
            struct phone_event e={0};e.kind=PHONE_STEP_PAD;e.pad=pad;e.down=(unsigned)down;
            e.when_ms=now_ms();e.step_ticket=route;
            /* Native ddffb0/de0020: messages <=8 bytes store MIDI inline. */
            int midi_size=FIELD(msg,0x10,int);
            e.midi[0]=midi_size>=3&&midi_size<=8?(FIELD(msg,2,unsigned char)&127u):100;
            if (!phone_events_push(&e)) queue_failed();
        } else if ((down || up) && !(atomic_load(&consumed_step)&bit) && atomic_load(&naming_active)) {
            struct phone_event e = {0};
            e.kind=PHONE_PAD; e.pad=pad; e.down=(unsigned)down; e.when_ms=now_ms();
            e.generation=atomic_load(&consumed_generation[pad]);
            if (!phone_events_push(&e)) queue_failed();
        }
        if (up) {consumed &= ~bit;atomic_fetch_and(&consumed_step,~bit);}
        return; /* Includes poly-pressure; nothing reaches the musical signal. */
    }
    if (down) passed |= bit;
    ORIG(H_PAD,void(*)(void*))(event);
}

static uint64_t step_confirm_deadline;
static _Alignas(8) unsigned char step_confirm_event[16];
static unsigned step_confirm_deferred; /* 1 down, 2 both edges */
static int step_question_to_native(void *event,unsigned route)
{
    unsigned code=FIELD(event,8,unsigned char),down=FIELD(event,9,unsigned char)!=0;
    unsigned bit=code==0x0c?1u:code==0x0e?2u:0u;
    if(!bit)return 0;
    if(!down){
        if(!(atomic_fetch_and(&step_question_pairs,~bit)&bit))return 0;
        forward_buttons(event);return 1;
    }
    if(atomic_load(&step_question_pairs)&bit)return 1;
    if(atomic_load(&naming_active)||(!(route&4u)&&!step_native_active()&&!atomic_load(&step_confirm_waiting)))return 0;
    /* UI owner only. Erase+pad in Events posts a native QuestionScreen.
     * Its buttons take priority even after the shortcut's 350 ms window. */
    void *question=FN(0x10f87a0,void*(*)(int))(0);
    if(!question||FIELD(question,0,uintptr_t)!=base+0x6e1fe48)return 0;
    atomic_store(&step_confirm_waiting,0);atomic_store(&step_confirm_forwarded,0);
    step_confirm_deferred=0;
    atomic_fetch_or(&step_question_pairs,bit);
    forward_buttons(event);return 1;
}
static void step_confirm_tick(void)
{
    if(!atomic_load(&step_confirm_waiting))return;
    void *question=FN(0x10f87a0,void*(*)(int))(0);
    if(step_confirm_deferred&&question){
        unsigned released=step_confirm_deferred==2;
        step_confirm_deferred=0;
        atomic_store(&step_confirm_waiting,0);
        atomic_store(&step_confirm_forwarded,!released);
        forward_buttons(step_confirm_event);
        if(released){step_confirm_event[9]=0;forward_buttons(step_confirm_event);}
    }else if(question&&FIELD(question,0,uintptr_t)==base+0x6e1fe48&&!atomic_load(&naming_active)){
        /* Erase+pad's actual QuestionScreen is now the owner, even when it
         * blocks the Events parent and clears Step's active/ticket flags.
         * The short deadline bounds waiting for creation, not user choice. */
        return;
    }else if(now_ms()>=step_confirm_deadline){
        step_confirm_deferred=0;
        atomic_store(&step_confirm_waiting,0);
    }
}
static int step_confirm_to_native(void*event,unsigned route)
{
    unsigned code=FIELD(event,8,unsigned char),down=FIELD(event,9,unsigned char)!=0;
    if(code!=0x0e)return 0;
    if(!down&&atomic_exchange(&step_confirm_forwarded,0)){
        forward_buttons(event);return 1;
    }
    if(down&&((route&4u)||atomic_load(&step_confirm_waiting))&&FN(0x10f87a0,void*(*)(int))(0)){
        /* Native confirmation now owns both B3 edges. */
        atomic_store(&step_confirm_waiting,0);step_confirm_deferred=0;
        atomic_store(&step_confirm_forwarded,1);
        forward_buttons(event);return 1;
    }
    if(!atomic_load(&step_confirm_waiting))return 0;
    /* The native dialog may be posted after the current input batch. */
    if(down&&!step_confirm_deferred){
        memcpy(step_confirm_event,event,16);step_confirm_deferred=1;
    }else if(!down&&step_confirm_deferred==1)step_confirm_deferred=2;
    return 1;
}
static unsigned process_events(void)
{
    extern void am_performance_automation_drain(void) __attribute__((weak));
    if(am_performance_automation_drain)am_performance_automation_drain();
    static unsigned seen;
    atomic_fetch_add(&ui_dispatching,1);
    struct phone_event e;
    unsigned budget = PHONE_EVENT_CAPACITY,processed=0;
    step_confirm_tick();
    while (budget-- && phone_events_pop(&e)) {
        ++processed;
        if((e.kind==PHONE_BUTTON||e.kind==PHONE_MIXER_BUTTON)&&music_ui_memory_gate(FIELD(e.native,8,unsigned char),FIELD(e.native,9,unsigned char)!=0))continue;
#if defined(MPC_CHORDS) && defined(MPC_PAD_MIDI_RECORDING_TRIAL)
        if(e.kind==PHONE_SYNTH_CHORD_PAD){workflow_synth_chords_pad(e.pad,e.down,e.up,e.generation);note_native_repaint_sample();continue;}
#endif
        if(e.kind==PHONE_REPEAT_STATE){note_native_repaint_sample();continue;}
        if(e.kind==PHONE_REPEAT_BUTTON){repeat_buttons_ui_at(e.native,1,e.down);continue;}
        if((e.kind==PHONE_BUTTON||e.kind==PHONE_MIXER_BUTTON)&&repeat_buttons_ui(e.native))continue;
        if(e.kind==PHONE_TAIL_PAD){
            unsigned tail=tail_mode();
            if(tail&&tail==e.workflow_ticket){
                /* Device report: the pad already sounding kept playing under
                 * its own tail. Second Stop (still held) silences it first. */
                unsigned char ev[16];int ready;
                pthread_mutex_lock(&stop_template_mutex);memcpy(ev,stop_template,16);ready=stop_template_ready;pthread_mutex_unlock(&stop_template_mutex);
                if(ready&&atomic_load(&stop_requested)){ev[8]=0x51;ev[9]=0;forward_buttons(ev);ev[9]=1;forward_buttons(ev);note("TAIL_PREVIEW SECOND_STOP");}
                workflow_tail_preview(e.pad,tail==2);
            }
            continue;
        }
#ifdef MPC_KNOB_RESET
        if(e.kind==PHONE_BANK_PAD){
#ifdef MPC_REAR_ROUTING
            if(rear_ui_pad_owns()){
                if(e.down&&e.pad<8&&!rear_native_busy())step_native_browser_bank((int)e.pad);
                continue;
            }
#endif
            _Alignas(8) unsigned char native[40];memcpy(native,e.native,16);memcpy(native+16,e.midi,24);
            ORIG(H_PAD,void(*)(void*))(native);continue;
        }
        if(e.kind==PHONE_KNOB_RESET){
            unsigned cc=FIELD(e.native,8,unsigned char),shift=!!(e.workflow_ticket&1),column=cc==0x14?3:cc-0x10;
            /* Mod windows that own the K knobs (browser, Batch, Rear Routing)
             * reset their own values; the Sample chain below stays blocked
             * behind them as before. */
            if(knob_reset_begin(e.workflow_ticket,cc)&&!atomic_load(&naming_active)&&!resample_running()){
              if(workflow_blocks_sample_controls()){
                if(!workflow_reset_knob(column,shift))note("KNOB_RESET no_default_for_current_parameter");
              }else{
                int done=0;
#ifdef MPC_MIXER_LIVE
                {struct mixer_control *mc=mixer_session_control(mixer_ui_session);
                 if(mixer_control_active(mc)){done=mixer_reset_ui(mc,cc,shift);
                 }}
#endif
#ifdef MPC_REAR_ROUTING
                if(!done&&rear_ui_reset_knob)done=rear_ui_reset_knob(column,shift);
#endif
                if(cc==0x14){if(!done)note("FADER_RESET no_default_for_current_parameter");continue;}
#ifdef MPC_COMPRESSOR
                if(!done)done=compressor_ui_reset_knob(column,shift);
#endif
#ifdef MPC_CHORDS
                if(!done)done=chords_ui_reset_knob(column,shift);
#endif
                if(!done&&song_ui_reset_knob)done=song_ui_reset_knob(column,shift);
                if(!done)done=step_native_reset_knob(column,shift);
                if(!done)done=music_ui_reset_knob(column,shift);
                if(!done)done=note_native_reset_knob(column,shift);
                if(!done)done=knob_reset_native(column,shift);
                if(!done)note("KNOB_RESET no_default_for_current_parameter");
              }
            }
            continue;
        }
#endif
#ifdef MPC_MIXER_LIVE
        if (mixer_dispatch(&e)) continue;
#endif
        if(e.kind==PHONE_PALETTE_PAD){
            music_ui_palette_pad(e.pad,e.down,e.up,e.when_ms,e.workflow_ticket);
            continue;
        }
        int current = !atomic_load(&editor_destroyed) && editor &&
            e.generation == atomic_load(&generation) && visible();
        if (e.kind == PHONE_CONTROLLER) {
#ifdef MPC_SONG_UI
            if(!(e.pad&256u))
#endif
            if(forward_knob_fx(e.native))continue;
            if (current && !(seen&1)) { seen|=1; note("FIFO_CONTROLLER_ON_UI"); }
            if (e.pad) {
                /* Never replay a claimed metadata edit as native audio pitch. */
#ifdef MPC_SONG_UI
                if(e.pad&256u){if(!song_ui_control_ticket(e.native,e.down,e.workflow_ticket))forward_controller(e.native);}
                else
#endif
#ifdef MPC_REAR_ROUTING
                if(e.pad&128u){if(!rear_ui_control_at(e.native,e.down))forward_controller(e.native);}
                else
#endif
#ifdef MPC_COMPRESSOR
                if(e.pad&64u)compressor_ui_control(e.native,e.workflow_ticket);
                else
#endif
#ifdef MPC_CHORDS
                if(e.pad&32u)chords_ui_control(e.native);
                else
#endif
#ifdef MPC_RESAMPLE_TRIAL
                if(e.pad&16u){if(!resample_ui_control(e.native,e.workflow_ticket))forward_controller(e.native);}
                else
#endif
                if (e.pad&8u){if(!workflow_control(e.native,e.workflow_ticket))forward_controller(e.native);}
                else if (e.pad&4u) step_native_control(e.native,e.step_ticket);
                else if (e.pad&2u) music_ui_control_at(e.native,e.down);
                else note_native_control(e.native);
            } else if (current || note_native_active() || music_ui_active() || step_native_active()
#ifdef MPC_COMPRESSOR
                       ||compressor_ui_owns(PHONE_CONTROLLER,FIELD(e.native,8,unsigned char))
#endif
                       ) controller_ui(e.native,e.step_ticket);
            else forward_controller(e.native);
        } else if (e.kind == PHONE_BUTTON) {
            if(step_question_to_native(e.native,e.pad))continue;
            close_background_knob_fx(e.native,e.pad);
            if(step_confirm_to_native(e.native,e.pad))continue;
            if (current && !(seen&2)) { seen|=2; note("FIFO_BUTTON_ON_UI"); }
#ifdef MPC_SONG_UI
            if(e.pad&256u){if(!song_ui_button_ticket(e.native,e.down,e.workflow_ticket))forward_buttons(e.native);}
            else
#endif
#ifdef MPC_REAR_ROUTING
            if(e.pad&128u){if(!rear_ui_button(e.native))forward_buttons(e.native);}
            else
#endif
#ifdef MPC_COMPRESSOR
            if(e.pad&64u)compressor_ui_button(e.native,e.workflow_ticket);
            else
#endif
#ifdef MPC_CHORDS
            if(e.pad&32u){
                if(!chords_ui_button_at(e.native,e.when_ms)){
                    unsigned code=FIELD(e.native,8,unsigned char),down=FIELD(e.native,9,unsigned char)!=0;
                    note_native_button_requested(code,down);music_ui_requested(code,down);step_native_requested(code,down);
                    buttons_ui(e.native,e.step_ticket);
                }
            }
            else
#endif
#ifdef MPC_RESAMPLE_TRIAL
            if(e.pad&16u){if(!resample_ui_button(e.native,e.workflow_ticket))forward_buttons(e.native);}
            else
#endif
            if (e.pad&8u){workflow_buttons(e.native,e.workflow_ticket);}
            else if (e.pad&4u) {
                if (step_native_button_at(e.native,e.step_ticket,e.when_ms)==2)
                    forward_buttons(e.native);
            }
            else if (e.pad&2u) music_buttons(e.native);
            else if (current || note_native_active() || music_ui_active() || step_native_active()
#ifdef MPC_SONG_UI
                    ||song_ui_stems_name_pending()
#endif
#ifdef MPC_COMPRESSOR
                    ||compressor_ui_owns(PHONE_BUTTON,FIELD(e.native,8,unsigned char))
#endif
                    ) buttons_ui(e.native,e.step_ticket);
            else forward_buttons(e.native);
            /* Let native FX visibility/LED listeners finish before the next
             * queued K movement chooses between FX and an underlying page. */
            if(FIELD(e.native,8,unsigned char)==0x00&&FIELD(e.native,9,unsigned char))break;
        }
#ifdef MPC_REAR_ROUTING
        else if(e.kind==PHONE_REAR_PAD){rear_ui_pad(e.pad,(int)e.down);}
#endif
#ifdef MPC_RESAMPLE_TRIAL
        else if(e.kind==PHONE_RESAMPLE_PAD){
            resample_pad_ui(&e);
        }
#endif
        else if(e.kind==PHONE_WORKFLOW_PAD){workflow_pad(e.pad,(int)e.down,e.when_ms,e.workflow_ticket);
        }
#if defined(MPC_SONG_UI) && defined(MPC_PATTERN_TOOLS_TRIAL)
        else if(e.kind==PHONE_SONG_PATTERN_PAD){if(e.up)song_ui_pattern_pad_release(e.pad,e.workflow_ticket);else song_ui_pattern_pad_velocity(e.pad,(int)e.down,(e.midi[2]&127u)?e.midi[2]&127u:100u,e.workflow_ticket);}
#endif
        else if (e.kind==PHONE_STEP_PAD) {
            if(e.down)step_native_pad_velocity(e.pad,e.step_ticket,e.midi[0]);else step_native_pad_release(e.pad,e.step_ticket);
        } else if (e.kind==PHONE_STEP_SHORTCUT_PAD && e.pad<16) {
            unsigned bit=1u<<e.pad;
            if(e.down&&!(shortcut_forwarded&bit)&&step_native_shortcut(e.step_ticket)){
                shortcut_forwarded|=bit;
                if(step_native_pad_route(e.step_ticket)==3){
                    step_confirm_deadline=now_ms()+350;
                    atomic_store(&step_confirm_waiting,1);
                }
            }
            if (shortcut_forwarded&bit) {
                /* Native Shift events precede this in the same UI FIFO.
                 * Message data is inline; no borrowed buffer is retained. */
                _Alignas(8) unsigned char native[40];
                memcpy(native,e.native,16);memcpy(native+16,e.midi,24);
                ORIG(H_PAD,void(*)(void*))(native);
                if (e.up) shortcut_forwarded&=~bit;
            }
        } else if (e.kind == PHONE_PAD && current && state.enabled && !atomic_load(&input_fault)) {
            if (!(seen&4)) { seen|=4; note("FIFO_PAD_ON_UI"); }
            phone_pad(&state,e.pad+1,(int)e.down,e.when_ms);
            if (e.down) feedback_until[e.pad]=now_ms()+FEEDBACK_MIN_MS;
            write_native();
            /* The caret and text are drawn by our field paint: repaint after
             * every pad, or a cursor move (pads 1/3) stays invisible until
             * something else redraws the screen. */
            if (e.pad==3 || e.pad==11) lights();
            else feedback_refresh(now_ms());
            repaint();
        }
#ifdef MPC_MIXER_LIVE
        if (e.kind == PHONE_BUTTON && e.native[8] == 0x31 && mixer_ui_session) {
            struct mixer_control *control = mixer_session_control(mixer_ui_session);
            mixer_input_button(control,0x31,atomic_load(&native_buttons_down[0x31]),mixer_control_ticket(control));
        }
#endif
        /* Close the session between queued actions, even if a later native
         * button opens another naming window before the next timer tick. */
        if (atomic_exchange(&editor_destroyed,0)) stop();
        else if (editor && !visible()) stop();
    }
    atomic_fetch_sub(&ui_dispatching,1);
    return processed;
}

/* Hook the shared final sender, including callers which inline 0x159f910.
 * Conversion and SysEx packaging still use the original native functions. */
#ifdef MPC_SEQUENCE_COLOURS
static _Atomic uint64_t sequence_palette[16];
static _Atomic unsigned sequence_palette_enabled;
/* UI-only playhead read, using the same validated native owner chain and
 * 88-byte PositionInfo ABI as the Chords arpeggiator. No RGB/audio callback
 * reads Components or tempo services. Engine ticks are 960 per quarter. */
struct sequence_timing {double bpm;unsigned beat,bar;};
struct sequence_clock {uint64_t ms,serial;int64_t tick;double stopped;int valid,running;};
static struct sequence_timing sequence_timing(void){
    struct sequence_timing t={120,960,3840};
    void*app=FIELD((void*)base,0x71e3dc8,void*);
    if(!app||FIELD(app,0,uintptr_t)!=base+0x6e07288)return t;
    void*audio=FIELD(app,0xd8,void*);
    if(!audio||FIELD(audio,0,uintptr_t)!=base+0x6e0c430)return t;
    void*core=FIELD(audio,0x148,void*);
    if(!core||FIELD(core,0,uintptr_t)!=base+0x6e0cf38)return t;
    void*playhead=FIELD(core,0x490,void*);
    if(!playhead||FIELD(playhead,0,uintptr_t)!=base+0x6d8a418)return t;
    _Alignas(8) unsigned char position[88]={0};
    if(!FN(0x13ad070,int(*)(void*,void*))(playhead,position))return t;
    double bpm=FIELD(position,0,double);
    if(isfinite(bpm)&&bpm>=20&&bpm<=999)t.bpm=bpm;
    unsigned n=FIELD(position,8,unsigned),d=FIELD(position,12,unsigned);
    if(n>=1&&n<=32&&d>=1&&d<=64&&!(d&(d-1))){t.beat=3840/d;t.bar=t.beat*n;}
    return t;
}
static double sequence_clock_time(struct sequence_clock*c,uint64_t now,int running,
                                  uint64_t serial,int64_t tick,double bpm){
    if(!c->valid||c->running!=running){
        c->valid=1;c->running=running;c->serial=serial;c->tick=tick;c->ms=now;c->stopped=0;
    }
    if(running){
        if(c->serial!=serial){c->serial=serial;c->tick=tick;c->ms=now;}
        return (double)c->tick+(double)(now-c->ms)*bpm*960./60000.;
    }
    c->stopped+=(double)(now-c->ms)*bpm*960./60000.;c->ms=now;
    return c->stopped;
}
static unsigned sequence_brightness(int occupied,unsigned index,int selected,int playing,
                                    double when,int queued,const struct sequence_timing*t){
    int current=(int)index==(playing>=0?playing:selected);
    if(!occupied&&!current&&!queued)return 0;
    /* Other occupied slots keep the same level before/after Play. Neither a
     * native dark phase nor a playback transition dims the assigned palette. */
    if(!current&&!queued)return 192;
    double period=queued?t->beat*.5:playing>=0?t->beat:t->bar;
    double width=fmin(period/3.,t->bpm*960.*.090/60.);
    double phase=fmod(when,period);if(phase<0)phase+=period;
    /* Short full-colour flash over a visible background, never fully off. */
    return phase<width?255:96;
}
static int sequence_light(unsigned pad,uint64_t *out){
    if(pad>=16||!atomic_load(&sequence_palette_enabled))return 0;
    *out=atomic_load(&sequence_palette[pad]);return 1;
}
static void sequence_palette_tick(void){
    int bank=step_native_browser_bank(-1);
    /* While recording the native app keeps the Sample pad layout on the Seq
     * screen (no sequence selection until Stop): show its lights as they are. */
    /* Song page: the pads choose sequences too, so they use the same
     * Seq Colour palette (device request; stock lights them all green). */
    int song=0;
#ifdef MPC_SONG_UI
    song=song_ui_pads_active();
#endif
    /* Seq+Sample: the Seq screen stays but the pads are Sample pads (device
     * report: AM Mod lit sequences there). Leaving the Seq screen ends it. */
    if(atomic_load(&seq_sample_pads)&&!music_ui_sequence_visible()&&now_ms()-atomic_load(&seq_sample_since)>700)
        atomic_store(&seq_sample_pads,0);
    int seq_sample=atomic_load(&seq_sample_pads)&&!song;
    int enabled=music_pad_lighting_mode()&&(music_ui_sequence_visible()||song)&&bank>=0&&bank<8&&!(step_native_transport_state()&4u)&&!seq_sample&&
        !atomic_load(&native_mute_mode)&&!atomic_load(&pad_bank_held_long);
    static struct sequence_clock clock;
    static int previous_bank=-1,previous_transport=-1,previous_selected=-1;
    if(!enabled){clock.valid=0;previous_bank=-1;atomic_store(&sequence_palette_enabled,0);return;}
    unsigned present=music_ui_sequence_presence((unsigned)bank);
    int selected=music_ui_sequence_selected();
#ifdef MPC_SONG_UI
    if(song)selected=song_ui_selected_sequence();
#endif
    int transport=(step_native_transport_state()&3u)==3u;
    uint64_t serial;unsigned running=0;int64_t tick=step_native_clock_ticks(&serial,&running);
    uint64_t now=now_ms();struct sequence_timing timing=sequence_timing();
    if(!transport&&selected!=previous_selected)clock.valid=0;
    static uint64_t selected_since;if(selected!=previous_selected)selected_since=now;
    double when=sequence_clock_time(&clock,now,transport,serial,tick,timing.bpm);
    previous_selected=selected;
    /* Native queued pulse: a pad's own brightness changed at least three
     * times within 1.5 s (a single change is a refresh). */
    static unsigned last_native[16];static uint64_t changed_ms[16][3];
    int pulsing[16];
    for(unsigned i=0;i<16;++i){
        unsigned old=(unsigned)atomic_load(&original_lights[i]);
        unsigned v=(old>>16)&255;if(((old>>8)&255)>v)v=(old>>8)&255;if((old&255)>v)v=old&255;
        if(bank!=previous_bank||transport!=previous_transport){
            last_native[i]=v;memset(changed_ms[i],0,sizeof(changed_ms[i]));
        }
        if(v!=last_native[i]){last_native[i]=v;
            changed_ms[i][2]=changed_ms[i][1];changed_ms[i][1]=changed_ms[i][0];changed_ms[i][0]=now;}
        /* breathing: changed in the last 0.4 s, three changes within 1.2 s */
        pulsing[i]=changed_ms[i][2]&&now-changed_ms[i][0]<400&&now-changed_ms[i][2]<1200;
    }
    /* Native semantics (lab trace): the context's sequence is the one that
     * plays; a pad selected while playing is only queued, and the native app
     * breathes it until the switch at the end of the bar. */
    previous_bank=bank;previous_transport=transport;
    struct step_transport_view source={0,0,selected,-1,-1,0};
    if(step_native_transport_view)step_native_transport_view(&source);
    int playing=transport?source.sequence:-1;
    for(unsigned i=0;i<16;++i){
        unsigned index=(unsigned)bank*16+i;
        int queued=transport&&pulsing[i]&&(int)index!=playing;
        unsigned brightness=sequence_brightness(!!(present&(1u<<i)),index,selected,playing,when,queued,&timing);
        int chosen=music_sequence_colour((unsigned)bank*16+i);
        unsigned colour=music_identity_rgb(chosen);
        /* Agreed: the selected sequence pad blinks white like the Sample
         * cursor (Mod Settings Cursor pulse; Steady keeps it white). */
        if((int)index==selected&&!queued&&music_cursor_on(now-selected_since,500)){
            atomic_store(&sequence_palette[i],pad_light(PAD_SELECT,.95f));continue;
        }
        if((int)index==selected&&brightness<96)brightness=96;
        /* Assigned hue is retained in both pulse and background phases. */
        unsigned red=((colour>>16)&255)*brightness/255;
        unsigned green=((colour>>8)&255)*brightness/255;
        unsigned blue=(colour&255)*brightness/255;
        float intensity=1;uint32_t bits;memcpy(&bits,&intensity,4);
        atomic_store(&sequence_palette[i],(uint64_t)((red<<16)|(green<<8)|blue)|((uint64_t)bits<<32));
    }
    atomic_store(&sequence_palette_enabled,1);
}
#endif
/* UI Timer publishes screen ownership; RGB callbacks must not inspect native
 * Components, which may belong to another thread. */
static _Atomic unsigned pad_colour_sample_layout,pad_colour_native_workflow,pad_colour_cursor_white,pad_colour_source_white;
static _Atomic int pad_colour_native_occupied=-1;
static _Atomic int pad_colour_native_selected=-1;
static _Atomic uint64_t pad_colour_chop_phase,pad_colour_target_phase;
static _Atomic int pad_colour_chop_source=-1;
static _Atomic int pad_colour_copy_source=-1; /* latched native Copy source, absolute index */
static _Atomic int pad_colour_bank;
/* Sample pad layout: the user's Pad Colour (Mix, K2) keeps the
 * native brightness of each pad (dim loaded, bright playing) and replaces
 * only its hue. Stock (0) passes the native colour through. */
static _Atomic unsigned compressor_pad_layout;
static _Atomic unsigned pad_colour_hide_levels_cursor;
static _Atomic uint64_t pad_colour_levels_background[16];
/* UI publishes the native SixteenLevelLighting1545930 base underneath the
 * selection layer. RGB producer consumes values only, never native objects. */
static void pad_colour_cursor_tick(unsigned on,unsigned mode,unsigned origin){
 int hide=on&&mode!=8&&!music_pad_cursor_visible(step_native_transport_state())&&
     !step_native_active()&&!atomic_load(&pad_colour_native_workflow)&&
     atomic_load(&pad_colour_sample_layout)&&!atomic_load(&compressor_pad_layout);
 if(hide)for(unsigned i=0;i<16;++i){
  int replace=0;uint64_t light=mode==1?music_pad_light(music_published(),i,(int)origin,&replace):0;
  if(!replace){uint32_t hue=mode==0?0xffff00u:mode==1?0xa000ffu:mode==2?FIELD(base,0x71ebba8,uint32_t):0;
   uint32_t rgb=FN(0x1a4c9d0,uint32_t(*)(uint32_t,float))(hue,(float)i/16.f);
   light=pad_light(rgb,1.f);
  }
  atomic_store(&pad_colour_levels_background[i],light);
 }
 atomic_store(&pad_colour_hide_levels_cursor,(unsigned)hide);
}
static _Atomic unsigned settings_pad_mask;
static _Atomic int settings_pad_bank=-1;
static int settings_pad_visible(void){
#ifdef MPC_MIXER_LIVE
    if((atomic_load(&mixer_route)&MIXER_OPEN)&&!atomic_load(&mixer_stock_pads))return 0;
#endif
#ifdef MPC_REAR_ROUTING
    if(rear_ui_pad_owns())return 0;
#endif
    return music_ui_pad_settings_visible();
}
static int settings_pad_light(unsigned pad,uint64_t *out){
    int bank=atomic_load(&settings_pad_bank);
    if(bank<0||pad>=16||!settings_pad_visible()||!music_pad_lighting_mode())return 0;
    unsigned mask=atomic_load(&settings_pad_mask);
    *out=mask&(1u<<pad)?pad_light(music_pad_rgb((unsigned)bank*16+pad),PAD_BRIGHT_CONTENT):0;
    return 1;
}
static void settings_pad_tick(int bank){
    if((!settings_pad_visible()&&!atomic_load(&compressor_pad_layout))||!music_pad_lighting_mode()){
        atomic_store(&settings_pad_bank,-1);return;
    }
    void *things=note_native_context();
    void *program=things?FIELD(things,0xb8,void*):NULL;
    if(!program||bank<0||bank>=8){atomic_store(&settings_pad_bank,-1);return;}
    unsigned occupied=0;
    for(unsigned pad=0;pad<16;++pad){
        void *instrument=FN(0x286bbe0,void*(*)(void*,int))(program,bank*16+(int)pad);
        if(instrument&&FN(0x2804760,int(*)(void*))(instrument))occupied|=1u<<pad;
    }
    atomic_store(&settings_pad_mask,occupied);
    atomic_store(&settings_pad_bank,bank);
}
static int pad_colour_light(unsigned pad,uint64_t *out){
    if(!music_pad_lighting_mode()||pad>=16||!atomic_load(&pad_colour_sample_layout)||atomic_load(&led_enabled))return 0;
    int bank=atomic_load(&pad_colour_bank);if(bank<0||bank>=8)return 0;
    if(atomic_load(&compressor_pad_layout)){
        unsigned used=atomic_load(&settings_pad_mask)&(1u<<pad);
        unsigned selected=atomic_load(&last_pad_pressed);
        uint32_t hue=used?music_pad_rgb((unsigned)bank*16+pad):PAD_SELECT;
        *out=selected==pad?pad_source_light(hue,atomic_load(&pad_colour_target_phase)):
             (used?pad_light(hue,PAD_BRIGHT_CONTENT):0);return 1;
    }
    if(atomic_load(&pad_colour_native_workflow)){
        unsigned kind=atomic_load(&pad_colour_native_workflow);
        if(kind==6){
            unsigned raw=(unsigned)atomic_load(&original_lights[pad])&0xffffffu;unsigned index=(unsigned)bank*16+pad;
            int occupied=atomic_load(&pad_colour_native_occupied);int used=occupied>=0&&((unsigned)occupied&(1u<<pad));
            unsigned r=(raw>>16)&255,g=(raw>>8)&255,b=raw&255;
            /* Device log: stock record screen = loaded pad 061f29 (pulsing blue ramp), chosen pad ff7700,
             * recording ff0000. Red stays red; the chosen pad pulses; loaded pads show their own colour. */
            if(raw==0xff0000u){*out=pad_light(PAD_DANGER,PAD_BRIGHT_DANGER);return 1;}
            if(r<=0x20&&g>=0x1f&&b>=g)used=1;
            int marked=raw==0xff7700u||(g>r&&g>b&&r>0x20);
#ifdef MPC_COMPRESSOR
            /* Compressor pad pick is not a destination: no free-green / used-red, just a blinking cursor. */
            if(compressor_ui_active()){
                *out=marked?pad_source_light(used?music_pad_rgb(index):PAD_SELECT,atomic_load(&pad_colour_target_phase))
                           :pad_light(used?music_pad_rgb(index):0,used?.70f:0.f);return 1;}
#endif
            *out=pad_target_colour(index,used,marked,marked,atomic_load(&pad_colour_target_phase));return 1;
        }
        if(kind==5){
            /* Stock sequence-resample destination dialog (device log: light blue 061f29 = loaded pad,
             * other lit colours = the chosen target). Show pad/track colours and a white-blinking cursor. */
            unsigned raw=(unsigned)atomic_load(&original_lights[pad])&0xffffffu;
            unsigned index=(unsigned)bank*16+pad;uint64_t phase=atomic_load(&pad_colour_target_phase);
            if(!raw){*out=0;return 1;}
            if(raw==0x061f29u){*out=pad_light(music_pad_rgb(index),.70f);return 1;}
            *out=pad_source_light(music_pad_rgb(index),phase);return 1;
        }
        unsigned raw=(unsigned)atomic_load(&original_lights[pad]);
        int occupied=atomic_load(&pad_colour_native_occupied);
        int used=occupied>=0&&((unsigned)occupied&(1u<<pad));
        uint64_t phase=atomic_load(&pad_colour_target_phase);
        unsigned index=(unsigned)bank*16+pad;
        if(kind==2||kind==3){
            /* Native Copy encoding (device log): source = pulsing pure green
             * (003000..00e800, 000000 in its off phase), chosen target =
             * ff0000 whether free or occupied. Agreed rules: source blinks
             * white/own colour, target free = Free colour, target occupied =
             * Occupied colour (steady), others own colour dim, empty off. */
            uint32_t hue=(kind==3?music_identity_rgb((unsigned)(music_sequence_colour?music_sequence_colour(index):0)):music_pad_rgb(index));
            unsigned r=(raw>>16)&255,g=(raw>>8)&255,b=raw&255;
            if(!r&&!b&&g)atomic_store(&pad_colour_copy_source,(int)index);
            if((int)index==atomic_load(&pad_colour_copy_source)&&raw!=0xff0000){
                *out=pad_source_light(used?hue:PAD_SELECT,phase);return 1;
            }
            if(raw==0xff0000){*out=pad_light(used?PAD_DANGER:PAD_FREE,used?PAD_BRIGHT_DANGER:.60f);return 1;}
            *out=pad_light(used?hue:0,used?.18f:0);return 1;
        }
        int muted=used&&(atomic_load(&pad_colour_native_muted)&(1u<<pad));
        /* Browser + Mute (device report: red, never grey): native Mute
         * emits ff0000 muted / ff7700 playable. Agreed Mute look: own colour
         * brighter, muted = Occupied/danger colour; outside Mute, muted
         * loaded pads are grey (Muted colour) as on the Sample screen. */
        if(kind==1&&(atomic_load(&native_mute_mode)||atomic_load(&native_buttons_down[0x2b]))){
            if(!used){*out=pad_light(0,0);return 1;}
            *out=raw==0xff0000u||muted?pad_light(PAD_DANGER,.80f):pad_light(music_pad_rgb((unsigned)bank*16+pad),.70f);return 1;
        }
        /* Replacement target is pinned across playing and bank changes.
         * Ignore every native cursor marker while other pads still play. */
        if(kind==1&&workflow_replacement_active&&workflow_replacement_active()){
            *out=atomic_load(&pad_colour_native_selected)==(int)index?
                pad_light(PAD_FREE,.8f):pad_light(used?music_pad_rgb(index):0,used?.18f:0);return 1;
        }
        /* Sample browser (kind 1): selected load pad. */
        if(kind==1&&atomic_load(&pad_colour_native_selected)==(int)index){
            *out=pad_source_light(used?music_pad_rgb((unsigned)bank*16+pad):0,phase);return 1;
        }
        if(occupied>=0){
            int marked=raw==0xff0000||raw==0xffffff;
            if(muted&&!marked){*out=pad_light(PAD_MUTED,.32f);return 1;}
            *out=pad_target_colour(index,used,marked,marked,phase);return 1;
        }
        return 0;
    }
    /* Mute mode and held Mute (0x23) still show the native colours (their
     * per-pad meaning is not decoded yet). Held Erase (0x09) keeps the user's
     * pad colours (agreed rules, PREF-05): occupied pads stay in their hue at
     * content brightness, empty pads stay off. */
    if(atomic_load(&native_mute_mode)||atomic_load(&pad_bank_held_long))return 0;
    int erase_held=atomic_load(&native_buttons_down[0x09]);
    unsigned enabled=0,mode=0,origin=0;music_lighting_levels_state(&enabled,&mode,&origin);
    if(enabled&&mode!=8&&atomic_load(&pad_colour_hide_levels_cursor)&&
       (unsigned)atomic_load(&original_lights[pad])==0xff7700u){
        *out=atomic_load(&pad_colour_levels_background[pad]);return 1;
    }
    if(enabled&&mode==8){
        unsigned raw=(unsigned)atomic_load(&original_lights[pad]);
        unsigned top=(raw>>16)&255;if(((raw>>8)&255)>top)top=(raw>>8)&255;if((raw&255)>top)top=raw&255;
        int source=atomic_load(&pad_colour_chop_source);
        if(source<0||source>=128)return 0;
        uint32_t hue=music_pad_rgb((unsigned)source);
        *out=raw==0xff7700&&music_pad_cursor_visible(step_native_transport_state())?pad_focus_light(hue,PAD_BRIGHT_CONTENT,atomic_load(&pad_colour_chop_phase)):pad_light(top?hue:0,top?PAD_BRIGHT_CONTENT:0);
        return 1;
    }
    if(enabled||(step_native_active()&&!step_native_sound_layout())
#ifdef MPC_CHORDS
       ||chords_active()
#endif
       )return 0;
    unsigned old=(unsigned)atomic_load(&original_lights[pad]);
    unsigned level=(old>>16)&255;if(((old>>8)&255)>level)level=(old>>8)&255;if((old&255)>level)level=old&255;
    if(!level)return 0;
    unsigned colour=music_pad_rgb((unsigned)bank*16+pad);
    if(erase_held){*out=pad_light(colour,PAD_BRIGHT_CONTENT);return 1;}
    unsigned red=((colour>>16)&255)*level/255,green=((colour>>8)&255)*level/255,blue=(colour&255)*level/255;
    float intensity=1;uint32_t bits;memcpy(&bits,&intensity,4);
    *out=(uint64_t)((red<<16)|(green<<8)|blue)|((uint64_t)bits<<32);return 1;
}
#ifdef MPC_MIXER_LIVE
static int mixer_light(unsigned pad,uint64_t *out)
{
    if (pad < 16 && atomic_load(&mixer_select_enabled) && !atomic_load(&mixer_stock_pads) && (atomic_load(&mixer_route) & MIXER_OPEN)) {
        *out = atomic_load(&mixer_select_lights[pad]);
        return 1;
    }
    uint32_t native=(uint32_t)atomic_load(&original_lights[pad]);
    if(!mixer_leds_light(pad,native,out))return 0;
    if(atomic_load(&mixer_project_invalidated)||atomic_load(&mixer_input_fault)||
       atomic_load(&native_mute_mode)||atomic_load(&native_buttons_down[0x2b])||
       atomic_load(&native_buttons_down[0x09]))
        *out=(UINT64_C(0x3f800000)<<32)|native;
    return 1;
}
#endif
static void rgb(void *s,uint32_t colour,unsigned pad)
{
    if (pad < 16) {
        if(atomic_load(&tap_tempo_hold))return;
        atomic_store(&sender,(uintptr_t)s);
        atomic_store(&original_lights[pad],colour);
        step_native_observe_rgb(pad,colour);
        atomic_fetch_or(&light_mask,1u << pad);
#ifdef MPC_MIXER_LIVE
        mixer_leds_native_rgb(pad);
#endif
        if(atomic_load(&startup_pads))return; /* startup row animation owns the pads */
        uint64_t palette_colour;
        if(music_ui_transfer_light(pad,&palette_colour)||music_ui_palette_light(pad,&palette_colour)||settings_pad_light(pad,&palette_colour)){
            uint32_t packed=FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&palette_colour);
            send_pad_rgb(s,packed,pad);return;
        }
#ifdef MPC_PATTERN_TOOLS_TRIAL
        if(step_pattern_light(pad,&palette_colour)){
            send_pad_rgb(s,FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&palette_colour),pad);return;
        }
#ifdef MPC_SONG_UI
        if(song_ui_name_light&&song_ui_name_light(pad,&palette_colour)){
            send_pad_rgb(s,FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&palette_colour),pad);return;
        }
#endif
#endif
#ifdef MPC_KNOB_RESET
        if((knob_reset_ticket()&2)&&atomic_load(&pad_bank_held_long)){ORIG(H_RGB,void(*)(void*,uint32_t,unsigned))(s,colour,pad);return;}
#endif
        {uint64_t seq_colour;if(seqmute_light(pad,&seq_colour)){send_pad_rgb(s,FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&seq_colour),pad);return;}}
        uint64_t workflow_colour;
#ifdef MPC_REAR_ROUTING
        if(rear_ui_light(pad,&workflow_colour)){
            uint32_t packed=FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&workflow_colour);
            ORIG(H_RGB,void(*)(void*,uint32_t,unsigned))(s,packed,pad);return;
        }
#endif
#ifdef MPC_STOCK_RESAMPLE
        if(resample_ui_light(pad,&workflow_colour)){
            uint32_t packed=FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&workflow_colour);
            send_pad_rgb(s,packed,pad);return;
        }
#endif
#if defined(MPC_SONG_UI)&&defined(MPC_SEQUENCE_COLOURS)
        if(song_ui_pads_active()&&sequence_light(pad,&workflow_colour)){
            uint32_t packed=FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&workflow_colour);
            send_pad_rgb(s,packed,pad);return;
        }
#endif
        if(workflow_light(pad,&workflow_colour)){
            uint32_t packed=FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&workflow_colour);
            send_pad_rgb(s,packed,pad);return;
        }
        if (atomic_load(&led_enabled)) {
            struct phone_input colours = {0};
            colours.numeric = (int)atomic_load(&led_numeric);
            colours.uppercase = (int)atomic_load(&led_uppercase);
            colours.held = atomic_load(&led_pressed);
            uint64_t replacement = phone_light(&colours,pad + 1);
            uint32_t packed = FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&replacement);
            send_pad_rgb(s,packed,pad);
            return;
        }
        uint64_t replacement;
        if (
#ifdef MPC_MIXER_LIVE
            performance_pad_light(pad,&replacement) ||
            mixer_light(pad,&replacement) ||
#endif
            workflow_light(pad,&replacement)
            ||(atomic_load(&pad_colour_native_workflow)&&pad_colour_light(pad,&replacement))
            || step_native_light(pad,&replacement)
#ifdef MPC_SEQUENCE_COLOURS
            || sequence_light(pad,&replacement)
#endif
            || pad_colour_light(pad,&replacement)
        ) {
            uint32_t packed=FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&replacement);
            send_pad_rgb(s,packed,pad);return;
        }
    }
    send_pad_rgb(s,colour,pad);
}
/* r27q-fix4 diagnostic (stderr -> MPC_CLONE_TRIAL.txt on power-off):
 * one line per change of lighting context/owners, at most 240 lines.
 * Owner per pad: W mod workflow, N native workflow, C chords, S steps,
 * Q sequence colours, P pad colour, - native passthrough. Read-only. */
static void lights_diagnostic(void){
    static unsigned lines;static char last[160];
    if(lines>=800)return;
    unsigned on=0,mode=0,origin=0;music_lighting_levels_state(&on,&mode,&origin);
    char owners[17];unsigned raw_mask=0;
    for(unsigned i=0;i<16;++i){
        uint64_t l;char o='-';
#ifdef MPC_PATTERN_TOOLS_TRIAL
        if(step_pattern_light(i,&l))o='R';
        else
#endif
        if(workflow_light(i,&l))o='W';
        else if(atomic_load(&pad_colour_native_workflow)&&pad_colour_light(i,&l))o='N';
#ifdef MPC_CHORDS
        else if(chords_light(i,&l))o='C';
#endif
        else if(step_native_light(i,&l))o='S';
#ifdef MPC_SEQUENCE_COLOURS
        else if(sequence_light(i,&l))o='Q';
#endif
        else if(pad_colour_light(i,&l))o=(l&0xffffffu)?'P':'p';
        owners[i]=o;if(atomic_load(&original_lights[i])&0xffffffu)raw_mask|=1u<<i;
    }
    owners[16]=0;
    char line[160];
    snprintf(line,sizeof(line),"lv=%u/%u/%u nw=%u sl=%u seq=%d tr=%u erase=%d mute=%u src=%d raw=%04x own=%s",
        on,mode,origin,atomic_load(&pad_colour_native_workflow),atomic_load(&pad_colour_sample_layout),
        music_ui_sequence_visible(),step_native_transport_state(),(int)atomic_load(&native_buttons_down[0x09]),
        atomic_load(&native_mute_mode),atomic_load(&pad_colour_chop_source),raw_mask,owners);
    if(!strcmp(line,last))return;
    memcpy(last,line,sizeof(line));++lines;
    char raws[16*7+1];
    for(unsigned i=0;i<16;++i)snprintf(raws+i*7,8,"%06x ",(unsigned)atomic_load(&original_lights[i])&0xffffffu);
    fprintf(stderr,"PAD_LIGHTS %s copy=%d sel=%d occ=%x raw: %s\n",line,workflow_copy_mode_id(),
        atomic_load(&pad_colour_native_selected),(unsigned)atomic_load(&pad_colour_native_occupied),raws);
}
extern int resample_ui_active_w(void) __asm__("resample_ui_active") __attribute__((weak));
extern void workflow_want_occupancy_w(void) __asm__("workflow_want_occupancy") __attribute__((weak));
#define RESAMPLE_DIALOG_IDLE (!resample_ui_active_w||!resample_ui_active_w())
static void send_step_lights(void)
{
    if(atomic_load(&tap_tempo_hold))return;
    atomic_store(&tap_tempo_mod_palette,music_pad_lighting_mode() &&
        (note_native_sample_visible() || music_ui_sequence_visible()));
    {static uint64_t bank_since;uint64_t t=now_ms();
     if(atomic_load(&native_buttons_down[0x23])){if(!bank_since)bank_since=t;}else bank_since=0;
     atomic_store(&pad_bank_held_long,bank_since&&t-bank_since>=300);}
    /* The compressor still plays the current Sample bank. Its algorithm and
     * Bypass do not change pad ownership. Other FX keep native status colours. */
    unsigned compressor_pads=0;
#ifdef MPC_COMPRESSOR
    compressor_pads=compressor_ui_active();
#endif
    atomic_store(&compressor_pad_layout,compressor_pads);
    unsigned native_workflow=workflow_native_pad_colours();
    {uint64_t since=atomic_load(&seq_resample_dialog_since);if(since&&(now_ms()-since>45000||atomic_load(&native_buttons_down[0x0c])||!music_ui_sequence_visible())){atomic_store(&seq_resample_dialog_since,0);since=0;}
     if(!native_workflow&&since)native_workflow=5;}
    /* Stock Sample Record target screen: all 16 pads yellow (333300), the chosen pad pulses green. */
    if(!compressor_pads&&!native_workflow&&RESAMPLE_DIALOG_IDLE&&!step_native_active()&&!(music_ui_sequence_visible_weak&&music_ui_sequence_visible_weak())){unsigned yellow=0;for(unsigned i=0;i<16;++i)if(((unsigned)atomic_load(&original_lights[i])&0xffffffu)==0x333300u)++yellow;
        if(yellow>=15){native_workflow=6;if(workflow_want_occupancy_w)workflow_want_occupancy_w();}}
    if(!compressor_pads&&!native_workflow&&!note_native_sample_visible()&&RESAMPLE_DIALOG_IDLE&&!step_native_active()&&!(music_ui_sequence_visible_weak&&music_ui_sequence_visible_weak())){
        unsigned occ=0,chosen=0,bad=0;
        for(unsigned i=0;i<16;++i){unsigned c=(unsigned)atomic_load(&original_lights[i])&0xffffffu;
            unsigned r=(c>>16)&255,g=(c>>8)&255,b=c&255;
            if(!c)continue;
            if(c==0xff7700u||c==0xff0000u){++chosen;continue;}
            if(r<=0x20&&g>=0x1f&&b>=g){++occ;continue;}
            ++bad;}
        /* chosen==0: the "Tap pad to record" frame, loaded pads only (device log r29zzg). */
        if(!bad&&(chosen==1||(chosen==0&&occ>=1))){native_workflow=6;if(workflow_want_occupancy_w)workflow_want_occupancy_w();}
    }
    /* Copy Sequence (kind 3): remember chosen targets (native ff0000) and,
     * when Copy closes, give every target that now holds a sequence the
     * source sequence's colour (device report: colour was not carried). */
    {static uint64_t targets[2];static int was_seq_copy;
     if(native_workflow==3){int b=step_native_browser_bank(-1);
        if(b>=0&&b<8)for(unsigned i=0;i<16;++i)if((unsigned)atomic_load(&original_lights[i])==0xff0000u){unsigned n=(unsigned)b*16+i;targets[n/64]|=1ull<<(n%64);}
        was_seq_copy=1;}
     else if(was_seq_copy){was_seq_copy=0;int source=atomic_load(&pad_colour_copy_source);
        if(source>=0&&source<128&&music_sequence_colour&&music_set_sequence_colour&&music_ui_sequence_presence){int colour=music_sequence_colour((unsigned)source);
            for(unsigned n=0;n<128;++n)if((targets[n/64]>>(n%64))&1&&(int)n!=source&&(music_ui_sequence_presence(n/16)>>(n%16)&1)){
                music_set_sequence_colour(n,(unsigned)colour);if(music_sequence_mutes_clear)music_sequence_mutes_clear(n);fprintf(stderr,"COPY_SEQUENCE_COLOUR %d->%u colour=%d seq_mutes=cleared\n",source,n,colour);}}
        targets[0]=targets[1]=0;}}
    if(native_workflow!=2&&native_workflow!=3)atomic_store(&pad_colour_copy_source,-1);
    atomic_store(&pad_colour_native_workflow,native_workflow);
    atomic_store(&pad_colour_native_occupied,workflow_native_occupied());
    atomic_store(&pad_colour_native_muted,workflow_native_muted?workflow_native_muted():0u);
    atomic_store(&pad_colour_native_selected,workflow_native_selected());
    int bank=step_native_browser_bank(-1);
    if(bank<0&&(native_workflow==6||compressor_pads)&&step_native_bank_or_last)bank=step_native_bank_or_last();
    atomic_store(&pad_colour_bank,bank);
    settings_pad_tick(bank);
    uint64_t selection_phase=now_ms();
    atomic_store(&pad_colour_cursor_white,music_cursor_on(selection_phase,500));
    atomic_store(&pad_colour_source_white,selection_phase%1000<80||(selection_phase%1000>=180&&selection_phase%1000<260));
    atomic_store(&pad_colour_target_phase,selection_phase);
    /* Resolve Chop focus on UI only. Its first frame must be white even if
     * selection occurs in the old cursor's identity phase. */
    static int last_chop=-1,last_source=-1;static uint64_t chop_since;
    unsigned on=0,mode=0,origin=0;music_lighting_levels_state(&on,&mode,&origin);
    int focus=-1,source=-1;
    if(on&&mode==8&&!native_workflow){int bank=atomic_load(&pad_colour_bank);
        /* origin is a 16-Levels reference position, not the source sound.
         * Resolve the actual retained instrument before publishing to RGB. */
        void *things=note_native_context(),*program=things?FIELD(things,0xb8,void*):NULL;
        void *instrument=things?FIELD(things,0x668,void*):NULL;
        if(program&&instrument){int index=FN(0x286bc20,int(*)(void*,void*))(program,instrument);if(index>=0&&index<128)source=index;}
        for(unsigned i=0;i<16;++i)if((unsigned)atomic_load(&original_lights[i])==0xff7700){focus=bank*16+(int)i;break;}}
    atomic_store(&pad_colour_chop_source,source);
    if(focus!=last_chop||source!=last_source){last_chop=focus;last_source=source;chop_since=selection_phase;}
    atomic_store(&pad_colour_chop_phase,selection_phase-chop_since);
    atomic_store(&pad_colour_sample_layout,native_workflow||step_native_sound_layout()||
#ifdef MPC_COMPRESSOR
        compressor_ui_active()||
#endif
        (music_ui_sequence_visible()?(!!(step_native_transport_state()&4u)||!!atomic_load(&seq_sample_pads)):!!note_native_sample_shown()));
#ifdef MPC_SEQUENCE_COLOURS
    sequence_palette_tick();
#endif
    pad_colour_cursor_tick(on,mode,origin);
    static unsigned owned;
    static uint64_t previous[16];
    static uint64_t workflow_generation;
    uintptr_t s=atomic_load(&sender);
#ifdef MPC_KNOB_RESET
    if((knob_reset_ticket()&2)&&atomic_load(&pad_bank_held_long)){
        if(s)for(unsigned i=0;i<16;++i)if(atomic_load(&light_mask)&(1u<<i))
            ORIG(H_RGB,void(*)(void*,uint32_t,unsigned))((void*)s,(uint32_t)atomic_load(&original_lights[i]),i);
        owned=0;return;
    }
#endif
    if (!s) {owned=0;return;}
    {static int was;
     int loading=startup_project_loading?startup_project_loading():workflow_startup_loading?workflow_startup_loading():0;
     loading=loading&&music_pad_lighting_mode();
     atomic_store(&startup_pads,(unsigned)loading);
     if(loading){
        /* One pad runs left to right, top to bottom: 13..16, 9..12, 5..8, 1..4. */
        unsigned step=(unsigned)((now_ms()/100u)%16u),lit=(3u-step/4u)*4u+step%4u;
        for(unsigned i=0;i<16;++i){
            uint64_t light=i==lit?pad_light(PAD_PLAYHEAD,.90f):pad_light(0,0);
            if(!(owned&(1u<<i))||previous[i]!=light){previous[i]=light;
                uint32_t packed=FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&light);
                ORIG(H_RGB,void(*)(void*,uint32_t,unsigned))((void*)s,packed,i);}
        }
        owned=0xffffu;was=1;return;
     }
     /* Loaded: let the native layer re-emit the real pad state. */
     if(was){was=0;music_lighting_request_refresh();}}
    uint64_t palette_epoch=workflow_palette_generation();
    int force_palette=palette_epoch!=workflow_generation;workflow_generation=palette_epoch;
    /* Events, Steps and Piano Roll share the same native screen. Force
     * an RGB frame on both edges even if the cached colours compare equal. */
    static unsigned previous_roll;
    unsigned in_roll=!!(step_native_ticket()&STEP_TICKET_PIANO);
    force_palette|=previous_roll!=in_roll;
    previous_roll=in_roll;
    uint64_t workflow_probe;int workflow_colours=workflow_light(0,&workflow_probe);
#ifdef MPC_PATTERN_TOOLS_TRIAL
    workflow_colours|=step_pattern_light(0,&workflow_probe);
#endif
#ifdef MPC_STOCK_RESAMPLE
    static uint64_t resample_generation;
    uint64_t resample_epoch=resample_ui_palette_generation();
    force_palette|=resample_epoch!=resample_generation;resample_generation=resample_epoch;
    workflow_colours|=resample_ui_light(0,&workflow_probe);
#endif
    /* A mod workflow (Extract, Copy, Stereo > Mono, browser) owned the pads
     * while the native layer may have repainted underneath (e.g. Extract
     * changes the program). On release, ask the native layer to re-emit. */
    {static int workflow_was;int now_workflow=workflow_colours||(int)native_workflow;
     if(workflow_was&&!now_workflow){music_lighting_request_refresh();}
     workflow_was=now_workflow;}
    if (atomic_load(&led_enabled)&&!workflow_colours) {owned=0;return;}
    /* After a mode change (Chords, 16 Levels, Sample/Seq screens) the native
     * app repaints only pads it thinks changed. Resend its own colours for
     * every pad we do not override for a few ticks, so no pad keeps a colour
     * from the mode just left. */
    static unsigned last_mode=~0u,resync;
    {
        unsigned enabled=0,mode=0,origin=0;music_lighting_levels_state(&enabled,&mode,&origin);
        unsigned m=(enabled?1u:0u)|((mode&7u)<<1)|(note_native_sample_visible()?16u:0u)|
                   (music_ui_sequence_visible()?32u:0u)|(step_native_active()?64u:0u)
#ifdef MPC_CHORDS
                   |(chords_active()?128u:0u)
#endif
#ifdef MPC_COMPRESSOR
                   |(compressor_ui_active()?256u:0u)
#endif
                   |(atomic_load(&native_mute_mode)?512u:0u)|(music_pad_lighting_mode()?1024u:0u)
#ifdef MPC_REAR_ROUTING
                   |(rear_ui_pad_owns()?2048u:0u)
#endif
                   |(synth_keys_on_screen()?4096u:0u);
        if(m!=last_mode){last_mode=m;resync=6;}
    }
    for(unsigned i=0;i<16;++i) {
        uint64_t light;unsigned bit=1u<<i;
        if (music_ui_transfer_light(i,&light) || music_ui_palette_light(i,&light) || settings_pad_light(i,&light) ||
#ifdef MPC_PATTERN_TOOLS_TRIAL
            step_pattern_light(i,&light) ||
#endif
#ifdef MPC_SONG_UI
            (song_ui_name_light&&song_ui_name_light(i,&light)) ||
#endif
            performance_pad_light(i,&light) ||

#ifdef MPC_REAR_ROUTING
            rear_ui_light(i,&light) ||
#endif
#ifdef MPC_STOCK_RESAMPLE
            resample_ui_light(i,&light) ||
#endif
            seqmute_light(i,&light) ||
#if defined(MPC_SONG_UI)&&defined(MPC_SEQUENCE_COLOURS)
            /* Song / Song Export: sequence colours win over the browser-style
             * occupancy layers (device report: Export lit them stock green). */
            (song_ui_pads_active()&&sequence_light(i,&light)) ||
#endif
            workflow_light(i,&light)
            ||(atomic_load(&pad_colour_native_workflow)&&pad_colour_light(i,&light))
#ifdef MPC_MIXER_LIVE
            || mixer_light(i,&light)
#endif
            || step_native_light(i,&light)
#ifdef MPC_SEQUENCE_COLOURS
            || sequence_light(i,&light)
#endif
            || pad_colour_light(i,&light)
        ) {
            int changed = force_palette || !(owned&bit) || previous[i]!=light;
#ifdef MPC_MIXER_LIVE
            uint32_t packed=FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&light);
            changed |= (atomic_load(&last_sent_mask)&bit) && atomic_load(&last_sent_rgb[i])!=packed;
            changed |= !!(atomic_load(&rgb_collision)&bit) || atomic_load(&rgb_sending[i]);
#endif
            if (changed) {
                previous[i]=light;
#ifdef MPC_MIXER_LIVE
                atomic_fetch_and(&rgb_collision,~bit);
#endif
#ifndef MPC_MIXER_LIVE
                uint32_t packed=FN(0x23b00c0,uint32_t(*)(const uint64_t*))(&light);
#endif
                send_pad_rgb((void*)s,packed,i);
            }
            owned|=bit;
        } else if ((owned&bit)||resync) {
            if(atomic_load(&light_mask)&bit)
                send_pad_rgb((void*)s,(uint32_t)atomic_load(&original_lights[i]),i);
            owned&=~bit;
        }
    }
    if(resync)--resync;
    lights_diagnostic();
}
static int mixer_buttons_active(void)
{
#ifdef MPC_MIXER_LIVE
    struct mixer_control *c=mixer_session_control(mixer_ui_session);
    return c&&mixer_control_active(c);
#else
    return 0;
#endif
}
/* Mixer uses only Mute among the blue buttons: Mute glows dimly until pressed,
 * 16 Levels, Chop and Loop stay dark. */
static unsigned mixer_button_value(unsigned code,unsigned value)
{
#ifdef MPC_MIXER_LIVE
    if(code==0x4a&&mixer_control_plugin_editor(mixer_session_control(mixer_ui_session)))return atomic_load(&native_buttons_down[code])?2u:1u;
    if(code==0x28||code==0x4a){unsigned keys=0,pick=0;if(mixer_synth_open(&keys,&pick))return (code==0x28?keys:pick)?2u:1u;} /* lit on the Synth page */
#endif
    if(code==0x28||code==0x4b||code==0x4a)return 0; /* 16 Levels, Chop, Loop */
    if(code==0x2b&&!value)return 1;
    return value;
}
static void mixer_button_sync(void)
{
    static int last;
    int now=mixer_buttons_active();
    uintptr_t s=atomic_load(&button_sender);
    if(!s||now==last)return;
    last=now;
    {
        char list[600];size_t used=0;list[0]=0;
        for(unsigned c=0;c<128&&used+16<sizeof list;++c){
            unsigned v=atomic_load(&native_button_lights[c]);
            if(v)used+=(size_t)snprintf(list+used,sizeof list-used," %02x=%u",c,v);
        }
        fprintf(stderr,"MIXER_BUTTON_LIGHTS %s lit:%s\n",now?"enter":"leave",list);
    }
    static const unsigned codes[4]={0x28,0x4b,0x4a,0x2b};
    for(unsigned i=0;i<4;++i){
        unsigned value=atomic_load(&native_button_lights[codes[i]]);
        if(now)value=mixer_button_value(codes[i],value);
        else{
            unsigned replacement;
            if(
#ifdef MPC_CHORDS
                chords_ui_button_light(codes[i],&replacement)||
#endif
                step_native_button_light(codes[i],&replacement))value=replacement;
        }
        ORIG(H_BUTTON_LIGHT,void(*)(void*,unsigned,unsigned))((void*)s,value,codes[i]);
    }
}
static void synth_keys_button_refresh(void)
{
    uintptr_t s=atomic_load(&button_sender);
    if(!s)return;
    unsigned v=atomic_load(&native_button_lights[0x28]);
    if(sample_synth_surface()&&!sample_pads_surface())v=sample_synth_input()?(synth_keys_on_screen()?2u:1u):0u;
    unsigned own;if(song_ui_button_light&&song_ui_button_light(0x28,&own))v=own;
    ORIG(H_BUTTON_LIGHT,void(*)(void*,unsigned,unsigned))((void*)s,v,0x28);
}
static void button_light(void *s,unsigned value,unsigned code)
{
    /* B0 CC0..15 are button LEDs (Knob FX, Sample, Seq, Erase...), not pads. */
    if (code<128) {
        if(code==0x2b)observe_mute_indicator(value);
        atomic_store(&button_sender,(uintptr_t)s);atomic_store(&native_button_lights[code],value);
        unsigned replacement;if(synth_record_button_light(code,&replacement)||(song_ui_button_light&&song_ui_button_light(code,&replacement))||
#ifdef MPC_CHORDS
            chords_ui_button_light(code,&replacement)||
#endif
            step_native_button_light(code,&replacement)) value=replacement;
        if(mixer_buttons_active()){
            unsigned before=value;
            value=mixer_button_value(code,value);
            static unsigned logged;
            if(code!=TAP_TEMPO_BUTTON&&logged<200){++logged;fprintf(stderr,"MIXER_BUTTON_LIGHT code=%02x native=%u sent=%u\n",code,before,value);}
        }
    }
    if(code==0x28&&sample_synth_surface()&&!sample_pads_surface()) /* Pads preserve the native 16 Levels LED. */
        value=sample_synth_input()?(synth_keys_on_screen()?2u:1u):0u;
    ORIG(H_BUTTON_LIGHT,void(*)(void*,unsigned,unsigned))(s,value,code);
}
static void send_record_light(void)
{
    static unsigned owned[6],last[6];const unsigned codes[6]={0x50,0x49,0x28,0x4b,0x2b,0x4a};
    uintptr_t s=atomic_load(&button_sender);unsigned value;
    if (!s) return;
    for(unsigned i=0;i<6;++i) {
        if (synth_record_button_light(codes[i],&value)||(song_ui_button_light&&song_ui_button_light(codes[i],&value))||
#ifdef MPC_CHORDS
            chords_ui_button_light(codes[i],&value)||
#endif
            step_native_button_light(codes[i],&value)) {
            if (!owned[i] || value!=last[i]) ORIG(H_BUTTON_LIGHT,void(*)(void*,unsigned,unsigned))((void*)s,value,codes[i]);
            owned[i]=1;last[i]=value;
        } else if (owned[i]) {
            ORIG(H_BUTTON_LIGHT,void(*)(void*,unsigned,unsigned))((void*)s,atomic_load(&native_button_lights[codes[i]]),codes[i]);
            owned[i]=0;
        }
    }
}
static int find_main(struct dl_phdr_info *info,size_t size,void *out)
{
    (void)size;
    if (info->dlpi_name && *info->dlpi_name) return 0;
    for (unsigned i=0;i<info->dlpi_phnum;++i) {
        const ElfW(Phdr) *p=&info->dlpi_phdr[i];
        if (p->p_type==PT_LOAD && PHONE_TABLE_VA>=p->p_vaddr
            && PHONE_TABLE_VA + 4096 <= p->p_vaddr+p->p_memsz) {
            *(uintptr_t*)out = info->dlpi_addr;
            return 1;
        }
    }
    return 0;
}

#ifdef PHONE_RGB_TEST
__attribute__((unused))
#else
__attribute__((constructor))
#endif
static void load(void)
{
    uintptr_t found=0;
    if (!dl_iterate_phdr(find_main,&found)) return; /* setarch also sees LD_PRELOAD. */
    base=found;
#ifdef MPC_SONG_UI
    song_ui_init(base);
    song_ui_set_forward(forward_buttons);
#endif
#ifdef MPC_COMPRESSOR
    compressor_ui_init(base);
#endif
    note_native_init(base);
#ifdef MPC_KNOB_RESET
    knob_reset_init(base);
#endif
    music_reset(); music_lighting_preferences_init(); music_archive_init(base); music_ui_init(base);
    if(am_external_image_init)am_external_image_init(base);
    if(am_external_bootstrap)am_external_bootstrap();
#ifdef MPC_PATTERN_TOOLS_TRIAL
    pt_init(base);
#endif
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
    am_synth_archive_init(base);
#endif
#ifdef MPC_MIXER_ARCHIVE
    mixer_archive_init(base);
#endif
    music_lighting_init(base);
#ifdef MPC_CHORDS
    chords_ui_init(base);
#endif
    step_native_init(base);workflow_init(base);batch_copy_init(base);
#ifdef MPC_RESAMPLE_TRIAL
    resample_ui_init(base);
#endif
    step_native_levels_processor(base+phone_hooks[H_SIXTEEN_PROCESS].trampoline);
    unsigned char *table=(unsigned char*)(base+PHONE_TABLE_VA);
    if (memcmp(table,PHONE_BRIDGE_MAGIC,sizeof(PHONE_BRIDGE_MAGIC)-1)) return;
    static void (*const callbacks[H_COUNT])(void)={
        [H_REBUILD]=(void(*)(void))rebuild,[H_DTOR]=(void(*)(void))editor_dtor,
        [H_DELETE]=(void(*)(void))editor_delete,[H_PAD]=(void(*)(void))pad_event,
        [H_CONTROLLER]=(void(*)(void))controller,[H_BUTTONS]=(void(*)(void))buttons,
        [H_SAMPLE_PAINT]=(void(*)(void))sample_paint,[H_PROJECT_PAINT]=(void(*)(void))project_paint,
        [H_RGB]=(void(*)(void))rgb,[H_CHAR_INCREMENT]=(void(*)(void))char_increment,
        [H_CASE]=(void(*)(void))case_change,[H_MOVE]=(void(*)(void))move_action,
        [H_CLEAR]=(void(*)(void))clear_action,[H_ERASE]=(void(*)(void))erase_action,
        [H_PLUS]=(void(*)(void))plus_action,[H_MINUS]=(void(*)(void))minus_action,
        [H_SCROLL]=(void(*)(void))scroll_action,[H_RIGHT]=(void(*)(void))right_action,
        [H_SAMPLE_DTOR]=(void(*)(void))sample_dtor,[H_PROJECT_DTOR]=(void(*)(void))project_dtor,
        [H_SIXTEEN_REFRESH]=(void(*)(void))sixteen_refresh,[H_SIXTEEN_PROCESS]=(void(*)(void))sixteen_process,
        [H_MUSIC_SAVE]=(void(*)(void))music_save,[H_MUSIC_LOAD]=(void(*)(void))PHONE_PATTERN_LOAD,
        [H_MUSIC_READ]=(void(*)(void))PHONE_PATTERN_READ,[H_MUSIC_KEY]=(void(*)(void))music_key,
        [H_NEW_PROJECT]=(void(*)(void))PHONE_PATTERN_NEW,[H_SIXTEEN_CTOR]=(void(*)(void))sixteen_ctor,
        [H_SIXTEEN_DTOR]=(void(*)(void))sixteen_dtor,[H_STEP_DTOR]=(void(*)(void))step_dtor,
        [H_NOW_TICK]=(void(*)(void))now_tick,[H_BANK_CTOR]=(void(*)(void))bank_ctor,
        [H_BANK_DTOR]=(void(*)(void))bank_dtor,[H_BUTTON_LIGHT]=(void(*)(void))button_light,
        [H_AUDITION_CTOR]=(void(*)(void))audition_ctor,
        [H_FILES_CTOR]=(void(*)(void))files_ctor,
        [H_MASTER_VOLUME_CTOR]=(void(*)(void))master_volume_ctor,[H_FILE_PREVIEW]=(void(*)(void))file_preview,
        [H_PRIVATE_PREVIEW_WORKER]=(void(*)(void))private_preview_worker,
        [H_CHOP_REFRESH]=(void(*)(void))chop_refresh,[H_NOTE_FOOTER]=(void(*)(void))note_footer,
        [H_MUSIC_PROJECT]=(void(*)(void))music_ui_request_project,
        [H_EVENT_LABEL]=(void(*)(void))step_native_event_label,
        [H_FILES_DTOR]=(void(*)(void))files_dtor,[H_COPY_DTOR]=(void(*)(void))copy_dtor,
        [H_COPY_CONTEXT_CTOR]=(void(*)(void))copy_context_ctor,[H_COPY_CONTEXT_DTOR]=(void(*)(void))copy_context_dtor,
        [H_COPY_SOURCE]=(void(*)(void))batch_copy_source,
        [H_COPY_RELEASE_EXIT]=(void(*)(void))batch_copy_native_release_exit,
        [H_PREVIEW_EVENT_GATE]=(void(*)(void))step_native_preview_suppressed,
        [H_SAMPLE_FILE_COPY]=(void(*)(void))sample_file_copy,
#ifdef PHONE_T4_MUTATION_TRACE
        [H_T4_PROJECT_DTOR]=am_t4_trace_t4_project_dtor,
        [H_T4_PROJECT_DELETE]=am_t4_trace_t4_project_delete,
        [H_T4_TRACKPOOL_DTOR]=am_t4_trace_t4_trackpool_dtor,
        [H_T4_TRACKPOOL_DELETE]=am_t4_trace_t4_trackpool_delete,
        [H_T4_TRACK_DTOR]=am_t4_trace_t4_track_dtor,
        [H_T4_TRACK_DELETE]=am_t4_trace_t4_track_delete,
        [H_T4_DRUMPROGRAM_DELETE]=am_t4_trace_t4_drumprogram_delete,
        [H_T4_TRACK_PROGRAM_RESET]=am_t4_trace_t4_track_program_reset,
        [H_T4_TRACK_PROGRAM_REPLACE]=am_t4_trace_t4_track_program_replace,
        [H_T4_TRACK_PROGRAM_BIND]=am_t4_trace_t4_track_program_bind,
        [H_T4_DRUMPROGRAM_DTOR]=am_t4_trace_t4_drumprogram_dtor,
        [H_T4_PROGRAM_COMMON_DTOR]=am_t4_trace_t4_program_common_dtor,
        [H_T4_TRACK_SUBOBJECT_RESET]=am_t4_trace_t4_track_subobject_reset,
        [H_T4_TRACK_LISTENER_RESET]=am_t4_trace_t4_track_listener_reset,
        [H_T4_TRACK_INLINED_RESET]=am_t4_trace_t4_track_inlined_reset,
#endif
    };
    for (unsigned i=0;i<H_COUNT;++i) {
        uint64_t *entry=(uint64_t*)(table+64+i*16);
        if (!callbacks[i] || entry[0]!=phone_hooks[i].entry || entry[1]) { note("BRIDGE_REJECTED"); return; }
    }
#ifdef PHONE_T4_MUTATION_TRACE
    if (!am_t4_trace_prepare(base)) { note("T4_MUTATION_TRACE_REJECTED"); return; }
#endif
    if (mprotect(table,4096,PROT_READ|PROT_WRITE)) { note("BRIDGE_NOT_WRITABLE"); return; }
    if (!music_ui_install(music_sample_paint,music_project_paint,music_tab_paint)) _exit(121);
#ifdef MPC_REAR_ROUTING
    if(!rear_native_install(base)||!rear_ui_install(base))_exit(121);
#endif
    if (!step_native_install(step_paint)) _exit(121);
    if (!workflow_install(workflow_files,workflow_copy)) _exit(121);
#ifdef MPC_LOOP_FEEDBACK
    if (!sample_playing_install(base)) _exit(121);
#endif
    if (!install_name_cursor()) _exit(121);
    install_song_enter(); /* optional: without it the Mixer keeps asking to stop playback */
    if (!project_exit_install(base)) _exit(121);
#ifdef MPC_EARLY_STARTUP
    if (!startup_project_install(base)) _exit(121);
#endif
#ifdef MPC_COMPRESSOR
    if (!compressor_ui_install()) _exit(121);
#endif
#ifdef MPC_SONG_UI
    /* Optional: a mismatched SongScreen leaves stock Song Mode untouched. */
    if (!song_ui_install()) note("SONG_UI NOT_INSTALLED");
#endif
#ifdef MPC_POWER_BUTTON
    if (!power_control_install(base)) _exit(121);
#endif
#ifdef MPC_POLY_RECORD
    if (!poly_record_install(base)) _exit(121);
#endif
#ifdef MPC_CHORDS
    /* Optional: without it Stop-Stop keeps the stock unguarded release. */
    if (!voice_guard_install(base)) note("VOICE_GUARD UNAVAILABLE");
    if (!takeover_native_check(base)) _exit(121);
#endif
    if (!values_bipolar_install(base)) note("VALUES_BIPOLAR UNAVAILABLE");
    if (!values_shift_pairs_install(base)) note("VALUES_SHIFT_PAIRS UNAVAILABLE");
    if (!values_loop_lock_install(base)) note("VALUES_LOOP_LOCK UNAVAILABLE");
#ifdef MPC_PAD_EQ
    if (!filter_spectrum_install(base,music_ui_filter_spectrum_visible)) _exit(121);
    filter_spectrum_tint_provider(music_ui_waveform_tint);
    filter_spectrum_painter(music_ui_filter_spectrum_paint);
    if (!pad_eq_native_install(base)) _exit(121);
    if (!pad_eq_history_install(base)) _exit(121);
#endif
#ifdef MPC_MIXER_LIVE
    if (!mixer_live_native_install(base)) _exit(121);
    if (!mixer_leds_install(base)) _exit(121);
    if (!mixer_bank_lights_install()) note("MIXER BANK_LED_NOT_INSTALLED");
    if (mixer_stems_install && !mixer_stems_install(base)) note("MIXER_STEMS NOT_INSTALLED");
#endif
    for (unsigned i=0;i<H_COUNT;++i) FIELD(table,64+i*16+8,uintptr_t)=(uintptr_t)callbacks[i];
    if (mprotect(table,4096,PROT_READ|PROT_EXEC)) _exit(120);
    if(am_mpc_mix_init){
        extern int mixer_live_mpc_mix_route(void*,void*,void*,const void*,unsigned) __attribute__((weak));
        if(!mixer_live_mpc_mix_route||!am_mpc_mix_init(base,(void*)mixer_live_mpc_mix_route))note("MPC_MIX NOT_READY");
    }
    note("SAMPLE_LOAD_TRACE READY bounded_native_copy_observer_no_retry");
#ifdef PHONE_T4_MUTATION_TRACE
    note("T4_MUTATION_TRACE READY entry_only_no_authority");
#endif
#ifdef MPC_FAST_RESAMPLE
    /* Constructor runs before main/audio startup. Later Render commands only
     * check readiness; they must never revoke X on running input handlers. */
    if (!resample_fast_native_install(base)) _exit(121);
#ifdef MPC_STOCK_RESAMPLE
    /* Freeze is also a first-use client. Install its export adapter before
     * native audio/UI threads start, not only after opening Resample. */
    if (!resample_stock_install(base)) _exit(121);
#endif
#endif
#ifdef MPC_MIDI_EVENTS
    /* Compose outside the offline renderer's already installed Engine gate;
     * keep its Mini filter and the clone's mute/preview gate in the chain. */
    if(!am_midi_native_install(base))_exit(121);
#endif
#ifdef MPC_FAST_RESAMPLE
#ifdef MPC_POWER_BUTTON
    note("BRIDGE_READY r23_power_button_sd_copy");
#else
    note("BRIDGE_READY r21c_lighting_power_audit");
#endif
#elif defined(MPC_RESAMPLE_TRIAL)
    note("BRIDGE_READY r17d_resample_selection_naming_cursor");
#else
    note("BRIDGE_READY r16d_sample_input_event_preview");
#endif
}
