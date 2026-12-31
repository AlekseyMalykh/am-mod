#define _GNU_SOURCE
#include "ui_choice_arrows.h"
#include "shift_badge.h"
#include "music_ui.h"
#include "music_lighting.h"
#pragma weak music_lighting_levels_state
#include "memory_guard.h"
#pragma weak song_ui_memory_stop
extern void phone_native_transport_stop(void) __attribute__((weak));
#include "repeat_toolbar.h"
#include "repeat_native_rate.h"
extern int song_ui_arrange_pads_monitoring(void) __attribute__((weak));
extern unsigned sample_record_ui_pad_layout_mode(void) __attribute__((weak));
#ifdef MPC_MIDI_TOOLS
#include "midi_ui.h"
#endif
#include "sample_mute.h"
#ifdef MPC_MIXER_LIVE
#include "mixer_sample_feedback.h"
#endif
#include "music_settings.h"
#include "mpc_mix.h"
#include "usb_drive_lights.h"
#include "screen_mirror_frame.h"
#include "phone_input.h"
#include "pad_palette.h"
#include "mod_build.h"
#include "transport_strip.h"
#include "record_count_in.h"
#include "native_meter.h"
extern int song_ui_record_meter(unsigned*,unsigned*) __attribute__((weak));
#include "song_ui.h"
#include "arrange_transport.h"
#pragma weak step_native_transport_view
#pragma weak song_ui_arrange_playback
#pragma weak song_ui_freeze_paint
#pragma weak song_ui_arrange_position
#pragma weak song_ui_arrange_progress
#pragma weak song_ui_arrange_transport_read
#pragma weak step_native_transport_progress
#pragma weak step_native_edit_progress
#ifdef MPC_MULTI_INPUT_STAGE3
#include "sample_record.h"
#include "sample_record_native.h"
#pragma weak sample_record_state
#pragma weak sample_record_native_state
#endif
#ifdef MPC_PROJECT_RECOVERY
#include "project_recovery.h"
#endif
#include "pad_lighting_project.h"
#include "music_archive.h"
#include "note_native.h"
#include "tab_screens.h"
#include "workflow_ui.h"
#include "project_exit.h"
#ifdef MPC_CHORDS
#include "chords_ui.h"
#pragma weak chords_ui_repeat_shift
#include "chords.h"
#endif
#include "takeover_native.h"
#include "control_takeover.h"
static struct am_control_takeover levels_knobs[3];
#ifdef MPC_POWER_BUTTON
#include "power_control.h"
#endif
#ifdef MPC_PAD_EQ
#include "pad_eq.h"
#include "pad_eq_native.h"
#include "resample_ui.h"
static int eq_page;
static void eq_close(void){if(eq_page){pad_eq_native_report();
#ifdef MPC_CHORDS
 takeover_native_context_changed();
#endif
 }eq_page=0;}
static void eq_paint(void*,unsigned);
static int choice(unsigned,int,int,int,int);
#endif
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <time.h>
#include <fcntl.h>

/* Components and drawing are accessed only by the existing native UI Timer.
 * Producer callbacks read numeric atomic flags; menu callbacks only post an
 * identity request. No worker thread paints or changes a Component. */
static uintptr_t base;
static void *sample,*project;
static _Atomic(uintptr_t) sample_id,project_id,request;
static _Atomic unsigned dead_sample,dead_project,active,custom,held_count;
static int lights,key_page,focus,last_shift=-1,last_index=-2;
/* Key / Scale / Tempo page: values preview live; B1 Cancel restores this snapshot, B3 Apply keeps. */
static int key_snap_tonic,key_snap_scale,key_snap_tempo;static float key_snap_bpm;
static void *project_tempo(float *bpm);
static uint64_t last_generation;
static char last_sample[MUSIC_NAME_BYTES];
static unsigned owned_buttons[112];
static unsigned log_count;
static _Atomic unsigned repeat_held,repeat_visible,dead_repeat;
static _Atomic unsigned sample_before_repeat;
static _Atomic unsigned repeat_explicit;
static unsigned repeat_button_owned;
static void *repeat_root;
static _Atomic unsigned seq_active,global_shift;
static _Atomic unsigned exit_blocked,usb_stop_pending;
static _Atomic unsigned usb_transfer_confirmed;
static int exit_usb;
int music_ui_take_stop(void){return atomic_exchange(&usb_stop_pending,0)!=0;}
int music_ui_transfer_light(unsigned pad,uint64_t*out){
 if(pad>=16||!atomic_load(&usb_transfer_confirmed)||!atomic_load(&exit_blocked))return 0;
 *out=usb_drive_amber_light();return 1;
}
static int exit_presented,exit_started,lighting_save_error;
static unsigned mod_tab,mod_row,mod_edit,mod_reset_confirm,palette_edit,palette_index;
static struct music_palette_edit palette_drafts[MUSIC_PALETTE_SLOTS];
static unsigned palette_changes;
static int palette_naming;
static struct phone_input palette_input;
static _Atomic int pad_settings_visible;
static void *midi_config_root;
int music_ui_pad_settings_visible(void){return atomic_load(&pad_settings_visible);}
static _Atomic uint64_t palette_pad_ticket,palette_lights[16];
static _Atomic unsigned palette_bank_owned;
static uint64_t palette_ticket;
enum { MOD_LAYOUT_TAB=4, MOD_ABOUT_TAB=5, MOD_DIAG_TAB=6, MOD_TAB_COUNT=7 };
static unsigned mod_last_row[MOD_TAB_COUNT];
static char exit_error[160];
int music_ui_exit_saving(void){return atomic_load(&exit_blocked)!=0;}
static void*seq_screen;
static void *knob_fx_root;
static _Atomic unsigned knob_fx_visible;
int music_ui_knob_fx_active(void){return atomic_load(&knob_fx_visible)!=0;}
static void sequence_paint(void*,void*);
static unsigned painted_headers[TAB_SCREEN_COUNT];
static void *transport_display;
static void transport_paint(void*,void*);
static void knob_underlay(void*,void*);
static void repeat_paint(void*,void*);
static int choice(unsigned,int,int,int,int);
#define OVERLAY_AMBER AM_UI_ACCENT
#define FIELD(p,off,type) (*(type *)((char *)(p)+(off)))
#define FN(off,type) ((type)(base+(off)))
static void transport_destroy(void*p){if(transport_display==p)transport_display=NULL;FN(0x15af610,void(*)(void*))(p);}
static void transport_delete(void*p){if(transport_display==p)transport_display=NULL;FN(0x15af8c0,void(*)(void*))(p);}
static void knob_fx_destroy(void*p){if(knob_fx_root==p){knob_fx_root=NULL;atomic_store(&knob_fx_visible,0);}FN(0x1627040,void(*)(void*))(p);}
static void knob_fx_delete(void*p){if(knob_fx_root==p){knob_fx_root=NULL;atomic_store(&knob_fx_visible,0);}FN(0x1628750,void(*)(void*))(p);}

static void sequence_destroy(void*p){if(seq_screen==p){seq_screen=NULL;atomic_store(&seq_active,0);}FN(0x169a0f0,void(*)(void*))(p);}
static void sequence_delete(void*p){if(seq_screen==p){seq_screen=NULL;atomic_store(&seq_active,0);}FN(0x169a6d0,void(*)(void*))(p);}
static void repeat_destroy(void*p){if(repeat_root==p){repeat_root=NULL;atomic_store(&repeat_visible,0);}FN(0x1639740,void(*)(void*))(p);}
static void repeat_delete(void*p){if(repeat_root==p){repeat_root=NULL;atomic_store(&repeat_visible,0);}FN(0x1639df0,void(*)(void*))(p);}
#define MIDI_CONFIG_VPTR 0x6e1e9e8
static void config_paint(void*p,void*g){
    (void)g;
    midi_config_root=p;
#ifdef MPC_MIDI_TOOLS
    am_midi_ui_paint(p,g);
#endif
}
static void midi_config_destroy(void*p){if(midi_config_root==p)midi_config_root=NULL;
#ifdef MPC_MIDI_TOOLS
    am_midi_ui_destroyed(p);
#endif
    FN(0x1637230,void(*)(void*))(p);}
static void midi_config_delete(void*p){if(midi_config_root==p)midi_config_root=NULL;
#ifdef MPC_MIDI_TOOLS
    am_midi_ui_destroyed(p);
#endif
    FN(0x1637710,void(*)(void*))(p);}
#define SAMPLE_VPTR 0x6e212a0
#define PROJECT_VPTR 0x6e1f788
static void report(const char *message)
{ if (log_count++<48) fprintf(stderr,"MUSIC_UI %s\n",message); }

void music_ui_init(uintptr_t b) { base=b;
#ifdef MPC_MIDI_TOOLS
    am_midi_ui_init(b);
#endif
}
void music_ui_requested(unsigned code,unsigned down)
{ if(code==0x0b)atomic_store(&repeat_held,!!down);if(code==0x31)atomic_store(&global_shift,!!down); }
#include "repeat_latch.inc"
int music_ui_repeat_held(void){return atomic_load(&repeat_held)!=0||music_ui_repeat_host_owned();}
int music_ui_repeat_active(void){return music_ui_repeat_held()||atomic_load(&repeat_visible)!=0;}
int music_ui_sequence_visible(void){return atomic_load(&seq_active);}
int music_ui_active(void) { return atomic_load(&active) || atomic_load(&held_count) || atomic_load(&seq_active)
#ifdef MPC_MIDI_TOOLS
    || am_midi_ui_active()
#endif
    ; }
int music_ui_owns(unsigned cc)
{
#ifdef MPC_MIDI_TOOLS
    if(am_midi_ui_owns(cc,0))return 1;
#endif
 return !music_ui_repeat_active() && ((music_pad_lighting_mode()&&atomic_load(&seq_active)&&atomic_load(&global_shift)&&cc==0x12) || (atomic_load(&custom) && (cc==0x10 || cc==0x11 || cc==0x12 || cc==0x64))); }
int music_ui_button_owns(unsigned code)
{
#ifdef MPC_MIDI_TOOLS
    if(am_midi_ui_owns(code,1))return 1;
#endif
    if(atomic_load(&exit_blocked)&&code!=0x31)return 1;
    if(code==0x23&&atomic_load(&palette_bank_owned))return 1;
    /* Native 0x159f330: note 0x6f -> InputController+0x2d50.
     * Binding 0x1659848 -> 0x16541a0 advances the native knob focus. */
    return !music_ui_repeat_active() && atomic_load(&custom) && code==0x6f;
}

/* These are per-class paintOverChildren slots, never the shared no-op entry.
 * Both tables are in the pinned ELF's GNU_RELRO mapping. */
int music_ui_install(void (*sp)(void*,void*),void (*pp)(void*,void*),void (*tp)(void*,void*))
{
    uintptr_t *slots[]={(uintptr_t*)(base+SAMPLE_VPTR+0xd8),
        (uintptr_t*)(base+PROJECT_VPTR+0xd8),(uintptr_t*)(base+0x706e940+0xd8),
        (uintptr_t*)(base+0x6e1e258+0xd0),(uintptr_t*)(base+0x6e1f060+0xd0),
        (uintptr_t*)(base+0x6e23e38+0xd8),(uintptr_t*)(base+0x6e23e38),(uintptr_t*)(base+0x6e23e38+8),
        (uintptr_t*)(base+0x6e1f060+0xd8),(uintptr_t*)(base+0x6e1f060),(uintptr_t*)(base+0x6e1f060+8),(uintptr_t*)(base+0x6e1e258),(uintptr_t*)(base+0x6e1e258+8),
        (uintptr_t*)(base+MIDI_CONFIG_VPTR+0xd8),(uintptr_t*)(base+MIDI_CONFIG_VPTR),(uintptr_t*)(base+MIDI_CONFIG_VPTR+8),
        (uintptr_t*)(base+0x6e17160+0xd8),(uintptr_t*)(base+0x6e17160),(uintptr_t*)(base+0x6e17160+8)};
    uintptr_t callbacks[]={(uintptr_t)sp,(uintptr_t)pp,(uintptr_t)tp,(uintptr_t)knob_underlay,(uintptr_t)knob_underlay,(uintptr_t)sequence_paint,(uintptr_t)sequence_destroy,(uintptr_t)sequence_delete,(uintptr_t)repeat_paint,(uintptr_t)repeat_destroy,(uintptr_t)repeat_delete,(uintptr_t)knob_fx_destroy,(uintptr_t)knob_fx_delete,
        (uintptr_t)config_paint,(uintptr_t)midi_config_destroy,(uintptr_t)midi_config_delete,
        (uintptr_t)transport_paint,(uintptr_t)transport_destroy,(uintptr_t)transport_delete};
    static const uintptr_t expected[]={
        0x10e2e10,0x10e2e10,0x10e2e10,0x10e2e10,0x10e2e10,0x10e2e10,
        0x169a0f0,0x169a6d0,0x10e2e10,0x1639740,0x1639df0,0x1627040,0x1628750,
        0x10e2e10,0x1637230,0x1637710,0x10e2e10,0x15af610,0x15af8c0};
    enum { slot_count=sizeof(slots)/sizeof(slots[0]) };
    for(unsigned i=0;i<slot_count;++i)if(*slots[i]!=base+expected[i])return 0;
    /* Frozen r16d footer code: only the Knob FX background MOV W9,#c247.
     * Constructor runs before native main/audio. Never change live code. */
    uint32_t*amber=(uint32_t*)(base+0x6d3ba84);
    if(*amber!=0x529848e9u || amber[1]!=0x72bfffe9u)return 0;
    if(memcmp((void*)(base+0x6d3b400),lighting_project_before,sizeof(lighting_project_before))||
       memcmp((void*)(base+0x1643908),lighting_dispatch_before,4)||
       memcmp((void*)(base+0x1644ff4),lighting_rows_before,4))return 0;
    long ps=sysconf(_SC_PAGESIZE);
    if (ps!=4096) return 0;
    void *pages[slot_count]; unsigned writable=0;
    for (unsigned i=0;i<slot_count;++i) {
        pages[i]=(void*)((uintptr_t)slots[i]&~(uintptr_t)4095);
        if (mprotect(pages[i],4096,PROT_READ|PROT_WRITE)) {
            for (unsigned j=0;j<writable;++j) if (mprotect(pages[j],4096,PROT_READ)) _exit(121);
            return 0;
        }
        ++writable;
    }
    void*code_pages[2]={(void*)(base+0x6d3b000),(void*)(base+0x1643000)};
    unsigned code_writable=0;
    for(unsigned i=0;i<2;++i){if(mprotect(code_pages[i],4096,PROT_READ|PROT_WRITE)){
        for(unsigned j=0;j<code_writable;++j)if(mprotect(code_pages[j],4096,PROT_READ|PROT_EXEC))_exit(121);
        for(unsigned j=0;j<slot_count;++j)if(mprotect(pages[j],4096,PROT_READ))_exit(121);
        return 0;}++code_writable;}
    *amber=0x52800009u|(0xb000u<<5);
    memcpy((void*)(base+0x6d3b400),lighting_project_after,sizeof(lighting_project_after));
    memcpy((void*)(base+0x1643908),lighting_dispatch_after,4);
    for(unsigned i=0;i<2;++i){__builtin___clear_cache((char*)code_pages[i],(char*)code_pages[i]+4096);
        if(mprotect(code_pages[i],4096,PROT_READ|PROT_EXEC))_exit(121);}
    for (unsigned i=0;i<slot_count;++i) *slots[i]=callbacks[i];
    for (unsigned i=0;i<slot_count;++i) if (mprotect(pages[i],4096,PROT_READ)) _exit(121);
    return 1;
}
static int visible(void *p)
{ return p && FN(0x112fd50,int(*)(void*))(p) && !FN(0x112f6b0,int(*)(void*))(p); }
static int sample_pad_muted(unsigned pad)
{
    void *things=note_native_context();
    void *program=things?FIELD(things,0xb8,void*):NULL;
    void *instrument=program&&pad<128?FN(0x286bbe0,void*(*)(void*,int))(program,(int)pad):NULL;
    return sample_instrument_muted(instrument);
}
static int sample_feedback(unsigned pad)
{
    if(sample_pad_muted(pad))return 1;
#ifdef MPC_MIXER_LIVE
    if(music_pad_lighting_mode())return mixer_phone_sample_gate(pad);
#endif
    return 0;
}
int music_ui_waveform_tint(uint32_t*rgb){
 unsigned pad;
 if(!rgb||!music_pad_lighting_mode()||!music_mod_setting(MUSIC_SETTING_WAVE)||!note_native_pad_index(&pad))return 0;
 int feedback=sample_feedback(pad);
 if(feedback==1){*rgb=SAMPLE_MUTED_TINT;return 1;}
#ifdef MPC_MIXER_LIVE
 if(feedback==MIXER_SAMPLE_SOLO_EXCLUDED){
    uint32_t hue=music_pad_rgb(pad);
    *rgb=(hue&0xfefefeu)>>1;
    return 1;
 }
#endif
 if(!music_pad_lighting_mode()||!music_mod_setting(MUSIC_SETTING_WAVE))return 0;
 *rgb=music_pad_rgb(pad);return 1;
}
int music_ui_filter_spectrum_visible(void*p){
#ifdef MPC_PAD_EQ
    return p&&FIELD(p,0,uintptr_t)==base+SAMPLE_VPTR&&visible(p)&&!visible(project)
        &&!music_ui_repeat_active()&&!eq_page&&FIELD(p,0xe50+0x21c,int)==2
        &&FIELD(p,0xe50+0x218,int)>=0&&FIELD(p,0xe50+0x218,int)<=1;
#else
    (void)p;return 0;
#endif
}
#pragma weak song_ui_arrange_pads_monitoring
int music_ui_chords_available(void){
 int arrange=song_ui_arrange_pads_monitoring&&song_ui_arrange_pads_monitoring();
 int available=arrange?sample_record_ui_pad_layout_mode&&sample_record_ui_pad_layout_mode()==1:visible(sample)&&!visible(project);
 return available&&!music_ui_repeat_active()&&!key_page;
}
static void sample_lights_tick(int sample_visible,int project_visible);
int music_ui_sample_performance_available(void){
    int held=music_ui_repeat_held();
    if(key_page||atomic_load(&seq_active)){if(!held)atomic_store(&sample_before_repeat,0);return 0;}
    if(visible(sample)&&!visible(project)){if(!held)atomic_store(&sample_before_repeat,1);return 1;}
    /* Note Repeat is a native modal: isCurrentlyBlockedByAnotherModalComponent
     * rejects Sample while the popup is on top. Only that specific popup may
     * keep the Sample performance surface alive; Project/other modals cannot. */
    int available=sample&&FN(0x112fd50,int(*)(void*))(sample)&&
        (visible(repeat_root)||(held&&atomic_load(&sample_before_repeat)&&
          (!repeat_root||!FN(0x112fd50,int(*)(void*))(repeat_root))))
        &&!(project&&FN(0x112fd50,int(*)(void*))(project));
    if(!held)atomic_store(&sample_before_repeat,0);
    return available;
}
/* NR is a temporary toolbar over the same Sample page. Preserve the virtual
 * third tab through that overlay; genuine page changes still reset it. */
