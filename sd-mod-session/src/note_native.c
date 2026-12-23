#define _GNU_SOURCE
#include "shift_badge.h"
#include "note_native.h"
#include "music_settings.h"
extern int music_pad_colour_locked(void) __attribute__((weak));
#define COLOUR_LOCKED() (music_pad_colour_locked&&music_pad_colour_locked())
#include "music_ui.h"
#include "music_lighting.h"
#include <math.h>
#ifdef MPC_MIXER_LIVE
int mixer_phone_pad_output(unsigned sound);
int mixer_phone_set_pad_output(unsigned sound,unsigned output);
#endif
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

/* Sample names are the native project sample-pool reference keys. The project
 * archive restores the per-project map. No cross-project filename registry. */
static uintptr_t base;
static void *root, *slider;
static _Atomic(uintptr_t) identity;
static _Atomic unsigned destroyed, active;
static _Atomic unsigned requested_shift, focused_k1,repeat_held;
static _Atomic unsigned trim_active,focused_trim,mix_track_active,focused_track;
static unsigned colour_push_owned;
static void give_back_knob_focus(void);
static int original_note = -1, previous_shift = -1, selection_valid;
static int selected_tuning;
static char selected_pad[16], selected_sample[513];
static int performance_source=-1;
extern int song_ui_active(void) __attribute__((weak));
#pragma weak music_lighting_source_select
static unsigned log_count;
static uint64_t selection_generation;
#define FN(off,type) ((type)(base+(off)))
#define FIELD(p,off,type) (*(type *)((char *)(p)+(off)))
#define SAMPLE_VPTR 0x6e212a0
#define SLIDER_VPTR 0x706e5d0
#define SEMI_OFFSET 0x60b8
extern void step_layer_sample(void*,unsigned,uintptr_t*,uintptr_t);
static const char *notes[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};

static void log_note(const char *s)
{
    if (log_count++ < 24) fprintf(stderr,"SAMPLE_NOTE %s\n",s);
}

void note_native_init(uintptr_t b) { base=b; }
int note_native_active(void) { return (int)(atomic_load(&active)||atomic_load(&trim_active)); }
void note_native_button_requested(unsigned code,unsigned down)
{
    if (code==0x31) atomic_store(&requested_shift,!!down);
    if (code==0x0b) atomic_store(&repeat_held,!!down);
}
int note_native_owns(unsigned cc)
{
    if (atomic_load(&repeat_held)) return 0;
    if (!atomic_load(&requested_shift))
        return atomic_load(&trim_active) && (cc==0x11 || (cc==0x64 && atomic_load(&focused_trim)));
    if (cc==0x10 && atomic_load(&mix_track_active)) return 1; /* Shift+K1 Mix: Pad Track */
    if (cc==0x64 && atomic_load(&mix_track_active) && atomic_load(&focused_track)) return 1;
    return atomic_load(&active) && (cc==0x10 || (cc==0x64 && atomic_load(&focused_k1)));
}
void note_native_destroyed(void *p)
{
    if ((uintptr_t)p == atomic_load(&identity)) {
        atomic_store(&active,0);
        atomic_store(&identity,0);
        atomic_store(&destroyed,1);
    }
}

static void forget(void)
{
    atomic_store(&active,0); atomic_store(&identity,0);
    atomic_store(&requested_shift,0); atomic_store(&focused_k1,0); atomic_store(&trim_active,0); atomic_store(&focused_trim,0); atomic_store(&mix_track_active,0);
    root=0; slider=0; original_note=-1; previous_shift=-1;
    selection_valid=0; selected_pad[0]=0; selected_sample[0]=0;
    selection_generation=0;
}

static int showing(void)
{
    if (atomic_exchange(&destroyed,0)) forget();
    if (!music_ui_chords_available() || atomic_load(&repeat_held) || !root || !slider || FIELD(root,0,uintptr_t)!=base+SAMPLE_VPTR
        || FIELD(slider,0,uintptr_t)!=base+SLIDER_VPTR) return 0;
    return FN(0x112fd50,int(*)(void*))(slider)
        && !FN(0x112f6b0,int(*)(void*))(slider);
}

/* Mix has an empty K2 without Shift. Pad Colour fills that slot; the native
 * Shift+K2 Kit Volume control and K1 Volume keep their own handlers. */
