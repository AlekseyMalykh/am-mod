#define _GNU_SOURCE
#include "audio_load.h"
#include "song_ui.h"
#include "ui_controls.h"
#include "music_ui.h"
#pragma weak music_ui_repeat_active
#pragma weak music_ui_repeat_held
#pragma weak music_ui_repeat_ticks
#pragma weak music_ui_repeat_select
#ifdef MPC_MULTI_INPUT_STAGE4
#include "sample_record_ui.h"
#include "sample_record_native.h"
#include "rear_native.h"
#endif
#ifdef MPC_POWER_BUTTON
#include "power_control.h"
#endif
#ifdef MPC_EARLY_STARTUP
#include "startup_project.h"
extern int internal_storage_enabled(void) __attribute__((weak));
#endif

#ifdef MPC_MIXER_LIVE
#include "mixer_stems.h"
#pragma weak mixer_stems_arm
#pragma weak mixer_stems_available
#pragma weak mixer_stems_disarm
#endif
#include "phone_events.h"
#include "music_settings.h"
#ifdef MPC_PATTERN_TOOLS_TRIAL
#include "pattern_tools.h"
#include "arrange_automation.h"
#pragma weak pt_arr_auto_armed
#include "step_native.h"
#pragma weak step_pattern_open
#pragma weak step_pattern_open_clip
#pragma weak step_pattern_active
#pragma weak step_pattern_recorded
#pragma weak step_pattern_close
#pragma weak step_pattern_button
#pragma weak step_pattern_control
#pragma weak step_pattern_pad
#pragma weak step_pattern_pad_velocity
#pragma weak step_pattern_pad_release
#pragma weak step_pattern_paint
#pragma weak step_native_transport_view
extern unsigned step_native_transport_state(void) __attribute__((weak));
static _Atomic unsigned arrangement_active;
#ifdef MPC_MULTI_INPUT_STAGE4
/* UI publishes recording ownership independently from recorder visibility. */
static _Atomic unsigned arrange_performance_input;
#endif
static _Atomic unsigned arrangement_editor;
static _Atomic unsigned arrange_audio_preparing;
static _Atomic unsigned arrange_service_busy,arrange_return_available,arrange_return_requested;
static _Atomic unsigned arrange_mixer_buttons,arrange_repeat_down,arrange_repeat_buttons;
static _Atomic unsigned arrange_transport_claim,arrange_external_buttons;
static _Atomic unsigned arrange_last_pad=128;
static _Atomic uint64_t arrange_last_pad_epoch;
enum { ARRANGE_SWITCH_TO_NATIVE=1, ARRANGE_SWITCH_TO_ARRANGE };
static unsigned arrange_switch_kind,arrange_switch_shift;
static uint64_t arrange_switch_epoch,arrange_switch_deadline;
static int64_t arrange_switch_from;
static uint64_t arrange_project_ticket_floor;
static void arrange_global_tick(void),arrange_global_stop(void);
static int arrange_external_valid(void);
extern void phone_native_play_continue(void) __attribute__((weak));
extern void phone_native_play_from_start(void) __attribute__((weak));
extern void phone_native_transport_stop(void) __attribute__((weak));
extern int step_native_step_audition_requested(void) __attribute__((weak));
static int arrange_repeat_visible(void);
static int arrange_curve_note_release(void);
extern int phone_native_arrange_mixer(void) __attribute__((weak));
static int arrange_mixer_transport(void);
static _Atomic unsigned arrange_naming; /* Arrange rename: pads type letters */
static _Atomic unsigned arrange_audio_modal;
static _Atomic unsigned arrange_layout_request;
static _Atomic unsigned arrange_source_picking;
static void arrange_open(void),arrange_close(void),arrange_paint(void*),arrange_tick(void);
static unsigned arrange_transport_state(void);
static int arrange_button(unsigned,int),arrange_control(unsigned,unsigned,int),arrange_forwarded_release(unsigned);
static void arrange_release(unsigned);
#ifdef MPC_MULTI_INPUT_STAGE4
static unsigned arrange_octave_held;
#endif
static void arrange_data_abort(void);
static int arrange_data_release_owned(void);
static int arrange_last_pad_selected(unsigned*) __attribute__((unused));
static int freeze_ui_capture(unsigned,int),freeze_ui_button(unsigned,int);
static int arrange_export_owns(unsigned),arrange_export_capture(unsigned,int);
#endif
#ifdef MPC_MIDI_TOOLS
#include "midi_file_native.h"
#include "note_native.h"
#include "step_native.h"
#endif
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#ifdef MPC_PATTERN_TOOLS_TRIAL
static int arrange_mixer_transport(void){return atomic_load(&arrange_return_available)&&phone_native_arrange_mixer&&phone_native_arrange_mixer();}
#endif

/* Pinned MPC Sample 1.3.0.12 addresses (virtual image offsets).
 * SongScreen: vptr 0x6e24a00; paintOverChildren +0xd8 is the shared no-op,
 * destructor/deleting destructor are its own. SongScreen+0x110 is the song
 * page controller: +0x260 sequencer, +0x1dc pad-selected sequence,
 * +0x292/+0x294 the "follow new selection" pair the stock Insert uses.
 * SongScreen+0x798 is the step list; 0x3b71e80 returns its selected row.
 * Sequencer: +0xb38 current song (<0: +0x1270), songs +0x1260/+0x126c.
 * Song: steps [+0x30,+0x38), 8 bytes each: int sequence, int repeats.
 * Stock edit builders (all queue an undoable command):
 *   0x19a0b50 editor context (8 bytes: *ctx = sequencer)
 *   0x19a2d20 Insert(ctx, song, long step, int seq, int repeats)
 *   0x19a1880 Delete(ctx, song, long step)
 *   0x19a3a40 Clear(ctx, song)
 *   0x19a20d0 SetRepeats(ctx, song, long step, int repeats)
 * Selected step: Property<int> at controller+0x168 (value +0x1c = +0x184);
 *   0x14e19c0(property,int) sets it and notifies the list (stock 0x1575a04).
 * Song length: 0x29ba240(song, sequencer) = sum of repeats x bars, 0x2909be0(sequencer, seq)+0x200 bars,
 * stock limit total <= 0x3137 (check 0x15756a0). */
#define SONG_VPTR 0x6e24a00
#define SLOT_PAINT 0xd8
#define NATIVE_NOOP 0x10e2e10
#define NATIVE_DTOR 0x16a6540
#define NATIVE_DELETE 0x16a6d90
/* SongExportScreen (Song B1): same three slots, only for pad colours. */
#define EXPORT_VPTR 0x6e24618
#define EXPORT_DTOR 0x169f960
#define EXPORT_DELETE 0x169fef0
#define SONG_BAR_LIMIT 0x3137
#define REPEATS_MAX 99
#define FIELD(p,off,type) (*(type *)((char *)(p)+(off)))
#define FN(off,type) ((type)(base+(off)))

enum { B1=0x0c, B2=0x0d, B3=0x0e, PLUS=0x36, MINUS=0x37, K1=0x10, DATA_ENCODER=0x64 };

static uintptr_t base;
static void *screen;                     /* UI thread only */
static _Atomic unsigned shown;           /* producer reads */
static _Atomic unsigned owned_buttons;   /* bit per claimed button down */
static _Atomic uint64_t input_epoch=1;
static _Atomic int selected_sequence=-1; /* published by the UI Timer for the RGB layer */
static void *export_screen;              /* UI thread only */
/* Owner of the native Stems naming modal (JUCE UI thread only).
 * Its paintOverChildren runs after the name editor; ExportScreen painting
 * runs behind the modal and cannot display this footer reliably. */
static void *stems_modal_root;
static unsigned stems_modal_scan_logs;
static _Atomic unsigned pads_shown;      /* Song or Song Export visible: sequence pad colours */
static _Atomic unsigned export_shown;    /* Song Export window visible */
/* Local Export chooser on SongScreen. Main DATA encoder navigates;
 * B1=Cancel, B3=Do It. Native export starts only on confirmation. */
static _Atomic unsigned export_choice; /* 0 Mixdown, 1 Sequence, 2 Stems dry, 3 Stems with FX */
static _Atomic unsigned export_shift;
static _Atomic unsigned clear_pending;
static void *clear_song; /* UI thread only */
static _Atomic unsigned export_paint_seen; /* vtable callback actually reached */
static unsigned export_shift_seen;       /* UI thread, to request the repaint */
/* Mix9: the choice screen is painted on SongScreen BEFORE any native B1.
 * The stock question is entered only after a confirmed choice, when we can
 * route to the pinned native actions. UI-thread-only transition state:
 * 0 idle, 1 waiting for the old question, 2 waiting for native ExportScreen. */
static _Atomic unsigned export_menu_active;
static unsigned export_route_stage,export_route_choice;
static uint64_t export_route_since;
static _Alignas(8) unsigned char export_route_template[16];
/* 0 none, 1 Mixdown naming, 2 Dry Stems naming, 3 Wet Stems naming. Both share the existing
 * TextEditor + pad keyboard; Sequence has no stock name dialog. */
/* Stock firmware has no stem export: its menu offers Mixdown and Sequence only. */
static unsigned audio_export_items(void){
#ifdef MPC_MIXER_LIVE
    return mixer_stems_available&&mixer_stems_available()?4u:2u;
#else
    return 2u;
#endif
}
static unsigned export_items(void){
    return (audio_export_items()==4u?3u:1u)+3u;
}
static unsigned export_kind(unsigned index){
    unsigned active=audio_export_items()==4u?3u:1u;
    if(index<active)return index?index+1u:0u;
    static const unsigned future[]={1u,4u,5u};
    return index-active<3u?future[index-active]:0u;
}
static int export_future(unsigned kind){return kind==1u||kind>=4u;}
#ifdef MPC_PATTERN_TOOLS_TRIAL
static int arrange_export_active(void);
static int arrange_export_confirm(void*);
static int arrange_export_preparing(void);
static void arrange_export_cancel(void);
static void arrange_export_continue(void);
#endif
static unsigned song_menu_items(void){
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(arrange_export_active())return export_items();
    return export_items();
#else
    return export_items();
#endif
}
static int song_export_ready(unsigned choice){
#ifdef MPC_EARLY_STARTUP
    return choice==1u||startup_song_export_ready();
#else
    (void)choice;return 1;
#endif
}
static _Atomic unsigned export_name_kind;
/* Mixdown and Stems use the same native name editor. Its Shift/B2 mean
 * case/Erase. 0=idle, 1=opening, 2=open, 3=Do It. */
static _Atomic unsigned stems_name_stage;
/* The stock naming modal is separate from SongScreen. K1 footer is painted
 * over the modal itself; keep it until TextEditor destruction. */