static void sample_lights_tick(int sample_visible,int project_visible){
 if(!sample_visible && !(music_ui_repeat_active()&&!project_visible&&music_ui_sample_performance_available()))lights=0;
}

int music_ui_shift_active(void){return atomic_load(&global_shift)!=0;}
static void repaint(void *p)
{ if (p) FN(0x1149880,void(*)(void*,uint64_t,uint64_t))(p,0,FIELD(p,0x28,uint64_t)); }
static int shifted(void *p,int is_project)
{
    if (!p) return 0;
    void *c=FIELD(p,is_project ? 0x100 : 0x108,void*);
    return c && __atomic_load_n((unsigned char*)c+0x22a0,__ATOMIC_ACQUIRE)!=0;
}
void music_ui_destroyed(void *p)
{
    if(p==repeat_root){atomic_store(&dead_repeat,1);atomic_store(&repeat_visible,0);}
    if ((uintptr_t)p==atomic_load(&sample_id)) {
        atomic_store(&sample_id,0); atomic_store(&dead_sample,1);
        atomic_store(&active,0); atomic_store(&custom,0);
    }
    if ((uintptr_t)p==atomic_load(&project_id)) {
        atomic_store(&project_id,0); atomic_store(&dead_project,1);
        atomic_store(&palette_pad_ticket,0);
        atomic_store(&palette_bank_owned,0);
        atomic_store(&pad_settings_visible,0);
        atomic_store(&active,0); atomic_store(&custom,0);
    }
}
void music_ui_request_project(void *p)
{ atomic_store(&request,(uintptr_t)p); }
uint64_t music_ui_palette_ticket(void){return atomic_load(&palette_pad_ticket);}
int music_ui_palette_light(unsigned pad,uint64_t *out){
 if(pad>=16||!music_ui_palette_ticket())return 0;
 *out=atomic_load(&palette_lights[pad]);return 1;
}
static int palette_cell_visible(unsigned index){
 if(!(palette_changes&(1u<<index)))return music_palette_present(index);
 return !palette_drafts[index].reset||index<MUSIC_PALETTE_SIZE;
}
static void palette_publish(void){
 if(key_page!=5||!palette_edit){atomic_store(&palette_pad_ticket,0);atomic_store(&palette_bank_owned,0);return;}
 atomic_store(&palette_bank_owned,!palette_naming);
 for(unsigned pad=0;pad<16;++pad){
  unsigned i=(palette_index/16)*16+pad;
  uint64_t light=0;
  if(palette_naming)light=palette_input.enabled?phone_light(&palette_input,pad+1):0;
  else if(palette_cell_visible(i)){
   /* Every slot at full strength so colours look as they are; the chosen
    * slot flashes white briefly. */
   struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);
   uint64_t ms=(uint64_t)ts.tv_sec*1000+(uint64_t)ts.tv_nsec/1000000;
   light=i==palette_index&&ms%900>=650?pad_light(0xffffff,.9f):pad_light(palette_drafts[i].rgb,1.f);
  }
  atomic_store(&palette_lights[pad],light);
 }
 atomic_store(&palette_pad_ticket,palette_ticket);
}
static void palette_bank_step(int direction){
 unsigned banks=(MUSIC_PALETTE_SLOTS+15)/16,bank=palette_index/16;
 palette_index=((bank+banks+(direction<0?banks-1:1))%banks)*16+palette_index%16;
 palette_publish();
}
static void knob_fx_research(void*);
static void metrovolume_restore(void);
extern int compressor_ui_active(void) __attribute__((weak));
static void developer_tick(void);
extern int workflow_synth_seq_target(unsigned*,uint64_t*) __attribute__((weak));
extern int workflow_synth_seq_recording(void) __attribute__((weak));
static unsigned seq_target=128,seq_taking,seq_badge;
static void seq_target_tick(void){
    static uint64_t until;
    unsigned pad=128;
    int visible_now=atomic_load(&seq_active)&&workflow_synth_seq_target&&workflow_synth_seq_target(&pad,NULL);
    if(!visible_now)pad=128;
    unsigned taking=visible_now&&workflow_synth_seq_recording&&workflow_synth_seq_recording();
    if(pad==128&&seq_target==128)return;
    struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);
    uint64_t now=(uint64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;
    int changed=seq_target!=pad||seq_taking!=taking;
    if(changed)until=now+4000;
    unsigned show=visible_now&&(taking||now<until);
    if(changed||show!=seq_badge){
        seq_target=pad;seq_taking=taking;seq_badge=show;
        if(atomic_load(&seq_active)&&seq_screen)repaint(seq_screen);
    }
}
int music_ui_tick(void)
{
    developer_tick();
    metrovolume_restore(); /* UI owner: retry until the native audio engine exists. */
    if(!atomic_load(&exit_blocked))atomic_store(&usb_transfer_confirmed,0);
    atomic_store(&knob_fx_visible,visible(knob_fx_root));
    if(knob_fx_root)knob_fx_research(knob_fx_root); /* r29g: poll while the stock screen exists, not only on paint */
#ifdef MPC_PROJECT_RECOVERY
    /* "Restored: <name>" (5 s after an autoload) was drawn only when some
     * native part repainted, so it showed partly, blinked under repainting
     * children and stayed on screen after expiry until a pad press forced a
     * repaint (device report). Repaint the Sample screen while it shows and
     * once more when it ends. */
    {static int shown;static uint64_t last;struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);
     uint64_t t=(uint64_t)ts.tv_sec*1000u+(uint64_t)ts.tv_nsec/1000000u;
     int now_shown=project_recovery_notice()!=NULL&&sample&&visible(sample);
     if(now_shown&&(!shown||t-last>=250)){last=t;repaint(sample);}
     else if(!now_shown&&shown&&sample)repaint(sample);
     shown=now_shown;}
#endif
    if(atomic_exchange(&dead_repeat,0))repeat_root=NULL;
    atomic_store(&repeat_visible,repeat_root&&visible(repeat_root));
    if (atomic_exchange(&dead_sample,0)) { sample=0; lights=0; last_index=-2;
#ifdef MPC_PAD_EQ
        eq_close();
#endif
    }
    if (atomic_exchange(&dead_project,0)) { project=0; key_page=0; }
    uintptr_t requested=atomic_exchange(&request,0);
    {static unsigned last=~0u;unsigned state=(unsigned)music_ui_repeat_held()|((unsigned)music_ui_shift_active()<<1)|(music_ui_repeat_ticks()<<2);
     if(state!=last){last=state;repaint(sample);repaint(repeat_root);}}
    if (requested && (requested&~(uintptr_t)7)==atomic_load(&project_id) && visible(project)) {
        exit_usb=(requested&7)==4;
        key_page=exit_usb?7:(requested&3)==3?6:(requested&2)?5:(requested&1)?2:1;lighting_save_error=0;
        if(key_page==1){music_get_key(&key_snap_tonic,&key_snap_scale);key_snap_tempo=project_tempo(&key_snap_bpm)!=NULL;}memset(mod_last_row,0,sizeof mod_last_row);mod_tab=mod_row=mod_edit=mod_reset_confirm=palette_edit=0; focus=0; repaint(project); report(key_page==2?"MOD_OFF_CONFIRM_OPEN":"PROJECT_KEY_PAGE_OPEN");
    }
    int sv=visible(sample)&&!music_ui_repeat_active(),pv=visible(project);
    /* Project is a native overlay; underlying Sample can remain showing.
     * Its hidden Lights controls must not consume the menu's encoder click. */
    if(pv||(compressor_ui_active&&compressor_ui_active()))sv=0;
    static int last_feedback;
    unsigned edited_pad;
    int feedback=sv&&note_native_pad_index(&edited_pad)?sample_feedback(edited_pad):0;
    if(feedback!=last_feedback){last_feedback=feedback;if(sv)repaint(sample);}
    atomic_store(&seq_active,!pv&&visible(seq_screen)&&!music_ui_repeat_active());
    seq_target_tick();
    sample_lights_tick(sv,pv);
#ifdef MPC_PAD_EQ
    if(sv&&FIELD(sample,0xe50+0x218,int)!=1)eq_close();
    /* Repaint-driven watching expires during silence. Keep capture alive
     * while a spectrum page is actually visible, and stop it on leaving. */
    unsigned spectrum_pad;
    if(sv&&(eq_page||music_ui_filter_spectrum_visible(sample))&&note_native_pad_index(&spectrum_pad))
        pad_eq_spectrum_watch((int)spectrum_pad);
    else pad_eq_spectrum_watch(-1);
#endif
    if (!pv&&(key_page<3||key_page==5||key_page==6)) key_page=0;
    atomic_store(&pad_settings_visible,pv||visible(midi_config_root));
#ifdef MPC_MIDI_TOOLS
    am_midi_ui_tick(visible(midi_config_root)?midi_config_root:NULL);
#endif
    palette_publish();
    if(key_page==3&&exit_presented){
        if(!exit_started&&(!exit_usb||!atomic_load(&usb_stop_pending))){
            exit_started=1;
            project_exit_start(base,workflow_project_services());
        }
        int saved=exit_started?project_exit_status():0;
        if(saved==2&&exit_started==1){
            int resume_ok=1;
            if(exit_usb){
                int rf=open("/run/mpc-trial-app/usb-resume-project",O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC|O_NOFOLLOW,0600);
                const char*path=project_exit_path();size_t size=strlen(path);
                resume_ok=rf>=0&&size>0&&write(rf,path,size)==(ssize_t)size;
                if(rf>=0)close(rf);
            }
            int fd=resume_ok?open(exit_usb?"/run/mpc-trial-app/usb-drive.request":"/run/mpc-trial-app/mod-off.request",O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC|O_NOFOLLOW,0600):-1;
            int ok=fd>=0&&write(fd,"1",1)==1;
            if(fd>=0)close(fd);
            if(ok){exit_started=2;exit_presented=0;report("MOD_OFF_COPY_SAVED_CONFIRMED");}
            else{snprintf(exit_error,sizeof(exit_error),exit_usb?"Could not request USB transfer":"Could not request Mod Off");key_page=4;atomic_store(&exit_blocked,0);}
        }else if(saved==3){
            snprintf(exit_error,sizeof(exit_error),"%s",project_exit_message());
            key_page=4;atomic_store(&exit_blocked,0);report("MOD_OFF_SAVE_FAILED_STAYING_IN_MOD");
        }
        repaint(project);
    }
    int shift=shifted(key_page ? project : sample,key_page);
    int index=sample ? FIELD(sample,0x7f0+0x218,int) : -1;
    if (lights && index!=1) lights=0;
    uint64_t gen=music_generation();
    char selected[MUSIC_NAME_BYTES]={0};
    if (sample) note_native_current(selected,sizeof(selected));
    int changed=strcmp(selected,last_sample)!=0;
    if (changed) memcpy(last_sample,selected,strlen(selected)+1);
#ifdef MPC_PAD_EQ
    /* Rebind restored project settings before EQ is opened, too. Model
     * pointers are still resolved exclusively by the queued owner. */
    if(gen!=last_generation||changed)resample_ui_prime_eq();
#endif
    if (shift!=last_shift || index!=last_index || gen!=last_generation || changed) {
        last_shift=shift; last_index=index; last_generation=gen;
        if (sv) repaint(sample);
        if (pv && key_page) repaint(project);
        if(atomic_load(&seq_active))repaint(seq_screen);
    }
    atomic_store(&active,(unsigned)(sv || (pv && key_page)));
    atomic_store(&custom,(unsigned)((sv && lights) || (pv && key_page)
#ifdef MPC_PAD_EQ
        || (sv&&eq_page)
#endif
    ));
    return sample!=NULL || atomic_load(&seq_active) || (project!=NULL && pv);
}
static void colour(void *g,uint32_t c) { FN(0x102d5e0,void(*)(void*,uint32_t))(g,c); }
static void rect(void *g,int x,int y,int w,int h)
{ FN(0x102e000,void(*)(void*,int,int,int,int))(g,x,y,w,h); }
/* Research log (r29f): the stock KNOB FX screen holds the chosen effect, its
 * Bypass state and the target pads somewhere in its object tree. While the
 * screen is painted, log which 8-byte words changed (root object + one level
 * of readable child objects) so the fields can be decoded from the card log. */
static int mem_readable(const void*q,size_t n){
    static int pf[2]={-1,-1};
    if(pf[0]<0&&pipe2(pf,O_NONBLOCK|O_CLOEXEC)){pf[0]=pf[1]=-1;return 0;}
    ssize_t w=write(pf[1],q,n);if(w<0)return 0;
    char tmp[512];while(w>0){ssize_t r=read(pf[0],tmp,(size_t)w>sizeof(tmp)?sizeof(tmp):(size_t)w);if(r<=0)break;w-=r;}
    return 1;
}
#define KFX_ROOT 0x400
#define KFX_CHILD 0x180
#define KFX_KIDS 48
static void knob_fx_research(void*p){
    static unsigned char root_prev[KFX_ROOT];static int have;
    static uintptr_t kid_ptr[KFX_KIDS];static unsigned char kid_prev[KFX_KIDS][KFX_CHILD];
    static uint64_t last_ms;static unsigned lines;
    struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);
    uint64_t now=(uint64_t)ts.tv_sec*1000+(uint64_t)ts.tv_nsec/1000000;
    if(now-last_ms<120||lines>=900||!mem_readable(p,KFX_ROOT))return;
    last_ms=now;
    unsigned char cur[KFX_ROOT];memcpy(cur,p,KFX_ROOT);
    unsigned printed=0;
    for(unsigned o=0;o+8<=KFX_ROOT;o+=8){
        uint64_t a,b;memcpy(&a,root_prev+o,8);memcpy(&b,cur+o,8);
        if(have&&a!=b&&printed<40){fprintf(stderr,"KNOBFX root+%03x %016llx -> %016llx\n",o,(unsigned long long)a,(unsigned long long)b);++printed;++lines;}
    }
    if(!have)fprintf(stderr,"KNOBFX first snapshot root=%p type=%016llx\n",p,(unsigned long long)FIELD(p,0,uintptr_t));
    unsigned k=0;
    for(unsigned o=8;o+8<=KFX_ROOT&&k<KFX_KIDS;o+=8){
        uintptr_t c;memcpy(&c,cur+o,8);
        if(c<0x10000||(c&7)||!mem_readable((void*)c,KFX_CHILD))continue;
        if(kid_ptr[k]!=c){kid_ptr[k]=c;memcpy(kid_prev[k],(void*)c,KFX_CHILD);if(have)fprintf(stderr,"KNOBFX kid%u@root+%03x -> %p (new)\n",k,o,(void*)c);++k;continue;}
        unsigned char now_bytes[KFX_CHILD];memcpy(now_bytes,(void*)c,KFX_CHILD);
        for(unsigned co=0;co+8<=KFX_CHILD&&printed<40;co+=8){
            uint64_t a,b;memcpy(&a,kid_prev[k]+co,8);memcpy(&b,now_bytes+co,8);
            if(have&&a!=b){fprintf(stderr,"KNOBFX kid%u@root+%03x+%02x %016llx -> %016llx\n",k,o,co,(unsigned long long)a,(unsigned long long)b);++printed;++lines;}
        }
        memcpy(kid_prev[k],now_bytes,KFX_CHILD);++k;
    }
    memcpy(root_prev,cur,KFX_ROOT);have=1;
}
static void knob_underlay(void*p,void*g){
    uintptr_t type=FIELD(p,0,uintptr_t);
    if(type!=base+0x6e1e258)return;
    knob_fx_root=p;atomic_store(&knob_fx_visible,visible(p));
    if(atomic_load(&knob_fx_visible))knob_fx_research(p);
    if(!atomic_load(&knob_fx_visible))return;
    /* This overlay's stock paint is empty. Cover the complete footer before
     * children paint, including gaps and the parent screen's focus bracket. */
    colour(g,OVERLAY_AMBER);rect(g,0,198,320,42);
}
static void text(void *g,const char *s,int x,int y,int w,int h,float height)
{
    uint64_t string=0,font=0;
    FN(0xf535c0,void(*)(uint64_t*,const char*))(&string,s);
    FN(0x1082810,void(*)(uint64_t*,int,float))(&font,0,height);
    FN(0x102dca0,void(*)(void*,const uint64_t*))(g,&font);
    FN(0x10817b0,void(*)(void*,const uint64_t*,int,int,int,int,int,int,float))
        (g,&string,x,y,w,h,0x24,1,0.70f);
    FN(0x1070d60,void(*)(uint64_t*))(&font);
    FN(0xf0a290,void(*)(uint64_t*))(&string);
}
static void shift_badge(void *g,int bx,int top,int on)
{
    colour(g,on ? 0xffff4747 : 0xffffffff);
    SHIFT_BADGE_RECTS(rect,g,bx,top);
}
extern void step_pad_string(void*,uint64_t*,uintptr_t);
static int header_toggled(void *button){
    /* JUCE Button::toggleState is a Value at +168. Native TextButton paint
     * reads Value::getValue -> var::operator bool, then destroys the var.
     * +1d4 is the listener-array size, not a toggle or cached Boolean.
     * step_pad_string is the generic nontrivial C++ return-in-x8 adapter. */
    if(!FIELD(button,0x168,void*))return 0;
    uint64_t value[2]={0,0};
    step_pad_string((char*)button+0x168,value,base+0xfb5580);
    int result=FN(0xf31660,int(*)(void*))(value);
    FN(0xf04380,void(*)(void*))(value);
    return !!result;
}
/* The native Note Repeat rate, as the toggled overlay button shows it,
 * mapped onto the Chords rate list (quarter through 1/32T). */