/* Mix page K1 "Volume" (SampleScreen+0x4638, the Mix anchor in ui-audit). */
#define MIX_VOLUME_OFFSET 0x4638
static void *volume_slider_here(void)
{
    if (!root || FIELD(root,0,uintptr_t)!=base+SAMPLE_VPTR) return NULL;
    void *s=(char*)root+MIX_VOLUME_OFFSET;
    return FIELD(s,0,uintptr_t)==base+SLIDER_VPTR ? s : NULL;
}
static void *trim_slider(void){ return volume_slider_here(); }
/* Mix is up when the B1 top control (Sample+0x190) is a sub-tab switch
 * (+0x21c == 2) with index 1 (+0x218: 0 Trim, 1 Mix, 2 Amp Env), and the
 * Sample screen itself is showing. */
static int trim_showing(void)
{
    /* Project is an overlay: native Sample children can still be showing
     * underneath it. Its encoder press belongs to the top-level menu. */
    if (!music_ui_chords_available() || !music_pad_lighting_mode() || !root || FIELD(root,0,uintptr_t)!=base+SAMPLE_VPTR || atomic_load(&repeat_held)) return 0;
    void *b1=(char*)root+0x190;
    return FIELD(b1,0x21c,int)==2 && FIELD(b1,0x218,int)==1
        && FN(0x112fd50,int(*)(void*))(root) && !FN(0x112f6b0,int(*)(void*))(root);
}
/* Native Mix Shift layer shows only K2 Kit Volume and hides K1 Volume and
 * K3 Pan, so Shift+Encoder (backwards) had a single stop. Keep both native
 * sliders shown while Shift is held, as on Amp Env where Shift replaces K2
 * only. Component::setVisible is vtable slot 12 (0x1172670, same in Slider
 * and SampleScreen vtables). Flags+0xa8 bit1 is JUCE visibleFlag. Only
 * exact native sliders at the two Mix offsets are touched; on Shift release
 * the native layer restores its own state. */