static _Atomic unsigned stems_modal_visible;
static _Atomic unsigned stems_modal_pads;
static _Atomic unsigned native_export_storage; /* UI-validated capability snapshot for input routing. */
static uint64_t stems_name_requested_ms; /* UI thread only */
void song_ui_shift_event(int down){atomic_store(&export_shift,down!=0);}
/* Compatibility with the native Shift input hook: Stems no longer uses it. */
void song_ui_stems_shift_up_forwarded(void){}
static void (*forward_native)(void*);
static void song_export_route_tick(int,int);
void song_ui_set_forward(void(*forward)(void*)){forward_native=forward;}
static int knob_last=-1;                 /* K1 relative baseline */
static int knob_accum;
static char toast[48];
static uint64_t toast_until;
static unsigned log_count;
static int pending_row=-1,pending_count;   /* select after the queued command lands */
static uint64_t pending_until;
static int last_row=-1,last_repeats=-1;

static uint64_t now_ms(void)
{ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_nsec/1000000u; }
static void report(const char*m){ if(log_count++<2000)fprintf(stderr,"SONG_UI %s\n",m); }
static int visible(void *p)
{ return p && FN(0x112fd50,int(*)(void*))(p) && !FN(0x112f6b0,int(*)(void*))(p); }
static void repaint(void *p)
{ if (p) FN(0x1149880,void(*)(void*,uint64_t,uint64_t))(p,0,FIELD(p,0x28,uint64_t)); }
void song_ui_repaint(void){if(atomic_load(&shown))repaint(screen);}
static unsigned button_bit(unsigned code)
{
    if(code==0x6f)return 256u; /* DATA also confirms the export chooser. */
#ifdef MPC_MULTI_INPUT_STAGE4
    if(code==0x49)return 131072u; /* Sample Record in Arrange: the Arrange recorder, not the Sample screen */
#endif
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(code==0x51)return 65536u;
    if(code==0x4b)return 32u;
    if(code==0x52)return 64u;
    if(code==0x50)return 128u;
    if(code==0x00)return 512u;
    if(code==0x28)return 1024u;
    if(code==0x09)return 2048u;
    if(code==0x23)return 4096u;
    if(code==0x2b)return 8192u;
    if(code==0x0b)return 16384u;
    if(code==0x4a)return 32768u;
    if(code==0x35)return 262144u;
#endif
    return code==B2?1u:code==B3?2u:code==PLUS?4u:code==MINUS?8u:code==B1?16u:0u;
}

void *song_ui_stems_name_editor(void)
{
    if(atomic_load(&stems_name_stage)!=1u||!export_screen||
       FIELD(export_screen,0,uintptr_t)!=base+EXPORT_VPTR)return NULL;
    /* SongExportScreen dtor at 169fab4 proves the embedded TextEditor. */
    void *editor=(char*)export_screen+0xa38;
    return FIELD(editor,0,uintptr_t)==base+0x6e18e20&&visible(editor)?editor:NULL;
}
int song_ui_stems_name_pending(void){return atomic_load(&stems_name_stage)==1u;}
int song_ui_stems_modal_visible(void){return atomic_load(&stems_modal_visible)!=0u;}
/* Called from the existing K1 handler on the JUCE/UI thread. */
void song_ui_stems_input_mode(int pads)
{
    if(!atomic_load(&stems_modal_visible))return;
    unsigned next=pads!=0;
    if(atomic_exchange(&stems_modal_pads,next)!=next && stems_modal_root)
        repaint(stems_modal_root);
}
int song_ui_stems_name_active(void){unsigned s=atomic_load(&stems_name_stage);return s==2u||s==3u;}
void song_ui_stems_name_opened(void)
{
    if(atomic_load(&stems_name_stage)!=1u)return;
    atomic_store(&stems_name_stage,2u);
    atomic_store(&stems_modal_pads,0u);
    atomic_store(&stems_modal_visible,1u);
#ifdef MPC_EARLY_STARTUP
    atomic_store(&native_export_storage,internal_storage_enabled&&internal_storage_enabled());
#endif
    /* The TextEditor painter will attach a guarded modal-root footer. */
    stems_modal_root=NULL;
    stems_modal_scan_logs=0;
    /* A B2-up may have reached the native modal before the input FIFO did.
     * It must not leave an owned bit which would swallow later stock Mixdown. */
    atomic_fetch_and(&owned_buttons,~button_bit(B2));
    fprintf(stderr,"SONG_EXPORT NAME_EDITOR_BOUND kind=%u (K1 Encoder/Pads)\n",
        atomic_load(&export_name_kind));
    if(atomic_load(&export_name_kind)>=2u)
        fprintf(stderr,"STEMS NAME_EDITOR_BOUND (K1 Encoder/Pads)\n");
}
void song_ui_stems_name_button(unsigned code,int down)
{
    if(!down||atomic_load(&stems_name_stage)!=2u)return;
    if(code==0x0c){ /* Cancel: never arm a later ordinary Mixdown. */
#ifdef MPC_MIXER_LIVE
        if(mixer_stems_disarm)mixer_stems_disarm();
#endif
        atomic_store(&stems_name_stage,0u);
        fprintf(stderr,"SONG_EXPORT NAME_CANCELLED kind=%u\n",atomic_load(&export_name_kind));
    }else if(code==0x0e){ /* Arm only after the user confirms the name. */
#ifdef MPC_MIXER_LIVE
        if(atomic_load(&export_name_kind)>=2u&&mixer_stems_arm)mixer_stems_arm(atomic_load(&export_name_kind)==3u);
#endif
        atomic_store(&stems_name_stage,3u);
        fprintf(stderr,"SONG_EXPORT NAME_CONFIRMED kind=%u (native dispatch)\n",
            atomic_load(&export_name_kind));
        if(atomic_load(&export_name_kind)>=2u)
            fprintf(stderr,"STEMS NAME_CONFIRMED (await native dispatch)\n");
    }
}
void song_ui_stems_name_closed(void)
{
    unsigned prev=atomic_exchange(&stems_name_stage,0u);
    atomic_store(&stems_modal_visible,0u);
    atomic_store(&stems_modal_pads,0u);
    /* Do not dereference a modal being destroyed. The class hook stays
     * installed, but paints nothing for unrelated native dialogs. */
    stems_modal_root=NULL;
#ifdef MPC_MIXER_LIVE
    if(prev==1u||prev==2u){if(mixer_stems_disarm)mixer_stems_disarm();}
#endif
    if(prev)fprintf(stderr,"SONG_EXPORT NAME_CLOSED kind=%u stage=%u\n",
        atomic_load(&export_name_kind),prev);
    atomic_store(&export_name_kind,0u);
}

void song_ui_init(uintptr_t b){ base=b; }
int song_ui_active(void){ return atomic_load(&shown)!=0; }
int song_ui_arrange_retained(void){
#ifdef MPC_PATTERN_TOOLS_TRIAL
    return atomic_load(&arrange_return_available)!=0;
#else
    return 0;
#endif
}
#ifdef MPC_PATTERN_TOOLS_TRIAL
int song_ui_request_arrange_return(void){
    if(atomic_load(&shown)||!atomic_load(&arrange_return_available))return 0;
    atomic_store(&arrange_return_requested,1);return 1;
}
#endif
int song_ui_selected_sequence(void){ return atomic_load(&selected_sequence); }
int song_ui_pads_active(void){
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(atomic_load(&shown)&&atomic_load(&arrangement_active)&&atomic_load(&arrangement_editor))return 0;
#ifdef MPC_MULTI_INPUT_STAGE4
    if(song_ui_arrange_pads_monitoring())return 0;
#endif
#endif
    return atomic_load(&pads_shown)!=0;
}
#ifdef MPC_PATTERN_TOOLS_TRIAL
/* Arrange owns the pads: in the block editor they play/choose rows, on the lane they choose a sequence. */
int song_ui_pattern_pads(void){
 if(atomic_load(&shown)&&atomic_load(&arrange_source_picking))return 1;
#ifdef MPC_MULTI_INPUT_STAGE4
 if(song_ui_arrange_pads_monitoring())return 0;
 if(atomic_load(&shown)&&sample_record_ui_arranging()&&sample_record_ui_minimized()&&atomic_load(&arrange_performance_input))return !song_ui_arrange_midi_status(NULL);
#endif
 return atomic_load(&shown)&&atomic_load(&arrangement_active)&&(atomic_load(&arrangement_editor)||atomic_load(&arrange_naming)||atomic_load(&arrange_audio_modal));}
int song_ui_arrange_pads_monitoring(void){
#ifdef MPC_MULTI_INPUT_STAGE4
 return atomic_load(&shown)&&atomic_load(&arrangement_active)&&!atomic_load(&arrangement_editor)&&!atomic_load(&arrange_naming)&&!atomic_load(&arrange_source_picking)&&atomic_load(&arrange_performance_input)&&sample_record_ui_pads_requested();
#else
 return 0;
#endif
}
void song_ui_arrange_pad_hit(unsigned pad){
#if defined(MPC_MULTI_INPUT_STAGE4) && defined(MPC_PATTERN_TOOLS_TRIAL)
 if(pad<128&&song_ui_arrange_pads_monitoring()&&!sample_record_ui_pad_layout_mode()){
  atomic_store(&arrange_last_pad,pad);atomic_store(&arrange_last_pad_epoch,pt_epoch());
 }
#else
 (void)pad;
#endif
}
#ifdef MPC_PATTERN_TOOLS_TRIAL
static int arrange_last_pad_selected(unsigned*out){
 if(!out)return 0;
 unsigned pad=atomic_load(&arrange_last_pad);
 if(pad>=128||atomic_load(&arrange_last_pad_epoch)!=pt_epoch())return 0;
 *out=pad;return 1;
}
#endif
void song_ui_arrange_layout_requested(void){
#ifdef MPC_PATTERN_TOOLS_TRIAL
 atomic_store(&arrange_layout_request,1);
#endif
}
int song_ui_arrange_recording(void){
#ifdef MPC_MULTI_INPUT_STAGE4
 return song_ui_arrange_midi_status(NULL)==2||(sample_record_ui_arranging()&&sample_record_state()==SAMPLE_RECORD_RUNNING);
#else
 return 0;
#endif
}
/* Arrange lane: the pad still selects the sequence natively; Arrange also asks to add it. */
/* Loop LED while Arrange is on screen: lane and block editor have separate loops. */
static int arrange_loop_lit(void);
#ifdef MPC_MULTI_INPUT_STAGE4
static int arrange_record_lit(void);
static int arrange_sample_record_lit(void);
static int arrange_performance_layout(unsigned);
#endif
int song_ui_button_light(unsigned code,unsigned*value){
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(code==0x50&&value&&pt_arr_auto_armed&&pt_arr_auto_armed()&&
       atomic_load(&arrangement_active)&&(atomic_load(&shown)||arrange_mixer_transport())){
        *value=((now_ms()/300)&1u)?2u:0u;return 1;
    }
#endif
#ifdef MPC_MULTI_INPUT_STAGE4
    /* Own idle LEDs too: stock Song hints must not look like active recording.
     * Piano Roll keeps its own write-arm indicator. */
    if((code==0x28||code==0x4b)&&value&&atomic_load(&shown)&&atomic_load(&arrangement_active)&&!atomic_load(&arrangement_editor)&&sample_record_ui_pads_source()){
        unsigned mode=sample_record_ui_pad_layout_mode();*value=arrange_performance_layout(code)&&mode==(code==0x28?1u:8u)?2u:0u;return 1;}
    if((code==0x49||code==0x50)&&value&&atomic_load(&shown)&&atomic_load(&arrangement_active)&&!atomic_load(&arrangement_editor)){
        *value=code==0x49?(unsigned)arrange_sample_record_lit():sample_record_ui_arranging()?(unsigned)arrange_record_lit():0u;return 1;}
#endif
    if(code!=0x4a||!value||!atomic_load(&shown)||!atomic_load(&arrangement_active))return 0;
    *value=arrange_loop_lit()?2u:0u;return 1;}