static _Atomic int repeat_rate=-1;
static _Atomic unsigned repeat_ticks=240;
static void remember_repeat_rate(const char*title){
    static const char*const names[]={"1/4","1/8","1/8T","1/16","1/16T","1/32","1/32T"};
    char t[16];unsigned n=0;
    for(const char*s=title;*s&&n<sizeof(t)-1;++s)if(*s!=' ')t[n++]=(char)((*s>='a'&&*s<='z')?*s-32:*s);
    t[n]=0;
    static const char*const native_names[]={"1/8","1/8T","1/16","1/16T","1/32","1/32T"};
    static const unsigned native_ticks[]={480,320,240,160,120,80};
    for(unsigned i=0;i<6;++i)if(!strcmp(t,native_names[i])){atomic_store(&repeat_ticks,native_ticks[i]);break;}
    for(int i=0;i<7;++i)if(!strcmp(t,names[i])){atomic_store(&repeat_rate,i);return;}
}
int music_ui_repeat_select(unsigned division){
 static const char*const names[]={"1/8","1/8T","1/16","1/16T","1/32","1/32T"};if(division>=6)return 0;remember_repeat_rate(names[division]);return 1;
}
/* A native popup may first paint after its captured B press. Keep the
 * selected value pending until a live Repeat component can publish it. */
static unsigned repeat_native_pending;
static void repeat_native_apply(void){
 if(repeat_native_pending&&repeat_root&&visible(repeat_root)&&am_repeat_native_rate(base,repeat_root,(unsigned)atomic_load(&repeat_rate)))repeat_native_pending=0;
}
int music_ui_repeat_pick(unsigned division){
 static const unsigned ticks[]={960,480,320,240,160,120,80};if(division>=7)return 0;
 atomic_store(&repeat_ticks,ticks[division]);atomic_store(&repeat_rate,(int)division);
 atomic_store(&repeat_explicit,1);repeat_native_pending=1;repeat_native_apply();
#ifdef MPC_CHORDS
 chords_set(CHORD_REPEAT_RATE,(int)division);
#endif
 return 1;
}
unsigned music_ui_repeat_ticks(void){return atomic_load(&repeat_ticks);}
int music_ui_repeat_button_at(unsigned code,int down,int held,unsigned shift){
 int column=am_repeat_button_column(code);if(column<0)return 0;
 unsigned bit=1u<<column;
 if(!down){int owned=(repeat_button_owned&bit)!=0;repeat_button_owned&=~bit;return owned;}
 if(!held)return 0;
 repeat_button_owned|=bit;
 music_ui_repeat_pick(am_repeat_toolbar_choice((unsigned)column,shift));return 1;
}
int music_ui_repeat_button(unsigned code,int down){
 int held=music_ui_repeat_held();
#ifdef MPC_CHORDS
 struct chord_config config;chords_get(&config);
 if(config.repeat&&chords_ui_repeat_shift)
  return music_ui_repeat_button_at(code,down,1,(unsigned)chords_ui_repeat_shift());
 held=held||config.repeat;
#endif
 return music_ui_repeat_button_at(code,down,held,(unsigned)music_ui_shift_active());
}
int music_ui_repeat_rate(void){return atomic_load(&repeat_rate);}
static void repeat_native_hint(const char*title){if(!atomic_load(&repeat_explicit))remember_repeat_rate(title);}
static void music_nr_rect(void*g,int x,int y,int w,int h,uint32_t ink){colour(g,ink);rect(g,x,y,w,h);}
static void music_nr_text(void*g,const char*s,int x,int y,int w,int h,unsigned size,uint32_t ink,int center){
 (void)center;colour(g,ink);text(g,s,x,y,w,h,(float)size);
}
void music_ui_repeat_toolbar_paint(void*g){
 if(!music_ui_repeat_held())return;
 const struct resample_painter p={g,music_nr_rect,music_nr_text};
 am_repeat_toolbar_draw(&p,(unsigned)music_ui_shift_active(),38,music_ui_repeat_ticks());
}
static void repeat_paint(void*p,void*g){
    if(FIELD(p,0,uintptr_t)!=base+0x6e1f060)return;
    repeat_root=p;unsigned shown=(unsigned)visible(p);atomic_store(&repeat_visible,shown);
    if(!shown)return; /* A queued hidden paint cannot reclaim the header after release. */
    repeat_native_apply();
    /* Native1638da0 lays out six alternative buttons, two per column.
     * Cover their entire38px hit areas after child paint: this also removes
     * native focus arms. The underlying Sample footer is never covered. */
    colour(g,OVERLAY_AMBER);rect(g,0,5,320,33);
    const unsigned offsets[]={0x1c0,0x3e0,0x600,0x820,0xa40,0xc60};
    for(unsigned i=0;i<6;++i){
        void*b=(char*)p+offsets[i];
        if(FIELD(b,0,uintptr_t)!=base+0x706e940||!FN(0x112fd50,int(*)(void*))(b))continue;
        const char*title=FIELD(b,0xb8,const char*);
        int x=FIELD(b,0x20,int),w=FIELD(b,0x28,int);
        if(!title||!*title||strnlen(title,48)>=48||x<0||w<50||x+w>320)continue;
        colour(g,0xff000000);text(g,title,x+4,7,w-8,24,16);
        if(header_toggled(b)){rect(g,x+10,32,w-20,3);repeat_native_hint(title);}
    }
    colour(g,0xff805800);rect(g,106,6,1,29);rect(g,am_ui_x(2),6,1,29);
    music_ui_repeat_toolbar_paint(g);
}
static void cell(void *g,int i,const char *name,const char *value,int shift,int badge,int enabled,int selected,int options)
{
    int x=am_ui_x(i),w=am_ui_w(i);
    uint32_t ink=!enabled ? 0xff707070 : focus==i ? 0xffffc247 : 0xffffffff;
    colour(g,0xff000000); rect(g,x,198,w,42);
    colour(g,focus==i&&enabled?AM_UI_FOCUS:AM_UI_PANEL);rect(g,x+2,198,w-4,40);
    colour(g,AM_UI_HINT); text(g,name,x+4,200,badge ? w-22 : w-8,12,12);
    colour(g,ink);text(g,value,x+4,211,w-8,19,16);
    if (badge) shift_badge(g,i*106+94,200,shift);
    if (focus==i && enabled) {
        colour(g,ink);rect(g,x+2,198,w-4,1);
    }
    if (options>0 && options<=49) {
        int width=w-8;
        for (int n=0;n<options;++n) {
            int left=n*width/options,right=(n+1)*width/options;
            int zero=options==49 && n==24;
            colour(g,enabled && n==selected ? ink : zero ? 0xff808080 : 0xff3b3b3b);
            int segment=right-left-1;
            if (segment<1) segment=1;
            rect(g,x+4+left,zero ? 234 : 235,segment,zero ? 4 : 2);
        }
    }
}
static int settings(char *name,struct music_sample *s)
{ if (!note_native_current(name,MUSIC_NAME_BYTES)) return 0; music_get_sample(name,s); return 1; }
static int sequence_index(void){
    void*things=note_native_context(),*seq=things?FIELD(things,0x1c8,void*):NULL;
    int index=seq?FIELD(seq,0x480,int):-1;
    return index>=0&&index<128?index:-1;
}
int music_ui_sequence_selected(void){return sequence_index();}
extern int song_ui_arrange_tempo(float*) __attribute__((weak));
float record_count_in_tempo(void){float value=0,*bpm=&value;
    if(song_ui_arrange_tempo&&song_ui_arrange_tempo(bpm))return *bpm;
    void*app=FIELD((void*)(base+0x71e3dc8),0,void*);if(!app||FIELD(app,0,uintptr_t)!=base+0x6e07288)return 0;
    void*audio=FIELD(app,0xd8,void*);if(!audio||FIELD(audio,0,uintptr_t)!=base+0x6e0c430)return 0;
    void*core=FIELD(audio,0x148,void*);if(!core||FIELD(core,0,uintptr_t)!=base+0x6e0cf38)return 0;
    void*controller=FIELD(core,0x588,void*);if(!controller||FIELD(controller,0,uintptr_t)!=base+0x6d95318)return 0;
    void*sequencer=FIELD(controller,0x28,void*);if(!sequencer)return 0;
    *bpm=FIELD(sequencer,0xac0,float);return *bpm>=20&&*bpm<=999?*bpm:0;
}

int record_count_in_meter(unsigned*beats,unsigned*unit){
 if(song_ui_record_meter){int result=song_ui_record_meter(beats,unit);if(result>=0)return result;}
 void*app=FIELD((void*)(base+0x71e3dc8),0,void*);if(!app||FIELD(app,0,uintptr_t)!=base+0x6e07288)return 0;
 void*audio=FIELD(app,0xd8,void*);if(!audio||FIELD(audio,0,uintptr_t)!=base+0x6e0c430)return 0;
 void*core=FIELD(audio,0x148,void*);if(!core||FIELD(core,0,uintptr_t)!=base+0x6e0cf38)return 0;
 void*controller=FIELD(core,0x588,void*);if(!controller||FIELD(controller,0,uintptr_t)!=base+0x6d95318)return 0;
 void*sq=FIELD(controller,0x28,void*);if(!sq)return 0;
 int index=FN(0x2909ce0,int(*)(void*))(sq);struct step_transport_view view={0,0,-1,-1,-1,0};if(step_native_transport_view)step_native_transport_view(&view);if((view.state&1u)&&view.sequence>=0&&view.sequence<128)index=view.sequence;if(index<0||index>=128)return 0;
 void*seq=FN(0x2909be0,void*(*)(void*,int))(sq,index);unsigned run=0;int64_t tick=step_native_clock_ticks(NULL,&run);
 return am_native_meter(base,seq,run&&tick>=0?tick:0,beats,unit);
}
static struct {int valid,fill;} transport_hold[2];
static unsigned transport_hold_source;
static uint64_t transport_hold_epoch,transport_edit_serial;
extern uint64_t pt_epoch(void) __attribute__((weak));
static void developer_status_paint(void*);
static void memory_guard_paint(void*);
static void transport_paint_inner(void*p,void*g){
    /* AC50Display owns every LCD screen. Paint after its children, so native
     * and custom screens share exactly one persistent source indication. */
    if(FIELD(p,0,uintptr_t)!=base+0x6e17160||FIELD(p,0x28,int)!=320||FIELD(p,0x2c,int)!=240)return;
    transport_display=p;
    if(pt_epoch){uint64_t epoch=pt_epoch();if(epoch!=transport_hold_epoch){memset(transport_hold,0,sizeof transport_hold);transport_hold_epoch=epoch;transport_edit_serial=0;}}
    struct step_transport_view native={0,0,-1,-1,-1,0};
    if(step_native_transport_view)step_native_transport_view(&native);
    int arrange=song_ui_arrange_playback&&song_ui_arrange_playback();
    if(arrange&&song_ui_arrange_transport_read){
        struct am_arrange_transport_view own={0};
        int valid=song_ui_arrange_transport_read(&own);
        native.state=2u|(valid?(own.flags&1u):0u)|(own.recording?4u:0u);
        native.bar=valid?(int)(own.position/3840):-1;
        native.beat=valid?(int)(own.position%3840/960):-1;
    }else if(arrange&&song_ui_arrange_position)song_ui_arrange_position(&native.bar,&native.beat);
    int recording=0;
#ifdef MPC_MULTI_INPUT_STAGE3
    recording=(sample_record_native_state?sample_record_native_state():sample_record_state?sample_record_state():SAMPLE_RECORD_IDLE)==SAMPLE_RECORD_RUNNING;
#endif
    struct transport_strip view;transport_strip_format(&view,&native,arrange,sequence_index(),recording);
    int fill=-1;int64_t position=0,duration=0;
    if((native.state&3u)==3u){
        int valid=arrange?(song_ui_arrange_progress&&song_ui_arrange_progress(&position,&duration)):
            (step_native_transport_progress&&step_native_transport_progress(&position,&duration));
        if(valid)fill=transport_strip_width(position,duration);
    }
    int64_t edit_position=0,edit_duration=0;uint64_t edit_serial=0;
    int have_edit=step_native_edit_progress&&step_native_edit_progress(&edit_position,&edit_duration,&edit_serial);
    int edit_moved=have_edit&&edit_serial!=transport_edit_serial;
    transport_edit_serial=have_edit?edit_serial:0;
    if(!arrange&&!(native.state&1u)&&!recording&&have_edit&&(edit_moved||!transport_hold[transport_hold_source].valid)){
        fill=transport_strip_width(edit_position,edit_duration);
        if(fill>=0){transport_hold_source=0;transport_hold[0].valid=1;transport_hold[0].fill=fill;view.background=0xff42ce88u;}
    }else if((native.state&3u)==3u&&fill>=0){transport_hold_source=arrange?1u:0u;transport_hold[transport_hold_source].valid=1;transport_hold[transport_hold_source].fill=fill;}
    else if(!(native.state&1u)&&!recording&&transport_hold[transport_hold_source].valid){
        fill=transport_hold[transport_hold_source].fill;
        view.background=transport_hold_source?0xffffc247u:0xff42ce88u;
    }
    /* Stock NowPosition paints y0..4. Clear its complete footprint before
     * drawing our thinner replacement, including when its old colour was
     * green for Arrange's service Sequence 128. */
    colour(g,0xff242930u);rect(g,0,0,320,TRANSPORT_STRIP_NATIVE_HEIGHT);
    if(fill<0){colour(g,view.background);rect(g,0,0,320,TRANSPORT_STRIP_HEIGHT);}
    else{
        /* One colour row always shows state; two rows show real progress. */
        colour(g,view.background);rect(g,0,0,320,1);
        if(fill)rect(g,0,1,fill,TRANSPORT_STRIP_HEIGHT-1);
    }
    if(record_count_in_active&&record_count_in_active()){
        unsigned left=record_count_in_left();char count[24];snprintf(count,sizeof count,"%u",left);
        int waiting_input=0;
#ifdef MPC_MULTI_INPUT_STAGE3
        waiting_input=!left&&arrange&&(native.state&1u)&&sample_record_state&&sample_record_state()==SAMPLE_RECORD_WAITING;
#endif
        colour(g,0xff181b20u);rect(g,80,74,160,79);colour(g,0xffffc247u);text(g,left?"Count-in":waiting_input?"Waiting for input":"Starting...",84,77,152,20,14);
        if(left){colour(g,0xffffffffu);text(g,count,84,98,152,31,26);}
        colour(g,0xffaaaaaau);text(g,waiting_input?"Check source / Stop: cancel":"Stop: cancel",84,132,152,16,11);
    }

}
void music_ui_transport_tick(void){
    static unsigned was_counting;unsigned counting=record_count_in_active&&record_count_in_active();
    if(transport_display)FN(0x1149880,void(*)(void*,uint64_t,uint64_t))(transport_display,0,((uint64_t)(counting||was_counting?240:TRANSPORT_STRIP_NATIVE_HEIGHT)<<32)|320u);
    was_counting=counting;
}
extern int phone_performance_tab(void) __attribute__((weak));
/* Native Pad FX may have no B2 child to repaint. Draw the tab on the LCD
 * after the children, leaving the transport strip and B3 untouched. */