#define MIX_PAN_OFFSET 0x4988
static int mix_showing(void)
{
    if (!music_ui_chords_available() || !root || FIELD(root,0,uintptr_t)!=base+SAMPLE_VPTR || atomic_load(&repeat_held)) return 0;
    void *b1=(char*)root+0x190;
    return FIELD(b1,0x21c,int)==2 && FIELD(b1,0x218,int)==1
        && FN(0x112fd50,int(*)(void*))(root) && !FN(0x112f6b0,int(*)(void*))(root);
}
static int shifted(void);
void note_native_mix_shift_tick(void)
{
    static unsigned reports;
#ifdef MPC_MIXER_LIVE
    /* Shift+K1 on Mix is the Pad's Mixer Track: repaint when Shift changes. */
    {static int last=-1;int now=mix_showing()&&shifted();if(now!=last){last=now;if(root)FN(0x1149880,void(*)(void*,uint64_t,uint64_t))(root,0,FIELD(root,0x28,uint64_t));}}
#endif
    if (!mix_showing() || !shifted()) return;
    const unsigned offsets[2]={MIX_VOLUME_OFFSET,MIX_PAN_OFFSET};
#ifdef MPC_MIXER_LIVE
    for (unsigned i=1;i<2;++i) { /* K1 slot is the Track cell */
#else
    for (unsigned i=0;i<2;++i) {
#endif
        void *c=(char*)root+offsets[i];
        if (FIELD(c,0,uintptr_t)!=base+SLIDER_VPTR || (FIELD(c,0xa8,unsigned)&2u)) continue;
        FN(0x1172670,void(*)(void*,int))(c,1);
        if (reports++<8) fprintf(stderr,"MIX_SHIFT_KEEP %s\n",i?"pan":"volume");
    }
}
static void trim_repaint(void)
{
    if (root) FN(0x1149880,void(*)(void*,uint64_t,uint64_t))(root,0,FIELD(root,0x28,uint64_t));
}
static int shifted(void)
{
    /* Pinned native binding at 0x166da40 links this exact BooleanProperty
     * to shiftIndicator. Read the controller property, not a delayed image. */
    void *controller=FIELD(root,0x108,void*);
    return controller && __atomic_load_n((unsigned char*)controller+0x2250+0x50,
                                         __ATOMIC_ACQUIRE)!=0;
}

static void *selection_instrument(unsigned *pad)
{
    void *things=note_native_context();
    void *program=things?FIELD(things,0xb8,void*):NULL;
    if(!program)return NULL;
    unsigned enabled,mode,origin;
    music_lighting_levels_state(&enabled,&mode,&origin);
    int index=(int)FIELD(things,0x5f8,unsigned);
    void *instrument;
    if(performance_source>=0&&song_ui_active&&song_ui_active()){index=performance_source;instrument=FN(0x286bbe0,void*(*)(void*,int))(program,index);}
    else if(enabled){
        instrument=FIELD(things,0x668,void*);
        index=instrument?FN(0x286bc20,int(*)(void*,void*))(program,instrument):-1;
    }else instrument=index>=0&&index<128?FN(0x286bbe0,void*(*)(void*,int))(program,index):NULL;
    if(index<0||index>=128)return NULL;
    *pad=(unsigned)index;
    return instrument;
}

static int selection(void)
{
    char pad[16]={0}, sample[513]={0};unsigned index=128;
    void *instrument=selection_instrument(&index);
    selected_tuning=0;
    if(index<128)snprintf(pad,sizeof(pad),"%c%02u",'A'+index/16,index%16+1);
    /* Hidden Sample labels/sliders do not follow pad changes in Compressor.
     * Resolve the same instrument/layer as the native 16 Levels processor. */
    if(instrument&&FIELD(instrument,0x22e8,void*)){
        uintptr_t value[2]={0};
        step_layer_sample(instrument,0,value,base+0x2803b90);
        if(value[0]){
            const char *name=FIELD((void*)value[0],0xa8,const char*);
            size_t n=name?strnlen(name,sizeof(sample)):0;
            if(n&&n<sizeof(sample)){
                memcpy(sample,name,n+1);
                void *layer=FIELD(instrument,0x22e8,void*);
                selected_tuning=FIELD(instrument,0xb98,int8_t)+FIELD(layer,0x60,int8_t);
            }
        }
        if(value[1])FN(0x123bca0,void(*)(void*))((void*)value[1]);
    }
    int ok=index<128&&sample[0];
    uint64_t generation=music_generation();
    if (strcmp(pad,selected_pad) || strcmp(sample,selected_sample) || selection_generation!=generation) {
        struct music_sample settings={0};
        music_get_sample(sample,&settings);
        original_note=ok ? settings.root : -1;
        memcpy(selected_pad,pad,strlen(pad)+1);
        memcpy(selected_sample,sample,strlen(sample)+1);
        selection_generation=generation;
        log_note("SELECTION_SETTINGS_RESTORED project_sample_key");
    }
    selection_valid=ok;
    return ok;
}

void note_native_observe_root(void *p)
{
    if (atomic_exchange(&destroyed,0)) forget();
    if (!p || FIELD(p,0,uintptr_t)!=base+SAMPLE_VPTR) return;
    if (root!=p) {
        forget(); root=p; slider=(char*)p+SEMI_OFFSET;
        atomic_store(&identity,(uintptr_t)p);
        log_note("TUNE_READY r12 project_sample_settings");
    }
}

int note_native_current(char *name,size_t size)
{
    if (atomic_exchange(&destroyed,0)) forget();
    if (!root || FIELD(root,0,uintptr_t)!=base+SAMPLE_VPTR || !selection()) return 0;
    size_t n=strlen(selected_sample);
    if (n>=size) return 0;
    memcpy(name,selected_sample,n+1); return 1;
}

int note_native_pad_index(unsigned*out){
    if(atomic_exchange(&destroyed,0))forget();
    if(!out)return 0;
    unsigned pad=128;selection_instrument(&pad);
    if(pad>=128)return 0;
    *out=pad;return 1;
}
int note_native_performance_source(int pad){
 if(pad< -1||pad>=128)return 0;
 if(pad>=0){void*t=note_native_context();void*p=t?FIELD(t,0xb8,void*):NULL;
  void*i=p?FN(0x286bbe0,void*(*)(void*,int))(p,pad):NULL;
  if(!i||!FIELD(i,0x22e8,void*))return 0;
  if(!music_lighting_source_select||!music_lighting_source_select((unsigned)pad))return 0;
 }
 performance_source=pad;selection_generation=UINT64_MAX;return 1;
}
unsigned note_native_chop_count(void){
 unsigned pad=128;void *instrument=selection_instrument(&pad);
 if(!instrument||!FIELD(instrument,0x22e8,void*)||FIELD(instrument,0x22e8,void*)==FIELD(instrument,0x22f0,void*))return 0;
 uintptr_t sample[2]={0};step_layer_sample(instrument,0,sample,base+0x2803b90);unsigned count=0;
 if(sample[0]&&FIELD((void*)sample[0],0x130,void*)){
  void*s=FN(0x2941ff0,void*(*)(void*))((void*)sample[0]);
  uintptr_t a=FIELD(s,0x60,uintptr_t),b=FIELD(s,0x68,uintptr_t);
  if(a&&b>=a&&(b-a)%8==0&&b-a<=128*8)count=(unsigned)((b-a)/8);
 }
 if(sample[1])FN(0x123bca0,void(*)(void*))((void*)sample[1]);
 return count;
}
void *note_native_context(void)
{
    if (atomic_exchange(&destroyed,0)) forget();
    /* Constructor 16737b8..7e8: CurrentThings at SampleScreen+148.
     * Consumed immediately by the UI Timer; no pointer retained. */
    return root && FIELD(root,0,uintptr_t)==base+SAMPLE_VPTR ? FIELD(root,0x148,void*) : NULL;
}
int note_native_request_poly(void)
{
    void *things=note_native_context();
    void *instrument=things?FIELD(things,0x668,void*):NULL;
    if (!instrument) return 0;
    if (FIELD(instrument,0x1690,int)==0) return 1;
    /* Native binding 166dd64: SamplePadControls+928 is the unsigned Play
     * property. 1671830 (the knob's float listener) calls this same command.
     * The widget's +170 is an intrusive observer list, NOT a JUCE Value. */
    void *controls=FIELD(root,0x178,void*);
    if (!controls) return 0;
    void *property=(char*)controls+0x928;
    if (!FIELD(property,0x88,void*) || !FIELD(property,0x78,uintptr_t)
        || !FIELD(property,0x80,uintptr_t) || !FIELD(property,0x38,void*)) return 0;
    const unsigned value=0;
    FN(0x1671650,void(*)(void*,const unsigned*))(property,&value);
    log_note("CHORDS_POLY_REQUEST native_unsigned_Play_command");
    return 2;
}

int note_native_sample_shown(void)
{
    return note_native_context() && FN(0x112fd50,int(*)(void*))(root);
}
int note_native_sample_visible(void)
{
    return note_native_context() && FN(0x112fd50,int(*)(void*))(root)
        && !FN(0x112f6b0,int(*)(void*))(root);
}
void note_native_repaint_sample_region(unsigned x,unsigned y,unsigned w,unsigned h)
{
    if(root && !atomic_load(&destroyed) && FIELD(root,0,uintptr_t)==base+SAMPLE_VPTR)
        FN(0x1149880,void(*)(void*,uint64_t,uint64_t))(root,x|((uint64_t)y<<32),w|((uint64_t)h<<32));
}
void note_native_repaint_sample(void){if(root&&FIELD(root,0,uintptr_t)==base+SAMPLE_VPTR)
 FN(0x1149880,void(*)(void*,uint64_t,uint64_t))(root,0,FIELD(root,0x28,uint64_t));}
static void repaint(void)
{
    if (slider) FN(0x1149880,void(*)(void*,uint64_t,uint64_t))
        (slider,0,FIELD(slider,0x28,uint64_t));
}

#ifdef MPC_MIXER_LIVE
static void give_back_track_focus(void);
#endif
int note_native_tick(void)
{
    int visible=showing();
    if (!root || !slider || FIELD(root,0,uintptr_t)!=base+SAMPLE_VPTR) {
        atomic_store(&active,0); atomic_store(&mix_track_active,0); music_publish(NULL,0); return 0;
    }
    int shift=shifted(), before=original_note, was_valid=selection_valid;
    atomic_store(&requested_shift,(unsigned)shift);
    atomic_store(&focused_k1,FIELD((void*)(base+0x723cde0),0,uintptr_t)
                              ==(uintptr_t)slider+0x1d8);
    {
        void *s=trim_slider();
        atomic_store(&trim_active,(unsigned)trim_showing());
#ifdef MPC_MIXER_LIVE
        atomic_store(&mix_track_active,(unsigned)mix_showing());
        if (atomic_load(&focused_track) && (!mix_showing() || !shift)) { give_back_track_focus(); trim_repaint(); }
#endif
        (void)s;
        /* A native knob movement can replace our focus before the next tick. */
        if ((!atomic_load(&trim_active) || shift || FIELD((void*)(base+0x723cde0),0,uintptr_t)) && atomic_load(&focused_trim)) { give_back_knob_focus(); trim_repaint(); }
        static int trim_shift=-1;
        if (atomic_load(&trim_active) && shift!=trim_shift) trim_repaint();
        trim_shift=shift;
    }
    selection();
    if (selection_valid) {
        struct music_sample settings;
        music_get_sample(selected_sample,&settings);
        int semi=selected_tuning;
        if (semi>= -96 && semi<=96) music_publish(&settings,semi);
        else music_publish(NULL,0);
    } else music_publish(NULL,0);
    if (shift!=previous_shift || original_note!=before || was_valid!=selection_valid) {
        previous_shift=shift; repaint();
    }
    atomic_store(&active,(unsigned)visible);
    return 1; /* Observe the bound selected sample while other screens show. */
}

/* Insert Pad Colour between native Mix Volume and Pan in the encoder cycle.
 * A physical K2 movement selects it directly. Shift hands K2 back to Kit Volume. */
/* The native knob focus (the pointer at base+0x723cde0, which the K panel
 * compares to paint its amber frame) is cleared while Pad Colour holds the
 * focus, so Kit Volume does not stay framed, and restored afterwards. A null
 * focus is the native state before the first encoder push on a page. */
static uintptr_t saved_knob_focus;
static void take_knob_focus(void)
{
    uintptr_t *focus=(uintptr_t*)(base+0x723cde0);
    saved_knob_focus=*focus; *focus=0;
    atomic_store(&focused_trim,1);
}
static void give_back_knob_focus(void)
{
    uintptr_t *focus=(uintptr_t*)(base+0x723cde0);
    if (atomic_exchange(&focused_trim,0) && *focus==0) *focus=saved_knob_focus;
    saved_knob_focus=0;
}
#ifdef MPC_MIXER_LIVE
/* Shift on Mix: the encoder cycle is Track (K1 cell) -> Kit Volume -> Pan.
 * The Track cell holds the focus like Pad Colour: native focus cleared while
 * it is ours, restored when the cycle moves on or Shift is released. */
static uintptr_t saved_track_focus;
static void take_track_focus(void)
{
    uintptr_t *focus=(uintptr_t*)(base+0x723cde0);
    if(atomic_exchange(&focused_track,1))return;
    saved_track_focus=*focus;*focus=0;
}
static void give_back_track_focus(void)
{
    uintptr_t *focus=(uintptr_t*)(base+0x723cde0);
    if(atomic_exchange(&focused_track,0)&&*focus==0)*focus=saved_track_focus;
    saved_track_focus=0;
}
static unsigned track_push_owned;
#endif
int note_native_button(void *event)
{
    unsigned code=FIELD(event,8,unsigned char),down=FIELD(event,9,unsigned char)!=0;
    if(code==0x6f && !down && colour_push_owned){colour_push_owned=0;return 1;}
#ifdef MPC_MIXER_LIVE
    if(code==0x6f && !down && track_push_owned){track_push_owned=0;return 1;}
#endif
    if (!root || FIELD(root,0,uintptr_t)!=base+SAMPLE_VPTR) return 0;
#ifdef MPC_MIXER_LIVE
    if(code==0x31 && !down && atomic_load(&focused_track)){ give_back_track_focus(); trim_repaint(); }
    if(code==0x6f && down && mix_showing() && shifted()){
        void *pan=(char*)root+MIX_PAN_OFFSET;
        if(atomic_load(&focused_track)){
            /* Track -> Kit Volume: hand the press to native from Pan, whose
             * next stop is Kit Volume. */
            give_back_track_focus();
            if(FIELD(pan,0,uintptr_t)==base+SLIDER_VPTR)FIELD((void*)(base+0x723cde0),0,uintptr_t)=(uintptr_t)pan+0x1d8;
            trim_repaint();return 0;
        }
        uintptr_t focus=FIELD((void*)(base+0x723cde0),0,uintptr_t);
        if(!focus || (FIELD(pan,0,uintptr_t)==base+SLIDER_VPTR && focus==(uintptr_t)pan+0x1d8)){
            take_track_focus();track_push_owned=1;trim_repaint();return 1;
        }
        return 0;
    }
#endif
    if(code==0x31 && down && atomic_load(&focused_trim)) { give_back_knob_focus(); trim_repaint(); }
    if(code!=0x6f || !down || !trim_showing() || shifted()) return 0;
    void *volume=trim_slider();
    if(atomic_load(&focused_trim)){
        give_back_knob_focus();
        /* Physical K2 can enter Colour from Pan, Kit Volume or no focus.
         * Resume before Pan, not from whichever native control preceded K2. */
        if(volume)FIELD((void*)(base+0x723cde0),0,uintptr_t)=(uintptr_t)volume+0x1d8;
        trim_repaint();return 0;
    }
    if(volume && FIELD((void*)(base+0x723cde0),0,uintptr_t)==(uintptr_t)volume+0x1d8){
        take_knob_focus();colour_push_owned=1;trim_repaint();return 1;
    }
    return 0;
}
int note_native_control(void *event)
{
    unsigned cc=FIELD(event,8,unsigned char), value=FIELD(event,9,unsigned char);
    if (root && FIELD(root,0,uintptr_t)==base+SAMPLE_VPTR && trim_showing() && !shifted()) {
        if(cc==0x10 || cc==0x12){if(atomic_load(&focused_trim))give_back_knob_focus();return 0;}
        if(cc!=0x11 && cc!=0x64)return 0;
        void *s=trim_slider();
        (void)s;
        if (cc==0x64 && !atomic_load(&focused_trim)) return 0;
        unsigned pad;
        if (!note_native_pad_index(&pad)) return 1;
        if (COLOUR_LOCKED()) return 1; /* Track colour source: Pad Colour is not editable */
        int current=(int)music_identity_index((unsigned)music_pad_colour(pad)),next;
        int choices=(int)music_identity_count();
        if (cc==0x11) { if(!atomic_load(&focused_trim))take_knob_focus(); next=(int)((value&127)*choices/128); }
        else {
            int step=value>64 ? (int)value-128 : (int)value;
            next=current+step;
            if (next<0) next=0;
            if (next>=choices) next=choices-1;
        }
        if (next!=current && music_set_pad_colour(pad,music_identity_choice((unsigned)next))) { trim_repaint(); log_note("PAD_COLOUR_CHANGED project_setting"); }
        return 1;
    }
#ifdef MPC_MIXER_LIVE
    if (root && FIELD(root,0,uintptr_t)==base+SAMPLE_VPTR && mix_showing() && shifted() && cc==0x10) {
        /* Shift+K1 on Mix: Output of the selected Pad, Master or Track A-H. */
        unsigned pad;
        if (!note_native_pad_index(&pad)) return 1;
        int current=mixer_phone_pad_output(pad);
        if (current<0) return 1;
        int next=(int)((value&127)*9/128);
        take_track_focus();
        if (next!=current && mixer_phone_set_pad_output(pad,(unsigned)next)) log_note("PAD_TRACK_CHANGED mixer_output");
        trim_repaint();
        return 1;
    }
    if (root && FIELD(root,0,uintptr_t)==base+SAMPLE_VPTR && mix_showing() && shifted() && cc==0x64 && atomic_load(&focused_track)) {
        unsigned pad;
        if (!note_native_pad_index(&pad)) return 1;
        int current=mixer_phone_pad_output(pad);
        if (current<0) return 1;
        int step=value>64 ? (int)value-128 : (int)value,next=current+step;
        if (next<0) next=0;
        if (next>8) next=8;
        if (next!=current && mixer_phone_set_pad_output(pad,(unsigned)next)) { trim_repaint(); log_note("PAD_TRACK_CHANGED mixer_output"); }
        return 1;
    }
#endif
    if (!showing() || !shifted()) return 0;
    if (cc!=0x10 && cc!=0x64) return 0;
    /* Encoder belongs to Original note only while the same K1 is focused. */
    if (cc==0x64 && FIELD((void*)(base+0x723cde0),0,uintptr_t)
        != (uintptr_t)slider+0x1d8) return 0;
    if (!selection() || !FN(0x10f98d0,int(*)(void*))(slider)) return 1;
    int next;
    if (cc==0x10) next=(int)((value&127)*13/128)-1;
    else {
        int step=value>64 ? (int)value-128 : (int)value;
        next=original_note+step;
        if (next< -1) next=-1;
        if (next>11) next=11;
    }
    if (next!=original_note) {
        if (music_set_sample(selected_sample,MUSIC_ROOT,next)) {
            original_note=next; repaint(); log_note("ROOT_CHANGED pitch_untouched project_setting");
        }
    }
    return 1;
}
int note_native_reset_knob(unsigned column,unsigned shift){
 if(column>2||!root)return 0;
#ifdef MPC_MIXER_LIVE
 if(shift&&column==0&&mix_showing()){unsigned pad;if(note_native_pad_index(&pad))mixer_phone_set_pad_output(pad,0);trim_repaint();return 1;}
#endif
 if(!shift&&column==1&&trim_showing()&&music_pad_lighting_mode()){
  unsigned pad;if(note_native_pad_index(&pad)&&!COLOUR_LOCKED())music_set_pad_colour(pad,0);
  trim_repaint();return 1;
 }
 if(shift&&column==0&&showing()){
  char name[MUSIC_NAME_BYTES];if(note_native_current(name,sizeof(name)))music_set_sample(name,MUSIC_ROOT,-1);
  note_native_tick();trim_repaint();return 1;
 }
 return 0;
}

static void colour(void *g,uint32_t c) { FN(0x102d5e0,void(*)(void*,uint32_t))(g,c); }
static void rect(void *g,int x,int y,int w,int h)
{ FN(0x102e000,void(*)(void*,int,int,int,int))(g,x,y,w,h); }
static void text(void *g,const char *s,int x,int y,int w,int h,float height)
{
    uint64_t string=0,font=0;
    FN(0xf535c0,void(*)(uint64_t*,const char*))(&string,s);
    FN(0x1082810,void(*)(uint64_t*,int,float))(&font,0,height);
    FN(0x102dca0,void(*)(void*,const uint64_t*))(g,&font);
    FN(0x10817b0,void(*)(void*,const uint64_t*,int,int,int,int,int,int,float))
        (g,&string,x,y,w,h,0x24,1,0.75f);
    FN(0x1070d60,void(*)(uint64_t*))(&font);
    FN(0xf0a290,void(*)(uint64_t*))(&string);
}
static void shift_badge(void *g,int bx,int top,int on)
{
    colour(g,on ? 0xffff4747 : 0xffffffff);
    SHIFT_BADGE_RECTS(rect,g,bx,top);
}

/* Mix K2 without Shift: Pad Colour of the selected pad (Stock = native). */
static void pad_colour_cell(void *g,int ox,int oy,int focused);
/* Pad Colour, K2 block at (ox,oy): the arrow marks the Kit Volume alternative. */
static void pad_colour_cell(void *g,int ox,int oy,int focused)
{
    unsigned pad; int valid=note_native_pad_index(&pad);
    int value=valid ? music_pad_colour(pad) : 0;
    unsigned choice=music_identity_index((unsigned)value);
    int choices=(int)music_identity_count();
    uint32_t ink=!valid ? 0xff707070 : focused ? 0xffffc247 : 0xffffffff;
    colour(g,0xff000000); rect(g,ox,oy,106,38);
    colour(g,ink); text(g,"Pad Colour",ox+7,oy+2,82,12,12.0f);
    shift_badge(g,ox+94,oy+2,0);
    int locked=valid&&COLOUR_LOCKED();
    if(locked)ink=0xff909090;
    uint32_t swatch=0xff000000|(locked?music_pad_rgb(pad):music_identity_rgb(value));

    colour(g,swatch); rect(g,ox+6,oy+18,10,10);
    colour(g,ink); text(g,locked ? "Track" : valid ? music_identity_name((unsigned)value) : "--",ox+18,oy+14,84,18,16.0f);
    for (int i=0;i<choices;++i) {
        int x=i*98/choices, next=(i+1)*98/choices;
        colour(g,(unsigned)i==choice ? ink : 0xff3b3b3b);
        rect(g,ox+4+x,oy+35,next-x-2,2);
    }
    if (focused && valid) { colour(g,ink); rect(g,ox,oy,106,2); rect(g,ox,oy,2,32); rect(g,ox+104,oy,2,32); }
}
/* Sample screen paint: K2 has no native child without Shift on Mix. */
#ifdef MPC_MIXER_LIVE
/* Shift+K1 on Mix, K1 block at (ox,oy): the Pad's Mixer Track. */
static void pad_track_cell(void *g,int ox,int oy,int focused)
{
    unsigned pad; int valid=note_native_pad_index(&pad);
    int output=valid ? mixer_phone_pad_output(pad) : -1;
    uint32_t ink=output<0 ? 0xff707070 : 0xffffffff;
    colour(g,0xff000000); rect(g,ox,oy,106,38);
    colour(g,ink); text(g,"Track",ox+7,oy+2,82,12,12.0f);
    shift_badge(g,ox+94,oy+2,1);
    char value[16];
    if (output<0) snprintf(value,sizeof(value),"--");
    else if (!output) snprintf(value,sizeof(value),"Master");
    else snprintf(value,sizeof(value),"Track %c",'A'+output-1);
    text(g,value,ox+6,oy+14,96,18,16.0f);
    for (int i=0;i<9;++i) {
        int x=i*98/9, next=(i+1)*98/9;
        colour(g,i==output ? ink : 0xff3b3b3b);
        rect(g,ox+4+x,oy+35,next-x-2,2);
    }
    if (focused && output>=0) { colour(g,0xffffc247); rect(g,ox,oy,106,2); rect(g,ox,oy,2,32); rect(g,ox+104,oy,2,32); }
}
#endif
void note_native_sample_overlay(void *p,void *g)
{
    if (!p || p!=root) return;
#ifdef MPC_MIXER_LIVE
    if(mix_showing()){
        if(shifted()){
            pad_track_cell(g,0,198,(int)atomic_load(&focused_track));
            return;
        }
        shift_badge(g,94,200,0);
    }
#endif
    if (!trim_showing() || shifted()) return;
    pad_colour_cell(g,106,198,(int)atomic_load(&focused_trim));
}
int note_native_footer(void *p,void *g)
{
    /* Called only from the guarded mod footer renderer on the UI thread. */
    if (FIELD(p,0,uintptr_t)!=base+SLIDER_VPTR
        || FIELD(p,0x20,int)!=0 || FIELD(p,0x24,int)!=198
        || FIELD(p,0x28,int)!=106 || FIELD(p,0x2c,int)!=38) return 0;
    void *r=p;
    for (unsigned i=0;i<32 && r;++i) {
        if (FIELD(r,0,uintptr_t)==base+SAMPLE_VPTR) break;
        r=FIELD(r,0x18,void*);
    }
    if (r && FIELD(r,0,uintptr_t)==base+SAMPLE_VPTR) {
        note_native_observe_root(r);
    }
    if (!r || FIELD(r,0,uintptr_t)!=base+SAMPLE_VPTR
        || (uintptr_t)p-(uintptr_t)r!=SEMI_OFFSET) return 0;
    note_native_observe_root(r);
    if (!note_native_tick()) return 0;
    int shift=shifted();
    double semi=FN(0x11234b0,double(*)(void*))(p);
    if (!isfinite(semi) || semi< -96 || semi>96) return 0;
    int enabled=FN(0x10f98d0,int(*)(void*))(p) && selection_valid;
    int focused=FIELD((void*)(base+0x723cde0),0,uintptr_t)==(uintptr_t)p+0x1d8;
    uint32_t ink=!enabled ? 0xff707070 : focused ? 0xffffc247 : 0xffffffff;
    char value[40];
    if (shift) snprintf(value,sizeof(value),"%s",original_note<0 ? "--" : notes[original_note]);
    else if (original_note<0) snprintf(value,sizeof(value),"%+.0f",semi);
    else {
        int pitch=(original_note+(int)lround(semi))%12;
        if (pitch<0) pitch+=12;
        snprintf(value,sizeof(value),"%+.0f %s",semi,notes[pitch]);
    }
    colour(g,0xff000000); rect(g,0,0,106,38);
    colour(g,ink); text(g,shift ? "Orig Note" : "Semi Tune",7,2,82,12,12.0f);
    text(g,value,4,14,98,18,16.0f);
    shift_badge(g,94,2,shift);
    colour(g,0xff3b3b3b); rect(g,4,35,98,2);
    colour(g,ink);
    if (shift) {
        for (int i=0;i<13;++i) {
            int x=i*98/13, next=(i+1)*98/13;
            colour(g,i==original_note+1 ? ink : 0xff3b3b3b);
            rect(g,4+x,35,next-x-2,2);
        }
    } else {
        /* Native pinned Semi Tune range at 0x4661ee0 is -24..24. */
        double fraction=(semi+24.0)/48.0;
        if (fraction<0) fraction=0;
        if (fraction>1) fraction=1;
        int width=(int)(fraction*98.0);
        if (width) rect(g,4,35,width,2);
    }
    if (focused && enabled) {
        colour(g,ink); rect(g,0,0,106,2); rect(g,0,0,2,32); rect(g,104,0,2,32);
    }
    return 1;
}