int song_ui_arrange_lane(void){
#ifdef MPC_MULTI_INPUT_STAGE4
 if(atomic_load(&arrange_performance_input))return 0;
#endif
 return atomic_load(&shown)&&atomic_load(&arrangement_active)&&!atomic_load(&arrangement_editor);}
static void arrange_pad(unsigned pad,int shifted);
static void arrange_source_choose(unsigned pad);
void song_ui_pattern_pad_release(unsigned pad,uint64_t value){
 /* Paired release remains ours after a screen/ticket change. */
 (void)value;if(step_pattern_pad_release)step_pattern_pad_release(pad);
}
void song_ui_pattern_pad(unsigned pad,int shifted,uint64_t value){song_ui_pattern_pad_velocity(pad,shifted,100,value);}
void song_ui_pattern_pad_velocity(unsigned pad,int shifted,unsigned velocity,uint64_t value){
    if(value!=song_ui_ticket()||!atomic_load(&shown)||!atomic_load(&arrangement_active))return;
    if(atomic_load(&arrange_source_picking)){arrange_source_choose(pad);return;}
#ifdef MPC_MULTI_INPUT_STAGE4
    if(atomic_load(&arrange_performance_input)&&sample_record_ui_minimized()&&!atomic_load(&arrangement_editor))return;
#endif
    if(atomic_load(&arrangement_editor)){if(step_pattern_pad_velocity)step_pattern_pad_velocity(pad,shifted,velocity);else if(step_pattern_pad)step_pattern_pad(pad,shifted);}
    else arrange_pad(pad,shifted);
}
#endif

#ifdef MPC_PATTERN_TOOLS_TRIAL
static int song_primary_waiting(void){return atomic_load(&shown)&&!atomic_load(&arrangement_active)&&!atomic_load(&export_menu_active)&&!export_route_stage&&!atomic_load(&export_shown)&&!atomic_load(&stems_name_stage)&&!atomic_load(&stems_modal_visible);}
#endif
int song_ui_owns(unsigned kind,unsigned code,int shift,int down)
{
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(kind==PHONE_BUTTON&&freeze_ui_capture(code,down))return 1;
    if(kind==PHONE_BUTTON&&arrange_export_owns(code))return 1;
#endif
    if(kind==PHONE_CONTROLLER){
#ifdef MPC_MULTI_INPUT_STAGE4
        if(arrange_repeat_visible())return code==DATA_ENCODER||(code>=0x10&&code<=0x12)||code==0x14;
#endif
#ifdef MPC_PATTERN_TOOLS_TRIAL
        if((atomic_load(&shown)&&atomic_load(&arrangement_active))||song_primary_waiting())return code==DATA_ENCODER||(code>=0x10&&code<=0x12)||code==0x14;
#endif
        if(code==0x12&&song_ui_stems_modal_visible())return !atomic_load(&native_export_storage);
        if(atomic_load(&shown)&&(code==K1||code==DATA_ENCODER))return 1;
        /* The main DATA encoder (not K1) scrolls Export choices only when
         * our menu is active. The native name dialog keeps its own encoder. */
        return code==DATA_ENCODER && atomic_load(&export_menu_active);
    }
    if(kind!=PHONE_BUTTON) return 0;
    unsigned bit=button_bit(code);
    if(!bit) return 0;
    if(!down) return (atomic_load(&owned_buttons)&bit)!=0;
    if((code==0x28||code==0x4b)&&(atomic_load(&owned_buttons)&bit))return 1; /* repeated layout Down retains the original Song owner */
    /* DATA click belongs to the chooser before the Arrange-only bit filter.
     * Otherwise it leaks into the native Song name character picker. */
    if(atomic_load(&export_menu_active)&&(code==0x6f||code==B1||code==B2||code==B3||code==PLUS||code==MINUS)){
        atomic_fetch_or(&owned_buttons,bit);return 1;
    }
#ifndef MPC_PATTERN_TOOLS_TRIAL
    if(code==0x6f)return 0;
#endif
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(atomic_load(&arrange_external_buttons)&bit)return 1;
    if(atomic_load(&shown)&&atomic_load(&arrangement_active)&&atomic_load(&arrange_audio_modal)==19&&(code==0x52||code==0x51)){atomic_fetch_or(&owned_buttons,bit);return 1;}
    if(code==0x52&&step_native_step_audition_requested&&step_native_step_audition_requested())return 0;
    if((code==0x51||code==0x52)&&atomic_load(&arrange_transport_claim)&&!atomic_load(&shown)&&!arrange_mixer_transport()){
        atomic_fetch_or(&owned_buttons,bit);atomic_fetch_or(&arrange_external_buttons,bit);return 1;
    }
    if((code==0x50||code==0x51||code==0x52)&&arrange_mixer_transport()){
        atomic_fetch_or(&owned_buttons,bit);atomic_fetch_or(&arrange_mixer_buttons,bit);return 1;
    }
    if(code==0x50&&atomic_load(&arrange_service_busy)&&!atomic_load(&shown)){
        atomic_fetch_or(&owned_buttons,bit);return 1;
    }
    if(atomic_load(&shown)&&atomic_load(&arrangement_active)){
#ifdef MPC_MULTI_INPUT_STAGE4
        if(arrange_repeat_visible()&&code>=B1&&code<=B3){atomic_fetch_or(&owned_buttons,bit);atomic_fetch_or(&arrange_repeat_buttons,bit);return 1;}
        if(code==0x51){atomic_fetch_or(&owned_buttons,bit);return 1;} /* UI chooses independent Stop or paired native forwarding. */
        if(code==0x49){if(atomic_load(&arrangement_editor))return 0;atomic_fetch_or(&owned_buttons,bit);return 1;}
        if((code==0x28||code==0x4b)&&sample_record_ui_arranging()&&sample_record_ui_pads_source()&&!atomic_load(&arrangement_editor)){atomic_fetch_or(&owned_buttons,bit);return 1;}
#endif
        if(code==0x51&&atomic_load(&arrange_transport_claim)){atomic_fetch_or(&owned_buttons,bit);return 1;}
        if(code==0x35){
            /* Keep both edges of Shift+Tap on the native input path. In
             * particular, its release still belongs there after Shift goes up. */
            if(atomic_load(&owned_buttons)&bit)return 1;
            if(shift)return 0;
            if(!atomic_load(&arrangement_editor)){atomic_fetch_or(&owned_buttons,bit);return 1;}
        }
        if(bit>=256u&&code!=0x6f&&code!=0x09&&code!=0x0b&&code!=0x4a&&code!=0x2b&&!atomic_load(&arrangement_editor))return 0;
        atomic_fetch_or(&owned_buttons,bit);return 1;
    }
    if(song_primary_waiting()&&(code==B1||code==B2||code==B3||code==PLUS||code==MINUS||code==0x6f)){atomic_fetch_or(&owned_buttons,bit);return 1;}
    if(bit>=32u)return 0;
#endif
    /* Bounded diagnostic of the exact context seen by the input thread.
     * It is intentionally passive: never claim/export based on a guess. */
    if(code==B2){
        static _Atomic unsigned b2_reports;
        if(atomic_fetch_add(&b2_reports,1)<32)
            fprintf(stderr,"SONG_UI B2_ROUTE shift=%d song=%u export=%u captured=%u held=%u\n",
                shift,atomic_load(&shown),atomic_load(&export_shown),
                atomic_load(&export_paint_seen),atomic_load(&export_shift));
    }
    /* Export chooser is on SongScreen, so the native B1 popup is NOT
     * opened yet. Capture B1=Cancel, B2=no action, B3=Confirm. */
    if(atomic_load(&export_menu_active)||atomic_load(&clear_pending)){
        atomic_fetch_or(&owned_buttons,bit);return 1;
    }
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(code==B1&&shift&&atomic_load(&shown)&&!atomic_load(&export_shown)&&
       !atomic_load(&stems_name_stage)&&!atomic_load(&stems_modal_visible)){
        atomic_fetch_or(&owned_buttons,bit);return 1;
    }
#endif
    if(code==B1 && atomic_load(&shown) && !shift &&
       !atomic_load(&stems_name_stage) && !atomic_load(&stems_modal_visible)){
        atomic_fetch_or(&owned_buttons,bit);return 1;
    }
    if(code==B1) return 0; /* Shift+B1 remains a stock action. */
    if(!atomic_load(&shown)||(!shift&&code!=PLUS&&code!=MINUS))return (atomic_load(&owned_buttons)&bit)!=0;
    atomic_fetch_or(&owned_buttons,bit);
    return 1;
}

/* ---- native model access (UI thread) ---- */
struct song_ref { void *controller,*sequencer,*song; int row,count; };
static int song_ref_core(struct song_ref *r,int allow_empty);
static int song_ref(struct song_ref *r){return song_ref_core(r,0);}
/* Arrange playback swaps steps of a Song that may still be empty (no step vector yet). */
static int song_ref_any(struct song_ref *r) __attribute__((unused));
static int song_ref_any(struct song_ref *r){return song_ref_core(r,1);}
static int song_ref_core(struct song_ref *r,int allow_empty)
{
    memset(r,0,sizeof(*r));
    if(!screen) return 0;
    r->controller=FIELD(screen,0x110,void*);
    if(!r->controller) return 0;
    r->sequencer=FIELD(r->controller,0x260,void*);
    if(!r->sequencer) return 0;
    int index=FIELD(r->sequencer,0xb38,int);
    if(index<0) r->song=FIELD(r->sequencer,0x1270,void*);
    else if((unsigned)index<FIELD(r->sequencer,0x126c,unsigned))
        r->song=FIELD(r->sequencer,0x1260,void**)[index];
    if(!r->song) return 0;
    char *begin=FIELD(r->song,0x30,char*),*end=FIELD(r->song,0x38,char*);
    if(allow_empty&&!begin&&!end){r->count=0;r->row=FN(0x3b71e80,int(*)(void*))((char*)screen+0x798);return 1;}
    if(!begin||end<begin||(end-begin)%8) return 0;
    r->count=(int)((end-begin)/8);
    r->row=FN(0x3b71e80,int(*)(void*))((char*)screen+0x798);
    return 1;
}
static int step_at(const struct song_ref *r,int i,int *seq,int *repeats)
{
    if(i<0||i>=r->count) return 0;
    const int *s=(const int*)(FIELD(r->song,0x30,char*)+8*i);
    *seq=s[0]; *repeats=s[1];
    return 1;
}
static int sequence_bars(const struct song_ref *r,int seq)
{
    void *sequence=FN(0x2909be0,void*(*)(void*,int))(r->sequencer,seq);
    return sequence?FIELD(sequence,0x200,int):0;
}
static int fits(const struct song_ref *r,int extra_bars)
{ return FN(0x29ba240,int(*)(void*,void*))(r->song,r->sequencer)+extra_bars<=SONG_BAR_LIMIT; }
static void say(const char *m)
{ snprintf(toast,sizeof(toast),"%s",m); toast_until=now_ms()+1500; repaint(screen); report(m); }