static void performance_tab_paint(void*g){
 if(!phone_performance_tab||music_ui_repeat_host_owned())return;
 int tab=phone_performance_tab();if(tab<0)return;
 colour(g,0xff000000u);rect(g,0,5,212,24);
 colour(g,AM_UI_PANEL);rect(g,2,5,102,23);rect(g,108,5,102,23);
 colour(g,0xffffffffu);text(g,"Back",4,6,98,20,13);
 colour(g,0xffffc247u);text(g,tab?"Flex Beat":"Pad FX",110,5,98,16,13);
 for(int i=0;i<2;++i){colour(g,i==tab?0xffffc247u:0xff666666u);rect(g,145+i*16,23,12,i==tab?3:1);}
}
static void transport_paint(void*p,void*g){
 transport_paint_inner(p,g);
 if(FIELD(p,0,uintptr_t)==base+0x6e17160&&FIELD(p,0x28,int)==320&&FIELD(p,0x2c,int)==240){
  performance_tab_paint(g);
  developer_status_paint(g);
#ifdef MPC_CHORDS
  if(chords_scope()==1&&chords_active())chords_ui_paint(p,g);
#endif
#ifdef MPC_CHORDS
  if(!chords_ui_repeat_paint(g))
#endif
  if(music_ui_repeat_host_owned())music_ui_repeat_toolbar_paint(g);
  if(song_ui_freeze_paint)song_ui_freeze_paint(g);
  memory_guard_paint(g);
 }
}
static int clip_map_has_events(void *header,unsigned *budget){
    void *node=FIELD(header,0x10,void*);
    while(node&&node!=header&&*budget){
        --*budget;
        void *clip=FIELD(node,0x28,void*);
        if(clip&&FIELD(clip,0x710,uint64_t))return 1;
        node=FN(0xb51538,void*(*)(void*))(node);
    }
    return 0;
}
static int sequence_has_events(void *seq){
    /* Native Sequence has a global EventList at670 and per-track clip maps
     * at620 (2957030, 2957260). The used flag490 can also be set by changing
     * a name/length; it does not mean there is a recorded event. */
    if(FIELD(seq,0x6f8,uint64_t))return 1;
    /* Track zero uses the separate map628, not vector[0]: stock2957330
     * and29572e0. Normal pad recordings live here. */
    unsigned budget=4096;
    if(clip_map_has_events((char*)seq+0x630,&budget))return 1;
    void *maps=FIELD(seq,0x620,void*);if(!maps)return 0;
    uintptr_t first=FIELD(maps,0,uintptr_t),end=FIELD(maps,8,uintptr_t);
    if(end<first||(end-first)%0xe0||end-first>0xe0*1024u)return 0;
    for(uintptr_t track=first;track<end;track+=0xe0){
        if(clip_map_has_events((void*)(track+0xb8),&budget))return 1;
        if(!budget)return 0;
    }
    return 0;
}
unsigned music_ui_sequence_presence(unsigned bank){
    void *project=note_native_context();
    if(bank>=8||!project||FIELD(project,0,uintptr_t)!=base+0x6ecc648)return 0;
    int count=FIELD(project,0x125c,int);
    if(count<0||count>1024||(count&&!FIELD(project,0x1250,void*)))return 0;
    unsigned mask=0;
    for(unsigned i=0;i<16&&bank*16+i<(unsigned)count;++i){
        void *seq=FN(0x2909be0,void*(*)(void*,int))(project,(int)(bank*16+i));
        if(seq&&FIELD(seq,0,uintptr_t)==base+0x6ecdff0&&sequence_has_events(seq))mask|=1u<<i;
    }
    return mask;
}
void music_ui_sequence_repaint(void){if(atomic_load(&seq_active)&&seq_screen)repaint(seq_screen);}
extern void resample_ui_paint_overlay(void*) __attribute__((weak));
extern int resample_ui_active_weak(void) __asm__("resample_ui_active") __attribute__((weak));
extern void phone_native_quick_paint(void*) __attribute__((weak));
static void sequence_paint_body(void*p,void*g){
    seq_screen=p;music_ui_tick();
#ifdef MPC_POWER_BUTTON
    if(power_control_busy()){power_control_paint(p,g);return;}
#endif
    if(!atomic_load(&seq_active))return;
    if(resample_ui_paint_overlay){resample_ui_paint_overlay(g);if(resample_ui_active_weak&&resample_ui_active_weak())return;}
    int index=sequence_index();if(index<0)return;
    if(seq_badge&&!atomic_load(&global_shift)){
        char label[64];
        snprintf(label,sizeof label,"%sSynth MIDI > %c%02u  |  Piano Roll",seq_taking?"REC  ":"",'A'+seq_target/16,1+seq_target%16);
        colour(g,0xff141820);rect(g,4,176,312,18);
        colour(g,seq_taking?0xffff826b:0xffffc247);text(g,label,6,176,308,18,12);
    }
    if(!music_pad_lighting_mode())return;
    int c=music_sequence_colour((unsigned)index);
    colour(g,0xff000000|music_identity_rgb(c));rect(g,304,43,7,24);
    /* Shift + K1 belongs to native Bars. Keep its controls and labels visible. */
    if(atomic_load(&global_shift)){
        int saved=focus;focus=2;
        cell(g,2,"Seq Colour","",1,1,1,(int)music_identity_index((unsigned)c),(int)music_identity_count());
        colour(g,0xff000000|music_identity_rgb(c));rect(g,219,218,11,11);
        colour(g,0xffffc247);text(g,music_identity_name((unsigned)c),231,214,84,19,16);
        focus=saved;
    }else shift_badge(g,307,200,0);
}
static void sequence_paint(void*p,void*g){
    sequence_paint_body(p,g);
    if(phone_native_quick_paint)phone_native_quick_paint(g);
}
#ifdef MPC_PAD_EQ
static void eq_rect(void*g,int x,int y,int w,int h,uint32_t ink){colour(g,ink);rect(g,x,y,w,h);}
static void eq_text(void*g,const char*s,int x,int y,int w,int h,unsigned size,uint32_t ink,int centre){
    (void)centre;colour(g,ink);text(g,s,x,y,w,h,(float)size);
}
void music_ui_filter_spectrum_paint(void*view,void*g){
 void*root=view;int x=0,y=0;
 for(unsigned depth=0;depth<32&&root;++depth){
  if(FIELD(root,0,uintptr_t)==base+SAMPLE_VPTR)break;
  x+=FIELD(root,0x20,int);y+=FIELD(root,0x24,int);root=FIELD(root,0x18,void*);
 }
 if(!music_ui_filter_spectrum_visible(root))return;
 unsigned pad;if(note_native_pad_index(&pad)){
  struct resample_painter painter={g,eq_rect,eq_text};
  pad_eq_spectrum_paint(pad,sample_pad_muted(pad),15-x,94-y,289,94,0xe05a4419u,&painter);
 }
}
static void eq_paint(void*g,unsigned pad){struct resample_painter p={g,eq_rect,eq_text};pad_eq_paint(music_get_pad_eq(pad),pad,sample_pad_muted(pad),shifted(sample,0),focus,&p);}
static int eq_control(unsigned cc,unsigned value){
    unsigned pad;if(!note_native_pad_index(&pad))return 1;
    int rel=cc==0x64;if(!rel)focus=(int)cc-0x10;
    int shift=shifted(sample,0);if(shift&&focus==2)return 1;
    uint64_t v=music_get_pad_eq(pad),next=v;if(!v)v=pad_eq_default();
    if(focus==2){
        int current=(v&(UINT64_C(1)<<24))?0:(int)((v>>21)&7)+1;
        int selected=choice(value,current,0,PAD_EQ_TYPES,rel);
        if(!selected)next=pad_eq_edit(v,PAD_EQ_BYPASS,127,0);
        else next=pad_eq_edit(v,PAD_EQ_TYPE,(unsigned)(selected-1)*128/PAD_EQ_TYPES+1,0);
    }else{
        int field=focus==0?PAD_EQ_FREQUENCY:shift?PAD_EQ_Q:PAD_EQ_GAIN;
        unsigned type=(v>>21)&7;if(field==PAD_EQ_GAIN&&(type==PAD_EQ_LOW_PASS||type==PAD_EQ_HIGH_PASS||type==PAD_EQ_NOTCH))return 1;
        next=pad_eq_edit(v,field,value,rel);
    }
    if(next!=music_get_pad_eq(pad))music_set_pad_eq(pad,next);
    repaint(sample);return 1;
}
#endif
/* Weak no-op defaults: host tests link music_ui.c without workflow_ui.c. */
__attribute__((weak)) const char*workflow_storage_tab(void*files_root){(void)files_root;return NULL;}
__attribute__((weak)) void workflow_storage_tab_painted(void){}
extern const char *phone_seqmute_header(unsigned,int*) __attribute__((weak));
extern const char *phone_performance_header(unsigned,unsigned,int*,int*) __attribute__((weak));
extern int seq_mutes_current(void) __attribute__((weak));
static int seqmute_badge_active(void){
 int index=seq_mutes_current?seq_mutes_current():-1;
 uint64_t muted[2]={0,0};
 return index>=0&&index<128&&music_sequence_mutes_get((unsigned)index,muted);
}
void music_ui_tab(void *p,void *g)
{
    if (FIELD(p,0,uintptr_t)!=base+0x706e940) return;
    int mode=FIELD(p,0x21c,int);
    if (mode<0 || mode>2) return;
    int count=mode==2 ? FIELD(p,0x214,int) : 0,index=mode==2 ? FIELD(p,0x218,int) : -1;
    int w=FIELD(p,0x28,int),h=FIELD(p,0x2c,int);
    if ((mode==2 && (count<1 || count>12 || index< -1 || index>=count))
        || w<50 || w>107 || h<18 || h>45) return;
    /* Shared top-row button inside the already audited Sample UI screens.
     * Physical hit areas and native action/toggle/tab bindings are untouched. */
    void *root=p; int x=0,y=0,found=0; unsigned screen_index=0;
    for (unsigned depth=0;depth<32 && root;++depth) {
        uintptr_t vptr=FIELD(root,0,uintptr_t);
        for (unsigned i=0;i<TAB_SCREEN_COUNT;++i) if (vptr==base+tab_screens[i]) { screen_index=i; found=1; break; }
        if (found) break;
        x+=FIELD(root,0x20,int); y+=FIELD(root,0x24,int);
        root=FIELD(root,0x18,void*);
    }
    if (!found || x<0 || x+w>320 || y<0 || y+h>45) return;
    /* QuestionScreen supplies answer captions through its own native binding.
     * Button+b8 can still be the identity Answer1/Answer2 here. Do not paint
     * over the native answer labels, including Erase+pad confirmation. */
    if (FIELD(root,0,uintptr_t)==base+0x6e1fe48) return;
    unsigned column=(unsigned)((x+w/2)*3/320);
    int seqmute_screen=FIELD(root,0,uintptr_t)==base+SAMPLE_VPTR||FIELD(root,0,uintptr_t)==base+0x6e23e38;
    int mute_selected=0;
    const char *mute_label=phone_seqmute_header&&seqmute_screen?
        phone_seqmute_header(column,&mute_selected):NULL;
    const char *performance_label=phone_performance_header?phone_performance_header(screen_index,column,&index,&count):NULL;
    const char *title=performance_label?performance_label:mute_label?mute_label:FIELD(p,0xb8,const char*);
    if(performance_label)mode=count?2:0;
    if (!title || !*title || strnlen(title,96)>=96) return;
    if(FIELD(root,0,uintptr_t)==base+SAMPLE_VPTR&&(uintptr_t)p-(uintptr_t)root==0xe50&&shifted(root,0)&&!music_ui_repeat_active()){
        title="Stereo > Mono";count=0;index=-1;
    }
    if (FIELD(root,0,uintptr_t)==base+SAMPLE_VPTR && (uintptr_t)p-(uintptr_t)root==0x7f0) {
        count=3;
        if (root==sample && lights && index==1) { index=2; title="Scales"; }
        else title=index==1 ? "Play" : "Tune";
    }
#ifdef MPC_PAD_EQ
    if(FIELD(root,0,uintptr_t)==base+SAMPLE_VPTR&&(uintptr_t)p-(uintptr_t)root==0xe50&&!shifted(root,0)){count=3;if(root==sample&&eq_page&&index==1){index=2;title="EQ";}}
#endif
    /* Files B2 storage tab: in the mod both pages read "Internal" (the card
     * the mod runs from is mounted like internal storage). Name it after the
     * open folder; keep the stock font and the two position dots. */
    if(FIELD(root,0,uintptr_t)==base+0x6e1cfb8&&(!strcmp(title,"Internal")||!strcmp(title,"External"))){
        const char*tab=workflow_storage_tab(root);
        if(tab){title=tab;if(mode==2&&count==2)index=tab[0]=='E';workflow_storage_tab_painted();}
    }
    if (column<3 && !(painted_headers[screen_index]&(1u<<column))) {
        painted_headers[screen_index]|=1u<<column;
        fprintf(stderr,"HEADER_TABS screen=%u column=%u mode=%d count=%d\n",screen_index,column,mode,count);
    }
    int enabled=FN(0x10f98d0,int(*)(void*))(p);
    int selected=index>=0 || (mode==1 && header_toggled(p));
    if(mute_label){title=mute_label;selected=mute_selected;count=0;mode=0;enabled=1;}
    uint32_t ink=0xffffffff;
    if (mode==0) {
        /* TextButton's own textColourOffId: keep native action colours such
         * as red Cancel on the common black header background. */
        ink=FN(0x11353f0,uint32_t(*)(void*,int))(p,0x1000102);
        if (!(ink&0xffffff)) ink=0xffffffff;
    }
    if (!enabled) ink=0xff707070;
    else if (selected) ink=0xffffc247;
    int content=h<29 ? h : 29;
    colour(g,0xff000000); rect(g,0,0,w,h);
    int sm=seqmute_screen&&column==2&&seqmute_badge_active();
    colour(g,ink); text(g,title,4,1,w-8-(sm?25:0),content-7,14);
    if(sm){colour(g,0xffff4747u);text(g,"SM",w-25,1,24,15,12);}
    if (count<2) {
        if (selected || (mode==0 && FIELD(p,0x160,int)==2)) { colour(g,ink); rect(g,8,content-4,w-16,1); }
        return;
    }
    int total=count*5+(count-1)*2,left=(w-total)/2;
    for (int i=0;i<count;++i) {
        int current=enabled && i==index;
        colour(g,current ? ink : 0xff606060);
        rect(g,left+i*7,content-4,5,current ? 3 : 1);
    }
}
void music_ui_sample(void *p,void *g)
{
    if (FIELD(p,0,uintptr_t)!=base+SAMPLE_VPTR) return;
    if (atomic_exchange(&dead_sample,0)) { sample=0; lights=0;
#ifdef MPC_PAD_EQ
        eq_close();
#endif
    }
    if (sample!=p) { sample=p; lights=0;
#ifdef MPC_PAD_EQ
        eq_close();
#endif
        atomic_store(&sample_id,(uintptr_t)p); report("SAMPLE_ROOT_OBSERVED"); }
    note_native_observe_root(p);
    music_ui_tick();
#ifdef MPC_CHORDS
    if(visible(p)&&chords_ui_paint(p,g))return;
#endif
#ifdef MPC_PAD_EQ
    if(visible(p)&&eq_page){unsigned pad=0;if(note_native_pad_index(&pad))eq_paint(g,pad);return;}
    /* The native sample rasteriser is suppressed separately on these pages.
     * Never clear this graph after native paint: that would erase the filter
     * and envelope curves as well. Device request: the same colour as EQ
     * (hue x 3/5); alpha e0 instead of EQ's ff leaves the native curves just
     * visible where a bar crosses them. */
    /* Spectrum is drawn inside the native waveform stage now. Drawing here,
     * after children, would cover the filter response and envelope paths. */
#endif
    void *group=(char*)p+0x7f0;
#ifdef MPC_PROJECT_RECOVERY
    const char *restored=project_recovery_notice();
    if(visible(p)&&!visible(project)&&!music_ui_repeat_active()&&restored){
        colour(g,0xff000000);rect(g,0,178,320,19);colour(g,0xffffc247);text(g,restored,4,179,312,17,13);
    }
#endif
    int index=FIELD(group,0x218,int);
    if (!visible(p) || music_ui_repeat_active() || index<0 || index>1) return;
    if (!lights) return;
    char name[MUSIC_NAME_BYTES],value[48]; struct music_sample s;
    int ok=settings(name,&s),shift=shifted(p,0);
    if (!ok) { memset(&s,0,sizeof(s)); s.root=-1; s.tonic=-1; s.scale=-1; }
    const char *modes[MUSIC_LAYOUT_CHOICES]={"Monochrome","Piano","Scale","Degrees"};
    if (shift) {
        cell(g,0,"Layout",modes[music_mode_ui_index(s.mode)],1,1,ok,music_mode_ui_index(s.mode),MUSIC_LAYOUT_CHOICES);
#ifdef MPC_CHORDS
        cell(g,1,"Arp",music_performance(0,0)?"On":"Off",1,1,ok,(int)music_performance(0,0),2);
        cell(g,2,"Pattern",chords_arp_names[music_performance(0,1)],1,1,ok,(int)music_performance(0,1)-1,ARP_PATTERNS-1);
#endif
    } else {
        int project_tonic,project_scale;char tonic_text[32],scale_text[64];
        music_get_key(&project_tonic,&project_scale);
        snprintf(tonic_text,sizeof(tonic_text),s.tonic<0 ? "%s (P)" : "%s",music_note_names[s.tonic<0 ? project_tonic : s.tonic]);
        snprintf(scale_text,sizeof(scale_text),s.scale<0 ? "%s (P)" : "%s",music_scale_names[s.scale<0 ? project_scale : s.scale]);
        snprintf(value,sizeof(value),s.mode==MUSIC_DEGREES?"%+d steps":"%+d st",s.transpose);
        if(music_levels_k1_octave()){int unit=s.mode==MUSIC_DEGREES?7:12;snprintf(value,sizeof value,"%+d",s.transpose/unit);cell(g,0,"Octave",value,0,1,ok,s.transpose/unit+2,5);}
        else cell(g,0,"Transpose16",value,0,1,ok,s.transpose+24,49);
        cell(g,1,"Tonic",tonic_text,0,s.mode!=MUSIC_PIANO,ok,s.tonic+1,13);
        cell(g,2,"Scale",scale_text,0,1,ok,s.scale+1,9);
    }
    if (!ok || s.root<0) {
        colour(g,0xff000000); rect(g,0,180,320,16); colour(g,0xffff4040);
        text(g,"Set Orig Note: Tune > Shift+K1",2,180,316,15,11);
    }
}
static int link_row(unsigned row){return mod_tab==0&&row==1;}
static int group_row(unsigned row){return mod_tab==0&&row==2;}
/* One audio backend; the last Quick row controls plugin graphics. */
static int textin_row(unsigned row){return mod_tab==0&&row==3;}
static int usbaudio_row(unsigned row){return mod_tab==0&&row==4;}
static int usbfiles_row(unsigned row){return mod_tab==0&&row==5;}
static int metrovolume_row(unsigned row){return mod_tab==0&&row==6;}
static int mpcmix_row(unsigned row){return mod_tab==0&&row==7;}
static const char *mpcmix_note(void){
 int status=am_mpc_mix_status?am_mpc_mix_status():0;
 int applied=am_mpc_mix_active&&am_mpc_mix_active();
 if((int)music_mpc_mix()!=applied)return status==4?"Bridge error: restart in USB Stereo":"Restart the application to apply";
 return status==4?"Bridge unavailable":status==3?"MPC Mix connected":status==2?"Waiting for MPC Mix on iPhone / iPad":status==1?"Waiting for USB network":"MPC Mix is off";
}
/* Same native property path as 21023f4..21024a4. The setter schedules the
 * sampler gain update; 13bb930 publishes its accepted value to listeners. */