void song_ui_toast(const char*m){if(m&&atomic_load(&shown))say(m);}
#ifdef MPC_PATTERN_TOOLS_TRIAL
static _Atomic uint64_t arrange_name_lights[16];
#endif
int song_ui_name_light(unsigned pad,uint64_t*light){
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(pad>=16||!light||!atomic_load(&arrange_naming)||!atomic_load(&shown))return 0;
    *light=atomic_load(&arrange_name_lights[pad]);return 1;
#else
    (void)pad;(void)light;return 0;
#endif
}
static void trace(const char*what,const struct song_ref*r,int a,int b)
{ char m[96]; snprintf(m,sizeof(m),"%s row=%d count=%d a=%d b=%d",what,r->row,r->count,a,b); report(m); }
static void set_repeats(const struct song_ref *r,int step,int repeats)
{
    void *ctx; FN(0x19a0b50,void(*)(void**,void*))(&ctx,r->sequencer);
    FN(0x19a20d0,void(*)(void**,void*,long,int))(&ctx,r->song,(long)step,repeats);
}
static void insert_step(const struct song_ref *r,int step,int seq,int repeats)
{
    /* Same selection-follow handshake as the stock Insert (0x15754e0). */
    unsigned char follow=FIELD(r->controller,0x292,unsigned char);
    FIELD(r->controller,0x292,unsigned char)=1;
    FIELD(r->controller,0x294,int)=step;
    void *ctx; FN(0x19a0b50,void(*)(void**,void*))(&ctx,r->sequencer);
    FN(0x19a2d20,void(*)(void**,void*,long,int,int))(&ctx,r->song,(long)step,seq,repeats);
    FIELD(r->controller,0x292,unsigned char)=follow;
    /* Lab: the list fell back to row 0 after our insert. Select the new
     * step explicitly once the queued command has changed the song. */
    pending_row=step; pending_count=r->count+1; pending_until=now_ms()+1500;
}
static void delete_step(const struct song_ref *r,int step)
{
    void *ctx; FN(0x19a0b50,void(*)(void**,void*))(&ctx,r->sequencer);
    FN(0x19a1880,void(*)(void**,void*,long))(&ctx,r->song,(long)step);
}
static void close_clear(void)
{
    clear_song=NULL;
    atomic_store(&clear_pending,0);
    repaint(screen);
}

static int change_repeats(int delta)
{
    struct song_ref r; int seq,rep;
    if(!song_ref(&r)||!step_at(&r,r.row,&seq,&rep)) return 0;
    int next=rep+delta;
    if(next<1) next=1;
    if(next>REPEATS_MAX) next=REPEATS_MAX;
    if(next==rep) return 1;
    if(next>rep&&!fits(&r,sequence_bars(&r,seq)*(next-rep))){ say("Song would be too long"); return 1; }
    trace("REPEATS",&r,rep,next);
    set_repeats(&r,r.row,next);
    char m[32]; snprintf(m,sizeof(m),"Repeats x%d",next); say(m);
    return 1;
}
static void request_clear(void)
{
    struct song_ref r;
    if(!song_ref(&r)||!r.count)return;
    clear_song=r.song;
    atomic_store(&clear_pending,1);
    repaint(screen);
}
static void confirm_clear(void)
{
    struct song_ref r;
    if(song_ref(&r)&&r.song==clear_song&&r.count){
        void *ctx;
        FN(0x19a0b50,void(*)(void**,void*))(&ctx,r.sequencer);
        FN(0x19a3a40,void(*)(void**,void*))(&ctx,r.song);
        pending_row=-1;
    }
    close_clear();
}
static int duplicate_step(void)
{
    struct song_ref r; int seq,rep;
    if(!song_ref(&r)||!step_at(&r,r.row,&seq,&rep)) return 0;
    trace("DUPLICATE_BEGIN",&r,seq,rep);
    if(!fits(&r,sequence_bars(&r,seq)*rep)){ say("Song would be too long"); return 1; }
    trace("DUPLICATE_FITS",&r,seq,rep);
    insert_step(&r,r.row+1,seq,rep);
    trace("DUPLICATE_INSERTED",&r,seq,rep);
    say("Step duplicated");
    return 1;
}
static int move_step(int direction)
{
    struct song_ref r; int seq,rep;
    if(!song_ref(&r)||!step_at(&r,r.row,&seq,&rep)) return 0;
    int target=r.row+direction;
    if(target<0||target>=r.count) return 1;
    /* Two stock commands (Undo restores in two steps). */
    trace("MOVE",&r,seq,target);
    delete_step(&r,r.row);
    insert_step(&r,target,seq,rep);
    pending_count=r.count;   /* delete + insert: same length */
    say(direction<0?"Step moved up":"Step moved down");
    return 1;
}

static void select_step(int delta)
{
    struct song_ref r;
    if(!delta||!song_ref(&r)||!r.count)return;
    int next=r.row+delta;
    if(next<0)next=0;
    if(next>=r.count)next=r.count-1;
    if(next!=r.row)
        FN(0x14e19c0,void(*)(void*,int))((char*)r.controller+0x168,next);
}

int song_ui_control_at(void *e,int shift)
{
    (void)shift;
    unsigned cc=FIELD(e,8,unsigned char); int value=FIELD(e,9,unsigned char);
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(atomic_load(&shown)&&atomic_load(&arrangement_active))return arrange_control(cc,(unsigned)value,shift);
    if(song_primary_waiting())return 1; /* Hidden legacy Song never receives its edit knobs. */
#endif
    if(cc==0x12&&song_ui_stems_modal_visible())return !atomic_load(&native_export_storage);
    if(atomic_load(&clear_pending))return cc==DATA_ENCODER||cc==K1;
    if(cc==DATA_ENCODER && atomic_load(&export_menu_active)){
#ifdef MPC_PATTERN_TOOLS_TRIAL
        if(arrange_export_preparing())return 1;
#endif
        /* Native DATA encoder is relative: 1..63=clockwise,
         * 65..127=counterclockwise (127 is -1). Clamp at each end. */
        int delta=value>64?value-128:value;
        if(delta && delta!=64){
            int previous=(int)atomic_load(&export_choice);
            int next=previous+delta;
            if(next<0) next=0;
            if(next>(int)song_menu_items()-1) next=(int)song_menu_items()-1;
            if(next!=previous){
                atomic_store(&export_choice,(unsigned)next);
                repaint(screen);
                fprintf(stderr,"SONG_EXPORT ENCODER selected=%d delta=%d\n",next,delta);
            }
        }
        return 1;
    }
    if(atomic_load(&export_menu_active))return cc==K1;
    if(cc==DATA_ENCODER&&atomic_load(&shown)){
        select_step(value>64?value-128:value==64?0:value);
        return 1;
    }
    if(cc!=K1||!screen||!atomic_load(&shown)) return 0;
    /* K1 is an absolute knob: count movement, 4 positions per repeat.
     * The baseline resets when the Song screen appears, never on a timer. */
    if(knob_last<0){ knob_last=value; knob_accum=0; return 1; }
    knob_accum+=value-knob_last; knob_last=value;
    int steps=knob_accum/4; knob_accum-=steps*4;
    if(steps) change_repeats(steps);
    return 1;
}
int song_ui_control(void *e){return song_ui_control_at(e,(int)atomic_load(&export_shift));}
uint64_t song_ui_ticket(void){return atomic_load(&input_epoch);}
int song_ui_control_ticket(void *e,int shift,uint64_t value){
    if(value!=song_ui_ticket())return 1;
    return song_ui_control_at(e,shift);
}
int song_ui_button_ticket(void *e,int shift,uint64_t value){
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(freeze_ui_button(FIELD(e,8,unsigned char),FIELD(e,9,unsigned char)!=0))return 1;
    if(arrange_export_capture(FIELD(e,8,unsigned char),FIELD(e,9,unsigned char)!=0))return 1;
#endif
    if(value!=song_ui_ticket()){
#ifdef MPC_PATTERN_TOOLS_TRIAL
        unsigned code=FIELD(e,8,unsigned char),down=FIELD(e,9,unsigned char)!=0,bit=button_bit(code);
        /* Transport belongs to the retained session, not a particular window.
         * Navigation may retire the UI ticket after input captured the press.
         * Never carry that exception across a new Arrange/project session. */
        if(down&&value>=arrange_project_ticket_floor&&value<song_ui_ticket()&&arrange_external_valid()){
            if(code==0x51&&(atomic_load(&arrange_transport_claim)||song_ui_arrange_playback())){arrange_switch_kind=0;arrange_global_stop();return 1;}
            if(code==0x52&&(atomic_load(&arrange_external_buttons)&bit))return song_ui_button(e,shift);
        }
#endif
        if(!FIELD(e,9,unsigned char)){
            unsigned bit=button_bit(FIELD(e,8,unsigned char));atomic_fetch_and(&owned_buttons,~bit);
#ifdef MPC_PATTERN_TOOLS_TRIAL
            (void)arrange_forwarded_release(FIELD(e,8,unsigned char));
            if(FIELD(e,8,unsigned char)==0x6f)arrange_data_abort();
#endif
#ifdef MPC_PATTERN_TOOLS_TRIAL
            atomic_fetch_and(&arrange_repeat_buttons,~bit);
#endif
#ifdef MPC_PATTERN_TOOLS_TRIAL
            atomic_fetch_and(&arrange_mixer_buttons,~bit);atomic_fetch_and(&arrange_external_buttons,~bit);
#endif
        }
        return 1;
    }
    return song_ui_button(e,shift);
}
int song_ui_button(void *e,int shift)
{
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(freeze_ui_button(FIELD(e,8,unsigned char),FIELD(e,9,unsigned char)!=0))return 1;
    if(arrange_export_capture(FIELD(e,8,unsigned char),FIELD(e,9,unsigned char)!=0))return 1;
#endif
    unsigned code=FIELD(e,8,unsigned char),down=FIELD(e,9,unsigned char)!=0,bit=button_bit(code);
    if(!bit) return 0;
    if(!down){ atomic_fetch_and(&owned_buttons,~bit);
#if defined(MPC_MULTI_INPUT_STAGE4) && defined(MPC_PATTERN_TOOLS_TRIAL)
        if(code==PLUS||code==MINUS)arrange_octave_held&=~(code==PLUS?1u:2u);
#endif
#ifdef MPC_PATTERN_TOOLS_TRIAL
        if(code==0x6f&&arrange_data_release_owned())return 1;
        atomic_fetch_and(&arrange_mixer_buttons,~bit);
        if(atomic_fetch_and(&arrange_external_buttons,~bit)&bit)return 1;
        if(atomic_fetch_and(&arrange_repeat_buttons,~bit)&bit)return 1;
        if(code==0x0b&&arrange_curve_note_release())return 1;
        if(code==0x0b&&atomic_exchange(&arrange_repeat_down,0)){repaint(screen);return 1;}
        int release=arrange_forwarded_release(code);if(release)return release==2?1:0; /* matched owner: consume chord or forward stock transport */
#ifdef MPC_MULTI_INPUT_STAGE4
        if(sample_record_ui_arranging()&&sample_record_ui_button_at(code,0,(unsigned)shift)&&!atomic_load(&arrangement_editor))return 1;
#endif
        if(atomic_load(&arrangement_editor)&&step_pattern_button&&code!=0x52&&code!=0x51)step_pattern_button(code,0,shift);
        else if(atomic_load(&arrangement_active))arrange_release(code);
#endif
        return 1;
    }
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(atomic_load(&arrange_external_buttons)&bit){
        if(!arrange_external_valid())return 1;
        if(code==0x51){arrange_switch_kind=0;arrange_global_stop();}
        else if(code==0x52){arrange_switch_kind=ARRANGE_SWITCH_TO_NATIVE;arrange_switch_shift=!!shift;arrange_switch_epoch=pt_epoch();arrange_switch_deadline=now_ms()+3000;arrange_global_stop();}
        return 1;
    }
    if(atomic_load(&arrange_mixer_buttons)&bit){
        /* A queued Mixer gesture cannot become native Seq Play after exit. */
        if(!arrange_mixer_transport()||!atomic_load(&arrangement_active))return 1;
        report(code==0x52?"ARRANGE_MIXER Play":code==0x50?"ARRANGE_MIXER Seq Rec":"ARRANGE_MIXER Stop");
        return arrange_button(code,shift);
    }
    if(code==0x50&&atomic_load(&arrange_service_busy)&&!atomic_load(&shown)){
        report("ARRANGE_RECORD blocked: stop Arrange before native sequence recording");
        say("Stop Arrange before sequence recording");return 1;
    }
    if(atomic_load(&shown)&&atomic_load(&arrangement_active))return arrange_button(code,shift);
    if(song_primary_waiting()){
        unsigned transport=arrange_transport_state();if((transport&2u)&&!(transport&4u))arrange_open();
        if(atomic_load(&arrangement_active))return arrange_button(code,shift);
        say((transport&4u)?"Finish recording before Arrange":"Waiting for transport to open Arrange");return 1;
    }
    if(code==B1&&shift&&atomic_load(&shown)&&!atomic_load(&export_menu_active)&&!atomic_load(&clear_pending)&&
       !atomic_load(&export_shown)&&!atomic_load(&stems_name_stage)&&!atomic_load(&stems_modal_visible)){
        if(!export_route_stage)arrange_open();
        return 1;
    }
#endif
    if(atomic_load(&clear_pending)){
        if(code==B1)close_clear();
        else if(code==B3)confirm_clear();
        return 1;
    }
    if(atomic_load(&export_menu_active)){
        if(code==0x6f)code=B3; /* DATA click and B3 confirm the same choice. */
        if(code==B1){
#ifdef MPC_PATTERN_TOOLS_TRIAL
            arrange_export_cancel();
#endif
            atomic_store(&export_menu_active,0u);
            repaint(screen);
            fprintf(stderr,"SONG_EXPORT MENU_CANCEL\n");
            return 1;
        }
        if(code==B2||code==PLUS||code==MINUS)return 1;
        if(code==B3){
#ifdef MPC_PATTERN_TOOLS_TRIAL
            if(atomic_load(&export_choice)==export_items()){arrange_open();return 1;}
#endif
            struct song_ref song;
            unsigned selected=export_kind(atomic_load(&export_choice));
            if(export_future(selected)){say("Available in future releases");repaint(screen);return 1;}
#ifdef MPC_PATTERN_TOOLS_TRIAL
            if(arrange_export_active()){arrange_export_confirm(e);repaint(screen);return 1;}
#endif
#ifdef MPC_PATTERN_TOOLS_TRIAL
            if(arrange_export_active()&&(selected==1||selected>=4)){struct pt_track_synth instruments[8];if(pt_arr_synths(instruments,8)>0){say("Independent Synth: use Mixdown or Stems");repaint(screen);return 1;}}
#endif
            if(!song_export_ready(selected)){repaint(screen);return 1;}
#ifdef MPC_MIDI_TOOLS
            if(selected>=4){
                if(step_native_transport_state()&4){say("Stop recording before MIDI export");return 1;}
                void *sequence=NULL;char path[512],error[96];
                if(selected==5){int index=FIELD(song.controller,0x1dc,int);if(index<0||index>=128){say("Select a sequence pad first");return 1;}sequence=FN(0x2909be0,void*(*)(void*,int))(song.sequencer,index);}
                if(am_midi_file_export(base,song.sequencer,note_native_context(),sequence,selected==4?song.song:NULL,path,error)){
                    atomic_store(&export_menu_active,0u);const char*name=strrchr(path,'/');char message[80];snprintf(message,sizeof(message),"Saved %.60s",name?name+1:path);say(message);
                }else say(error);
                repaint(screen);return 1;
            }
#endif
#ifdef MPC_MIXER_LIVE
            if(selected>=2u && (!mixer_stems_available || !mixer_stems_available() || !mixer_stems_arm)){
                fprintf(stderr,"SONG_EXPORT STEMS_UNAVAILABLE\n");return 1;
            }
#else
            if(selected>=2u){fprintf(stderr,"SONG_EXPORT STEMS_UNAVAILABLE\n");return 1;}
#endif
            if(!forward_native)return 1;
#ifdef MPC_PATTERN_TOOLS_TRIAL
            if(!arrange_export_confirm(e))return 1;
#endif
            if(!song_ref(&song)||(!song.count&&selected!=5))return 1;
            /* Exit our custom menu BEFORE entering the native workflow.
             * Sequence will use its original native handler (no naming modal). */
            atomic_store(&export_menu_active,0u);
            export_route_choice=selected;
            export_route_stage=1u;
            export_route_since=now_ms();
            memcpy(export_route_template,e,sizeof(export_route_template));
            /* Pin both edges. Unlike Mix7, native B1 is NOT sent on Export. */
            _Alignas(8) unsigned char ev[16];
            memcpy(ev,e,sizeof(ev));
            ev[8]=B1;ev[9]=1;forward_native(ev);
            ev[9]=0;forward_native(ev);
            /* The native modal is often installed synchronously. Finish its
             * choice in this UI turn, before an obsolete question is painted. */
            song_export_route_tick(visible(screen),visible(export_screen));
            fprintf(stderr,"SONG_EXPORT MENU_CONFIRMED selected=%u route=%u\n",selected,export_route_stage);
            return 1;
        }
    }
    if(code==B1 && atomic_load(&shown) &&
       !atomic_load(&stems_name_stage) && !atomic_load(&stems_modal_visible)){
        /* Song B1 opens our menu ONLY. No native dialog = no initial flash. */
        if(export_route_stage)return 1;
        atomic_store(&export_choice,0u);
        atomic_store(&export_menu_active,1u);
        repaint(screen);
        fprintf(stderr,"SONG_EXPORT MENU_OPEN\n");
        return 1;
    }
    if(!screen||!atomic_load(&shown)) return 1;
    if(!shift){
        if(code==PLUS||code==MINUS)select_step(code==PLUS?1:-1);
        else return 0;
    }else if(code==B3)duplicate_step();
    else if(code==B2)request_clear();
    else if(code==PLUS||code==MINUS)move_step(code==PLUS?1:-1);
    return 1;
}

/* ---- paint / lifetime ---- */
static void colour(void *g,uint32_t c){ FN(0x102d5e0,void(*)(void*,uint32_t))(g,c); }
static void rect(void *g,int x,int y,int w,int h){ FN(0x102e000,void(*)(void*,int,int,int,int))(g,x,y,w,h); }
static void text_at(void *g,const char *s,int x,int y,int w,int h,float height,int align);
static void text(void *g,const char *s,int x,int y,int w,int h,float height){ text_at(g,s,x,y,w,h,height,0x24); }
static void text_at(void *g,const char *s,int x,int y,int w,int h,float height,int align)
{
    uint64_t string=0,font=0;
    FN(0xf535c0,void(*)(uint64_t*,const char*))(&string,s);
    FN(0x1082810,void(*)(uint64_t*,int,float))(&font,0,height);
    FN(0x102dca0,void(*)(void*,const uint64_t*))(g,&font);
    FN(0x10817b0,void(*)(void*,const uint64_t*,int,int,int,int,int,int,float))(g,&string,x,y,w,h,align,1,0.70f);
    FN(0x1070d60,void(*)(uint64_t*))(&font);
    FN(0xf0a290,void(*)(uint64_t*))(&string);
}
#ifndef MPC_PATTERN_TOOLS_TRIAL
int song_ui_performance_history(int direction){(void)direction;return 0;}
#endif
#ifdef MPC_PATTERN_TOOLS_TRIAL
#include "arrangement_ui.inc"
#include "arrange_browser_target.inc"
int song_ui_performance_history(int direction){
#ifdef MPC_MULTI_INPUT_STAGE4
 if((direction!=-1&&direction!=1)||!atomic_load(&arrangement_active)||!sample_record_ui_arranging()||arrange_epoch!=pt_epoch())return 0;
 if(arrange_midi_mode==3&&atomic_load(&arrange_midi_phase)){if(direction<0)arrange_loop_undo();else say("Finish the loop take before Redo");return 1;}
 if(atomic_load(&arrange_midi_phase)||arrange_record_take||arrange_midi_audio){say("Finish recording before Undo / Redo");return 1;}
 pt_expect_epoch(arrange_epoch);arrange_result(pt_history(direction));return 1;
#else
 (void)direction;return 0;
#endif
}
/* UI owns handoff. No transport may start until the other owner acknowledged
 * Stop and the native clock agrees; keep the physical press/release local. */