static void *metrovolume_property(float *value){
 if(!base)return NULL;
 void*app=FIELD((void*)base,0x71e3dc8,void*);if(!app||FIELD(app,0,uintptr_t)!=base+0x6e07288)return NULL;
 void*audio=FIELD(app,0xd8,void*);if(!audio||FIELD(audio,0,uintptr_t)!=base+0x6e0c430)return NULL;
 void*core=FIELD(audio,0x148,void*);if(!core||FIELD(core,0,uintptr_t)!=base+0x6e0cf38)return NULL;
 /* Core ctor 14ee960/14ee964 stores the live owner at +518. The live
  * music call reads owner+5c0 (18dbf0c), not TempoController+28 (project).
  * 21259b8 reads engine+748 for the very same native metronome. */
 void*owner=FIELD(core,0x518,void*);if(!owner)return NULL;
 void*engine=FIELD(owner,0x5c0,void*),*clock=FIELD(owner,0x588,void*);
 if(!engine||!clock||FIELD(engine,0x788,void*)!=clock)return NULL;
 void*metro=FIELD(engine,0x748,void*);if(!metro)return NULL;
 void*property=(char*)metro+0x230;
 if(!FIELD(property,0x68,uintptr_t)||!FIELD(property,0x70,uintptr_t))return NULL;
 *value=FIELD(property,0x50,float);
 return isfinite(*value)&&*value>=0.f&&*value<=1.f?property:NULL;
}
static int metrovolume_percent(void){float v;return metrovolume_property(&v)?(int)lroundf(v*100.f):-1;}
static int metrovolume_apply(unsigned percent){
 typedef float (*metro_setter_fn)(void*,const float*);
 float value;void*property=metrovolume_property(&value);if(!property||percent>100)return 0;
 float requested=percent/100.f;
 float accepted=FIELD(property,0x70,metro_setter_fn)((char*)property+0x58,&requested);
 if(!isfinite(accepted)||accepted<0.f||accepted>1.f)return 0;
 FN(0x13bb930,void(*)(void*,float))(property,accepted);return 1;
}
static void *metrovolume_restored;
static uint64_t metrovolume_generation=UINT64_MAX;
static void metrovolume_restore(void){
 float value;void*property=metrovolume_property(&value);
 if(!property){metrovolume_restored=NULL;return;}
 uint64_t generation=music_generation();
 if(property==metrovolume_restored&&generation==metrovolume_generation)return;
 int saved=music_metronome_volume();
 if(saved>=0&&metrovolume_apply((unsigned)saved)){metrovolume_restored=property;metrovolume_generation=generation;}
}
static int metrovolume_set(unsigned percent){
 if(!metrovolume_apply(percent))return 0;
 /* Save the accepted native level in the project, including zero, rather than a default
  * or a requested value that the native setter may have clamped. */
 int accepted=metrovolume_percent();
 return accepted>=0&&music_set_metronome_volume((unsigned)accepted);
}
static unsigned usb_audio_choice(void){return music_fx_mode_active()==1?music_usb_audio():0;}
static int usbfiles_enabled(void){return access("/run/mpc-trial-app/usb-files.on",F_OK)==0;}
static int usbfiles_set(unsigned on){
 const char *path="/run/mpc-trial-app/usb-files.on";
 if(!on)return !usbfiles_enabled()||unlink(path)==0;
 int fd=open(path,O_WRONLY|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0600);
 return fd>=0&&close(fd)==0;
}
static int rec_row(unsigned row){(void)row;return 0;} /* Record routing now lives in Mixer > Input > ROUTE */
static int steppreview_row(unsigned row){return mod_tab==3&&row==2;}
static int hidecursor_row(unsigned row){return mod_tab==3&&row==1;}
static int fadercurve_row(unsigned row){return mod_tab==0&&row==8;}
static int fxview_row(unsigned row){return mod_tab==0&&row==9;}
static const char*const fader_curve_names[]={"Classic","dB Linear","Log / Amplitude","Fine 0 dB"};
static int levelsk1_row(unsigned row){return mod_tab==1&&row==5;}
static int rollcol_row(unsigned row){return mod_tab==1&&row==4;}
static int trackcol_row(unsigned row){return mod_tab==1&&row==3;}
static const char *const rec_point_names[]={"Input","Track","Master"};
static const char *const rec_track_names[]={"A","B","C","D","E","F","G","H"};
static const char *const rec_wet_names[]={"Dry","Wet"};
static const char *rec_label(unsigned row){return row==6?"Record via":row==7?"Record track":"Record FX";}
static const char *rec_name(unsigned row,unsigned value){return row==6?rec_point_names[value%3]:row==7?rec_track_names[value%8]:rec_wet_names[value%2];}
static const char *const textin_names[]={"Encoder","Pads"};
static const char *const link_modes[]={"Off","Selected","Playing","Both"};
static int mirror_enabled(void){return access(SCREEN_MIRROR_FLAG,F_OK)==0;}
static int mirror_set(int enabled){
 if(!enabled)return !mirror_enabled()||unlink(SCREEN_MIRROR_FLAG)==0;
 if(mirror_enabled())return 1;
 unlink(SCREEN_MIRROR_FRAME);
 int fd=open(SCREEN_MIRROR_FLAG,O_WRONLY|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0600);
 if(fd<0)return 0;
 return close(fd)==0;
}
/* Colours tab rows: 0 RGB editor, 1..6 system roles, then Pad Link, Mute
 * Group (card-level relation colours) and LED strength, then Restore. */
static int relation_row(unsigned row){return mod_tab==2&&row>MUSIC_SERVICE_COUNT&&row<=MUSIC_SERVICE_COUNT+MUSIC_RELATION_COUNT;}
static unsigned relation_role(unsigned row){return row-MUSIC_SERVICE_COUNT-1;}
static int vivid_row(unsigned row){return mod_tab==2&&row==MUSIC_SERVICE_COUNT+MUSIC_RELATION_COUNT+1;}
static int reserved_row(unsigned row){return mod_tab==2&&row==MUSIC_SERVICE_COUNT+MUSIC_RELATION_COUNT+2;}
static const char *const vivid_names[]={"Standard","Strong","Max"};
static unsigned colour_row_slot(unsigned row){return relation_row(row)?music_relation_colour(relation_role(row)):row&&row<=MUSIC_SERVICE_COUNT?music_service_colour(row-1):0;}
static uint32_t colour_row_rgb(unsigned row){return relation_row(row)?music_palette_rgb(music_relation_colour(relation_role(row))):music_service_rgb(row-1);}
/* "Pad lighting" is the master switch: rows that only act in Am MOD mode
 * (Pad Link, Mute Group, every Colours row) are greyed and locked in Standard. */
static unsigned mod_rows(void);
static void mod_switch_tab(unsigned next){
 mod_last_row[mod_tab]=mod_row;
 mod_tab=(mod_tab+(next?1:MOD_TAB_COUNT-1))%MOD_TAB_COUNT;
 unsigned last=mod_tab==MOD_DIAG_TAB?2:mod_rows();
 mod_row=mod_last_row[mod_tab]>last?last:mod_last_row[mod_tab];
 mod_edit=0;
}
static int row_disabled(unsigned row){
 if(metrovolume_row(row))return metrovolume_percent()<0;
 if(usbaudio_row(row)&&music_fx_mode_active()!=1)return 1; /* Stock exposes only its stereo master. */
 if(rec_row(row)&&music_fx_mode_active()!=1)return 1; /* Record routing works only in Am MOD */
 if(trackcol_row(row)&&music_fx_mode_active()!=1)return 1; /* Track colours exist only in Am MOD */
 if(music_pad_lighting_mode())return 0;
 return hidecursor_row(row)||trackcol_row(row)||link_row(row)||group_row(row)||(mod_tab==2&&row<mod_rows());
}
static unsigned mod_rows(void){return mod_tab==MOD_LAYOUT_TAB?MUSIC_LAYOUT_COLOURS:mod_tab==MOD_ABOUT_TAB?0:mod_tab==2?MUSIC_SERVICE_COUNT+MUSIC_RELATION_COUNT+3:mod_tab==1?6:mod_tab==0?10:3;}
static unsigned mod_field(unsigned row){return mod_tab==1?(row==2?MUSIC_SETTING_TAIL:MUSIC_SETTING_WAVE+row):mod_tab==3?MUSIC_SETTING_BLINK:MUSIC_SETTING_LIGHTING;}
static int palette_row(unsigned row){return mod_tab==2&&row==0;}
static unsigned mod_value(void){if(fxview_row(mod_row))return music_fx_view();if(fadercurve_row(mod_row))return music_mixer_fader_curve();if(levelsk1_row(mod_row))return music_levels_k1_octave();if(mpcmix_row(mod_row))return music_mpc_mix();if(metrovolume_row(mod_row)){int v=metrovolume_percent();return v<0?0:(unsigned)v;}if(steppreview_row(mod_row))return music_step_preview();if(hidecursor_row(mod_row))return music_hide_play_cursor();if(rollcol_row(mod_row))return music_piano_roll_colour();if(reserved_row(mod_row))return music_palette_reserved();return usbaudio_row(mod_row)?usb_audio_choice():usbfiles_row(mod_row)?(unsigned)usbfiles_enabled():trackcol_row(mod_row)?music_pad_colour_source():rec_row(mod_row)?music_rec_get(mod_row-6):textin_row(mod_row)?music_text_input():vivid_row(mod_row)?music_led_vivid():relation_row(mod_row)?music_relation_colour(relation_role(mod_row)):link_row(mod_row)?(unsigned)music_pad_link_lighting():group_row(mod_row)?(unsigned)music_mute_group_lighting():mod_tab==2?music_service_colour(mod_row-1):(unsigned)music_mod_setting(mod_field(mod_row));}
static unsigned palette_select(unsigned value,unsigned current,int relative,int system){
 unsigned slots[MUSIC_PALETTE_SLOTS],count=0,index=0;
 for(unsigned s=0;s<MUSIC_PALETTE_SLOTS;++s)if(system?music_palette_present(s):music_palette_available(s)){
  if(s==current)index=count;
  slots[count++]=s;
 }
 return count?slots[choice(value,(int)index,0,(int)count-1,relative)]:0;
}
static void choice_rect(void*g,int x,int y,int w,int h,uint32_t ink){colour(g,ink);rect(g,x,y,w,h);}
static unsigned mod_directions(void){
 if(mod_tab==MOD_LAYOUT_TAB){unsigned v=music_layout_colour(mod_row);return ui_choice_directions((int)(mod_row==8?v:music_light_colour_index(v)),0,mod_row==8?1:(int)music_light_colour_count()-1);}
 unsigned value=mod_value();
 if(fadercurve_row(mod_row))return ui_choice_directions((int)value,0,3);
 if(metrovolume_row(mod_row))return ui_choice_directions((int)value,0,100);
 if(fxview_row(mod_row)||levelsk1_row(mod_row)||mpcmix_row(mod_row)||steppreview_row(mod_row)||hidecursor_row(mod_row)||rollcol_row(mod_row)||reserved_row(mod_row)||trackcol_row(mod_row)||usbaudio_row(mod_row)||usbfiles_row(mod_row)||textin_row(mod_row))return ui_choice_directions((int)value,0,1);
 if(relation_row(mod_row)||(mod_tab==2&&!vivid_row(mod_row)&&!reserved_row(mod_row)))
  return (palette_select(127,value,1,!relation_row(mod_row))!=value?1u:0u)|(palette_select(1,value,1,!relation_row(mod_row))!=value?2u:0u);
 unsigned hi=rec_row(mod_row)?(mod_row==6?2:mod_row==7?7:1):vivid_row(mod_row)?2:link_row(mod_row)||group_row(mod_row)||mod_tab==3?3:mod_field(mod_row)==MUSIC_SETTING_TAIL?MUSIC_TAIL_CHOICES-1:1;
 return ui_choice_directions((int)value,0,(int)hi);
}
static void mod_change(unsigned value,int relative){
 if(mod_tab==MOD_ABOUT_TAB||palette_row(mod_row)||mod_row==mod_rows()||row_disabled(mod_row))return;
 if(mod_tab==MOD_LAYOUT_TAB){unsigned v=music_layout_colour(mod_row);
  unsigned next=(unsigned)choice(value,(int)(mod_row==8?v:music_light_colour_index(v)),0,mod_row==8?1:(int)music_light_colour_count()-1,relative);
  lighting_save_error=!music_set_layout_colour(mod_row,mod_row==8?next:music_light_colour_choice(next));repaint(project);return;}
 if(mpcmix_row(mod_row)){lighting_save_error=!music_set_mpc_mix((unsigned)choice(value,(int)music_mpc_mix(),0,1,relative));repaint(project);return;}
 if(metrovolume_row(mod_row)){lighting_save_error=!metrovolume_set((unsigned)choice(value,(int)mod_value(),0,100,relative));repaint(project);return;}
 if(steppreview_row(mod_row)){lighting_save_error=!music_set_step_preview((unsigned)choice(value,(int)music_step_preview(),0,1,relative));repaint(project);return;}
 if(hidecursor_row(mod_row)){lighting_save_error=!music_set_hide_play_cursor((unsigned)choice(value,(int)music_hide_play_cursor(),0,1,relative));repaint(project);return;}
 if(fxview_row(mod_row)){lighting_save_error=!music_set_fx_view((unsigned)choice(value,(int)music_fx_view(),0,1,relative));repaint(project);return;}
 if(fadercurve_row(mod_row)){lighting_save_error=!music_set_mixer_fader_curve((unsigned)choice(value,(int)music_mixer_fader_curve(),0,3,relative));repaint(project);return;}
 if(levelsk1_row(mod_row)){lighting_save_error=!music_set_levels_k1_octave((unsigned)choice(value,(int)music_levels_k1_octave(),0,1,relative));repaint(project);return;}
 if(rollcol_row(mod_row)){lighting_save_error=!music_set_piano_roll_colour((unsigned)choice(value,(int)music_piano_roll_colour(),0,1,relative));repaint(project);return;}
 if(reserved_row(mod_row)){lighting_save_error=!music_set_palette_reserved((unsigned)choice(value,(int)music_palette_reserved(),0,1,relative));repaint(project);return;}
 if(trackcol_row(mod_row)){
  lighting_save_error=!music_set_pad_colour_source((unsigned)choice(value,(int)music_pad_colour_source(),0,1,relative));
  repaint(project);return;
 }
 if(rec_row(mod_row)){
  unsigned f=mod_row-6;
  lighting_save_error=!music_rec_set(f,(unsigned)choice(value,(int)music_rec_get(f),0,f==0?2:f==1?7:1,relative));
  repaint(project);return;
 }
 if(usbaudio_row(mod_row)||usbfiles_row(mod_row)){
  unsigned next=(unsigned)choice(value,(int)mod_value(),0,1,relative);
  lighting_save_error=!(usbaudio_row(mod_row)?music_set_usb_audio(next):usbfiles_set(next));
  repaint(project);return;
 }

 if(textin_row(mod_row)){
  lighting_save_error=!music_set_text_input((unsigned)choice(value,(int)music_text_input(),0,1,relative));
  repaint(project);return;
 }

 if(vivid_row(mod_row)){
  lighting_save_error=!music_set_led_vivid((unsigned)choice(value,(int)music_led_vivid(),0,2,relative));
  repaint(project);return;
 }
 if(relation_row(mod_row)){
  unsigned next=palette_select(value,mod_value(),relative,0);
  lighting_save_error=!music_set_relation_colour(relation_role(mod_row),next);
  repaint(project);return;
 }
 if(link_row(mod_row)||group_row(mod_row)){
  unsigned next=(unsigned)choice(value,(int)mod_value(),0,3,relative);
  lighting_save_error=!(link_row(mod_row)?music_set_pad_link_lighting(next):music_set_mute_group_lighting(next));
  repaint(project);return;
 }
 unsigned field=mod_field(mod_row);
 unsigned hi=mod_tab==2?MUSIC_PALETTE_SLOTS-1:field==MUSIC_SETTING_TAIL?MUSIC_TAIL_CHOICES-1:mod_tab==3?3:1;
 unsigned next=mod_tab==2?palette_select(value,mod_value(),relative,1):(unsigned)choice(value,(int)mod_value(),0,(int)hi,relative);
 lighting_save_error=!(mod_tab==2?music_set_service_colour(mod_row-1,next):music_set_mod_setting(field,next));
 repaint(project);
}
static void text_aligned(void *g,const char *s,int x,int y,int w,int h,float height,int align)
{
    uint64_t string=0,font=0;
    FN(0xf535c0,void(*)(uint64_t*,const char*))(&string,s);
    FN(0x1082810,void(*)(uint64_t*,int,float))(&font,0,height);
    FN(0x102dca0,void(*)(void*,const uint64_t*))(g,&font);
    FN(0x10817b0,void(*)(void*,const uint64_t*,int,int,int,int,int,int,float))
        (g,&string,x,y,w,h,align,1,0.70f);
    FN(0x1070d60,void(*)(uint64_t*))(&font);
    FN(0xf0a290,void(*)(uint64_t*))(&string);
}
/* Mod Settings uses the stock list style of Project / Input Config: label on
 * the left, value on the right, grey fill on the selected row. */
static void palette_load(unsigned index){
 for(unsigned i=0;i<MUSIC_PALETTE_SLOTS;++i){
  palette_drafts[i].rgb=music_palette_rgb(i);
  palette_drafts[i].reset=0;
  snprintf(palette_drafts[i].name,sizeof(palette_drafts[i].name),"%s",music_palette_name(i));
 }
 palette_index=index;
 palette_changes=0;
 lighting_save_error=0;
}
void music_ui_palette_pad(unsigned pad,int down,int shift,uint64_t when,uint64_t ticket){
 if(!ticket||ticket!=music_ui_palette_ticket()||pad>=MUSIC_PALETTE_SLOTS)return;
 if(palette_naming){
  palette_input.shift=shift;
  phone_pad(&palette_input,pad+1,down,when);
 }else if(down)palette_index=(palette_index/16)*16+pad;
 palette_publish();repaint(project);
}
static void ui_header_key(void*g,unsigned i,const char *label,uint32_t ink){
 int x=am_ui_x(i)+2,w=am_ui_w(i)-4;
 colour(g,AM_UI_PANEL);rect(g,x,2,w,26);
 colour(g,ink);text(g,label,x,2,w,25,13);
}
static void palette_paint(void*g){
 colour(g,0xff000000u);rect(g,0,0,320,240);
 ui_header_key(g,0,palette_naming||palette_changes?"Cancel":"Back",0xffffffffu);
 ui_header_key(g,1,palette_naming?"Delete":music_ui_shift_active()?"Reset":"Name",0xffffffffu);
 ui_header_key(g,2,palette_naming?"Done":"Save",palette_naming||palette_changes?0xffffc247u:0xff888888u);
 if(palette_naming){
  char preview[96];phone_view(&palette_input,15,preview,sizeof(preview));
  text(g,"Colour name",12,37,296,28,19);
  colour(g,0xff292929u);rect(g,12,78,296,42);
  colour(g,0xffffffffu);text(g,preview,17,79,286,40,18);
  text(g,palette_input.enabled?"Press pads: type  /  Turn DATA: move":"Turn DATA: edit  /  Press DATA: advance",12,144,296,24,13);
  cell(g,0,"Input",palette_input.enabled?"Pads":"Encoder",0,0,1,0,0);
  return;
 }
 char bank_title[32];snprintf(bank_title,sizeof(bank_title),"Palette %c / B",'A'+palette_index/16);
 colour(g,0xffffffffu);text_aligned(g,bank_title,12,34,126,22,17,0x21);
 text_aligned(g,palette_drafts[palette_index].name,143,34,165,22,14,0x22);
 for(unsigned pad=0;pad<16;++pad){
  unsigned i=(palette_index/16)*16+pad;
  int x=12+(int)(pad%4)*75,y=62+(3-(int)(pad/4))*26;
  int present=palette_cell_visible(i);
  colour(g,i==palette_index?0xffffc247u:0xff303030u);rect(g,x,y,71,22);
  colour(g,present?0xff000000u|(palette_drafts[i].rgb):0xff111111u);
  rect(g,x+2,y+2,67,18);
 }
 char hex[8];snprintf(hex,sizeof(hex),"#%06X",(unsigned)(palette_drafts[palette_index].rgb&0xffffffu));
 colour(g,0xffffffffu);text_aligned(g,hex,12,171,78,21,15,0x21);
 colour(g,lighting_save_error?0xffff4040u:0xffaaaaaau);
 text_aligned(g,lighting_save_error?"SD unavailable: changes pending":palette_changes?"B3: save all changes":"DATA: select / Pad Bank: bank",91,171,217,21,11,0x22);
 static const char*const labels[]={"Red","Green","Blue"};
 for(unsigned k=0;k<3;++k){
  unsigned channel=(palette_drafts[palette_index].rgb>>(16-8*k))&255u;
  char value[5];snprintf(value,sizeof(value),"%u",channel);
  cell(g,(int)k,labels[k],value,0,0,1,(int)channel,0);
 }
}
#include "developer_info.h"
#include "developer_threads.h"
extern void mixer_live_native_budget(uint64_t[8]) __attribute__((weak));
#include "audio_load.h"
static int developer_audio_budget(uint64_t out[8]){
 memset(out,0,8*sizeof *out);
 if(am_audio_load_read){uint64_t v[AM_LOAD_VALUES];
  if(am_audio_load_read(AM_LOAD_FULL,v)){
   out[0]=v[AM_LOAD_CALLS];out[1]=v[AM_LOAD_WALL];out[2]=v[AM_LOAD_MAX_WALL];
   out[3]=v[AM_LOAD_LATE];out[4]=v[AM_LOAD_BUDGET];out[5]=v[AM_LOAD_MAX_PERMILLE];
   out[6]=v[AM_LOAD_FRAMES];out[7]=v[AM_LOAD_INVALID];
   return 1;
  }
 }
 return 0;
}
extern void usb_audio_alsa_diag_read(uint64_t[11]) __attribute__((weak));
extern int sample_playing_voice_count(unsigned*) __attribute__((weak));
extern int sample_playing_voice_stats(unsigned*,unsigned*) __attribute__((weak));
#include "synth.h"
#pragma weak am_synth_instance_peek
static unsigned developer_open,developer_tab;
static unsigned developer_drum_valid,developer_drum_current,developer_drum_peak;
static struct am_dev_info developer_metrics;
static uint64_t developer_sample_at,developer_threads_at;
static struct am_dev_threads developer_threads;
#include "memory_guard_ui.inc"