static int arrange_external_valid(void){return atomic_load(&arrangement_active)&&arrange_epoch==pt_epoch();}
static void arrange_global_stop(void){
#ifdef MPC_MULTI_INPUT_STAGE4
 if(atomic_load(&arrange_midi_phase)){arrange_midi_finish();sample_record_ui_arm(0);}
 if(arrange_record_take&&rear_native_busy())arrange_record_stop_capture();
#endif
 arrange_restart_at=arrange_restart_own=0;
 if(arrange_play_state)arrange_transport_stop(1);
}
void song_ui_memory_stop(void){arrange_switch_kind=0;arrange_global_stop();}
static void arrange_global_tick(void){
 if(arrange_switch_kind){
  unsigned native=step_native_transport_state?step_native_transport_state():0;
  if(arrange_switch_epoch!=pt_epoch()||now_ms()>arrange_switch_deadline){
   if(arrange_switch_kind==ARRANGE_SWITCH_TO_ARRANGE)say("Arrange Play cancelled before Seq stopped");
   arrange_switch_kind=0;report("TRANSPORT_SWITCH cancelled: epoch/timeout");
  }else if(arrange_switch_kind==ARRANGE_SWITCH_TO_ARRANGE&&
           (!arrange_external_valid()||(!atomic_load(&shown)&&!arrange_mixer_transport()))){
   arrange_switch_kind=0;
  }else if(!arrange_play_state&&(!am_arrange_playback_state||!am_arrange_playback_state())&&
           (arrange_switch_kind==ARRANGE_SWITCH_TO_NATIVE?!(native&1u):(native&7u)==2u)){
   unsigned kind=arrange_switch_kind;arrange_switch_kind=0;
   if(kind==ARRANGE_SWITCH_TO_NATIVE){
    report("TRANSPORT_SWITCH Arrange -> Sequence acknowledged");
    if(arrange_switch_shift&&phone_native_play_continue)phone_native_play_continue();
    else if(phone_native_play_from_start)phone_native_play_from_start();
   }else{
    report("TRANSPORT_SWITCH Sequence -> Arrange acknowledged");
    if(arrange_switch_shift)arrange_cursor=arrange_switch_from;
    arrange_button(0x52,arrange_switch_shift);
   }
  }
 }
 atomic_store(&arrange_transport_claim,arrange_play_state||arrange_switch_kind);
}

#endif
/* One-time probe (lab/device log): locate the step list rows so the sequence
 * colour can be drawn in each row. Reads only Component parent/bounds/child
 * array; every child pointer must point back to its parent. */
static int plausible(const void *p){ uintptr_t v=(uintptr_t)p; return v>0x10000&&!(v&7)&&v<((uintptr_t)1<<48); }
static int child_offset=-1;
static int children(void *c,void ***list)
{
    if(child_offset<0||!plausible(c)) return 0;
    void **data=FIELD(c,child_offset,void**); int n=FIELD(c,child_offset+12,int),cap=FIELD(c,child_offset+8,int);
    if(n<=0||n>64||cap<n||!plausible(data)) return 0;
    for(int i=0;i<n;++i) if(!plausible(data[i])||FIELD(data[i],0x18,void*)!=c) return 0;
    *list=data; return n;
}
static void probe_tree(void *c,int depth,int x0,int y0,unsigned *lines)
{
    void **list; int n=children(c,&list);
    for(int i=0;i<n&&*lines<90;++i){
        void *k=list[i]; int x=x0+FIELD(k,0x20,int),y=y0+FIELD(k,0x24,int);
        char m[128]; snprintf(m,sizeof(m),"PROBE d=%d off=%lx vptr=%lx xy=%d,%d wh=%d,%d vis=%d",depth,
            (unsigned long)((char*)k-(char*)screen),(unsigned long)(FIELD(k,0,uintptr_t)-base),x,y,
            FIELD(k,0x28,int),FIELD(k,0x2c,int),FN(0x112fd50,int(*)(void*))(k));
        fprintf(stderr,"SONG_UI %s\n",m); ++*lines;
        if(depth<6) probe_tree(k,depth+1,x,y,lines);
    }
}
static void probe(void *p)
{
    static int done; if(done) return; done=1;
    const int offsets[]={0x40,0x30,0x38,0x48,0x50,0x58};
    for(unsigned i=0;i<sizeof(offsets)/sizeof(offsets[0]);++i){
        child_offset=offsets[i]; void **list;
        if(children(p,&list)){ fprintf(stderr,"SONG_UI PROBE child_offset=0x%x list_off=0x798\n",child_offset);
            unsigned lines=0; probe_tree(p,0,0,0,&lines); return; }
    }
    child_offset=-1; fprintf(stderr,"SONG_UI PROBE no child array found\n");
}
/* Step list rows (device probe 06.11): SongScreen+0x798 list -> ... ->
 * viewport content -> row components (vptr 0x6d84cf0), 320x33 each, row y
 * inside the content = index*33. Reserve the standard K footer below it. */
#define ROW_VPTR 0x6d84cf0
#define ROW_HEIGHT 33
#define LIST_TOP 38
#define LIST_BOTTOM 198
#define SONG_LIST_VPTR 0x706d690
struct row_hit { void *row; int y; };
static unsigned find_rows(void *c,int y0,int depth,struct row_hit *out,unsigned n)
{
    void **list; int k=children(c,&list);
    for(int i=0;i<k&&n<16;++i){
        void *x=list[i]; int y=y0+FIELD(x,0x24,int);
        if(FIELD(x,0,uintptr_t)==base+ROW_VPTR){ out[n].row=x; out[n].y=y; ++n; }
        else if(depth<6) n=find_rows(x,y,depth+1,out,n);
    }
    return n;
}
static void paint_rows(void *p,void *g,const struct song_ref *r)
{
    if(child_offset<0)return;
    int custom_colours=music_pad_lighting_mode();
    void *listbox=(char*)p+0x798;
    struct row_hit rows[16]; unsigned n=find_rows(listbox,FIELD(listbox,0x24,int),0,rows,0);
    /* Real row pitch: the firmware lays rows out at the component's own height (26 px on
     * this build), not always the 33 px of the first probe. Use the smallest gap between rows
     * and fall back to the row height field. */
    int pitch=0;
    for(unsigned a=0;a<n;++a){
        int ay=FIELD(rows[a].row,0x24,int);
        for(unsigned b=0;b<n;++b){int d=FIELD(rows[b].row,0x24,int)-ay;if(d>0&&(!pitch||d<pitch))pitch=d;}
    }
    if(n&&(pitch<16||pitch>64)){int h=FIELD(rows[0].row,0x2c,int);pitch=h>=16&&h<=64?h:ROW_HEIGHT;}
    if(!pitch)pitch=ROW_HEIGHT;
    {static int logged;if(n&&logged<6){++logged;fprintf(stderr,"SONG_UI ROW_GEOMETRY rows=%u pitch=%d height=%d first_y=%d\n",n,pitch,FIELD(rows[0].row,0x2c,int),FIELD(rows[0].row,0x24,int));}}
    for(unsigned i=0;i<n;++i){
        void *row=rows[i].row; int ry=FIELD(row,0x24,int);
        if(ry<0||ry%pitch||!FN(0x112fd50,int(*)(void*))(row)) continue;
        int index=ry/pitch,seq,rep;
        if(!step_at(r,index,&seq,&rep)) continue;
        int y=rows[i].y;
        int top=y<LIST_TOP?LIST_TOP:y;
        int bottom=y+pitch>LIST_BOTTOM?LIST_BOTTOM:y+pitch;
        if(bottom-top<14)continue;
        int selected=index==r->row;
        uint32_t ink=selected?0xffffc247u:0xffaaaaaau;
        uint32_t background=selected?0xff30343bu:0xff000000u;
        char number[16];snprintf(number,sizeof(number),"%d",index+1);
        colour(g,background);rect(g,4,top,21,bottom-top);
        colour(g,ink);text(g,number,4,top,21,bottom-top,10.0f);
        if(custom_colours){
            uint32_t hue=music_identity_rgb((unsigned)music_sequence_colour((unsigned)seq));
            colour(g,0xff000000u|hue);rect(g,0,top+3,3,bottom-top-6);
        }
        if(rep>1){
            char bars[24];snprintf(bars,sizeof(bars),"%d bars ×%d",sequence_bars(r,seq),rep);
            colour(g,background);rect(g,236,top+2,72,bottom-top-4);
            colour(g,selected?0xff3aa0e8u:0xffffffffu);text_at(g,bars,236,top,72,bottom-top,11.0f,0x24);
        }
    }
}
static int song_footer_ready(void *p)
{
    void *list=(char*)p+0x798;
    return FIELD(list,0,uintptr_t)==base+SONG_LIST_VPTR&&
        FIELD(list,0x20,int)==0&&FIELD(list,0x24,int)==LIST_TOP&&
        FIELD(list,0x28,int)==320&&FIELD(list,0x2c,int)==LIST_BOTTOM-LIST_TOP;
}
static void reserve_song_footer(void *p)
{
    void *list=(char*)p+0x798;
    if(FIELD(list,0,uintptr_t)==base+SONG_LIST_VPTR&&
       FIELD(list,0x20,int)==0&&FIELD(list,0x24,int)==LIST_TOP&&
       FIELD(list,0x28,int)==320&&FIELD(list,0x2c,int)==198){
        /* Same Component::setBounds rectangle ABI as SongScreen::resized. */
        FN(0x1160fc0,void(*)(void*,uint64_t,uint64_t))(list,
            (uint64_t)LIST_TOP<<32,((uint64_t)(LIST_BOTTOM-LIST_TOP)<<32)|320);
        repaint(p);
    }
}
extern void phone_native_quick_paint(void*) __attribute__((weak));
static void paint(void *p,void *g)
{
    if(FIELD(p,0,uintptr_t)!=base+SONG_VPTR) return;
    screen=p;
#ifdef MPC_POWER_BUTTON
    if(power_control_busy()){power_control_paint(p,g);return;}
#endif
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(!atomic_load(&arrangement_active)&&!atomic_load(&export_menu_active)&&!arrange_export_pending&&!export_route_stage){
        unsigned transport=arrange_transport_state();if((transport&2u)&&!(transport&4u))arrange_open();
    }
    if(atomic_load(&arrangement_active)){
        arrange_paint(g);
        if(phone_native_quick_paint)phone_native_quick_paint(g);
        return;
    }
    if(!atomic_load(&export_menu_active)){
        colour(g,0xff000000u);rect(g,0,0,320,240);colour(g,0xffffffffu);
        text(g,"",0,4,106,25,13);text(g,"Song / Arrange",8,36,304,28,20);text(g,arrange_export_pending?"Returning from export...":"Waiting for transport / finish recording",8,104,304,24,15);return;
    }
#endif
    { struct song_ref pr; if(song_ref(&pr)&&pr.count>=1) probe(p); } /* rows exist only once the song has steps */
    struct song_ref r; int seq,rep;
    char line[128];
    if(atomic_load(&export_menu_active)){
        /* Paint after SongScreen children. Cover all of the song list/buttons;
         * the old native Cancel/Mixdown/Sequence modal was never entered. */
        const unsigned selected=atomic_load(&export_choice)%song_menu_items();
        int has_ref=song_ref(&r),has_song=has_ref&&r.count>0;
#ifdef MPC_PATTERN_TOOLS_TRIAL
        if(arrange_export_active())has_song=1;
#endif
        int has_source=has_song||(has_ref&&export_kind(selected)==5&&FIELD(r.controller,0x1dc,int)>=0&&FIELD(r.controller,0x1dc,int)<128);
        int future=export_future(export_kind(selected));
        int can_export=!future&&has_source&&song_export_ready(export_kind(selected));
        const char *items[]={"Mixdown","Sequence","Stems without FX","Stems with FX","MIDI song","MIDI sequence","Horizontal Arrange"};
        const char *detail[]={"One stereo WAV","Combine into a sequence",
                              "Separate WAVs without mixer FX","Separate WAVs with mixer FX","Song steps and repeats as .mid","Pad-selected sequence as .mid","Pattern blocks / editing trial"};
#ifdef MPC_PATTERN_TOOLS_TRIAL
        int arranging=selected==export_items();
#else
        int arranging=0;
#endif
        colour(g,0xff000000u);rect(g,0,0,320,240);
        AM_UI_NATIVE_BUTTONS(g);
        colour(g,0xffffffffu);text(g,"Back",2,2,102,25,13.0f);
        colour(g,can_export||arranging?0xffffc247u:0xff777777u);text(g,arranging?"Open":future?"Later":"Export",214,2,105,25,13.0f);
        colour(g,0xffffffffu);text_at(g,arranging?"Song Mode":"Song Export",14,31,292,28,20.0f,0x21);
        unsigned first=selected>3?selected-3:0;
        for(unsigned i=first;i<song_menu_items()&&i<first+4;++i){
            int y=67+(int)(i-first)*31;unsigned kind=i==export_items()?6:export_kind(i);
            int current=i==selected;
            AM_UI_NATIVE_ROW(g,12,y,288,28,current,0);
            int deferred=export_future(kind);
            colour(g,deferred?0xff888888u:current?0xffffc247u:0xffeeeeeeu);
            text_at(g,items[kind],23,y+1,273,16,14.0f,0x21);
            colour(g,0xffb5b5b5u);
            text_at(g,deferred?"Available in future releases":detail[kind],23,y+16,273,11,10.0f,0x21);
        }
        unsigned count=song_menu_items();
        if(count>4){
            const int track_y=67,track_h=121;
            int thumb_h=track_h*4/(int)count;
            int thumb_y=track_y+(track_h-thumb_h)*(int)first/((int)count-4);
            colour(g,0xff3b3b3bu);rect(g,305,track_y,4,track_h);
            colour(g,0xffffc247u);rect(g,305,thumb_y,4,thumb_h);
        }
        colour(g,0xff252525u);rect(g,12,198,296,1);
        colour(g,0xffbbbbbbu);text(g,arranging?"DATA / B3: open Arrange":future?"Available in future releases":can_export?"Turn DATA: select / Press: export":has_song?"Insert SD card to export":"Insert a sequence before exporting",12,204,296,22,12.0f);
        return;
    }
    if(atomic_load(&clear_pending)){
        colour(g,0xff000000u);rect(g,0,0,320,240);
        AM_UI_NATIVE_BUTTONS(g);
        colour(g,0xffffffffu);text(g,"Cancel",2,2,102,25,13.0f);
        colour(g,0xffff4040u);text(g,"Clear All",214,2,105,25,13.0f);
        colour(g,0xffffffffu);text(g,"Clear all song steps?",12,74,296,29,20.0f);
        text(g,"Sequences stay in the project",12,116,296,22,14.0f);
        return;
    }
    { struct song_ref pr; if(song_ref(&pr)) paint_rows(p,g,&pr); }
    if(atomic_load(&export_shift)){
        /* Same look and baseline as the native Remove/Insert labels (no boxes, centred at y=17). */
#ifdef MPC_PATTERN_TOOLS_TRIAL
        colour(g,0xff000000u);rect(g,0,2,107,34);
        colour(g,0xffffc247u);text(g,"Arrange",0,2,107,30,14.0f);
#endif
        colour(g,0xff000000u);rect(g,107,2,213,34);
        colour(g,0xffff4040u);text(g,"Clear All",110,2,107,30,14.0f);
        colour(g,0xffffffffu);text(g,"Duplicate",216,2,104,30,14.0f);
    }
    if(!song_footer_ready(p))return;
    int have_step=song_ref(&r)&&step_at(&r,r.row,&seq,&rep);
    colour(g,0xff000000u);rect(g,0,198,320,42);
    colour(g,AM_UI_PANEL);rect(g,2,198,102,40);colour(g,AM_UI_RULE);rect(g,2,198,102,1);
    colour(g,have_step?0xffffffffu:0xff888888u);
    text(g,"Repeats",4,200,98,12,12.0f);
    if(have_step)snprintf(line,sizeof(line),"×%d",rep);
    else snprintf(line,sizeof(line),"--");
    text(g,line,4,211,98,19,16.0f);
    if(have_step){
        colour(g,0xffaaaaaau);snprintf(line,sizeof(line),"Step %d / %d",r.row+1,r.count);
        text_at(g,line,112,200,200,12,12.0f,0x21);
        colour(g,0xff3b3b3bu);rect(g,112,235,200,2);
        int marker=r.count>1?(int)((int64_t)196*r.row/(r.count-1)):0;
        colour(g,0xffffc247u);rect(g,112+marker,235,4,2);
    }
    if(toast_until&&now_ms()<toast_until){
        colour(g,0xffffc247u);text_at(g,toast,112,214,200,19,12.0f,0x21);
    }else{
        colour(g,0xffaaaaaau);text_at(g,"Turn DATA / +/−: select step",112,214,200,19,12.0f,0x21);
    }
}
static void forget(void *p){ if(screen==p){
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(atomic_load(&arrangement_active)&&!atomic_load(&arrangement_editor)&&arrange_epoch==pt_epoch()){
        arrange_detached=1;atomic_store(&arrange_return_available,1);
        report("ARRANGE detached: Song screen destroyed, session retained");
    }else arrange_close();
#endif
    atomic_fetch_add(&input_epoch,1);screen=NULL; close_clear(); atomic_store(&shown,0); } }
/* The native Create name dialog is a separate JUCE component tree.
 * Attach only to an ancestor whose paintOverChildren is the pinned native
 * no-op. A different firmware/class or an already-hooked slot is untouched.
 * The callback runs after the dialog's children, unlike ExportScreen paint. */
static void stems_modal_footer_paint(void *p,void *g)
{
    if(p!=stems_modal_root||!atomic_load(&stems_modal_visible))return;
    int w=FIELD(p,0x28,int),h=FIELD(p,0x2c,int);
    if(w<200||w>320||h<150||h>240)return;
    /* Keep the native Storage control when Internal is persistent. */
    const int x=(w>=300)?38:8;
    const int y=(h>=230)?180:h-44;
    const unsigned pads=atomic_load(&stems_modal_pads);
    colour(g,0xff000000u);rect(g,x,y,75,43);
    colour(g,0xffffffffu);
    text_at(g,"Input (K1)",x,y+3,75,13,12.0f,0x24);
    text_at(g,pads?"Pads":"DATA",x,y+17,75,19,17.0f,0x24);
    colour(g,0xff3b3b3bu);rect(g,x+7,y+39,61,2);
    colour(g,0xffffffffu);rect(g,x+7+(pads?30:0),y+39,31,2);
#ifdef MPC_EARLY_STARTUP
    if(!atomic_load(&native_export_storage)){
        colour(g,0xff000000u);rect(g,w/2-44,h-36,w/2+44,34);
        colour(g,0xffffffffu);
        text_at(g,"Save to SD Card",w/2-39,h-33,w/2+29,29,15.0f,0x22);
    }
#endif
}

/* Called only from the existing TextEditor::paint hook on the JUCE thread.
 * Component::parentComponent is +0x18, bounds are +0x28/+0x2c. Limit the
 * walk, validate the native vptr and never patch non-noop callbacks. */
static void export_paint(void *p,void *g);
void song_ui_stems_name_modal_attach(void *editor)
{
    if(!editor||!atomic_load(&stems_modal_visible)||stems_modal_root)return;
    void *candidate=FIELD(editor,0x18,void*);
    for(unsigned depth=0;candidate&&depth<12;depth++){
        int w=FIELD(candidate,0x28,int),h=FIELD(candidate,0x2c,int);
        uintptr_t vp=FIELD(candidate,0,uintptr_t);
        if(w>=200&&w<=320&&h>=150&&h<=240&&
           vp>=base+0x6000000u&&vp<base+0x8000000u){
            uintptr_t *slot=(uintptr_t*)(vp+SLOT_PAINT);
            uintptr_t orig=*slot;
            /* ExportScreen already has our paintOverChildren callback.
             * Recognize it as the owner instead of skipping its non-noop slot. */
            if(vp==base+EXPORT_VPTR&&orig==(uintptr_t)export_paint){
                stems_modal_root=candidate;repaint(candidate);return;
            }
            if(stems_modal_scan_logs<4){
                fprintf(stderr,"STEMS MODAL_CANDIDATE depth=%u wh=%dx%d vptr=%lx paint=%lx\n",
                    depth,w,h,(unsigned long)(vp-base),(unsigned long)(orig-base));
                ++stems_modal_scan_logs;
            }
            if(orig==base+NATIVE_NOOP||orig==(uintptr_t)stems_modal_footer_paint){
                if(orig==base+NATIVE_NOOP){
                    if(sysconf(_SC_PAGESIZE)!=4096)return;
                    void *page=(void*)((uintptr_t)slot&~(uintptr_t)4095);
                    if(mprotect(page,4096,PROT_READ|PROT_WRITE))return;
                    *slot=(uintptr_t)stems_modal_footer_paint;
                    if(mprotect(page,4096,PROT_READ))_exit(121);
                }
                stems_modal_root=candidate;
                fprintf(stderr,"STEMS MODAL_FOOTER_ATTACHED depth=%u wh=%dx%d\n",depth,w,h);
                repaint(stems_modal_root);
                return;
            }
        }
        void *parent=FIELD(candidate,0x18,void*);
        if(parent==candidate)break;
        candidate=parent;
    }
    if(stems_modal_scan_logs<5){
        fprintf(stderr,"STEMS MODAL_FOOTER_UNAVAILABLE (no verified native modal painter)\n");
        stems_modal_scan_logs=5;
    }
}

static void export_paint(void *p,void *g)
{
    /* Native ExportScreen is now a hidden routing step, not our chooser. */
    if(FIELD(p,0,uintptr_t)!=base+EXPORT_VPTR)return;
    export_screen=p;
    if(!atomic_exchange(&export_paint_seen,1u))
        fprintf(stderr,"SONG_UI EXPORT_PAINT_SEEN\n");
    /* paintOverChildren covers the obsolete Export screen after its children.
     * The separate native name modal must remain visible and interactive. */
    if(g&&!atomic_load(&stems_modal_visible)&&
       (export_route_stage||atomic_load(&stems_name_stage)==1u)){
        colour(g,0xff000000u);rect(g,0,0,320,240);
        colour(g,0xffffffffu);text(g,"Song Export",14,31,292,28,20.0f);
        colour(g,0xffbbbbbbu);text(g,"Opening name editor...",14,104,292,24,14.0f);
    }
    if(g&&p==stems_modal_root&&atomic_load(&stems_modal_visible))stems_modal_footer_paint(p,g);
}
/* Advance only after the native screen transition acknowledges the previous
 * event. Do not keep the obsolete question visible for a fixed 120 ms. */