static void developer_tick(void){
 static uint64_t previous;if(key_page!=5)developer_open=0;if(!developer_open&&!music_status_overlay())return;
 struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);uint64_t now=(uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;
 if(now-previous>=500){previous=now;am_dev_sample(&developer_metrics);if(am_audio_load_read){uint64_t values[8]={0};if(developer_audio_budget(values))am_dev_audio(&developer_metrics,values,now*1000000);}developer_drum_valid=sample_playing_voice_stats?sample_playing_voice_stats(&developer_drum_current,&developer_drum_peak):sample_playing_voice_count?sample_playing_voice_count(&developer_drum_current):0;developer_sample_at=now;if(developer_open)repaint(project);if(music_status_overlay()&&transport_display)FN(0x1149880,void(*)(void*,uint64_t,uint64_t))(transport_display,((uint64_t)32<<32),((uint64_t)14<<32)|320u);}
 if(developer_open&&developer_tab==2&&(!developer_threads_at||now-developer_threads_at>=1000)){developer_threads_at=now;am_dev_threads_sample(&developer_threads,now*1000000);if(music_app_trace()){
 unsigned top[5];unsigned n=am_dev_threads_top(&developer_threads,top);
 fprintf(stderr,"DEV_THREADS mono_ms=%llu count=%u truncated=%u late=%llu max_render_ns=%llu\n",(unsigned long long)now,developer_threads.count,developer_threads.truncated,(unsigned long long)developer_metrics.late,(unsigned long long)developer_metrics.max_ns);
 for(unsigned i=0;i<n;++i){const struct am_dev_thread*t=developer_threads.rows+top[i];fprintf(stderr,"DEV_THREAD tid=%u core=%d cpu=%.1f name=%.31s\n",t->tid,t->core+1,t->percent,t->name);}
}}

}

static void developer_status_paint(void*g){
 if(!music_status_overlay())return;
 char value[5][32];
 if(developer_metrics.count&&developer_metrics.cpu[0].valid)snprintf(value[0],32,"CPU %.0f%%",developer_metrics.cpu[0].percent);else snprintf(value[0],32,"CPU --");
 if(developer_metrics.audio_valid)snprintf(value[1],32,"AUD %.0f%%",developer_metrics.audio_percent);else snprintf(value[1],32,"AUD --");
 if(developer_metrics.rss_kib)snprintf(value[2],32,"RAM %.0fM",developer_metrics.rss_kib/1024.);else snprintf(value[2],32,"RAM --");
 if(developer_drum_valid)snprintf(value[3],32,"DV %u",developer_drum_current>developer_drum_peak?developer_drum_current:developer_drum_peak);else snprintf(value[3],32,"DV --");
 if(am_synth_instance_peek){unsigned voices=0;for(unsigned i=0;i<9;++i){struct am_synth_state state={0};if(am_synth_instance_peek(i,&state))voices+=state.voices;}snprintf(value[4],32,"SV %u",voices);}else snprintf(value[4],32,"SV --");
 colour(g,0xff15191fu);rect(g,0,32,320,14);colour(g,0xff59616au);for(unsigned i=1;i<5;++i)rect(g,(int)i*64,32,1,14);
 colour(g,0xffffc247u);for(unsigned i=0;i<5;++i)text(g,value[i],(int)i*64+2,32,60,14,10);
}
static void developer_paint(void*g){
 struct timespec stamp;clock_gettime(CLOCK_MONOTONIC,&stamp);uint64_t now=(uint64_t)stamp.tv_sec*1000+stamp.tv_nsec/1000000;
 if(!developer_sample_at||now-developer_sample_at>=500){am_dev_sample(&developer_metrics);if(am_audio_load_read){uint64_t values[8]={0};if(developer_audio_budget(values))am_dev_audio(&developer_metrics,values,now*1000000);}developer_sample_at=now;}
 colour(g,0xff000000);rect(g,0,0,320,240);
 ui_header_key(g,0,"Back",0xffffffffu);ui_header_key(g,1,"Resources",developer_tab==0?AM_UI_ACCENT:0xffffffffu);ui_header_key(g,2,"Voices",developer_tab==1?AM_UI_ACCENT:0xffffffffu);
 colour(g,0xffffc247u);text(g,developer_tab==2?"Developer Info / Threads":developer_tab==3?"Developer Info / Synth load":"Developer Info",10,36,300,22,17);
 char line[80];colour(g,0xffffffffu);
 if(developer_tab==3){
  text(g,"Slot / max wall / max CPU (since state load)",8,61,304,16,10);
  for(unsigned i=0;i<9;++i){uint64_t v[AM_LOAD_VALUES];
   if(am_audio_load_read&&am_audio_load_read(AM_LOAD_SYNTH0+i,v)&&v[AM_LOAD_CALLS])
    snprintf(line,sizeof line,"%s%u: %.3f / %.3f ms  idle %llu",i?"Track ":"Input ",i,
     v[AM_LOAD_MAX_WALL]/1e6,v[AM_LOAD_MAX_CPU]/1e6,(unsigned long long)v[AM_LOAD_IDLE_CALLS]);
   else snprintf(line,sizeof line,"%s%u: --",i?"Track ":"Input ",i);
   text(g,line,8,80+(int)i*15,304,15,10);
  }
  text(g,"Idle can include tails / DATA: Resources",8,219,304,16,10);return;
 }
 if(developer_tab==2){
  colour(g,0xffffffffu);text(g,"Threads: CPU% / last core / TID",8,61,304,16,11);
  unsigned top[5];unsigned count=am_dev_threads_top(&developer_threads,top);
  for(unsigned i=0;i<count;++i){const struct am_dev_thread*t=developer_threads.rows+top[i];
   snprintf(line,sizeof line,"%.12s %.0f%% C%d #%u",t->name,t->percent,t->core+1,t->tid);text(g,line,8,81+(int)i*19,304,18,11);}
  if(!count)text(g,developer_threads.count?"Sampling thread deltas...":"Threads unavailable",8,86,304,22,12);
  if(developer_metrics.count>4&&developer_metrics.cpu[4].valid)snprintf(line,sizeof line,"Core4 %.0f%% / IRQ %.0f%%",developer_metrics.cpu[4].percent,developer_metrics.cpu[4].irq_percent);else snprintf(line,sizeof line,"Core4: unavailable");text(g,line,8,181,304,18,11);
  snprintf(line,sizeof line,"Late +%llu / max %.2f ms (since boot)",(unsigned long long)developer_metrics.late_delta,developer_metrics.max_ns/1e6);text(g,line,8,201,304,18,10);
  colour(g,0xffaaaaaau);text(g,developer_threads.truncated?"First 128 threads / DATA: Synth load":"MPC threads / DATA: Synth load",8,222,304,16,10);return;
 }
 if(!developer_tab){
  unsigned count=developer_metrics.count;if(count>6)count=6;
  for(unsigned i=0;i<count;++i){char label[24];if(i)snprintf(label,sizeof label,"Core %u",i);else snprintf(label,sizeof label,"CPU total");
   if(developer_metrics.cpu[i].valid)snprintf(line,sizeof line,"%s: %.1f %%",label,developer_metrics.cpu[i].percent);else snprintf(line,sizeof line,"%s: sampling...",label);
   text(g,line,12,65+(int)i*18,296,18,12);
  }
  if(developer_metrics.rss_kib)snprintf(line,sizeof line,"Process RSS: %.1f MiB",developer_metrics.rss_kib/1024.);else snprintf(line,sizeof line,"Process RSS: unavailable");text(g,line,12,178,296,18,12);
  if(developer_metrics.available_kib)snprintf(line,sizeof line,"Available RAM: %.1f MiB",developer_metrics.available_kib/1024.);else snprintf(line,sizeof line,"Available RAM: unavailable");text(g,line,12,198,296,18,12);
  colour(g,0xffaaaaaau);text(g,"DATA: inspect MPC threads",12,221,296,16,10);
 }else{
  if(am_synth_instance_peek){unsigned voices=0;for(unsigned i=0;i<9;++i){struct am_synth_state state={0};if(am_synth_instance_peek(i,&state))voices+=state.voices;}snprintf(line,sizeof line,"Built-in Synth voices: %u",voices);}
  else snprintf(line,sizeof line,"Built-in Synth voices: unavailable");
  text(g,line,12,72,296,22,13);
  if(developer_drum_valid)snprintf(line,sizeof line,"Drum voices: %u / peak %u",developer_drum_current,developer_drum_peak);else snprintf(line,sizeof line,"Drum voices: unavailable");text(g,line,12,100,296,22,13);
  if(developer_metrics.audio_valid)snprintf(line,sizeof line,"Full render: %.1f %%",developer_metrics.audio_percent);else snprintf(line,sizeof line,"Audio busy: unavailable");text(g,line,12,128,296,22,13);
  snprintf(line,sizeof line,"Full late: %llu",(unsigned long long)developer_metrics.late);text(g,line,12,154,296,20,12);
  if(usb_audio_alsa_diag_read){uint64_t usb[11]={0};usb_audio_alsa_diag_read(usb);snprintf(line,sizeof line,"USB missing: %llu / gaps: %llu",(unsigned long long)usb[4],(unsigned long long)usb[3]);}else snprintf(line,sizeof line,"USB counters: unavailable");text(g,line,12,180,296,20,11);
  uint64_t load[AM_LOAD_VALUES];
  if(am_audio_load_read&&am_audio_load_read(AM_LOAD_FULL,load)&&load[AM_LOAD_CALLS])
   snprintf(line,sizeof line,"Full max wall %.2f / CPU %.2f ms",load[AM_LOAD_MAX_WALL]/1e6,load[AM_LOAD_MAX_CPU]/1e6);
  else snprintf(line,sizeof line,"Full callback timing unavailable");
  colour(g,0xffaaaaaa);text(g,line,8,208,304,18,10);
 }
}
static void mod_settings_paint(void*g){
 if(developer_open){developer_paint(g);return;}
 if(palette_edit){palette_paint(g);return;}
 static const char*const tabs[]={"Quick","Sample","Colours","Cursor","Scale LEDs","About","Diagnostics"};
 static const char*const titles[]={"Quick settings","Sample","System colours","Selected pad","Scale / Degrees colours","About","Diagnostics"};
 static const char*const sample_labels[]={"Waveform tint","Spectrum tint","Preview from end","Pad colour from","Roll event colour"};
 static const char*const services[]={"Cursor / selection","Free target","Occupied target","Original value","Play position","Muted","Pad Link","Mute Group"};
 static const char*const speeds[]={"Steady","Slow","Normal","Fast"};
 colour(g,0xff000000);rect(g,0,0,320,240);colour(g,0xffffffff);
 if(mod_reset_confirm){
  /* Stock confirmation box: B1 Cancel, B3 confirms. */
  ui_header_key(g,0,"Cancel",0xffffffffu);ui_header_key(g,2,"Restore",AM_UI_ACCENT);
  colour(g,0xffffffff);rect(g,6,51,308,145);colour(g,0xff000000);rect(g,7,52,306,143);
  colour(g,0xffffffff);text_aligned(g,"Restore recommended",24,66,272,26,18,0x21);rect(g,24,100,272,1);
  colour(g,0xffffc247);text_aligned(g,titles[mod_tab],24,112,272,24,18,0x21);
  colour(g,0xffffffff);text_aligned(g,mod_tab==2?"Default colour roles are restored.":"Only this section is reset.",24,144,272,20,13,0x21);
  return;
 }
 char prev[24],next[24];
 snprintf(prev,sizeof(prev),"< %s",tabs[(mod_tab+MOD_TAB_COUNT-1)%MOD_TAB_COUNT]);snprintf(next,sizeof(next),"%s >",tabs[(mod_tab+1)%MOD_TAB_COUNT]);
 ui_header_key(g,0,mod_edit?"Done":"Back",0xffffffffu);
 ui_header_key(g,1,mod_tab==2&&music_pad_lighting_mode()&&music_ui_shift_active()?"Palette":prev,0xffffffffu);
 ui_header_key(g,2,next,0xffffffffu);
 colour(g,0xffffc247);text_aligned(g,titles[mod_tab],12,34,220,22,16,0x21);
 for(unsigned t=0;t<MOD_TAB_COUNT;++t){colour(g,t==mod_tab?0xffffc247:0xff4a4a4a);rect(g,240+(int)t*10,43,t==mod_tab?8:5,3);}
 if(mod_tab==MOD_DIAG_TAB){
  static const char*const labels[]={"Developer Info","Status bar","App trace"};
  for(unsigned i=0;i<3;++i){int y=65+(int)i*31;AM_UI_NATIVE_ROW(g,8,y,304,30,i==mod_row,0);
   colour(g,0xffffffffu);text(g,labels[i],16,y+3,190,24,14);text(g,i==2?(music_app_trace()!=music_app_trace_active()?(music_app_trace()?"On *":"Off *"):(music_app_trace()?"On":"Off")):i?(music_status_overlay()?"On":"Off"):"Open",216,y+3,88,24,14);
  }
  colour(g,0xffaaaaaau);text(g,"DATA: select / push: open or toggle",10,173,300,20,11);
  text(g,mod_row==2?"App trace: restart MPC to apply":mod_row==1?"Status bar: applies immediately":"Open: B1 Back / B2 Resources / B3 Voices",10,196,300,15,10);
  if(lighting_save_error){colour(g,0xffff4747u);text(g,"Could not save setting",10,218,300,18,11);}
  else if(music_app_trace()!=music_app_trace_active()){
   colour(g,0xff3b2c12u);rect(g,6,212,308,27);colour(g,0xffffc247u);text(g,"Restart required: App trace",12,212,296,13,11);
   text(g,"Save project, then restart MPC",12,225,296,12,10);
  }return;
 }
 if(mod_tab==MOD_ABOUT_TAB){
  colour(g,0xffffffff);text(g,"Am MOD",8,78,304,34,28);
  colour(g,0xffffc247);text(g,"Version " AM_MOD_VERSION,8,108,304,25,17);
  colour(g,0xffa0a0a0);text(g,"Source and updates",8,138,304,18,12);
  colour(g,0xffffffff);text(g,AM_MOD_REPO_URL,5,154,310,23,12);
  colour(g,0xffa0a0a0);text(g,"MPC Mix bridge: orrpunk-art",5,175,310,12,11);
  text(g,"github.com/orrpunk-art",5,187,310,12,11);
  colour(g,0xff000000);rect(g,0,200,320,40);

  return;
 }
 if(mod_tab==MOD_LAYOUT_TAB){
  static const char*const labels[]={"Scale: tonic","Scale: key notes","Scale: other","Degrees: tonic","Degrees: key notes","Degrees: IV","Degrees: V","Original colour","Highlight Original"};
  unsigned first=mod_row<5?0:mod_row-4;
  for(unsigned i=first;i<=mod_rows()&&i<first+5;++i){int y=62+22*(int)(i-first);
   AM_UI_NATIVE_ROW(g,6,y,308,21,i==mod_row,mod_edit);
   colour(g,0xffffffff);text_aligned(g,i==mod_rows()?"Restore recommended":labels[i],14,y,185,21,13,0x21);
   const char*value=i==mod_rows()?"Press":i==8?(music_layout_colour(i)?"On":"Off"):music_light_colour_name(music_layout_colour(i));
   colour(g,i==mod_row?0xffffc247:0xffffffff);text_aligned(g,value,200,y,105,21,12,0x22);
  }
  colour(g,0xffa0a0a0);text_aligned(g,"Card-wide; applies to every sample and project",12,178,300,18,11,0x21);
  text_aligned(g,lighting_save_error?"Could not save setting":"Original follows its scale degree when highlight is Off",12,196,300,26,10,0x21);
  colour(g,0xffffc247);text_aligned(g,mod_row==mod_rows()?"Press DATA: review":mod_edit?"K1 / DATA: change":"K1: change / DATA: select / press: edit",8,221,304,16,12,0x21);return;
 }
 unsigned first=mod_row<5?0:mod_row-4;
 char value_text[24]="";const char*k1_label="",*k1_value="";
 for(unsigned i=first;i<=mod_rows()&&i<first+5;++i){
  int y=62+22*(int)(i-first),current=i==mod_row;
  AM_UI_NATIVE_ROW(g,6,y,308,21,current,mod_edit);
  int off=row_disabled(i);
  if(palette_row(i)){
   colour(g,off?0xff606060:0xffffc247);text_aligned(g,"RGB Palette Editor",14,y,220,21,13,0x21);
   colour(g,off?0xff606060:0xffa0a0a0);text_aligned(g,"Open",240,y,66,21,12,0x22);
   continue;
  }
  if(i==mod_rows()){
   colour(g,current?0xffffffff:0xffa0a0a0);text_aligned(g,"Restore recommended",14,y,220,21,13,0x21);
   colour(g,0xffa0a0a0);text_aligned(g,"Press",240,y,66,21,12,0x22);
   if(current){k1_label="Restore";k1_value="Press";}
   continue;
  }
  const char*label=fxview_row(i)?"Plugin graphics":fadercurve_row(i)?"Mixer fader curve":levelsk1_row(i)?"16 Levels K1":mpcmix_row(i)?"MPC Mix":metrovolume_row(i)?"Metronome volume":steppreview_row(i)?"Step preview":hidecursor_row(i)?"Hide cursor on Play":reserved_row(i)?"Reserve system colours":usbaudio_row(i)?"USB audio":usbfiles_row(i)?"SD files via USB":mod_tab==0?(rec_row(i)?rec_label(i):link_row(i)?"Pad Link":group_row(i)?"Mute Group":textin_row(i)?"Text input":"Pad lighting"):mod_tab==1?sample_labels[i]:mod_tab==2?(vivid_row(i)?"LED strength":services[i-1]):"Cursor pulse";
  unsigned field=mod_field(i);
  unsigned value=fxview_row(i)?music_fx_view():fadercurve_row(i)?music_mixer_fader_curve():levelsk1_row(i)?music_levels_k1_octave():mpcmix_row(i)?music_mpc_mix():metrovolume_row(i)?(unsigned)(metrovolume_percent()<0?0:metrovolume_percent()):steppreview_row(i)?music_step_preview():hidecursor_row(i)?music_hide_play_cursor():rollcol_row(i)?music_piano_roll_colour():reserved_row(i)?music_palette_reserved():usbaudio_row(i)?usb_audio_choice():usbfiles_row(i)?(unsigned)usbfiles_enabled():trackcol_row(i)?music_pad_colour_source():rec_row(i)?music_rec_get(i-6):textin_row(i)?music_text_input():vivid_row(i)?music_led_vivid():relation_row(i)?music_relation_colour(relation_role(i)):link_row(i)?(unsigned)music_pad_link_lighting():group_row(i)?(unsigned)music_mute_group_lighting():mod_tab==2?music_service_colour(i-1):(unsigned)music_mod_setting(field);
  char duration[16];
  if(metrovolume_row(i)){int v=metrovolume_percent();if(v<0)snprintf(duration,sizeof(duration),"Unavailable");else snprintf(duration,sizeof(duration),"%d %%",v);}else if(field==MUSIC_SETTING_TAIL){if(music_tail_ms(value))snprintf(duration,sizeof(duration),"%u ms",music_tail_ms(value));else snprintf(duration,sizeof(duration),"Off");}
  const char*name=fxview_row(i)?(value?"On":"Off"):fadercurve_row(i)?fader_curve_names[value%4]:levelsk1_row(i)?(value?"Octave":"Transpose"):mpcmix_row(i)?(value?"On":"Off"):metrovolume_row(i)?duration:steppreview_row(i)?(value?"On":"Off"):hidecursor_row(i)?(value?"On":"Off"):rollcol_row(i)?(value?"Pad":"Amber"):reserved_row(i)?(value?"On":"Off"):usbaudio_row(i)?(value?"18: Master + A-H":music_mpc_mix()?"Stereo + Mix":"Stereo"):usbfiles_row(i)?(value?"On":"Off"):trackcol_row(i)?(value?"Track":"Pad"):mod_tab==0?(rec_row(i)?rec_name(i,value):link_row(i)?link_modes[value]:group_row(i)?link_modes[value]:textin_row(i)?textin_names[value]:(value?"Am MOD":"Standard")):field==MUSIC_SETTING_TAIL?duration:mod_tab==1?(value?"Pad colour":"Original"):mod_tab==2?(vivid_row(i)?vivid_names[value]:music_palette_name(value)):speeds[value];
  colour(g,off?0xff606060:0xffffffff);text_aligned(g,label,14,y,190,21,13,0x21);
  int value_width=110;
  if(mod_tab==2&&!vivid_row(i)&&!reserved_row(i)){
   colour(g,off?0xff303030:0xff000000u|colour_row_rgb(i));rect(g,294,y+5,11,11);
   value_width=92;
  }
  int editing=current&&mod_edit&&!off;
  colour(g,off?0xff606060:editing?0xffffc247:0xffffffff);text_aligned(g,name,196+(editing?10:0),y,value_width-(editing?20:0),21,13,0x22);
  if(editing){struct resample_painter painter={g,choice_rect,NULL};ui_choice_arrows(&painter,196,y,value_width,21,mod_directions(),0xffffc247);}
  if(current){k1_label=label;snprintf(value_text,sizeof(value_text),"%s",name);k1_value=value_text;}
 }
 colour(g,((usbaudio_row(mod_row)&&music_fx_mode_active()==1))?0xffff6060:0xffa0a0a0);
 text_aligned(g,fxview_row(mod_row)?"Off: simple controls; audio stays active":fadercurve_row(mod_row)?"Fine 0 dB: 0.125 dB steps around unity":levelsk1_row(mod_row)?"16 Levels: direct K1 selects Transpose or Octave":mpcmix_row(mod_row)?mpcmix_note():metrovolume_row(mod_row)?"Native metronome level for Seq and Arrange":hidecursor_row(mod_row)?"Sample / Chop / 16 Levels: selection returns on Stop":reserved_row(mod_row)?"On: system colours are hidden from other selectors":usbaudio_row(mod_row)?(music_fx_mode_active()==1?"Restart to apply USB output channel count":"Stock: stereo Master L/R for phones and computers"):usbfiles_row(mod_row)?"Browser: http://192.168.155.1:8082":trackcol_row(mod_row)&&row_disabled(mod_row)?"Needs Am MOD and Pad lighting: Am MOD":trackcol_row(mod_row)?"Sample window: Pad = own colour, Track = its Mixer track colour":rec_row(mod_row)&&row_disabled(mod_row)?"Am MOD only: Stock records through its own effects":rec_row(mod_row)?(mod_row==6?"Input: Input FX. Track: + Track FX, fader, pan. Master: + Master FX":mod_row==7?"Track used by Record via Track or Master":"Dry: record and monitor without effects"):textin_row(mod_row)?"Naming, search and export windows open in Pads or Encoder":row_disabled(mod_row)?"Off: set Pad lighting to Am MOD (Quick tab)":mod_tab==2?(relation_row(mod_row)||vivid_row(mod_row)?(music_pad_lighting_mode()?(vivid_row(mod_row)?"Washed-out colours: Strong or Max":"Blinks with the pad's own colour"):"Used only with Pad lighting: Am MOD"):music_service_colours_fallback()?"Missing system colour: using default":"Shift + B2: edit RGB palette"):mod_tab==1?"Hold STOP and tap a pad to hear its end":mod_tab==3?"Sequence pulses still follow tempo":link_row(mod_row)?"Sample: selected links / playing double pulse":group_row(mod_row)?"Sample: group blinks when selected / flashes when playing":"Standard keeps Piano, Scale and Degrees",12,172,300,13,11,0x21);
 colour(g,lighting_save_error?0xffff4040:0xffa0a0a0);
 text_aligned(g,lighting_save_error?(mpcmix_row(mod_row)?"Could not save USB profile to this SD":"Could not change setting"):mpcmix_row(mod_row)?"Saved on card; USB Stereo required":metrovolume_row(mod_row)?"Uses the native metronome setting":usbfiles_row(mod_row)?"Off after restart; new WAV files go to USB Inbox":usbaudio_row(mod_row)?(music_fx_mode_active()==1?(music_usb_audio()?"USB18: Master + A-H; MPC Mix unavailable":"Stereo: Master L/R; Mixer remains active"):"Track outputs are available in Am MOD mode"):fxview_row(mod_row)||hidecursor_row(mod_row)||trackcol_row(mod_row)||rec_row(mod_row)||link_row(mod_row)||group_row(mod_row)||textin_row(mod_row)?"Saved on this card; applies to all projects":"Saved in the project and as card default",12,185,300,13,11,0x21);
 /* K1 changes the selected row directly; the encoder selects and edits. */
 colour(g,0xff000000);rect(g,0,198,320,42);
 colour(g,mod_edit?AM_UI_FOCUS:AM_UI_PANEL);rect(g,2,198,102,40);colour(g,AM_UI_HINT);text(g,k1_label,4,200,98,12,12);colour(g,mod_edit?AM_UI_ACCENT:0xffffffff);text(g,k1_value,4,211,98,19,16);
 colour(g,0xffa0a0a0);
 text_aligned(g,palette_row(mod_row)?"Press DATA: open":mod_row==mod_rows()?"Press DATA: review":mod_edit?"Turn DATA: change  /  Press: done":"Turn DATA: select  /  Press: edit",116,206,196,20,13,0x21);
}
/* AC50Core constructs the stock TempoController at +0x588. Its master
 * tempo property belongs to the sequencer and is saved by the native project. */