static void song_export_route_tick(int v,int exporting){
    if(export_route_stage){
        uint64_t elapsed=now_ms()-export_route_since;
        if(elapsed>5000u){
            fprintf(stderr,"SONG_EXPORT ROUTE_TIMEOUT stage=%u song=%d export=%d\n",
                export_route_stage,v,exporting);
            export_route_stage=0;
        }else if(export_route_stage==1u && !v && forward_native){
            unsigned selected=export_route_choice;
            /* The first native B1 created its original question. The native
             * B2/B3 below is the real action for that question. */
            export_route_stage=(selected==1u)?0u:2u;
            export_route_since=now_ms();
            _Alignas(8) unsigned char ev[16];
            memcpy(ev,export_route_template,sizeof(ev));
            ev[8]=(unsigned char)(selected==1u?B3:B2);
            ev[9]=1;forward_native(ev);
            ev[9]=0;forward_native(ev);
            fprintf(stderr,"SONG_EXPORT ROUTE_NATIVE selected=%u code=%02x\n",selected,ev[8]);
            if(selected==1u)
                fprintf(stderr,"SONG_EXPORT SEQUENCE_USES_NATIVE_SONG_NAME (no editor)\n");
        }else if(export_route_stage==2u && exporting && forward_native){
            unsigned selected=export_route_choice;
            export_route_stage=0u;
            atomic_store(&stems_name_stage,1u);
            atomic_store(&export_name_kind,selected>=2u?selected:1u);
            stems_name_requested_ms=now_ms();
#ifdef MPC_MIXER_LIVE
            if(mixer_stems_disarm)mixer_stems_disarm();
#endif
            /* Second native B2 enters the same stock Create name dialog for
             * both Mixdown and Stems. The existing phone pad bridge is
             * activated by song_ui_stems_name_pending() for either type. */
            _Alignas(8) unsigned char ev[16];
            memcpy(ev,export_route_template,sizeof(ev));
            ev[8]=B2;
            ev[9]=1;forward_native(ev);
            ev[9]=0;forward_native(ev);
            fprintf(stderr,"SONG_EXPORT NAME_REQUESTED kind=%u\n",atomic_load(&export_name_kind));
        }
    }
}
static void export_forget(void *p){ if(export_screen==p) export_screen=NULL; }
static void export_destroy(void *p){ export_forget(p); FN(EXPORT_DTOR,void(*)(void*))(p); }
static void export_delete(void *p){ export_forget(p); FN(EXPORT_DELETE,void(*)(void*))(p); }
static void destroy(void *p){ forget(p); FN(NATIVE_DTOR,void(*)(void*))(p); }
static void destroy_delete(void *p){ forget(p); FN(NATIVE_DELETE,void(*)(void*))(p); }

void song_ui_tick(void)
{
#ifdef MPC_PATTERN_TOOLS_TRIAL
    audio_editor_tick();
    arrange_browser_import_tick();arrange_render_tick();
    arrange_freeze_ui_tick();
#endif
    extern void step_native_arrange_audio_collect(void) __attribute__((weak));
    if(step_native_arrange_audio_collect)step_native_arrange_audio_collect();
    int v=visible(screen);
    int exporting=visible(export_screen);
#if defined(MPC_PATTERN_TOOLS_TRIAL) && defined(MPC_MULTI_INPUT_STAGE4)
    sample_record_ui_arrange_visible(v);
#endif
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(atomic_load(&arrangement_active)&&arrange_epoch!=pt_epoch())arrange_close();
    atomic_store(&arrange_return_available,atomic_load(&arrangement_active)&&arrange_epoch==pt_epoch());
    if(atomic_exchange(&arrange_return_requested,0)&&atomic_load(&arrange_return_available)){
        extern int phone_native_show_song(void) __attribute__((weak));
        if(phone_native_show_song&&phone_native_show_song())report("ARRANGE return requested: native Song navigation");
        else report("ARRANGE return failed: Song navigation unavailable");
    }
    arrange_sequence_restore_tick();
    arrange_slot_guard_tick();
    song_ui_prepare_editor();
    /* Leaving Song while Arrange plays (Mixer etc.): keep playing and keep Arrange for the return. */
    if(!v){
#ifdef MPC_MULTI_INPUT_STAGE4
        /* Device report (5f): Arrange Record left open behind the Mixer (Knob FX) kept B1-B3, DATA,
         * Seq Rec, K1-K3 and the fader on the next screen, so in Sample they did nothing visible and
         * B3 could start an unseen take. Leaving Song minimizes it as Shift+B1 does: an armed or
         * running take goes on, and B3 in Arrange opens the recorder again. */
        if(sample_record_ui_arranging()&&!sample_record_ui_minimized()){
            sample_record_ui_minimize(1);report("ARRANGE_RECORD minimized: Song left");
        }
#endif
        if(atomic_load(&arrangement_active)&&!atomic_load(&arrangement_editor)){
            if(!arrange_detached){arrange_detached=1;report("ARRANGE detached: kept for the return to Song");}
            if(arrange_mixer_transport())arrange_tick();else if(arrange_play_state)arrange_play_tick();
        }else{arrange_detached=0;arrange_close();}
    }else{if(arrange_detached){arrange_detached=0;report("ARRANGE_PLAY attached");}if(atomic_load(&arrangement_active))arrange_tick();}
#endif
#ifdef MPC_PATTERN_TOOLS_TRIAL
    arrange_export_continue();
#endif
    unsigned shift=atomic_load(&export_shift);
    /* Log transitions only. If the Export screen is visible but this
     * predicate stays zero, the resulting trace shows the exact failure. */
    static int last_exporting=-1,last_song=-1,last_capture=-1;
    int captured=(int)atomic_load(&export_paint_seen);
    if(exporting!=last_exporting||v!=last_song||captured!=last_capture){
        fprintf(stderr,"SONG_UI VISIBLE song=%d export=%d paint_seen=%d\n",v,exporting,captured);
        last_exporting=exporting;last_song=v;last_capture=captured;
    }
    /* Shift edges are received on the MIDI/input thread. Schedule the
     * safe on-UI repaint here, including when Shift is released. */
    if(shift!=export_shift_seen && v)repaint(screen);
    export_shift_seen=shift;
    /* Native export routing begins ONLY after our Song-screen chooser is
     * confirmed. Never synthesize B2 while Song is still visible. */
    song_export_route_tick(v,exporting);
    unsigned stage=atomic_load(&stems_name_stage);
    if(stage==1u && now_ms()-stems_name_requested_ms>20000u){
        /* If native Mixdown failed to open a name dialog, don't leave an
         * armed export waiting to steal the user's next normal Mixdown. */
#ifdef MPC_MIXER_LIVE
        if(mixer_stems_disarm)mixer_stems_disarm();
#endif
        atomic_store(&stems_name_stage,0u);
        atomic_fetch_and(&owned_buttons,~button_bit(B2));
        if(exporting)repaint(export_screen);
        fprintf(stderr,"SONG_EXPORT NAME_OPEN_TIMEOUT kind=%u stage=%u\n",
            atomic_load(&export_name_kind),stage);
        atomic_store(&export_name_kind,0u);
    }
    atomic_store(&export_shown,(unsigned)exporting);
    atomic_store(&pads_shown,(unsigned)(v||exporting));
    /* If the Song page was closed externally while our local selector was
     * open, discard the selector rather than drawing it on a stale screen. */
    if(!v && atomic_load(&export_menu_active))atomic_store(&export_menu_active,0u);
    if(v!=(int)atomic_load(&shown)){ atomic_fetch_add(&input_epoch,1);atomic_store(&shown,(unsigned)v); knob_last=-1; if(v)report("SONG_SCREEN_VISIBLE"); }
#ifdef MPC_PATTERN_TOOLS_TRIAL
    arrange_global_tick();
#endif
    if(toast_until&&now_ms()>=toast_until){ toast_until=0; repaint(screen); }
    if(!v){ if(atomic_load(&clear_pending))close_clear(); pending_row=-1; last_row=last_repeats=-1; return; } /* keep the last selection for Song Export */
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(song_primary_waiting()&&!arrange_export_pending){unsigned transport=arrange_transport_state();if((transport&2u)&&!(transport&4u))arrange_open();}
#endif
    reserve_song_footer(screen);
    struct song_ref r;
    if(!song_ref(&r)) return;
    { int chosen=FIELD(r.controller,0x1dc,int); atomic_store(&selected_sequence,chosen>=0&&chosen<128?chosen:-1); }
    if(pending_row>=0&&(r.count==pending_count||now_ms()>=pending_until)){
        if(pending_row<r.count){
            FN(0x14e19c0,void(*)(void*,int))((char*)r.controller+0x168,pending_row);
            r.row=pending_row;
        }
        pending_row=-1;
    }
    int seq,rep;
    if(!step_at(&r,r.row,&seq,&rep))rep=-1;
    if(r.row!=last_row||rep!=last_repeats){
        last_row=r.row;
        last_repeats=rep;
        repaint(screen);
    }
}

#include "song_repeats.inc"
#ifdef MPC_PATTERN_TOOLS_TRIAL
#include "song_navigation_native.inc"
#endif

int song_ui_install(void)
{
    uintptr_t *slots[6]={(uintptr_t*)(base+SONG_VPTR+SLOT_PAINT),(uintptr_t*)(base+SONG_VPTR),(uintptr_t*)(base+SONG_VPTR+8),
        (uintptr_t*)(base+EXPORT_VPTR+SLOT_PAINT),(uintptr_t*)(base+EXPORT_VPTR),(uintptr_t*)(base+EXPORT_VPTR+8)};
    const uintptr_t expected[6]={base+NATIVE_NOOP,base+NATIVE_DTOR,base+NATIVE_DELETE,base+NATIVE_NOOP,base+EXPORT_DTOR,base+EXPORT_DELETE};
    const uintptr_t callbacks[6]={(uintptr_t)paint,(uintptr_t)destroy,(uintptr_t)destroy_delete,
        (uintptr_t)export_paint,(uintptr_t)export_destroy,(uintptr_t)export_delete};
    for(unsigned i=0;i<6;++i) if(*slots[i]!=expected[i]) return 0;
    if(sysconf(_SC_PAGESIZE)!=4096) return 0;
    void *page=(void*)((uintptr_t)slots[0]&~(uintptr_t)4095);
    for(unsigned i=1;i<6;++i) if(((uintptr_t)slots[i]&~(uintptr_t)4095)!=(uintptr_t)page) return 0;
    if(!song_repeats_install(base))return 0;
#ifdef MPC_PATTERN_TOOLS_TRIAL
    if(!song_navigation_install())return 0;
#endif
    if(mprotect(page,4096,PROT_READ|PROT_WRITE)) return 0;
    for(unsigned i=0;i<6;++i) *slots[i]=callbacks[i];
    if(mprotect(page,4096,PROT_READ)) _exit(121);
    report("INSTALLED");
    return 1;
}