static void *project_tempo(float *bpm)
{
    if(!base)return NULL;
    void *app=FIELD(base,0x71e3dc8,void*);
    if(!app||FIELD(app,0,uintptr_t)!=base+0x6e07288)return NULL;
    void *audio=FIELD(app,0xd8,void*);
    if(!audio||FIELD(audio,0,uintptr_t)!=base+0x6e0c430)return NULL;
    void *core=FIELD(audio,0x148,void*);
    if(!core||FIELD(core,0,uintptr_t)!=base+0x6e0cf38)return NULL;
    void *controller=FIELD(core,0x588,void*);
    if(!controller||FIELD(controller,0,uintptr_t)!=base+0x6d95318)return NULL;
    void *sequencer=FIELD(controller,0x28,void*);
    if(!sequencer)return NULL;
    *bpm=FIELD(sequencer,0xac0,float);
    return isfinite(*bpm)&&*bpm>0?controller:NULL;
}
extern int stock_project_icons(uintptr_t,void*) __attribute__((weak));
void music_ui_project(void *p,void *g)
{
    if (FIELD(p,0,uintptr_t)!=base+PROJECT_VPTR) return;
    if (atomic_exchange(&dead_project,0)) { project=0; key_page=0; }
    if (project!=p) { project=p; key_page=0; atomic_store(&project_id,(uintptr_t)p); report("PROJECT_ROOT_OBSERVED");
        if(!access("/run/mpc-trial-app/usb-drive.failed",F_OK)){unlink("/run/mpc-trial-app/usb-drive.failed");key_page=8;}}
    music_ui_tick();
    if (!visible(p)) return;
    if(!key_page){if(stock_project_icons&&stock_project_icons(base,p))repaint(p);return;} /* Seven native rows: four stock commands, Key / Scale / Tempo, Mod Settings and Screen Mirror. */
    if(key_page==5){
        mod_settings_paint(g);return;
    }
    if(key_page==6){
        int on=mirror_enabled();
        colour(g,0xff000000);rect(g,0,0,320,240);
        ui_header_key(g,0,"Back",0xffffffffu);ui_header_key(g,2,on?"Turn off":"Turn on",0xffffc247u);
        colour(g,0xffffffff);text(g,"Screen Mirror",8,55,304,28,20);
        colour(g,on?0xff60e060u:0xffa0a0a0u);text(g,on?"On":"Off",8,95,304,32,26);
        colour(g,0xffffffff);text(g,"View the screen over USB at",8,139,304,20,13);
        colour(g,0xffffc247);text(g,"http://192.168.155.1:8081",8,160,304,20,14);
        colour(g,lighting_save_error?0xffff4040:0xffa0a0a0);
        text(g,lighting_save_error?"Could not change setting":"Turns off when the mod restarts",8,190,304,20,12);
        colour(g,0xffa0a0a0);text(g,"DATA or B3: turn on / off",8,210,304,20,12);
        return;
    }
    if(key_page==8){
        char reason[65]="See SD autorun log";
        int ef=open("/run/mpc-trial-app/usb-drive-error",O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
        if(ef>=0){ssize_t n=read(ef,reason,sizeof(reason)-1);close(ef);if(n>0)reason[n]=0;else snprintf(reason,sizeof(reason),"See SD autorun log");}
        reason[strcspn(reason,"\r\n")]=0;
        colour(g,0xff000000);rect(g,0,0,320,240);ui_header_key(g,0,"Back",0xffffffffu);
        colour(g,0xffff6060);text(g,"USB transfer interrupted",6,67,308,28,18);
        colour(g,0xffffffff);text(g,reason,6,112,308,22,13);
        text(g,"Check the files copied on the PC",6,146,308,22,13);
        text(g,"Your saved project copy is restored",4,183,312,20,12);return;
    }
    if(key_page==7){
        colour(g,0xff000000);rect(g,0,0,320,240);
        ui_header_key(g,0,"Cancel",0xffffffffu);ui_header_key(g,2,"Connect",0xffffc247u);
        colour(g,0xffffc247);text(g,"SD Card Access",8,57,304,28,20);
        colour(g,0xffffffff);text(g,"Save a copy and connect to PC?",8,104,304,22,14);
        colour(g,0xffff6060);text(g,"Playback and USB audio will stop",8,139,304,20,13);
        text(g,"Eject on PC, then B3 to disconnect",4,168,312,20,13);
        colour(g,0xffffffff);text(g,"The mod restarts with your saved copy",4,198,312,20,12);return;
    }
    if(key_page==3||key_page==4){
        colour(g,0xff000000);rect(g,0,0,320,240);
        colour(g,key_page==4?0xffff4040:0xffffc247);
        text(g,key_page==4?"Project copy failed":"Saving project copy",4,65,312,28,20);
        colour(g,0xffffffff);
        if(key_page==3){
            text(g,"SD / Projects / Mod-Exit-Last",4,108,312,22,15);
            colour(g,0xffff6060);text(g,"Please keep the card inserted",4,143,312,22,14);colour(g,0xffffffff);
            text(g,exit_usb?"Opening USB disk after saving":"The mod will close after saving",4,177,312,22,13);
            exit_presented=1;
        }else{
            text(g,"Back",0,6,106,23,14);text(g,"Retry",214,6,106,23,14);
            text(g,exit_error,4,109,312,36,12);
            text(g,"The mod is still running",4,170,312,22,14);
        }
        return;
    }
    if(key_page==2){
        colour(g,0xff000000);rect(g,0,0,320,240);colour(g,0xffffffff);text(g,"Cancel",0,6,106,23,14);
        colour(g,0xffff4040);text(g,"Exit",214,6,106,23,14);text(g,"Exit to bootloader?",8,65,304,25,20);
        colour(g,0xffffffff);text(g,"Bootloader menu, or stock if none",8,105,304,20,14);
        text(g,"A project copy is saved to SD as",8,139,304,20,13);text(g,"Projects/Mod-Exit-Last (replaced).",8,163,304,20,13);
        text(g,"B1: cancel  |  B3: confirm",8,202,304,20,13);return;
    }
    int tonic,scale; music_get_key(&tonic,&scale);
    colour(g,0xff000000); rect(g,0,0,320,240);
    ui_header_key(g,0,"Cancel",0xffffffffu); ui_header_key(g,2,"Apply",0xffffc247u); text(g,"Key / Scale / Tempo",20,55,280,28,20);
    char key[48]; music_key_text(tonic,scale,key,sizeof(key));
    colour(g,0xffffc247); text(g,key,10,95,300,26,20);
    colour(g,0xffffffff); text(g,"Default for pad layouts",10,137,300,18,13);
    text(g,"Save the project to keep changes",6,158,308,18,12);
    if (music_archive_status()==2) {
        colour(g,0xffff4040); text(g,"Mod settings could not serialize",2,178,316,16,11);
    }
    cell(g,0,"Tonic",music_note_names[tonic],0,0,1,tonic,12);
    cell(g,1,"Scale",music_scale_names[scale],0,0,1,scale,8);
    char tempo[24]="Unavailable";
    float bpm;
    int available=project_tempo(&bpm)!=NULL;
    if(available)snprintf(tempo,sizeof(tempo),"%.2f BPM",bpm);
    int fine=shifted(p,1);
    cell(g,2,fine?"Master Fine":"Master Tempo",tempo,fine,1,available,0,0);
}
static int choice(unsigned value,int current,int lo,int hi,int relative)
{
    int n=relative ? current+(value>64 ? (int)value-128 : value==64?0:(int)value) : lo+(int)((value&127)*(unsigned)(hi-lo+1)/128);
    return n<lo ? lo : n>hi ? hi : n;
}
int music_ui_control(void *event)
{ return music_ui_control_at(event,atomic_load(&global_shift)); }
int music_ui_control_at(void *event,unsigned event_shift)
{
    music_ui_tick();
#ifdef MPC_MIDI_TOOLS
    if(am_midi_ui_control(event,event_shift))return 1;
#endif
    if(music_pad_lighting_mode()&&atomic_load(&seq_active)&&event_shift&&FIELD(event,8,unsigned char)==0x12){
        int index=sequence_index();if(index>=0)music_set_sequence_colour((unsigned)index,music_identity_choice(FIELD(event,9,unsigned char)*music_identity_count()/128u));
        repaint(seq_screen);return 1;
    }
    if (!atomic_load(&custom)) return 0;
    if(key_page==5){
        if(mod_tab==MOD_ABOUT_TAB||developer_open||mod_reset_confirm)return 1;
        unsigned cc=FIELD(event,8,unsigned char),value=FIELD(event,9,unsigned char);
        if(mod_tab==MOD_DIAG_TAB){if(cc==0x64)mod_row=(unsigned)choice(value,(int)mod_row,0,2,1);repaint(project);return 1;}
        if(palette_edit){
            if(palette_naming){
                if(cc==0x10&&value<=127&&palette_input.enabled!=(value>=64))phone_enable(&palette_input,value>=64);
                if(cc==0x64){
                    int delta=value>64?(int)value-128:value==64?0:(int)value;
                    if(palette_input.enabled||event_shift)phone_move(&palette_input,delta);
                    else phone_turn_character(&palette_input,delta);
                }
            }else if(cc==0x64){
                palette_index=(unsigned)choice(value,(int)palette_index,0,MUSIC_PALETTE_SLOTS-1,1);
            }else if(cc>=0x10&&cc<=0x12&&value<=127){
                unsigned bits=16-8*(cc-0x10),channel=(value*255+63)/127;
                struct music_palette_edit *draft=&palette_drafts[palette_index];
                draft->rgb=(draft->rgb&~(255u<<bits))|(channel<<bits);
                draft->reset=0;palette_changes|=1u<<palette_index;lighting_save_error=0;
            }
            palette_publish();repaint(project);return 1;
        }
        if(cc==0x10||(cc==0x64&&mod_edit))mod_change(value,cc==0x64);
        else if(cc==0x64){mod_row=(unsigned)choice(value,(int)mod_row,0,(int)mod_rows(),1);repaint(project);}
        return 1;
    }
    if(key_page>=2)return 1;
    unsigned cc=FIELD(event,8,unsigned char),v=FIELD(event,9,unsigned char);
    if (cc!=0x10 && cc!=0x11 && cc!=0x12 && cc!=0x64) return 0;
#ifdef MPC_PAD_EQ
    if(eq_page&&!key_page)return eq_control(cc,v);
#endif
    int rel=cc==0x64;
    if (!rel) focus=(int)cc-0x10;
    if (key_page) {
        if(focus==2){
            float bpm;
            void *controller=project_tempo(&bpm);
            if(controller){
                int cents=(int)lroundf(bpm*100);
                int delta=v>64?(int)v-128:v==64?0:(int)v;
                int fine=event_shift!=0;
                if(rel)cents+=delta*(fine?1:100);
                else if(fine)cents=cents/100*100+(int)(v*100/128);
                else cents=(20+((int)v*280+63)/127)*100+cents%100;
                if(cents<2000)cents=2000;
                if(cents>30000)cents=30000;
                float next=cents/100.f;
                /* SetMasterTempoCommand, including undo. Keep the current
                 * Master/Sequence tempo source selected by the user. */
                if(next!=bpm)FN(0x1956f00,void(*)(void*,float))(controller,next);
            }
            repaint(project);return 1;
        }
        int tonic,scale; music_get_key(&tonic,&scale);
        if (focus==0) tonic=choice(v,tonic,0,11,rel);
        if (focus==1) scale=choice(v,scale,0,7,rel);
        music_set_key(tonic,scale); repaint(project); report("PROJECT_KEY_EDITED"); return 1;
    }
    char name[MUSIC_NAME_BYTES]; struct music_sample s;
    if (!settings(name,&s)) return 1;
    int field,current,lo=0,hi;
    if (shifted(sample,0)) {
        if (focus==0) { field=MUSIC_MODE; current=music_mode_ui_index(s.mode); hi=MUSIC_LAYOUT_CHOICES-1; }
        else {
#ifdef MPC_CHORDS
            unsigned field=focus==1?0:1;int current=(int)music_performance(0,field),next=current;
            if(rel)next=choice(v,current,field?1:0,field?ARP_PATTERNS-1:1,1);
            else if(!am_control_takeover_input(levels_knobs+focus,am_control_takeover_mode(base,cc),0x800000u+field,v,current,field?1:0,field?ARP_PATTERNS-1:1,&next))return 1;
            music_set_performance(0,field,(unsigned)next);
#endif
            repaint(sample);return 1;
        }
    } else {
        if (focus==0) { field=MUSIC_TRANSPOSE; current=s.transpose; lo=-24; hi=24; }
        else if (focus==1) { field=MUSIC_LOCAL_TONIC; current=s.tonic; lo=-1; hi=11; }
        else { field=MUSIC_LOCAL_SCALE; current=s.scale; lo=-1; hi=7; }
    }
    int octave=field==MUSIC_TRANSPOSE&&music_levels_k1_octave(),unit=s.mode==MUSIC_DEGREES?7:12;
    if(octave){current=s.transpose/unit;if(current < -2)current=-2;if(current>2)current=2;lo=-2;hi=2;}
    int next=current;
    if(!rel){unsigned pad=128;note_native_pad_index(&pad);uint64_t identity=((uint64_t)pad<<16)|((uint64_t)(unsigned)s.mode<<8)|(unsigned)field|((uint64_t)octave<<32);
     if(!am_control_takeover_input(levels_knobs+focus,am_control_takeover_mode(base,cc),identity,v,current,lo,hi,&next))return 1;
    }else next=choice(v,current,lo,hi,1);
    if(octave)next*=unit;
    if(field==MUSIC_MODE)next=music_mode_from_ui_index(next);
    if (!music_set_sample(name,field,next)) report("SAMPLE_SETTING_REJECTED");
    note_native_tick(); repaint(sample); return 1;
}
int music_ui_reset_knob(unsigned column,unsigned shift){
 if(column>2||music_ui_repeat_active())return 0;
 if(music_pad_lighting_mode()&&atomic_load(&seq_active)&&shift&&column==2){
  int index=sequence_index();if(index>=0)music_set_sequence_colour((unsigned)index,0);repaint(seq_screen);return 1;
 }
 if(!atomic_load(&custom))return 0;
 if(key_page>=2)return 1; /* No reset of menus, confirmation or About. */
#ifdef MPC_PAD_EQ
 if(eq_page&&!key_page){
  unsigned pad;if(!note_native_pad_index(&pad))return 1;
  uint64_t v=music_get_pad_eq(pad),defaults=pad_eq_default();if(!v)v=defaults;
  if(column==2&&shift)return 1;
  unsigned offset=column==0?0:column==1?(shift?14:7):21;
  uint64_t mask=(column==2?UINT64_C(7):UINT64_C(127))<<offset;
  if(column==2)mask|=UINT64_C(1)<<24; /* Type includes the Bypass choice. */
  music_set_pad_eq(pad,(v&~mask)|(defaults&mask));repaint(sample);return 1;
 }
#endif
 if(key_page==1){
  if(column==2){
   float bpm;
   void *controller=project_tempo(&bpm);
   if(controller){
    float next=shift?floorf(bpm):120.f;
    if(next!=bpm)FN(0x1956f00,void(*)(void*,float))(controller,next);
   }
  }else{
   int tonic,scale;music_get_key(&tonic,&scale);
   music_set_key(column==0?0:tonic,column==1?0:scale);
  }
  repaint(project);return 1;
 }
 if(lights){
  char name[MUSIC_NAME_BYTES];struct music_sample s;if(!settings(name,&s))return 1;
  int field,value;
  if(shift){if(column==0){field=MUSIC_MODE;value=MUSIC_MONO;}else{
#ifdef MPC_CHORDS
   if(column==1)music_set_performance(0,0,0);else music_set_performance(0,1,ARP_UP);
#endif
   repaint(sample);return 1;}}
  else{field=column==0?MUSIC_TRANSPOSE:column==1?MUSIC_LOCAL_TONIC:MUSIC_LOCAL_SCALE;value=column==0?0:-1;}
  music_set_sample(name,field,value);note_native_tick();repaint(sample);return 1;
 }
 return 0;
}
int music_ui_button(void *event)
{
#ifdef MPC_MIDI_TOOLS
    if(am_midi_ui_button(event))return 1;
#endif
    unsigned code=FIELD(event,8,unsigned char),down=FIELD(event,9,unsigned char)!=0;
    if (code>=112) return 0;
    if (owned_buttons[code]) {
        if (!down) { owned_buttons[code]=0; atomic_fetch_sub(&held_count,1); }
        return 1;
    }
    music_ui_tick();
    if(key_page==3)return code==0x31?0:1;
    if (!down) return 0;
    /* Key/Scale, Mod Settings, Mod Off question, error page: a screen/mode
     * button (Sample, Seq, Main...) leaves the page and keeps its stock
     * action. Page keys, encoder, Shift, transport, Tap, Knob FX stay. */
    if((key_page==1||key_page==2||key_page==4||key_page==5||key_page==6)&&visible(project)&&
       code!=0x0c&&code!=0x0d&&code!=0x0e&&code!=0x6f&&code!=0x31&&code!=0x51&&code!=0x52&&code!=0x50&&code!=0x35&&code!=0x00&&
       !(key_page==5&&palette_edit&&!palette_naming&&(code==0x23||code==0x36||code==0x37))){
        /* +/- have no action on Project subpages. Keep both edges away from
         * the native menu beneath the subpage. */
        if(code==0x36||code==0x37){
            owned_buttons[code]=1;atomic_fetch_add(&held_count,1);return 1;
        }
        key_page=0;mod_reset_confirm=mod_edit=palette_edit=0;repaint(project);music_ui_tick();report("PAGE_LEFT_BY_SCREEN_BUTTON");return 0;
    }
    if(key_page==4&&visible(project)){
        if(code==0x31)return 0;
        if(code==0x0c){key_page=0;repaint(project);music_ui_tick();}
        else if(code==0x0e){key_page=3;exit_presented=exit_started=0;atomic_store(&exit_blocked,1);repaint(project);}
        return 1;
    }
    /* Only the pitch keyboard owns octave keys. Keep Chop banks, Shift
     * history and all project dialogs on their original routes. */
    if((code==0x36||code==0x37)&&!key_page&&visible(sample)&&!shifted(sample,0)
#ifdef MPC_PAD_EQ
       &&!eq_page
#endif
       &&music_lighting_levels_state){
        unsigned enabled,mode,origin;
        char name[MUSIC_NAME_BYTES];struct music_sample cfg;
        if(music_lighting_levels_state(&enabled,&mode,&origin)&&enabled&&mode==1&&settings(name,&cfg)){
            int dir=owned_buttons[code==0x36?0x37:0x36]?0:code==0x36?1:-1;
            int scale=(int)((music_light_snapshot(&cfg,0)>>24)&7);
            int next=music_octave_step(cfg.transpose,dir,cfg.mode==MUSIC_DEGREES&&cfg.root>=0,scale);
            if(next!=cfg.transpose&&music_set_sample(name,MUSIC_TRANSPOSE,next))note_native_tick();
            owned_buttons[code]=1;atomic_fetch_add(&held_count,1);repaint(sample);return 1;
        }
    }
    /* Note Repeat's B buttons must never open underlying Sample pages. */
    if(music_ui_repeat_active())return 0;
    if(key_page==5&&palette_edit&&!palette_naming&&(code==0x23||code==0x36||code==0x37)){
        if(down){palette_bank_step(code==0x37||(code==0x23&&atomic_load(&global_shift))?-1:1);owned_buttons[code]=1;atomic_fetch_add(&held_count,1);}
        palette_publish();repaint(project);return 1;
    }
    if(code==0x51||code==0x52)return 0;
    if(code==0x0e&&visible(sample)&&shifted(sample,0)&&!key_page){
        if(workflow_mono_open(sample)){
            return 1; /* The new workflow owns the matching B3 release. */
        }
    }
#ifdef MPC_PAD_EQ
    if(visible(sample)&&!key_page){
        if(eq_page&&(code==0x0c||code==0x0d||code==0x0e)){eq_close();repaint(sample);music_ui_tick();return 0;}
        if(!eq_page&&code==0x0e&&!shifted(sample,0)&&FIELD(sample,0xe50+0x218,int)==1){
            eq_page=1;lights=0;focus=0;owned_buttons[code]=1;atomic_fetch_add(&held_count,1);resample_ui_prime_eq();repaint(sample);music_ui_tick();report("PAD_EQ_OPEN");return 1;
        }
    }
#endif
    if(key_page==5&&visible(project)){
        if(developer_open){
            if(code==0x31)return 0;
            if(code==0x6f){developer_tab=developer_tab==2?3:developer_tab==3?0:2;developer_threads_at=0;}
            else if(code==0x0c)developer_open=0;
            else if(code==0x0d)developer_tab=0;
            else if(code==0x0e)developer_tab=1;
            owned_buttons[code]=1;atomic_fetch_add(&held_count,1);repaint(project);return 1;
        }
        if(code==0x6f&&mod_tab==MOD_DIAG_TAB){
            if(!mod_row){developer_open=1;developer_tab=0;developer_sample_at=0;memset(&developer_metrics,0,sizeof developer_metrics);}
            else if(mod_row==1){lighting_save_error=!music_set_status_overlay(!music_status_overlay());if(transport_display)repaint(transport_display);}
            else lighting_save_error=!music_set_app_trace(!music_app_trace());
            owned_buttons[code]=1;atomic_fetch_add(&held_count,1);repaint(project);return 1;
        }

        if(code==0x31)return 0;
        if(palette_edit){
            struct music_palette_edit *draft=&palette_drafts[palette_index];
            if(palette_naming){
                if(code==0x0c){palette_naming=0;++palette_ticket;}
                else if(code==0x0d)phone_delete(&palette_input,!palette_input.enabled&&palette_input.cursor<palette_input.length);
                else if(code==0x6f)phone_move(&palette_input,1);
                else if(code==0x0e){
                    char name[MUSIC_COLOUR_NAME_BYTES];
                    phone_commit(&palette_input);
                    if(phone_utf8(&palette_input,name,sizeof(name))){
                        snprintf(draft->name,sizeof(draft->name),"%s",name);
                        draft->reset=0;palette_changes|=1u<<palette_index;
                        palette_naming=0;++palette_ticket;
                    }
                }
            }else if(code==0x0c){
                palette_edit=0;lighting_save_error=0;
            }else if(code==0x0d&&music_ui_shift_active()){
                draft->rgb=music_palette_default_rgb(palette_index);
                draft->reset=1;palette_changes|=1u<<palette_index;lighting_save_error=0;
            }else if(code==0x0d){
                phone_init(&palette_input,MUSIC_COLOUR_NAME_BYTES-1);
                const char *name=music_palette_present(palette_index)||strcmp(draft->name,music_palette_name(palette_index))?draft->name:"";
                if(phone_sync(&palette_input,name,0)){palette_naming=1;++palette_ticket;}
            }else if(code==0x0e){
                if(palette_changes){
                    int saved=music_palette_apply(palette_drafts,palette_changes);
                    if(saved)palette_load(palette_index);
                    else lighting_save_error=1;
                }
            }
            palette_publish();repaint(project);
        }
        else if(!mod_reset_confirm&&music_pad_lighting_mode()&&((code==0x6f&&palette_row(mod_row))||
                (mod_tab==2&&code==0x0d&&music_ui_shift_active()))){
            palette_edit=1;palette_naming=0;++palette_ticket;
            palette_load(mod_row<mod_rows()?colour_row_slot(mod_row):0);
            palette_publish();repaint(project);
        }
        else if(mod_reset_confirm){
            if(code==0x0c)mod_reset_confirm=0;
            else if(code==0x0e){lighting_save_error=!(mod_tab==MOD_LAYOUT_TAB?music_layout_colours_reset():music_mod_restore_recommended(mod_tab));mod_reset_confirm=0;}
            repaint(project);
        }
        else if(code==0x0c){if(mod_edit)mod_edit=0;else key_page=0;repaint(project);music_ui_tick();}
        else if(code==0x0d||code==0x0e){mod_switch_tab(code==0x0e);repaint(project);}
        else if(code==0x6f&&mod_tab!=MOD_ABOUT_TAB){if(mod_row==mod_rows()){mod_reset_confirm=1;mod_edit=0;}else if(!row_disabled(mod_row))mod_edit=!mod_edit;repaint(project);}
        owned_buttons[code]=1;atomic_fetch_add(&held_count,1);return 1;
    }
    if(key_page==7&&visible(project)){
        if(code==0x31)return 0;
        if(code==0x0c){key_page=0;exit_usb=0;repaint(project);music_ui_tick();}
        else if(code==0x0e){
            key_page=3;exit_presented=exit_started=0;exit_error[0]=0;
            atomic_store(&usb_stop_pending,1);atomic_store(&exit_blocked,1);atomic_store(&usb_transfer_confirmed,1);repaint(project);
        }
        owned_buttons[code]=1;atomic_fetch_add(&held_count,1);return 1;
    }
    if(key_page==6&&visible(project)){
        if(code==0x31)return 0;
        if(code==0x0c){key_page=0;repaint(project);music_ui_tick();}
        else if(code==0x6f||code==0x0e){lighting_save_error=!mirror_set(!mirror_enabled());repaint(project);}
        owned_buttons[code]=1;atomic_fetch_add(&held_count,1);return 1;
    }
    if(key_page==2&&visible(project)){
        if(code==0x31)return 0;
        if(code==0x0c){key_page=0;repaint(project);music_ui_tick();report("MOD_OFF_CANCEL");}
        else if(code==0x0e){
            key_page=3;exit_presented=exit_started=0;exit_error[0]=0;
            atomic_store(&exit_blocked,1);repaint(project);report("MOD_OFF_SAVE_COPY_REQUESTED");
        }
        owned_buttons[code]=1;atomic_fetch_add(&held_count,1);return 1;
    }
    if (atomic_load(&custom) && code==0x6f) {
        int shift=shifted(key_page ? project : sample,key_page);
        int count=3;
        if (!key_page && shift
#ifdef MPC_PAD_EQ
            && !eq_page
#endif
        ) {
            char name[MUSIC_NAME_BYTES]; struct music_sample s;
            if (!settings(name,&s) || s.mode==MUSIC_MONO) count=1;
        }
        focus=(focus+(shift ? count-1 : 1))%count;
        owned_buttons[code]=1; atomic_fetch_add(&held_count,1);
        repaint(key_page ? project : sample);
        report(shift ? "FOCUS_PREVIOUS" : "FOCUS_NEXT");
        return 1;
    }
    if (key_page && visible(project)) {
        if (code==0x31) return 0; /* native Shift remains a real modifier */
        if (key_page==1&&code==0x0c) { /* Cancel: restore Key / Scale / Tempo */
            music_set_key(key_snap_tonic,key_snap_scale);
            float bpm;void *controller=project_tempo(&bpm);
            if(key_snap_tempo&&controller&&bpm!=key_snap_bpm)FN(0x1956f00,void(*)(void*,float))(controller,key_snap_bpm);
            key_page=0; repaint(project); music_ui_tick(); report("PROJECT_KEY_CANCELLED");
        }
        else if (key_page==1&&code==0x0e) { key_page=0; repaint(project); music_ui_tick(); report("PROJECT_KEY_APPLIED"); }
        else if (code==0x0c) { key_page=0; repaint(project); music_ui_tick(); }
        owned_buttons[code]=1; atomic_fetch_add(&held_count,1); return 1;
    }
    if (!visible(sample)) return 0;
    if (lights && code!=0x31 && code!=0x0d) {
        if (code==0x0c || code==0x0e) { lights=0; repaint(sample); music_ui_tick(); return 0; }
        /* Screen and transport buttons keep their native behaviour. */
        return 0;
    }
    /* Layout/Transpose16 settings remain available with Standard lighting.
     * Pad/Seq identity-colour controls have their own mode guards. */
    if (code!=0x0d || shifted(sample,0)) return 0;
    int index=FIELD(sample,0x7f0+0x218,int);
    if (lights) { lights=0; repaint(sample); music_ui_tick(); return 0; }
    if (index!=1) return 0;
    lights=1; focus=0; owned_buttons[code]=1; atomic_fetch_add(&held_count,1); report("LIGHTS_PAGE_OPEN");
    repaint(sample); music_ui_tick(); return 1;
}
