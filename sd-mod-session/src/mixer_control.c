#include "mixer_control.h"
#include "fx_catalog.h"
#include "external_plugin_runtime.h"
#include "external_plugin_ui.h"
#include "fader_curve.h"
extern unsigned music_mixer_fader_curve(void) __attribute__((weak));
extern unsigned music_levels_k1_octave(void) __attribute__((weak));
extern int chords_ui_enable(int) __attribute__((weak));
extern int chords_active(void) __attribute__((weak));
extern int sample_record_ui_mixer_record(int) __attribute__((weak));
extern const char*sample_record_ui_notice(void) __attribute__((weak));
extern int workflow_synth_input_midi(void) __attribute__((weak));
extern int workflow_synth_record_target(unsigned*) __attribute__((weak));
extern int sample_record_ui_mixer_capturing(void) __attribute__((weak));
extern unsigned music_performance(unsigned,unsigned) __attribute__((weak));
extern int music_set_performance(unsigned,unsigned,unsigned) __attribute__((weak));
static unsigned fader_curve(void){return music_mixer_fader_curve?music_mixer_fader_curve():0;}
#include "phone_input.h"
#include "rear_audio.h"
#ifdef MPC_MULTI_INPUT_STAGE1
#include "source_channel.h"
#include "mixer_surface.h"
#include "source_input.h"
#ifndef MPC_MULTI_INPUT_STAGE2
static unsigned source_id(unsigned page){return source_channel_page(page,rear_setting(0,REAR_MODE)!=REAR_STEREO&&rear_setting(0,REAR_MODE)!=REAR_MIX);}
#endif
#endif
extern unsigned am_synth_param_get(unsigned) __attribute__((weak));
extern unsigned am_synth_record_mode_get(void) __attribute__((weak));
extern unsigned song_ui_arrange_midi_status(unsigned*) __attribute__((weak));
extern int am_synth_record_mode_set(unsigned) __attribute__((weak));
extern unsigned step_native_transport_state(void) __attribute__((weak));
extern void music_global_sync(int) __attribute__((weak));
extern void am_synth_param_set(unsigned,unsigned) __attribute__((weak));
extern void am_synth_note(unsigned,unsigned,int) __attribute__((weak));
extern void am_synth_hold_set(int) __attribute__((weak));
extern int am_synth_hold_get(void) __attribute__((weak));
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
extern int workflow_synth_record_toggle(void);
extern int workflow_synth_record_ensure(void) __attribute__((weak));
extern int workflow_synth_pad(unsigned,unsigned,unsigned,int);
extern int workflow_synth_pad_queue(unsigned,unsigned,unsigned,int) __attribute__((weak));
extern int workflow_synth_audio_pad_queue(unsigned,unsigned,unsigned,int) __attribute__((weak));
extern void workflow_synth_record_stop(void);
#endif
extern void am_synth_fader(unsigned) __attribute__((weak));
extern void am_synth_keys_cfg(unsigned,unsigned,unsigned,unsigned,unsigned,const unsigned char*) __attribute__((weak));
extern uint64_t am_synth_pad_info(unsigned,unsigned*) __attribute__((weak));
extern float mixer_view_synth_frac(const struct mixer_view_state*,int) __attribute__((weak));
extern unsigned music_light_colour_count(void) __attribute__((weak));
extern unsigned music_light_colour_choice(unsigned) __attribute__((weak));
extern unsigned music_light_colour_index(unsigned) __attribute__((weak));
extern const char *music_light_colour_name(unsigned) __attribute__((weak));
extern int am_synth_keys_get(void) __attribute__((weak));
extern void am_synth_keys_set(int) __attribute__((weak));
extern unsigned rear_setting(unsigned,unsigned) __attribute__((weak));
extern int rear_set_setting(unsigned,unsigned,unsigned) __attribute__((weak));
extern int sample_record_mix_set(unsigned,unsigned,float) __attribute__((weak));
extern int sample_record_mix_snapshot(struct mixer_project*,int*) __attribute__((weak));
extern unsigned sample_record_ui_record_tap(void) __attribute__((weak));
extern int sample_record_ui_record_tap_set(unsigned) __attribute__((weak));
extern int sample_record_ui_input_source(unsigned) __attribute__((weak));
extern int rear_native_source(void) __attribute__((weak));
extern unsigned input_fx_mode(void) __attribute__((weak));
extern void input_fx_set_mode(unsigned) __attribute__((weak));
extern int rear_native_use_synth(void) __attribute__((weak));
extern void am_synth_keys_get_cfg(unsigned*,unsigned*,unsigned*,unsigned*,unsigned*,unsigned char*) __attribute__((weak));
extern int rear_native_busy(void) __attribute__((weak));
extern void rear_native_clear(void) __attribute__((weak));
#include <time.h>
#define MIXER_HISTORY 16u
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
struct mixer_control {
    struct mixer_control_ops ops;
    struct mixer_project model,desired,history[MIXER_HISTORY];
    unsigned history_start,history_count,history_pos;
    int history_request,history_step;
    struct phone_input name;
    unsigned naming;
    unsigned source_original;
    unsigned synth_browser_from_source;
    char name_preview[80];
    struct mixer_view_state view,back;
    struct mixer_meter_snapshot meter;
    struct mixer_fx_monitor fx_signal;
    uint64_t fx_signal_ms,name_since;
    unsigned name_target;
    uint64_t revision,epoch,ticket,submitted,present[2];
    double rate;
    unsigned synth_notes,synth_hold;uint8_t synth_pad_note[16],synth_hold_note,synth_last;
    unsigned synth_input_velocity,synth_trial_notes,synth_performance_notes,synth_performance_audio;
    unsigned active,shift,owned_buttons,owned_pads,held_tracks,temporary,dirty,exit_requested,fx_editing;
    unsigned pickup,last_fader_valid,last_fader;
    float anchors[8];
    unsigned erase_held,erase_used;
    unsigned takeover_mode[3];
    struct {uint64_t key;unsigned valid,physical,picked,mode;float position,expected;} takeover[4];
    unsigned catalog,parameter_page,fx_copied;
    unsigned plugin_loop_owned,plugin_owned_pads,plugin_momentary;
    uint64_t plugin_pad_ref[16];unsigned plugin_pad_parameter[16];
    struct fx_stage fx_clipboard;
    char fx_select_error[128];
    char synth_record_message[80];
    const char*message;
};
static unsigned history_index(const struct mixer_control*c,unsigned pos)
{return (c->history_start+pos)%MIXER_HISTORY;}
static void history_record(struct mixer_control*c,const struct mixer_project*p)
{
    c->history_count=c->history_pos+1;
    if(c->history_count==MIXER_HISTORY){c->history_start=(c->history_start+1)%MIXER_HISTORY;--c->history_count;}
    c->history_pos=c->history_count++;
    c->history[history_index(c,c->history_pos)]=*p;
}
static uint64_t name_time(void)
{
    struct timespec now={0};
    timespec_get(&now,TIME_UTC);
    return (uint64_t)now.tv_sec*1000+(unsigned long)now.tv_nsec/1000000;
}
static unsigned count(unsigned mask){unsigned n=0;while(mask){n+=mask&1;mask>>=1;}return n;}
#ifdef MPC_MULTI_INPUT_STAGE2
static unsigned source_index(const struct mixer_control*c){return source_channel_page(c->view.source_page,c->desired.source_split!=0);}
#endif
static struct mixer_channel*selected(struct mixer_control*c){
#ifdef MPC_MULTI_INPUT_STAGE2
 if(c->view.source_page)return c->desired.source+source_index(c);
#endif
 return c->view.master==2?&c->desired.input:c->view.master?&c->desired.master:c->desired.track+c->view.primary;
}
extern unsigned music_rec_get(unsigned field) __attribute__((weak));
extern int music_rec_set(unsigned field,unsigned value) __attribute__((weak));
extern int rear_native_monitor_set(unsigned value) __attribute__((weak));
extern int rear_native_monitor(void) __attribute__((weak));
extern int rear_native_source_set(int) __attribute__((weak));
extern int rear_native_threshold_set(float) __attribute__((weak));
extern int rear_native_threshold(float*) __attribute__((weak));
/* 0 Mic/Resample, 1 Rear, 2 USB (stereo, L, R): kinds 1 and 2 have a mode row. */
static int input_kind(void){int v=rear_native_source?rear_native_source():-1;return v==1?1:(v==5||v==6||v==7)?2:0;}
static unsigned input_rows(void){return mixer_view_input_rows(input_kind());}
extern void phone_native_open_midi_in(void) __attribute__((weak));
#define INPUT_PAGE(c) ((c)->view.master==2&&(c)->view.page==MIXER_KNOB_FX&&!(c)->catalog&&!(c)->view.fx_parameters&&!(c)->view.fx_delete)
static void pickup(struct mixer_control*c){c->pickup=0;c->last_fader_valid=0;}
static void changed(struct mixer_control*c){c->dirty=1;c->message="";}
static void external_buttons_release(struct mixer_control*c){
    for(unsigned i=0;i<16;++i)if(c->plugin_momentary&(1u<<i)){
        if(am_external_fx_button)am_external_fx_button(c->plugin_pad_ref[i],c->plugin_pad_parameter[i],AM_EXTERNAL_MOMENTARY,0);
    }
    c->plugin_momentary=0;c->view.plugin_button_held=0;
}
static void external_buttons_end(struct mixer_control*c){
    external_buttons_release(c);c->view.plugin_buttons=0;
}
static int external_step(struct mixer_control*c,uint64_t ref,int delta,int bank){
    if(am_external_ui_step_shift)return am_external_ui_step_shift(ref,delta,bank,c->shift);
    return am_external_ui_step?am_external_ui_step(ref,delta,bank):0;
}
static int external_parameter_set(struct fx_stage*stage,unsigned index,float value,int reset){
    struct am_external_button b={0};uint64_t ref=stage->external_state;
    int mapped=am_external_ui_button_parameter&&am_external_ui_button_parameter(ref,index,&b)&&b.kind==AM_EXTERNAL_TOGGLE;
    if(reset&&am_external_parameter_default)value=am_external_parameter_default(ref,index);
    if(mapped)value=roundf(value*(b.steps-1))/(b.steps-1);
    struct fx_stage next=*stage;
    int ok=reset&&!mapped?(am_external_stage_reset&&am_external_stage_reset(&next,index)):(am_external_stage_set&&am_external_stage_set(&next,index,value));
    if(!ok)return 0;
    if(mapped&&fabsf(value-b.value)>1e-6f&&am_external_fx_button_set&&!am_external_fx_button_set(ref,index,value))return 0;
    *stage=next;return 1;
}
extern unsigned workflow_synth_live_slot(void) __attribute__((weak));
extern uint64_t am_synth_track_slot_id(unsigned) __attribute__((weak));
extern int am_synth_track_follows_input(uint64_t) __attribute__((weak));
static unsigned external_synth_slot(void){unsigned s=workflow_synth_live_slot?workflow_synth_live_slot():0;return s<9?s:0;}
static uint64_t external_synth_id(unsigned slot){return slot?(am_synth_track_slot_id?am_synth_track_slot_id(slot):0):0;}
static uint64_t external_synth_ref(const struct mixer_control*c){
    unsigned slot=external_synth_slot();uint64_t id=external_synth_id(slot);if(slot&&!id)return 0;
    for(unsigned i=0;i<c->desired.external_instrument_count;++i)if(c->desired.external_instrument[i].id==id)return c->desired.external_instrument[i].state;
    return 0;
}
extern int pt_arr_synth_retained(uint64_t) __attribute__((weak));
static int external_instrument_room(struct mixer_control*c){
    unsigned n=c->desired.external_instrument_count;if(n<9)return 1;
    if(!pt_arr_synth_retained)return 0;
    unsigned keep[9],count=0;
    for(unsigned i=0;i<n;++i){uint64_t id=c->desired.external_instrument[i].id;
        if(!id||pt_arr_synth_retained(id)!=0)keep[count++]=i;}
    if(count==n)return 0;
    for(unsigned i=0;i<count;++i)c->desired.external_instrument[i]=c->desired.external_instrument[keep[i]];
    c->desired.external_instrument_count=count;return 1;
}
static void external_synth_put(struct mixer_control*c,uint64_t ref){
    unsigned slot=external_synth_slot();uint64_t id=external_synth_id(slot);if(slot&&!id){c->message="Instrument route unavailable";return;}
    unsigned n=c->desired.external_instrument_count,i=0;
    while(i<n&&c->desired.external_instrument[i].id!=id)++i;
    if(!ref){if(i<n){memmove(c->desired.external_instrument+i,c->desired.external_instrument+i+1,(n-i-1)*sizeof(c->desired.external_instrument[0]));--c->desired.external_instrument_count;changed(c);}return;}
    if(i==n&&n==9){if(!external_instrument_room(c)){c->message="External instrument limit reached";return;}i=n=c->desired.external_instrument_count;}
    if(i==n)++c->desired.external_instrument_count;
    c->desired.external_instrument[i].id=id;c->desired.external_instrument[i].state=ref;changed(c);
}
int mixer_control_instrument_snapshot(struct mixer_control*c,unsigned slot,uint64_t*out){
    if(!c||!out||slot>=9||c->submitted)return 0;
    uint64_t id=external_synth_id(slot);if(slot&&!id)return 0;
    *out=0;
    for(unsigned i=0;i<c->desired.external_instrument_count;++i)if(c->desired.external_instrument[i].id==id){
        struct fx_stage s={0};s.kind=FX_STAGE_EXTERNAL;s.external_state=c->desired.external_instrument[i].state;
        if(!am_external_snapshot_id||!am_external_stage_capture_clone)return 0;
        s.native_id=am_external_snapshot_id(s.external_state);
        if(am_external_stage_feedback&&am_external_stage_feedback(&s)){c->desired.external_instrument[i].state=s.external_state;changed(c);}
        if(!am_external_stage_capture_clone(&s))return 0;
        *out=s.external_state;return 1;
    }
    return 1;
}
int mixer_control_instrument_bind(struct mixer_control*c,uint64_t id,uint64_t ref){
    if(!c||!id||!ref||!am_external_snapshot_is_instrument||!am_external_snapshot_is_instrument(ref))return 0;
    unsigned i=0,n=c->desired.external_instrument_count;
    while(i<n&&c->desired.external_instrument[i].id!=id)++i;
    /* Never replace an existing block's instrument with an input default. */
    if(i<n)return c->desired.external_instrument[i].state==ref;
    if(n>=9){if(!external_instrument_room(c))return 0;i=n=c->desired.external_instrument_count;}
    c->desired.external_instrument[i].id=id;c->desired.external_instrument[i].state=ref;
    ++c->desired.external_instrument_count;changed(c);return 1;
}
static uint64_t external_editor_ref(const struct mixer_control*c){
    if(!c||!c->active||c->naming||c->catalog||c->view.fx_delete)return 0;
    if(c->view.synth_page&&!c->view.synth_plugin_browser&&!c->view.synth_keys_setup)return external_synth_ref(c);
    if(c->view.page==MIXER_KNOB_FX&&c->view.fx_parameters){
        const struct mixer_channel*ch=selected((struct mixer_control*)c);
        if(c->view.fx_slot<ch->fx.count&&ch->fx.stage[c->view.fx_slot].kind==FX_STAGE_EXTERNAL)return ch->fx.stage[c->view.fx_slot].external_state;
    }
    return 0;
}
int mixer_control_plugin_editor(const struct mixer_control*c){return external_editor_ref(c)!=0;}
static int external_synth_index(const struct mixer_control*c,uint64_t ref,unsigned knob,int shifted){
    unsigned controls[3];if(am_external_ui_controls&&am_external_ui_controls(ref,shifted,controls))return controls[knob]==UINT32_MAX?-1:(int)controls[knob];
    unsigned i=c->parameter_page*6+(shifted?3:0)+knob;
    return am_external_parameter_count&&i<am_external_parameter_count(am_external_snapshot_id(ref))?(int)i:-1;
}
static int external_synth_knob(struct mixer_control*c,unsigned cc,unsigned value,int reset,int shifted){
    uint64_t ref=external_synth_ref(c);if(!ref||c->view.synth_keys_setup||c->view.synth_plugin_browser)return 0;
    if(cc==0x64){int d=value>64?(int)value-128:value==64?0:(int)value;
        if(d&&!external_step(c,ref,d,0)){int next=(int)c->parameter_page+d;unsigned pages=(am_external_parameter_count(am_external_snapshot_id(ref))+5)/6;
            c->parameter_page=next<0?0:(unsigned)next>=pages?(pages?pages-1:0):(unsigned)next;}return 1;}
    if(cc<0x10||cc>0x12)return 0;
    int index=external_synth_index(c,ref,cc-0x10,shifted);if(index<0)return 1;
    struct fx_stage stage={0};stage.kind=FX_STAGE_EXTERNAL;stage.external_state=ref;
    int ok=external_parameter_set(&stage,(unsigned)index,value/127.f,reset);
    if(ok)external_synth_put(c,stage.external_state);
    return 1;
}
#ifdef MPC_MULTI_INPUT_STAGE2
static void source_monitor_set(struct mixer_control*,unsigned,unsigned);
#endif
static int one(const struct mixer_control*c){return c->view.source_page||c->view.master||count(c->view.selected)==1;}
static const struct mixer_comp_ops*comp_ops;
void mixer_control_set_comp_ops(const struct mixer_comp_ops*ops){comp_ops=ops;}
static unsigned name_pads_default;
void mixer_control_set_name_pads_default(unsigned pads){name_pads_default=pads!=0;}
static int comp_visible(const struct mixer_control*c){return c->view.master==1&&comp_ops&&comp_ops->state;}
static int comp_pinned(const struct mixer_control*c){return comp_visible(c)&&c->view.fx_slot==MIXER_COMP_SLOT;}
static int comp_available(void){struct mixer_sample_comp k;memset(&k,0,sizeof(k));return comp_ops&&comp_ops->state&&comp_ops->state(&k)&&k.available;}
static void open_fx(struct mixer_control*);
static void clear_fx_page(struct mixer_control*c)
{
    c->catalog=c->view.fx_parameters=c->view.fx_delete=0;c->fx_signal_ms=0;
}
struct mixer_control*mixer_control_create(const struct mixer_control_ops*ops,double rate)
{
    if(!ops||!ops->submit||!isfinite(rate)||rate<8000||rate>192000)return NULL;
    struct mixer_control*c=calloc(1,sizeof(*c));if(!c)return NULL;
    c->takeover_mode[0]=c->takeover_mode[1]=c->takeover_mode[2]=2;
    c->ops=*ops;c->rate=rate;c->ticket=1;c->view.selected=1;c->message="";c->view.synth_octave=3;c->view.synth_transpose=24;c->view.synth_root=c->view.synth_scale=0;c->view.synth_layout=2;mixer_view_synth_defaults(&c->view);
    mixer_defaults(&c->model);c->desired=c->model;return c;
}
void mixer_control_destroy(struct mixer_control*c){if(c)external_buttons_end(c);free(c);}
int mixer_control_confirm(struct mixer_control*c,const struct mixer_project*p,uint64_t revision,uint64_t epoch)
{
    if(!c||!epoch||!mixer_project_valid(p)||(epoch==c->epoch&&revision<c->revision))return 0;
    int replacement=epoch!=c->epoch;
    if(replacement){mixer_control_close(c);c->epoch=epoch;c->submitted=c->dirty=0;}
    if(!replacement&&c->submitted&&revision<c->submitted)return 0;
    if(!replacement&&revision==c->revision)return 1;
    int own_ack=c->submitted&&revision==c->submitted;
    if(!own_ack){
        c->history_start=c->history_pos=0;c->history_count=1;
        c->history[0]=*p;c->history_step=c->history_request=0;c->naming=0;
    }else if(c->history_step){
        c->history_pos=(unsigned)((int)c->history_pos+c->history_step);c->history_step=0;
    }else if(memcmp(&c->model,p,sizeof(*p)))history_record(c,p);
    c->model=*p;c->revision=revision;c->submitted=0;
    if(!own_ack||!c->dirty)c->desired=*p;
#ifdef MPC_MULTI_INPUT_STAGE2
    /* A Mixer acknowledgement must preserve the selected Rear recording mode.
     * Mix still processes physical L and R as two independent Mixer sources. */
    if(rear_set_setting&&(!c->dirty||p->source_split==c->desired.source_split)&&(!rear_setting||((rear_setting(0,REAR_MODE)!=REAR_STEREO)!=(p->source_split!=0))))
        rear_set_setting(0,REAR_MODE,p->source_split?REAR_DUAL:REAR_STEREO);
#endif
    if(!own_ack){c->dirty=0;c->view.colour_edit=0;pickup(c);if(c->view.page==MIXER_KNOB_FX)open_fx(c);}
    return 1;
}
int mixer_control_open(struct mixer_control*c,int ready,int blocked)
{
    if(!c||!ready||blocked||!c->epoch)return 0;
    if(am_synth_keys_set)am_synth_keys_set(0);
    clear_fx_page(c);c->name_since=0;
    c->view.route_tab=c->view.route_focus=0;
    if(c->view.master==2)c->view.master=1;
    c->view.source_page=0;c->view.synth_page=0;c->view.synth_keys=0;c->view.synth_keys_setup=0;c->view.synth_pick=0;c->active=1;c->erase_held=c->erase_used=0;c->view.page=MIXER_OVERVIEW;c->temporary=0;c->held_tracks=0;
    c->view.cursor=c->view.scroll=c->view.colour_edit=c->view.fx_delete=0;c->message="";++c->ticket;pickup(c);return 1;
}
int mixer_control_reject(struct mixer_control*c,uint64_t revision,const char *reason)
{
    if(!c||!revision||revision!=c->submitted)return 0;
    c->submitted=c->dirty=0;c->history_step=c->history_request=0;c->desired=c->model;c->message=reason?reason:"Update failed";
    if(c->view.page==MIXER_KNOB_FX)open_fx(c);
    pickup(c);return 1;
}
static unsigned synth_key_note(const struct mixer_control*c,unsigned pad){
    unsigned n=60u+pad;(void)c;if(am_synth_pad_info)am_synth_pad_info(pad,&n);return n;
}
static void synth_release_all(struct mixer_control*c){
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
    workflow_synth_record_stop();
    c->synth_trial_notes=c->synth_performance_notes=c->synth_performance_audio=0;
#endif
    if(am_synth_note){for(unsigned i=0;i<16;++i)if(c->synth_notes&(1u<<i))am_synth_note(c->synth_pad_note[i],0,0);if(c->synth_hold){if(am_synth_hold_set)am_synth_hold_set(-1);else am_synth_note(c->synth_hold_note,0,0);}}
    c->synth_notes=c->synth_hold=0;
}
static int synth_pitch_down(const struct mixer_control*c,unsigned note){for(unsigned i=0;i<16;++i)if((c->synth_notes&(1u<<i))&&c->synth_pad_note[i]==note)return 1;return 0;}
static void synth_set_slot(struct mixer_control*c,int id,unsigned value){
    if(id<0)return;
    if(id<10){
        if(!am_synth_param_set)return;
        unsigned v=id==0?value*4/128:id==7?value*16/128:id==8?value*2/128:id==9?value*3/128:value;
        am_synth_param_set((unsigned)id,v);
    }else if(id>=17&&id<=41){
        if(am_synth_param_set){unsigned v=id==17||id==22?value*3/128:id==23||id==28||id==41?value*4/128:value;am_synth_param_set((unsigned)id-6u,v);}
        return;
    }else if(id==50||id==51){if(music_set_performance)music_set_performance(1,id==50?0:1,id==50?value*2/128:1+value*7/128);return;
    }else if(id==10){unsigned layout=value*(music_set_performance?5u:4u)/128;if(music_set_performance)music_set_performance(1,2,layout==4);c->view.synth_layout=layout==4?3:layout;if(c->view.synth_role>=mixer_view_synth_roles(c->view.synth_layout))c->view.synth_role=0;}
    else if(id==11)c->view.synth_root=value*13/128;
    else if(id==12)c->view.synth_scale=value*9/128;
    else if(id==13)c->view.synth_octave=value*8/128;
    else if(id==14)c->view.synth_transpose=music_levels_k1_octave&&music_levels_k1_octave()?(unsigned)(((int)(value*5/128)-2)*(c->view.synth_layout==3?7:12)+24):value*49/128;
    else if(id==15){unsigned n=music_light_colour_count?music_light_colour_count():6;if(music_light_colour_choice)c->view.synth_cols[mixer_view_synth_field(c->view.synth_layout,c->view.synth_role)]=(unsigned char)music_light_colour_choice(value*n/128);}
    else if(id==16)c->view.synth_role=value*mixer_view_synth_roles(c->view.synth_layout)/128;
    if(id>=10&&am_synth_keys_cfg)am_synth_keys_cfg(c->view.synth_layout,c->view.synth_root,c->view.synth_scale,c->view.synth_octave,c->view.synth_transpose,c->view.synth_cols);
}
/* Pad Bank + knob on the synth page: default of the parameter under that knob. */
static void synth_reset(struct mixer_control*c,unsigned cc,int shift){
    if(external_synth_knob(c,cc,0,1,shift))return;
    if(cc<0x10||cc>0x12)return;
    int id=mixer_view_synth_slot(mixer_view_synth_knob_page(&c->view),cc-0x10,shift?1:0);
    if(id<0)return;
    if(id<10){static const unsigned char def[10]={0,100,2,40,90,40,100,15,0,0};if(am_synth_param_set)am_synth_param_set((unsigned)id,def[id]);return;}
    if(id==50||id==51){if(music_set_performance)music_set_performance(1,id==50?0:1,id==50?0:1);return;}
    if(id>=17){static const unsigned char def[25]={0,0,0,40,0,0,0,30,64,0,127,0,0,64,0,0,0,64,21,2,40,90,40,0,0};if(am_synth_param_set&&id<=41)am_synth_param_set((unsigned)id-6u,def[id-17]);return;}
    static const unsigned char colours[6]={5,1,10,4,8,3};
    if(id==10){if(music_set_performance)music_set_performance(1,2,0);c->view.synth_layout=2;c->view.synth_role=0;}
    else if(id==11)c->view.synth_root=0;
    else if(id==12)c->view.synth_scale=0;
    else if(id==13)c->view.synth_octave=3;
    else if(id==14)c->view.synth_transpose=24;
    else if(id==15){unsigned f=mixer_view_synth_field(c->view.synth_layout,c->view.synth_role);c->view.synth_cols[f]=colours[f];}
    else if(id==16)c->view.synth_role=0;
    if(am_synth_keys_cfg)am_synth_keys_cfg(c->view.synth_layout,c->view.synth_root,c->view.synth_scale,c->view.synth_octave,c->view.synth_transpose,c->view.synth_cols);
}
/* Keys remembers the synth parameter page underneath its K-only overlay. */
static void synth_goto_module(struct mixer_control*c,unsigned module){
    unsigned cur=c->view.synth_cursor;
    if(module==2){if(cur!=MIXER_SYNTH_KEYS_PAGE)c->view.synth_prev=cur;c->view.synth_cursor=MIXER_SYNTH_KEYS_PAGE;c->view.synth_keys_setup=1;}
    else c->view.synth_cursor=mixer_view_synth_first_page(module);
}
/* Keyboard ownership and the visible K page are independent: B2 can hide
 * key setup while held pads keep sounding and the synth knobs become usable. */
static void synth_keyboard_toggle(struct mixer_control*c){
    synth_release_all(c);c->view.synth_keys^=1;
    if(am_synth_keys_set)am_synth_keys_set(c->view.synth_keys);
    c->view.synth_keys_setup=0;
}
static void synth_control(struct mixer_control*c,unsigned cc,unsigned value){
    if(c->view.synth_plugin_browser){if(cc==0x64){int d=value>64?(int)value-128:value==64?0:(int)value;int n=(int)c->view.synth_plugin_index+d;unsigned last=am_external_instrument_count?am_external_instrument_count():0;c->view.synth_plugin_index=n<0?0:(unsigned)n>last?last:(unsigned)n;}return;}
    if(external_synth_knob(c,cc,value,0,c->shift))return;
    if(cc==0x14){if(am_synth_fader)am_synth_fader(value);return;}
    if(cc>=0x10&&cc<=0x12)synth_set_slot(c,mixer_view_synth_slot(mixer_view_synth_knob_page(&c->view),cc-0x10,c->shift?1:0),value);
    else if(cc==0x64){int d=value>64?(int)value-128:value==64?0:(int)value;if(d){
        if(!c->view.synth_keys_setup){
            int next=(int)c->view.synth_cursor+(d>0?1:-1);
            c->view.synth_cursor=next<0?MIXER_SYNTH_PAGES-1:next>=(int)MIXER_SYNTH_PAGES?0u:(unsigned)next;}
    }}
}
void mixer_control_close(struct mixer_control*c)
{
    if(c)external_buttons_end(c);
    if(c){synth_release_all(c);c->erase_held=c->erase_used=0;if(am_synth_keys_set)am_synth_keys_set(0);c->view.synth_page=0;c->view.synth_keys=0;c->view.synth_keys_setup=0;c->view.synth_pick=0;c->active=0;c->naming=0;c->temporary=0;c->held_tracks=0;c->shift=c->view.colour_edit=0;++c->ticket;pickup(c);}
}
int mixer_control_active(const struct mixer_control*c){return c&&c->active;}
uint64_t mixer_control_name_light(const struct mixer_control*c,unsigned pad)
{return c&&c->naming?phone_light(&c->name,pad+1):0;}
uint64_t mixer_control_ticket(const struct mixer_control*c){return c?c->ticket:0;}
/* Device-agreed layout (07.11.2026): one Mixer page with Track cells.
 * B1 = back to the Mixer from PAD FX/KNOB FX, from the Mixer exit to Sample;
 * Mute and B3 control the selected Tracks; B2 opens Route.
 * Shift+B2 renames the selected Track; Shift+B3 clears all solos.
 * Fader = Level, K1 = Pan, K3 = Colour. The last moved control sets the
 * encoder parameter. */
static void group_gate(struct mixer_control*c,int solo)
{
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c->view.source_page){struct mixer_mix*m=&selected(c)->mix;if(solo)m->solo^=1;else m->mute^=1;changed(c);return;}
#endif
    if(c->view.master){c->message="Master has no Mute/Solo";return;}
    int all=1;for(unsigned i=0;i<8;++i)if(c->view.selected&(1u<<i))if(!(solo?c->desired.track[i].mix.solo:c->desired.track[i].mix.mute))all=0;
    for(unsigned i=0;i<8;++i)if(c->view.selected&(1u<<i)){
        if(solo)c->desired.track[i].mix.solo=!all;else c->desired.track[i].mix.mute=!all;}
    changed(c);
}
static void clear_solos(struct mixer_control*c){
    for(unsigned i=0;i<MIXER_TRACKS;++i)if(c->desired.track[i].mix.solo){c->desired.track[i].mix.solo=0;changed(c);}
#ifdef MPC_MULTI_INPUT_STAGE2
    for(unsigned i=0;i<MIXER_SOURCES;++i)if(c->desired.source[i].mix.solo){c->desired.source[i].mix.solo=0;changed(c);}
#endif
}
static void open_fx(struct mixer_control*c)
{
    if(c->view.fx_slot!=MIXER_COMP_SLOT&&c->view.fx_slot>=MIXER_FX_SLOTS)c->view.fx_slot=MIXER_FX_SLOTS-1;
    if(c->view.fx_slot==MIXER_COMP_SLOT&&!comp_visible(c))c->view.fx_slot=MIXER_FX_SLOTS-1;
    clear_fx_page(c);
    c->parameter_page=0;
    c->view.cursor=0;
}
static struct fx_eq_band mixer_eq_point_default(unsigned point,double rate)
{
    static const double hz[MIXER_EQ_POINTS]={100,250,4000,8000};
    double frequency=hz[point<MIXER_EQ_POINTS?point:MIXER_EQ_POINTS-1];
    return (struct fx_eq_band){fmin(frequency,rate*.45),0,1,FX_EQ_BELL,1};
}
static int fx_page_count(const struct fx_stage*stage)
{
    if(stage->kind==FX_STAGE_EQ)return stage->eq.count?stage->eq.count:1;
    return (int)fx_catalog_page_count(fx_catalog_find(stage->native_id));
}
static void select_fx_page(struct mixer_control*c,const struct fx_stage*stage,int delta,int wrap)
{
    if(stage->kind==FX_STAGE_EXTERNAL&&external_step(c,stage->external_state,delta,0))return;
    int count=fx_page_count(stage);
    int next=(int)c->parameter_page+delta;
    if(wrap)next=(next%count+count)%count;
    else if(next<0)next=0;
    else if(next>=count)next=count-1;
    c->parameter_page=c->view.cursor=(unsigned)next;
}
static void browse_track(struct mixer_control*c,int previous)
{
    unsigned current=c->view.master?MIXER_TRACKS:c->view.primary;
    unsigned next=(current+(previous?MIXER_TRACKS:1))%(MIXER_TRACKS+1);
    c->view.master=next==MIXER_TRACKS;
    c->view.selected=c->view.master?0:1u<<next;
    if(!c->view.master)c->view.primary=next;
    else if(c->view.cursor>PARAM_PAN)c->view.cursor=PARAM_LEVEL;
    c->held_tracks=0;c->view.colour_edit=0;c->name_since=0;pickup(c);
    if(c->view.page==MIXER_KNOB_FX){
        int editing=c->view.fx_parameters;unsigned page=c->parameter_page;
        open_fx(c);
        c->view.fx_parameters=editing&&c->view.fx_slot<selected(c)->fx.count;
        if(c->view.fx_parameters){unsigned count=(unsigned)fx_page_count(selected(c)->fx.stage+c->view.fx_slot);
            c->parameter_page=c->view.cursor=page<count?page:count-1;}
    }
}
void mixer_control_set_fx_editing(struct mixer_control*c,int on){if(c)c->fx_editing=on!=0;}
static int put_fx(struct mixer_control*c,const struct fx_stage*stage)
{
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c->view.source_page&&stage->kind==FX_STAGE_SIDECHAIN){c->message="Source FX has no Track sidechain";return 0;}
#endif
    if(c->view.master==2&&stage->kind==FX_STAGE_SIDECHAIN){c->message="Input FX has no Track sidechain";return 0;}
    struct fx_chain_config*chain=&selected(c)->fx;
    unsigned slot=c->view.fx_slot,free_slot=slot;
    if(slot>=MIXER_FX_SLOTS){c->message="Select an insert slot";return 0;}
    while(free_slot<chain->count&&chain->stage[free_slot].kind!=FX_STAGE_EMPTY)++free_slot;
    if(free_slot>=MIXER_FX_SLOTS){
        c->message="FX chain full";return 0;
    }
    struct fx_chain_config next=*chain;
    if(free_slot>=next.count){memset(next.stage+next.count,0,(free_slot+1-next.count)*sizeof(next.stage[0]));next.count=free_slot+1;}
    memmove(next.stage+slot+1,next.stage+slot,(free_slot-slot)*sizeof(next.stage[0]));
    next.stage[slot]=*stage;
    if(!fx_chain_valid(&next,c->rate)){c->message="Invalid effect";return 0;}
    *chain=next;
    open_fx(c);changed(c);return 1;
}
static void each(struct mixer_control*c,void(*apply)(struct mixer_mix*,float),float value)
{
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c->view.source_page){apply(&selected(c)->mix,value);changed(c);return;}
#endif
    if(c->view.master==2)return;
    if(c->view.master){apply(&c->desired.master.mix,value);changed(c);return;}
    for(unsigned i=0;i<8;++i)if(c->view.selected&(1u<<i))apply(&c->desired.track[i].mix,value);
    changed(c);
}
static void set_send(struct mixer_mix*m,float value){m->send=fmaxf(0,fminf(1,value));}
static void set_send_destination(struct mixer_control*c,unsigned destination)
{
    if(!mixer_set_send_to(&c->desired,c->view.selected,destination)){
        c->message="Send would create a loop";return;
    }
    changed(c);
}
static void set_level(struct mixer_mix*m,float db){m->level_db=db;}
static float step_level(float db,int delta)
{
    float next=(isfinite(db)?db:MIXER_LEVEL_MIN_DB-.5f)+delta*.5f;
    return next<MIXER_LEVEL_MIN_DB?-INFINITY:fminf(next,MIXER_LEVEL_MAX_DB);
}
static void set_pan(struct mixer_mix*m,float pan){m->pan=pan<-1?-1:pan>1?1:pan;}
static void set_colour(struct mixer_control*c,unsigned index)
{
    if(c->view.master){c->message="Master colour is fixed";return;}
    uint32_t rgb=mixer_colour_at(index<mixer_colour_count()?index:mixer_colour_count()-1);
    for(unsigned i=0;i<8;++i)if((c->view.selected&(1u<<i))&&c->desired.track[i].colour!=rgb){c->desired.track[i].colour=rgb;changed(c);}
}
static const struct mixer_mix*primary_mix(const struct mixer_control*c)
{return c->view.master?&c->desired.master.mix:&c->desired.track[c->view.primary].mix;}
/* Routing edits address one visible row, even if a group opened Route. */
static void route_track(struct mixer_control*c,unsigned track)
{
    c->view.master=track==MIXER_TRACKS;
    c->view.selected=c->view.master?0:1u<<track;
    if(!c->view.master)c->view.primary=track;
    c->held_tracks=0;pickup(c);
}
static void route_value(struct mixer_control*c,unsigned knob,int value)
{
    if(c->view.route_tab==MIXER_ROUTE_SENDS){
        if(knob==0){route_track(c,(unsigned)value);return;}
        if(c->view.master){c->message="Master has no send";return;}
        if(knob==1){
            if(!mixer_set_send_to(&c->desired,1u<<c->view.primary,(unsigned)value)){
                c->message="Send would create a loop";return;
            }
        }else c->desired.track[c->view.primary].mix.send=value/100.f;
        changed(c);
    }else{
        if(knob==2){route_track(c,(unsigned)value);return;}
        struct fx_chain_config *chain=&selected(c)->fx;
        if(knob==1){
            unsigned last=MIXER_FX_SLOTS-1;
            c->view.fx_slot=(unsigned)value>last?last:(unsigned)value;
            return;
        }
        if(c->view.fx_slot>=chain->count||
           chain->stage[c->view.fx_slot].kind!=FX_STAGE_SIDECHAIN){
            c->message="Select a Sidechain or Empty slot";return;
        }
        chain->stage[c->view.fx_slot].parameter[0]=value/8.f;
        changed(c);
    }
}
static int route_control(struct mixer_control*c,unsigned cc,unsigned value)
{
    int delta=value>64?(int)value-128:value==64?0:(int)value;
    unsigned knob=cc==0x64?(c->view.route_tab==MIXER_ROUTE_KEYS?1:c->view.route_focus):cc-0x10;
    if(knob>2)return 1;
    int maximum=8,current=0;
    if(c->view.route_tab==MIXER_ROUTE_SENDS){
        if(knob==0)current=c->view.master?8:(int)c->view.primary;
        else if(knob==1){maximum=(int)mixer_routing_choice_count(mixer_send_excluded(&c->desired,1u<<c->view.primary))-1;current=(int)mixer_routing_index(mixer_send_excluded(&c->desired,1u<<c->view.primary),c->desired.send_to[c->view.primary]);}
        else {maximum=100;current=(int)lroundf(c->desired.track[c->view.primary].mix.send*100);}
    }else{
        if(knob==2)current=c->view.master?8:(int)c->view.primary;
        else if(knob==1){maximum=3;current=(int)c->view.fx_slot;}
        else {
            const struct fx_chain_config *chain=&selected(c)->fx;
            if(c->view.fx_slot<chain->count&&chain->stage[c->view.fx_slot].kind==FX_STAGE_SIDECHAIN)
                current=(int)fx_sidechain_value(0,chain->stage[c->view.fx_slot].parameter[0]);
        }
    }
    if(c->view.route_tab==MIXER_ROUTE_KEYS&&knob==0){unsigned excluded=c->view.master?0:1u<<c->view.primary;
        maximum=(int)mixer_routing_choice_count(excluded)-1;current=(int)mixer_routing_index(excluded,(unsigned)current);}
    int next=cc==0x64?current+delta:(int)((value*(unsigned)maximum+63)/127);
    if(next<0)next=0;
    if(next>maximum)next=maximum;
    if(cc==0x64&&!delta)return 1;
    c->view.route_focus=knob;c->message="";
    if(c->view.route_tab==MIXER_ROUTE_SENDS&&knob==1)next=(int)mixer_routing_source(mixer_send_excluded(&c->desired,1u<<c->view.primary),(unsigned)next);
    if(c->view.route_tab==MIXER_ROUTE_KEYS&&knob==0)next=(int)mixer_routing_source(c->view.master?0:1u<<c->view.primary,(unsigned)next);
    route_value(c,knob,next);
    return 1;
}
static void route_open_key(struct mixer_control*c)
{
    if(!c->fx_editing){c->message="Track FX unavailable";return;}
    struct fx_chain_config *chain=&selected(c)->fx;
    if(c->view.fx_slot>=chain->count){
        struct fx_stage stage;
        if(!fx_mixer_catalog_stage(fx_catalog_count(),c->rate,&stage)||
           fx_chain_add(chain,&stage,c->rate)!=FX_OK){c->message="FX chain full";return;}
        c->view.fx_slot=chain->count-1;changed(c);
        c->message="Sidechain added: Shift+K1 = Key";return;
    }
    if(chain->stage[c->view.fx_slot].kind!=FX_STAGE_SIDECHAIN){
        c->message="Select a Sidechain or Empty slot";return;
    }
    route_track(c,c->view.master?MIXER_TRACKS:c->view.primary);
    c->view.page=MIXER_KNOB_FX;c->temporary=2;open_fx(c);
    c->view.fx_parameters=1;
}
/* Shift+Knob FX (Am MOD): select the Track that carries this sound (Master when
 * it has none) and open its FX page. */
/* Input Config (Am MOD): open the Mixer straight on the Input track, tab 1 FX or 2 ROUTE. */
int mixer_control_show_input(struct mixer_control*c,unsigned tab)
{
    if(!c||!c->active)return 0;
    c->view.source_page=0;
    c->view.master=2;c->view.selected=0;c->held_tracks=0;clear_fx_page(c);c->view.input_tab=tab==2?2u:1u;c->view.cursor=0;c->view.input_edit=0;c->view.input_tuner=0;
    c->view.page=MIXER_KNOB_FX;c->temporary=2;c->view.fx_slot=0;open_fx(c);return 1;
}
int mixer_control_focus_sound_fx(struct mixer_control*c,unsigned sound)
{
    if(!c||!c->active)return 0;
    c->view.source_page=0;
    unsigned out=sound<MIXER_PADS?c->desired.output[sound]:0;
    if(out>=1&&out<=MIXER_TRACKS){c->view.primary=out-1;c->view.selected=1u<<(out-1);c->view.master=0;}
    else{c->view.master=1;c->view.selected=0;}
    c->held_tracks=0;pickup(c);c->view.colour_edit=0;
    c->view.page=MIXER_KNOB_FX;c->temporary=2;c->view.fx_slot=0;open_fx(c);
    if(!c->fx_editing)c->message="Track FX: coming later";
    return 1;
}
#ifdef MPC_MULTI_INPUT_STAGE2
static void source_instrument(struct mixer_control*c,int keys){
    c->synth_browser_from_source=0;c->view.synth_plugin_browser=0;
    c->view.source_page=0;c->view.synth_page=1;c->view.synth_cursor=0;c->view.master=2;
    c->view.synth_keys=am_synth_keys_get?(unsigned)am_synth_keys_get():0;
    if(am_synth_keys_get_cfg){unsigned l,r,sc,o,t;am_synth_keys_get_cfg(&l,&r,&sc,&o,&t,NULL);c->view.synth_layout=l%4;c->view.synth_root=r;c->view.synth_scale=sc;c->view.synth_octave=o;c->view.synth_transpose=t;}
    if(keys)synth_keyboard_toggle(c);
    else c->view.synth_keys_setup=0;
}
static void source_mode(struct mixer_control*c,unsigned split){
    if(rear_native_busy&&rear_native_busy()){c->message="Stop Rear recording to change mode";return;}
    if(c->desired.source_split!=split){c->desired.source_split=split;changed(c);pickup(c);}
}
static const char*select_input_source(unsigned choice){
 if(choice>3||(rear_native_busy&&rear_native_busy()))return "Stop recording to change input";
 if(choice==3){if(!rear_native_use_synth||!rear_native_use_synth())return "Synth input unavailable";}
 else{if(!rear_native_source_set||!rear_native_source_set(source_input_id(choice)))return "Input unavailable";
  if(input_fx_set_mode)input_fx_set_mode(1);
 }
 if(sample_record_ui_input_source&&!sample_record_ui_input_source(choice==3))return "Finish recording before changing Sample source";
 return NULL;
}
static unsigned source_mode_choice(const struct mixer_control*c){return !c->desired.source_split?0:rear_setting&&rear_setting(0,REAR_MODE)==REAR_MIX?2:1;}
static int source_mode_apply(struct mixer_control*c,unsigned mode){
 if(mode>2)return 0;
 if(rear_native_busy&&rear_native_busy()){c->message="Stop recording to change input mode";return 0;}
 if(rear_set_setting&&!rear_set_setting(0,REAR_MODE,mode==2?REAR_MIX:mode?REAR_DUAL:REAR_STEREO)){c->message="Input mode unavailable";return 0;}
 source_mode(c,mode!=0);return 1;
}
static unsigned source_route_value(const struct mixer_control*c,unsigned id){
 unsigned row=mixer_view_source_route_row(c->view.cursor,c->view.source_page==1);
 if(row==4){float db=-96;return rear_native_threshold&&rear_native_threshold(&db)&&db> -96?(unsigned)lroundf(fmaxf(0,fminf(60,db+60)))+1:0;}
 if(row==5)return sample_record_ui_record_tap?sample_record_ui_record_tap():1;
 if(!row)return c->desired.source_output[id];
 if(c->view.source_page!=1&&row==1)return source_mode_choice(c);
 if(row==3)return source_input_menu_choice(rear_native_source?rear_native_source():-1,input_fx_mode&&input_fx_mode()==2);
 int monitor=rear_native_monitor?rear_native_monitor():-1;
 return id==SOURCE_SYNTH?c->desired.source_monitor[id]!=0:monitor>=0?(unsigned)monitor:c->desired.source_monitor[id]?2u:0u;
}
static int source_route_apply(struct mixer_control*c,unsigned id){
 unsigned row=mixer_view_source_route_row(c->view.cursor,c->view.source_page==1),value=c->view.input_value;
 if(value==c->source_original)return 1;
 if(row==4)return rear_native_threshold_set&&rear_native_threshold_set(value?(float)value-61:-96);
 if(row==5)return sample_record_ui_record_tap_set&&sample_record_ui_record_tap_set(value);
 if(!row){c->desired.source_output[id]=(unsigned char)value;changed(c);}
 else if(c->view.source_page!=1&&row==1)return source_mode_apply(c,value);
 else if(row==3){const char*error=select_input_source(value);if(error){c->message=error;return 0;}}
 else if(id==SOURCE_SYNTH){c->desired.source_monitor[id]=(unsigned char)value;changed(c);}
 else{if(!rear_native_monitor_set||!rear_native_monitor_set(value)){c->message="Monitor unavailable";return 0;}for(unsigned i=SOURCE_REAR_STEREO;i<MIXER_SOURCES;++i)c->desired.source_monitor[i]=(unsigned char)(value!=0);changed(c);}
 return 1;
}
static int source_button(struct mixer_control*c,enum mixer_action action){
    unsigned id=source_index(c),tab=c->view.source_tab;
    if(action==MIXER_PAD_FX)return 1;
    if(action==MIXER_KNOB){
        clear_fx_page(c);c->view.input_edit=0;c->view.cursor=0;
        if(tab==1){c->view.source_tab=0;c->view.page=MIXER_OVERVIEW;}
        else{c->view.source_tab=1;c->view.page=MIXER_KNOB_FX;c->temporary=2;c->fx_editing=1;c->view.fx_slot=0;open_fx(c);}
        pickup(c);return 1;
    }
    if(c->view.source_page==1&&(action==MIXER_LEVELS||(action==MIXER_B2&&tab!=1))){
        source_instrument(c,action==MIXER_LEVELS);
        if(action==MIXER_B2){
            /* Open always shows the instrument, even with its keyboard on. */
            c->view.synth_keys_setup=0;
            if(c->shift){
                c->view.synth_plugin_browser=1;c->synth_browser_from_source=1;
                c->view.synth_plugin_index=0;
                uint64_t ref=external_synth_ref(c);
                uint32_t id=ref&&am_external_snapshot_id?am_external_snapshot_id(ref):0;
                unsigned count=am_external_instrument_count?am_external_instrument_count():0;
                for(unsigned i=0;id&&i<count;++i){
                    const struct fx_catalog_entry*entry=am_external_instrument_at?am_external_instrument_at(i):NULL;
                    if(entry&&entry->id==id){c->view.synth_plugin_index=i+1;break;}
                }
            }
        }
        return 1;
    }
    if(action==MIXER_MUTE){selected(c)->mix.mute^=1;changed(c);return 1;}
    if(tab==1){
        if(action==MIXER_B1&&!c->catalog&&!c->view.fx_parameters&&!c->view.fx_delete){clear_fx_page(c);c->view.source_tab=0;c->view.page=MIXER_OVERVIEW;c->view.cursor=0;return 1;}
        return 0;
    }
    if(action==MIXER_B1){if(tab==2){c->view.source_tab=0;c->view.cursor=0;c->view.input_edit=0;}else{c->view.source_page=0;c->view.master=1;}pickup(c);}
    else if(action==MIXER_B2){c->view.source_tab=2;c->view.cursor=0;c->view.input_edit=0;pickup(c);}
    else if(action==MIXER_B3){if(c->shift)clear_solos(c);else{selected(c)->mix.solo^=1;changed(c);}}
    else if(action==MIXER_SELECT&&tab==2){
        if(c->view.input_edit){if(source_route_apply(c,id)){c->view.input_edit=0;c->message="";}}
        else{c->source_original=c->view.input_value=source_route_value(c,id);c->view.input_edit=1;c->message="";}
    }
    return 1;
}
static void source_monitor_set(struct mixer_control*c,unsigned id,unsigned enabled){
    if(id==SOURCE_SYNTH)c->desired.source_monitor[id]=(unsigned char)enabled;
    else{
        if(rear_native_monitor_set&&!rear_native_monitor_set(enabled?2:0)){c->message="Monitor unavailable";return;}
        for(unsigned i=SOURCE_REAR_STEREO;i<MIXER_SOURCES;++i)c->desired.source_monitor[i]=(unsigned char)enabled;
    }
    changed(c);
}
static int source_cc(struct mixer_control*c,unsigned cc,unsigned value,int reset){
    if(!c->view.source_page||c->view.source_tab==1)return 0;
    unsigned id=source_index(c);struct mixer_mix*m=&selected(c)->mix;
    if(cc==0x14){m->level_db=reset?0:mixer_fader_db(value);c->view.cursor=c->view.source_tab==2?c->view.cursor:PARAM_LEVEL;changed(c);}
    else if(cc==0x10){m->pan=reset||value==64?0:((float)value-64)/(value<64?64:63);if(c->view.source_tab!=2)c->view.cursor=PARAM_PAN;changed(c);}
    else if(cc==0x11){c->desired.source_output[id]=(unsigned char)(reset?0:value*9/128);changed(c);}
    else if(cc==0x12){
        if(c->view.source_tab==2&&c->shift&&c->view.source_page!=1)source_mode_apply(c,reset?0:value*3/128);
        else source_monitor_set(c,id,reset?1:value>=64);
    }else if(cc==0x64&&!reset){int delta=value>64?(int)value-128:value==64?0:(int)value;
        if(c->view.source_tab==2){if(c->view.input_edit){
            unsigned maximum=mixer_view_source_route_max(c->view.cursor,c->view.source_page==1);
            int next=(int)c->view.input_value+delta;c->view.input_value=(unsigned)(next<0?0:next>(int)maximum?(int)maximum:next);
        }else{int row=(int)c->view.cursor+(delta>0?1:delta<0?-1:0),last=c->view.source_page==1?1:5;c->view.cursor=(unsigned)(row<0?0:row>last?last:row);}}
        else if(c->view.cursor==PARAM_PAN){m->pan=fmaxf(-1,fminf(1,m->pan+delta*.02f));changed(c);}
        else {m->level_db=step_level(m->level_db,delta);changed(c);}
    }
    return 1;
}
#endif
static void request_fx_delete(struct mixer_control*c,int whole_effect){
 const struct fx_chain_config*chain=&selected(c)->fx;
 if(c->catalog||c->view.fx_slot>=chain->count||chain->stage[c->view.fx_slot].kind==FX_STAGE_EMPTY)return;
 const struct fx_stage*stage=chain->stage+c->view.fx_slot;
 if(whole_effect||!c->view.fx_parameters)c->view.fx_delete=MIXER_DELETE_EFFECT;
 else if(stage->kind==FX_STAGE_EQ&&c->parameter_page<stage->eq.count)c->view.fx_delete=MIXER_DELETE_POINT;
}
int mixer_control_button(struct mixer_control*c,enum mixer_action action,int down,uint64_t ticket)
{
    if(!c||(unsigned)action>MIXER_SAMPLE_RECORD)return 0;
    unsigned bit=1u<<action;
    if(action==MIXER_CHORDS){
        /* Own both Chop edges here even before Chords' next availability poll.
         * Otherwise the first press can reach stock Sample and leave the Synth. */
        if(!down&&(c->owned_buttons&bit)){c->owned_buttons&=~bit;return 1;}
        if(!down||!c->active||!c->view.synth_page||c->naming||c->shift||!chords_ui_enable)return 0;
        if(ticket!=c->ticket)return 1;
        if(!c->view.synth_keys)return 0; /* Chop cannot activate the 16 Levels keyboard. */
        int opening=!(chords_active&&chords_active());
        synth_release_all(c);
        if(chords_ui_enable(opening)){if(opening)c->view.synth_keys=1;c->message="";}
        else c->message="Chords unavailable";
        c->owned_buttons|=bit;return 1;
    }
    if(action==MIXER_STOP){
        if(down&&sample_record_ui_mixer_record)sample_record_ui_mixer_record(1);
        return 0; /* The same Stop still stops the native transport. */
    }
    if(action==MIXER_SAMPLE_RECORD){
        if(!down&&(c->owned_buttons&bit)){c->owned_buttons&=~bit;return 1;}
        if(down&&c->active&&c->view.synth_page&&!c->naming&&sample_record_ui_mixer_record){
            if(ticket!=c->ticket)return 1;
            synth_release_all(c);sample_record_ui_mixer_record(0);
            c->message=sample_record_ui_notice?sample_record_ui_notice():"Synth audio -> Seq";
            c->owned_buttons|=bit;return 1;
        }
        return 0;
    }
    if(action==MIXER_RECORD){
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
    if(!down&&(c->owned_buttons&bit)){c->owned_buttons&=~bit;return 1;}
        if(down&&c->active&&c->view.synth_page&&!c->naming&&sample_record_ui_mixer_capturing&&sample_record_ui_mixer_capturing()){
            c->message="Finish Synth audio before MIDI recording";c->owned_buttons|=bit;return 1;
        }
        if(down&&c->active&&c->view.synth_page&&!c->naming&&am_synth_record_mode_get&&am_synth_record_mode_get()){
            if(!am_synth_record_mode_set||!am_synth_record_mode_set(0)){c->message="MIDI mode unavailable";c->owned_buttons|=bit;return 1;}
        }
        if(down&&c->active&&c->view.synth_page&&!c->naming&&am_synth_record_mode_get&&!am_synth_record_mode_get()&&workflow_synth_record_ensure){
            int state=workflow_synth_record_ensure();
            if(state<=0){c->message=state==-1?"MIDI: No free Synth note slot":"MIDI binding unavailable";c->owned_buttons|=bit;return 1;}
            unsigned carrier;
            if(workflow_synth_record_target&&workflow_synth_record_target(&carrier)){
                snprintf(c->synth_record_message,sizeof c->synth_record_message,"MIDI %c%02u: Seq > Piano Roll",'A'+carrier/16,carrier%16+1);c->message=c->synth_record_message;
            }else c->message="MIDI notes: Seq Rec + Play";
        }
#endif
        return 0;
    }
    if(action==MIXER_LOOP){
        if(!down&&c->plugin_loop_owned){external_buttons_end(c);c->plugin_loop_owned=0;return 1;}
        uint64_t ref=external_editor_ref(c);
        if(down&&(ref||c->plugin_loop_owned)){
            if(c->plugin_loop_owned)return 1;
            c->plugin_loop_owned=1;c->message="";
            unsigned buttons=am_external_ui_button_count?am_external_ui_button_count(ref):0;
            if(buttons){c->view.plugin_buttons=1;c->view.plugin_button_page=0;c->view.plugin_button_ref=ref;}
            else c->message="No mapped plugin buttons";
            return 1;
        }
    }
    if((action==MIXER_LEVELS||action==MIXER_LOOP)&&!(c->active&&(c->view.synth_page||(action==MIXER_LEVELS&&c->view.source_page==1))&&!c->naming)){if(action==MIXER_LOOP)c->view.synth_pick=0;return 0;} /* stock Loop outside the synth instrument editor */
    if(action==MIXER_LOOP){
        /* Key setup belongs to every instrument, AM modules only to AM Synth. */
        if(c->view.synth_page&&external_synth_ref(c)){
            c->view.synth_pick=0;
            if(down)c->message="Loop buttons: return from Key setup first";
            return 1;
        }
        c->view.synth_pick=down!=0;return 1;
    }
    if(action==MIXER_SHIFT){
        if(c->shift!=(down!=0))pickup(c);
        c->shift=down!=0;
        return 0;
    }
    if(c->view.plugin_buttons&&action!=MIXER_NATIVE_MODE){
        if(down)c->owned_buttons|=bit;else c->owned_buttons&=~bit;return 1;
    }
    if(action==MIXER_ERASE&&!c->naming&&c->active&&(c->erase_held||(!c->shift&&!c->view.synth_keys&&!c->view.synth_pick))){
        if(ticket!=c->ticket)return 1;
        if(down){if(!c->erase_held){c->erase_held=1;c->erase_used=0;}c->owned_buttons|=bit;}
        else{int used=c->erase_used;c->erase_held=c->erase_used=0;c->owned_buttons&=~bit;
            if(!used&&c->view.page==MIXER_KNOB_FX&&c->fx_editing&&!c->view.fx_delete)request_fx_delete(c,0);}
        return 1;
    }
    if(!down&&(c->owned_buttons&bit)){c->owned_buttons&=~bit;return 1;}
    if(down&&(c->owned_buttons&bit))return 1;
    int bank_action=action>=MIXER_BANK&&action<=MIXER_BANK_PREVIOUS;
    if(action==MIXER_ERASE&&!c->naming&&(c->view.page!=MIXER_KNOB_FX||!c->fx_editing)){
        /* Shift+Erase in the Mixer must not reach the stock Copy-from-pads gesture. */
        if(down&&c->active&&c->shift){c->owned_buttons|=bit;return 1;}
        return 0;
    }
    int bank_page=c->view.page==MIXER_ASSIGN||c->view.page==MIXER_INSPECT;
    int history=bank_action&&action!=MIXER_BANK&&c->shift&&!c->naming;
    if(bank_action&&!bank_page&&!history&&!c->naming&&
       c->view.page!=MIXER_OVERVIEW&&c->view.page!=MIXER_KNOB_FX)return 0;
    if(action==MIXER_NATIVE_MODE){if(down&&c->active)mixer_control_close(c);return 0;}
    if(!c->active)return 0;
    if(ticket!=c->ticket)return 1;
    if(!down)return 1;
    c->owned_buttons|=bit;c->message="";
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c->view.source_page&&!c->naming&&source_button(c,action))return 1;
#elif defined(MPC_MULTI_INPUT_STAGE1)
    if(c->view.source_page&&!c->naming){
        unsigned page=c->view.source_page,id=source_id(page);
        if(action==MIXER_B1){c->view.source_page=0;c->view.master=1;pickup(c);}
        else if((action==MIXER_B2||action==MIXER_LEVELS)&&page==1){
            c->view.source_page=0;c->view.synth_page=1;c->view.synth_cursor=0;c->view.master=2;
            c->view.synth_keys=am_synth_keys_get?(unsigned)am_synth_keys_get():0;
            if(am_synth_keys_get_cfg){unsigned l,r,sc,o,t;am_synth_keys_get_cfg(&l,&r,&sc,&o,&t,NULL);c->view.synth_layout=l%4;c->view.synth_root=r;c->view.synth_scale=sc;c->view.synth_octave=o;c->view.synth_transpose=t;}
            if(action==MIXER_LEVELS)synth_keyboard_toggle(c);
            else c->view.synth_keys_setup=0;
        }else if(action==MIXER_B2&&page!=1){
            unsigned mode=source_id(page)==SOURCE_REAR_STEREO?REAR_DUAL:REAR_STEREO;
            if(!rear_set_setting(0,REAR_MODE,mode))c->message="Stop Rear recording to change mode";
            pickup(c);
        }else if(action==MIXER_B3)source_channel_set(id,SOURCE_MONITOR,!source_channel_get(id,SOURCE_MONITOR));
        else if(action==MIXER_MUTE)source_channel_set(id,SOURCE_MUTE,!source_channel_get(id,SOURCE_MUTE));
        return 1;
    }
#endif
    if(!c->naming&&c->view.synth_page){
        if(action==MIXER_KNOB){
            /* Leave the instrument without changing its binding or audio owner.
             * Shift opens the same Synth channel chain as its Mixer source tile. */
            synth_release_all(c);c->view.synth_page=c->view.synth_plugin_browser=0;
            c->view.synth_keys_setup=c->view.synth_pick=c->synth_browser_from_source=0;
            clear_fx_page(c);c->held_tracks=0;c->view.master=0;c->view.cursor=0;
#ifdef MPC_MULTI_INPUT_STAGE2
            c->view.source_page=c->shift?1u:0u;c->view.source_tab=c->shift?1u:0u;
#else
            c->view.source_page=0;
#endif
            c->view.selected=c->shift?0u:1u<<c->view.primary;
            c->view.page=c->shift?MIXER_KNOB_FX:MIXER_OVERVIEW;c->temporary=c->shift?2u:0u;
            if(c->shift){c->view.fx_slot=0;open_fx(c);}
            pickup(c);return 1;
        }
        if(action==MIXER_SELECT&&c->shift){c->synth_browser_from_source=0;c->view.synth_plugin_browser^=1u;c->view.synth_plugin_index=0;return 1;}
        if(c->view.synth_plugin_browser){
            if(action==MIXER_B1){
                c->view.synth_plugin_browser=0;
                if(c->synth_browser_from_source){
                    c->view.synth_page=0;c->view.source_page=1;c->view.source_tab=0;
                    c->view.page=MIXER_OVERVIEW;c->view.master=0;pickup(c);
                }
                c->synth_browser_from_source=0;
            }
            else if(action==MIXER_SELECT){uint64_t ref=c->view.synth_plugin_index&&am_external_instrument_state?am_external_instrument_state(c->view.synth_plugin_index-1):0;
                if(c->view.synth_plugin_index&&!ref){c->message="Plugin unavailable";return 1;}
                synth_release_all(c);external_synth_put(c,ref);c->parameter_page=0;c->view.synth_plugin_browser=0;c->synth_browser_from_source=0;c->view.synth_keys_setup=0;pickup(c);}
            return 1;
        }
        uint64_t external_ref=external_synth_ref(c);
        if(external_ref&&!c->view.synth_keys_setup){
            if(action==MIXER_SELECT)return 1; /* DATA push selects in browsers, never changes plugin pages. */
            if((action==MIXER_BANK_NEXT||action==MIXER_BANK_PREVIOUS)&&external_step(c,external_ref,action==MIXER_BANK_NEXT?1:-1,1))return 1;
            if(action==MIXER_B3&&c->shift&&am_external_ui_toggle){am_external_ui_toggle(external_ref);pickup(c);return 1;}
        }
        if(action==MIXER_B1){synth_release_all(c);c->view.synth_page=0;
#ifdef MPC_MULTI_INPUT_STAGE1
            c->view.source_page=1;c->view.source_tab=0;c->view.page=MIXER_OVERVIEW;c->view.master=0;
#endif
            if(music_global_sync)music_global_sync(1);}
        else if(action==MIXER_B2&&c->shift&&am_synth_record_mode_set){
            if((rear_native_busy&&rear_native_busy())||(song_ui_arrange_midi_status&&song_ui_arrange_midi_status(NULL))||(step_native_transport_state&&(step_native_transport_state()&4u))){c->message="Finish recording before changing type";return 1;}
            synth_release_all(c);unsigned mode=am_synth_record_mode_get?am_synth_record_mode_get():0;
            c->message=am_synth_record_mode_set(!mode)?(mode?"Record MIDI: Seq Rec + Play":"Record Audio: use Sample Record"):"Synth record setting unavailable";
        }
        else if(action==MIXER_B3&&am_synth_note){
            /* Hold the last 16 Levels note played (C4 if none yet); with Hold on, B3 moves it to a newer note, otherwise releases. */
            unsigned want=c->synth_last?c->synth_last:60u;
            if(am_synth_hold_set){
                if(c->synth_hold&&want==c->synth_hold_note){am_synth_hold_set(-1);c->synth_hold=0;if(synth_pitch_down(c,want))am_synth_note(want,100,1);}
                else{c->synth_hold_note=(uint8_t)want;c->synth_hold=1;am_synth_hold_set((int)want);}
                return 1;
            }
            if(c->synth_hold&&want!=c->synth_hold_note&&c->view.synth_keys){if(!synth_pitch_down(c,c->synth_hold_note))am_synth_note(c->synth_hold_note,0,0);c->synth_hold_note=(uint8_t)want;if(!synth_pitch_down(c,want))am_synth_note(want,100,1);}
            else if(c->synth_hold){if(!synth_pitch_down(c,c->synth_hold_note))am_synth_note(c->synth_hold_note,0,0);c->synth_hold=0;}
            else{c->synth_hold_note=(uint8_t)want;c->synth_hold=1;if(!synth_pitch_down(c,want))am_synth_note(want,100,1);}
        }
        else if(action==MIXER_B2)c->view.synth_keys_setup^=1u;
        else if((action==MIXER_BANK_NEXT||action==MIXER_BANK_PREVIOUS)&&!external_ref){
            int m=(int)mixer_view_synth_module(c->view.synth_cursor)+(action==MIXER_BANK_NEXT?1:-1);
            if(m>=0&&m<5)synth_goto_module(c,(unsigned)m);}
        else if(action==MIXER_LEVELS)synth_keyboard_toggle(c);
        return 1;
    }
    if(!c->naming&&INPUT_PAGE(c)&&c->view.input_tuner){
        /* The tuner window is modal: B1, B2, B3 and DATA go back. */
        if(action==MIXER_B1||action==MIXER_B2||action==MIXER_B3||action==MIXER_SELECT)c->view.input_tuner=0;
        return 1;
    }
    if(c->naming){
        if(action==MIXER_B1)c->naming=0;
        else if(action==MIXER_B3&&c->naming==2){
            char text[MIXER_NAME_BYTES]={0};
            if(c->name.length&&!phone_utf8(&c->name,text,sizeof(text))){c->message="Bad text";return 1;}
            fx_mixer_search_set("");c->view.catalog_filter=0;
            if(text[0]&&!fx_mixer_filtered_count(0)){c->message="No effect found";return 1;}
            fx_mixer_search_set(text);c->view.cursor=0;c->naming=0;
        }else if(action==MIXER_B3){
            char name[MIXER_NAME_BYTES]={0};
            if(!phone_utf8(&c->name,name,sizeof(name))){c->message="Name required (max 31 bytes)";return 1;}
            if(strcmp(selected(c)->name,name)){memcpy(selected(c)->name,name,sizeof(name));c->name_since=0;changed(c);}
            c->naming=0;
        }else if((action==MIXER_ERASE||action==MIXER_B2)&&c->shift){
            /* Shift+Erase clears the whole name, as in Search. */
            phone_move(&c->name,(int)c->name.length);while(c->name.length&&phone_delete(&c->name,0));
        }else if(action==MIXER_ERASE||action==MIXER_B2)phone_delete(&c->name,!c->name.enabled&&c->name.cursor<c->name.length);
        else if(action==MIXER_SELECT||action==MIXER_BANK_NEXT)phone_move(&c->name,1);
        else if(action==MIXER_BANK_PREVIOUS)phone_move(&c->name,-1);
        return 1;
    }
    if(c->view.fx_delete){
        if(action==MIXER_B1)c->view.fx_delete=MIXER_DELETE_NONE;
        else if(action==MIXER_B3){
            struct fx_chain_config *chain=&selected(c)->fx;
            if(c->view.fx_delete==MIXER_DELETE_POINT){
                if(c->view.fx_slot<chain->count){
                    struct fx_stage *stage=chain->stage+c->view.fx_slot;
                    unsigned point=c->parameter_page;
                    if(stage->kind==FX_STAGE_EQ&&point<stage->eq.count){
                        struct fx_eq_config *eq=&stage->eq;
                        --eq->count;
                        memmove(eq->band+point,eq->band+point+1,(eq->count-point)*sizeof(eq->band[0]));
                        eq->band[eq->count]=(struct fx_eq_band){0};
                        c->parameter_page=c->view.cursor=point<eq->count?point:eq->count?eq->count-1:0;
                        changed(c);
                    }
                }
                c->view.fx_delete=MIXER_DELETE_NONE;
            }else if(c->view.fx_slot<chain->count){
                memset(chain->stage+c->view.fx_slot,0,sizeof(chain->stage[0]));
                while(chain->count&&chain->stage[chain->count-1].kind==FX_STAGE_EMPTY)--chain->count;
                open_fx(c);changed(c);
            }
        }
        return 1;
    }
    if(c->view.page==MIXER_INSPECT){
        if(action==MIXER_B2||action==MIXER_B3){
            c->view.route_tab=(c->view.route_tab+(action==MIXER_B2?MIXER_ROUTE_TABS-1:1))%MIXER_ROUTE_TABS;
            c->view.route_focus=c->view.route_tab==MIXER_ROUTE_KEYS?1:0;
            return 1;
        }
        if(action==MIXER_SELECT&&c->view.route_tab){
            if(c->view.route_tab==MIXER_ROUTE_KEYS)route_open_key(c);
            else c->view.route_focus=(c->view.route_focus+1)%3;
            return 1;
        }
    }
    if(action==MIXER_ERASE&&c->shift&&c->view.page==MIXER_KNOB_FX&&c->fx_editing&&!c->catalog&&!c->view.fx_delete){
        struct fx_chain_config*chain=&selected(c)->fx; /* Shift+Erase: Copy the selected effect */
        if(c->view.fx_slot>=chain->count)c->message="Select an effect to copy";
        else{c->fx_clipboard=chain->stage[c->view.fx_slot];c->fx_copied=1;c->message="Effect copied";}
        return 1;
    }
    if(action==MIXER_ERASE){request_fx_delete(c,0);return 1;}
    if(action==MIXER_MUTE&&c->view.master==2){c->desired.input.mix.mute^=1u;changed(c);return 1;} /* Mute button = Input mute */
    if(action==MIXER_MUTE){
        if(c->view.page==MIXER_INSPECT)return 1;
        if(!c->shift)group_gate(c,0);
        else for(unsigned i=0;i<MIXER_TRACKS;++i)if(c->desired.track[i].mix.mute){
            c->desired.track[i].mix.mute=0;changed(c);
        }
        return 1;
    }
    /* One Shift mapping in the list, catalog and every effect editor. */
    if(c->shift&&c->view.page==MIXER_KNOB_FX&&c->fx_editing&&(action==MIXER_B2||action==MIXER_B3)){
        /* Shift+B2 = Chain Bypass, Shift+B3 = Paste FX (Copy is Shift+Erase). */
        if(action==MIXER_B2){selected(c)->fx_bypass^=1;changed(c);}
        else if(!c->fx_copied)c->message="No effect copied";
        else{
            /* The pinned compressor cannot be replaced: paste into an insert. */
            if(comp_pinned(c)){
                if(selected(c)->fx.count>=MIXER_FX_SLOTS){c->message="FX chain full";return 1;}
                c->view.fx_slot=selected(c)->fx.count;
            }
            struct fx_stage pasted=c->fx_clipboard;
            if(pasted.kind==FX_STAGE_EXTERNAL&&(!am_external_stage_clone||!am_external_stage_clone(&pasted))){c->message="Cannot copy plugin state";return 1;}
            if(put_fx(c,&pasted))c->message="Effect pasted";
        }
        return 1;
    }
    if(c->catalog&&action==MIXER_B2){ /* Add Effect: search by name */
        phone_init(&c->name,MIXER_NAME_BYTES-1);
        if(phone_sync(&c->name,fx_mixer_search_get(),0)){c->naming=2;if(name_pads_default)phone_enable(&c->name,1);}
        return 1;
    }
    if(c->catalog&&action==MIXER_B3)return 1;
    if(c->view.page==MIXER_KNOB_FX&&c->view.fx_parameters&&!c->catalog){
        struct mixer_channel*ch=selected(c);
        if(c->view.fx_slot<ch->fx.count&&ch->fx.stage[c->view.fx_slot].kind==FX_STAGE_EXTERNAL){
            uint64_t ref=ch->fx.stage[c->view.fx_slot].external_state;
            if(action==MIXER_B3&&!c->shift&&am_external_ui_toggle){am_external_ui_toggle(ref);pickup(c);return 1;}
            if((action==MIXER_BANK_NEXT||action==MIXER_BANK_PREVIOUS)&&!c->shift&&
                external_step(c,ref,action==MIXER_BANK_NEXT?1:-1,1)){pickup(c);return 1;}
            if(action==MIXER_SELECT&&!c->shift)return 1;
        }
    }
    if(c->view.page==MIXER_KNOB_FX&&c->fx_editing&&!c->catalog&&comp_pinned(c)&&
       (action==MIXER_SELECT||action==MIXER_B2||action==MIXER_B3)){
        if(action==MIXER_SELECT){
            if(!c->view.fx_parameters){
                if(!comp_available())c->message="Open the compressor once (Shift+Pad 5)";
                else if(c->shift){if(comp_ops->bypass)comp_ops->bypass();} /* Shift+DATA: Bypass, as on the other slots */
                else c->view.fx_parameters=1;
            }else if(c->shift&&comp_available()&&comp_ops->warm)comp_ops->warm();
        }else if(!c->view.fx_parameters&&action==MIXER_B2&&!c->shift){
            if(comp_available()&&comp_ops->bypass)comp_ops->bypass();
        }else if(c->view.fx_parameters){
            if(action==MIXER_B2){
                if(comp_available()&&comp_ops->bypass)comp_ops->bypass();
            }else if(comp_available()){
                if(comp_ops->type)comp_ops->type();
            }
        }
        return 1;
    }
    if(history){
        if(c->view.page==MIXER_INSPECT)return 1;
        c->history_request=action==MIXER_BANK_PREVIOUS?-1:1;return 1;
    }
    if(bank_action&&c->view.page==MIXER_INSPECT&&c->view.route_tab){
        unsigned track=c->view.master?8:c->view.primary;
        int previous=action==MIXER_BANK_PREVIOUS||(action==MIXER_BANK&&c->shift);
        route_track(c,(track+(previous?8:1))%9);
        return 1;
    }
    if(bank_action){
        int inspect=c->view.page==MIXER_INSPECT;
        int bank_key=action==MIXER_BANK;
        int previous=action==MIXER_BANK_PREVIOUS||(bank_key&&c->shift);
        /* Pad FX / Assign: +/- browse tracks; PAD BANK changes pad banks.
         * Read-only Routing retains its existing navigation. */
        int track_action=c->view.page==MIXER_ASSIGN?!bank_key:inspect?bank_key:!bank_key;
        if(track_action){
            browse_track(c,previous);
        }else if(bank_page){
            c->view.bank=(c->view.bank+(previous?7:1))%8;
            c->view.sound=c->view.bank*16+c->view.sound%16;
        }
    }else if(INPUT_PAGE(c)&&(action==MIXER_B1||(!c->shift&&(action==MIXER_B2||action==MIXER_B3)))){
        /* Input page: B1 Back, B2 FX, B3 ROUTE. */
        if(action==MIXER_B1){c->view.master=1;clear_fx_page(c);c->view.page=MIXER_OVERVIEW;c->temporary=0;c->view.cursor=PARAM_LEVEL;}
        else{c->view.input_tab=action==MIXER_B2?1u:2u;c->view.cursor=0;c->view.input_edit=0;}
    }else if(INPUT_PAGE(c)&&c->view.input_tab!=1&&action==MIXER_SELECT){
        /* ROUTE: DATA click selects the row for editing, a second click accepts. */
        if(c->view.input_tab==2){
            unsigned id=mixer_view_input_row(c->view.cursor,input_kind());
            if(id==0)c->view.input_tuner=1;
            else if(id==3&&music_rec_get&&music_rec_get(0)!=1)c->message="Record track: set Record via to Track";
            else c->view.input_edit^=1u;
        }
    }else if(action==MIXER_B1){
        if(c->view.master==2&&c->view.page==MIXER_KNOB_FX&&!c->catalog&&!c->view.fx_parameters)c->view.master=1;
        if(c->view.page==MIXER_KNOB_FX&&(c->catalog||c->view.fx_parameters)){open_fx(c);return 1;}
        if(c->view.page!=MIXER_OVERVIEW){c->view.page=MIXER_OVERVIEW;c->temporary=0;c->view.cursor=PARAM_LEVEL;}
        else{c->exit_requested=1;mixer_control_close(c);}
    }else if(c->view.page==MIXER_KNOB_FX&&c->fx_editing&&
             action==MIXER_B2&&!c->view.fx_parameters){
        struct fx_chain_config*chain=&selected(c)->fx;
        if(c->shift){selected(c)->fx_bypass^=1;changed(c);} /* Shift+B2 = Chain Bypass */
        else if(c->view.fx_slot<chain->count&&chain->stage[c->view.fx_slot].kind!=FX_STAGE_EMPTY){chain->stage[c->view.fx_slot].bypass^=1;changed(c);}
        else c->message="Select an effect to bypass";
    }else if(action==MIXER_B2&&c->view.page==MIXER_KNOB_FX&&c->view.fx_parameters){
        selected(c)->fx.stage[c->view.fx_slot].bypass^=1;changed(c);
    }else if(action==MIXER_B2&&c->view.page==MIXER_OVERVIEW){
        if(!c->shift){
            clear_fx_page(c);c->view.page=MIXER_INSPECT;c->temporary=1;return 1;
        }
        if(!one(c)){c->message="Select one Track";return 1;}
        phone_init(&c->name,MIXER_NAME_BYTES-1);
        if(phone_sync(&c->name,selected(c)->name,0)){c->naming=1;if(name_pads_default)phone_enable(&c->name,1);}
    }else if(action==MIXER_B2&&c->view.page==MIXER_ASSIGN&&!c->shift){
        c->view.pad_lock^=1;
    }else if(action==MIXER_B3){
        if(c->view.page==MIXER_KNOB_FX&&c->fx_editing){
            if(c->shift){ /* Shift+B3 = Paste FX; Copy is Shift+Erase */
                if(!c->fx_copied)c->message="No effect copied";
                else if(put_fx(c,&c->fx_clipboard))c->message="Effect pasted";
            }
            else group_gate(c,1);
        }else if(c->view.page==MIXER_OVERVIEW&&c->shift){
            clear_solos(c);
        }else if(c->view.page==MIXER_OVERVIEW||c->view.page==MIXER_ASSIGN)group_gate(c,1);
    }else if(action==MIXER_PAD_FX){
        if(c->view.master==2){c->view.master=1;clear_fx_page(c);c->view.page=MIXER_OVERVIEW;return 1;}
        if(c->view.page==MIXER_ASSIGN||c->view.page==MIXER_INSPECT){c->view.page=MIXER_OVERVIEW;c->temporary=0;return 1;}
        if(!c->shift&&!one(c)){c->message="Select one Track";return 1;}
        clear_fx_page(c);c->view.page=c->shift?MIXER_INSPECT:MIXER_ASSIGN;c->temporary=1;
        c->view.pad_lock=1;
    }else if(action==MIXER_KNOB){
        if(c->shift&&c->view.page==MIXER_OVERVIEW){
            c->view.master=2;c->view.selected=0;c->held_tracks=0;clear_fx_page(c);c->view.input_tab=1;c->view.input_edit=0;c->view.input_tuner=0;
            c->view.page=MIXER_KNOB_FX;c->temporary=2;c->view.fx_slot=0;open_fx(c);return 1;
        }
        if(c->view.master==2)c->view.master=1;
        if(c->view.page==MIXER_KNOB_FX){clear_fx_page(c);c->view.page=MIXER_OVERVIEW;c->temporary=0;c->view.cursor=PARAM_LEVEL;return 1;}
        if(c->fx_editing&&!one(c)){c->message="Select one Track";return 1;}
        c->view.page=MIXER_KNOB_FX;c->temporary=2;c->view.fx_slot=0;open_fx(c);
        if(!c->fx_editing)c->message="Track FX: coming later";
    }else if(action==MIXER_SELECT){
        if(c->view.page==MIXER_OVERVIEW||c->view.page==MIXER_ASSIGN){
            unsigned last=c->view.master?PARAM_PAN:PARAM_COLOUR;
            c->view.cursor=c->view.cursor>=last?PARAM_LEVEL:c->view.cursor+1;
        }
        else if(c->view.page==MIXER_KNOB_FX&&c->fx_editing){struct mixer_channel*ch=selected(c);
            if(c->catalog){struct fx_stage stage;
                if(fx_mixer_catalog_stage(fx_mixer_filtered_index(c->view.catalog_filter,c->view.cursor),c->rate,&stage)){
                    if(stage.kind==FX_STAGE_EQ)stage.eq.count=1;
                    put_fx(c,&stage);
                }else{
                    unsigned index=fx_mixer_filtered_index(c->view.catalog_filter,c->view.cursor);
                    const struct fx_catalog_entry*entry=fx_mixer_catalog_at(index);
                    const char*reason=entry&&AM_EXTERNAL_ID(entry->id)&&am_external_error?am_external_error():NULL;
                    snprintf(c->fx_select_error,sizeof c->fx_select_error,"%s",reason&&*reason?reason:"Cannot add selected effect");
                    c->message=c->fx_select_error;
                }
            }else if(c->view.fx_slot>=ch->fx.count||ch->fx.stage[c->view.fx_slot].kind==FX_STAGE_EMPTY||(c->shift&&!c->view.fx_parameters)){
                unsigned free_slot=c->view.fx_slot;while(free_slot<ch->fx.count&&ch->fx.stage[free_slot].kind!=FX_STAGE_EMPTY)++free_slot;
                if(free_slot>=MIXER_FX_SLOTS){c->message="FX chain full";return 1;}
                c->catalog=1;c->view.cursor=0;fx_mixer_search_set("");if(c->view.catalog_filter>=fx_mixer_category_count())c->view.catalog_filter=0;}
            else if(c->view.fx_parameters){
                struct fx_stage*stage=ch->fx.stage+c->view.fx_slot;
                if(c->shift&&stage->kind==FX_STAGE_EQ){
                    struct fx_eq_config*eq=&stage->eq;
                    if(eq->count>=MIXER_EQ_POINTS)c->message="Four EQ points maximum";
                    else{unsigned point=eq->count++;eq->band[point]=mixer_eq_point_default(point,c->rate);
                        c->parameter_page=c->view.cursor=point;changed(c);}
                }else select_fx_page(c,stage,1,1);
            }
            else c->view.fx_parameters=1;
        }
    }
    return 1;
}
int mixer_control_pad(struct mixer_control*c,unsigned pad,int down,uint64_t ticket)
{
    if(!c||pad>=16)return 0;
    unsigned bit=1u<<pad;
    if(!down&&(c->plugin_owned_pads&bit)){
        if((c->plugin_momentary&bit)&&am_external_fx_button)am_external_fx_button(c->plugin_pad_ref[pad],c->plugin_pad_parameter[pad],AM_EXTERNAL_MOMENTARY,0);
        c->plugin_momentary&=~bit;c->plugin_owned_pads&=~bit;c->view.plugin_button_held&=~bit;return 1;
    }
    if(down&&(c->plugin_owned_pads&bit))return 1;
    if(down&&c->active&&c->view.plugin_buttons){
        if(ticket!=c->ticket)return 1;
        c->plugin_owned_pads|=bit;
        struct am_external_button b={0};uint64_t ref=c->view.plugin_button_ref;
        if(!am_external_ui_button_info||!am_external_ui_button_info(ref,c->view.plugin_button_page*16+pad,&b))return 1;
        if(!b.enabled){c->message="Plugin action unavailable";return 1;}
        if(b.kind!=AM_EXTERNAL_TOGGLE){
            if(!am_external_fx_button||!am_external_fx_button(ref,b.parameter,b.kind,1)){c->message="Plugin action queue full";return 1;}
            if(b.kind==AM_EXTERNAL_MOMENTARY){c->plugin_momentary|=bit;c->plugin_pad_ref[pad]=ref;c->plugin_pad_parameter[pad]=b.parameter;}
        }else{
            if(b.release_held&&c->plugin_momentary)external_buttons_release(c);
            int step=(int)lroundf(b.value*(b.steps-1))+(c->shift?-1:1);step=(step%(int)b.steps+(int)b.steps)%(int)b.steps;
            struct fx_stage stage={0};stage.kind=FX_STAGE_EXTERNAL;stage.external_state=ref;
            if(!am_external_stage_set||!am_external_stage_set(&stage,b.parameter,(float)step/(b.steps-1))){c->message="Cannot change plugin button";return 1;}
            if(am_external_fx_button_set&&!am_external_fx_button_set(ref,b.parameter,(float)step/(b.steps-1))){c->message="Plugin action queue full";return 1;}
            if(c->view.synth_page)external_synth_put(c,stage.external_state);
            else{selected(c)->fx.stage[c->view.fx_slot].external_state=stage.external_state;changed(c);}
            c->view.plugin_button_ref=stage.external_state;
        }
        c->view.plugin_button_held|=bit;c->message="";return 1;
    }
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
    if(!down&&(c->synth_performance_notes&bit)){
     if(c->synth_performance_audio&bit){if(workflow_synth_audio_pad_queue)workflow_synth_audio_pad_queue(pad,0,0,0);}
     else if(workflow_synth_pad_queue)workflow_synth_pad_queue(pad,0,0,0);
     c->synth_performance_notes&=~bit;c->synth_performance_audio&=~bit;c->owned_pads&=~bit;return 1;
    }
    if(!down&&(c->synth_trial_notes&bit)){workflow_synth_pad(pad,0,0,0);c->synth_trial_notes&=~bit;c->owned_pads&=~bit;return 1;}
#endif
    if(!down&&(c->synth_notes&bit)){unsigned note=c->synth_pad_note[pad];c->synth_notes&=~bit;if(am_synth_note&&!(c->synth_hold&&c->synth_hold_note==note&&!am_synth_hold_set)&&!synth_pitch_down(c,note))am_synth_note(note,0,0);c->owned_pads&=~bit;return 1;}
    if(!down&&(c->owned_pads&bit)){if(c->naming)phone_pad(&c->name,pad+1,0,name_time());c->owned_pads&=~bit;if(pad<8)c->held_tracks&=~bit;return 1;}
    if(down&&(c->owned_pads&bit))return 1;
    if(!c->active)return 0;
    if(ticket!=c->ticket)return 1;
    if(!down)return 1;
    c->owned_pads|=bit;
#ifdef MPC_MULTI_INPUT_STAGE2
    /* A keyboard/module chooser owns physical pads. Leaving the plain
     * instrument editor restores the mixer surface before interpreting them. */
    if(c->view.synth_page&&!c->naming&&!c->view.synth_keys&&!c->view.synth_pick){
        synth_release_all(c);c->view.synth_page=0;c->view.master=0;c->view.source_page=1;c->view.source_tab=0;c->view.page=MIXER_OVERVIEW;
    }
    if(!c->naming&&!c->view.synth_page&&!mixer_view_sound_pads(&c->view))pad=mixer_surface_pad(pad);
#endif
#ifdef MPC_MULTI_INPUT_STAGE1
    if(!c->naming&&!c->view.synth_page&&!c->view.fx_delete&&
       (c->view.page==MIXER_OVERVIEW||c->view.page==MIXER_KNOB_FX)&&pad>=12&&pad<=14){
        if(pad!=12&&rear_native_source_set){
#ifndef MPC_MULTI_INPUT_STAGE2
            if(!rear_native_source_set(1)){c->message="Rear source unavailable; stop recording";return 1;}
            if(input_fx_set_mode)input_fx_set_mode(1);
#endif
        }
        int chain=c->view.page==MIXER_KNOB_FX;
        clear_fx_page(c);c->view.source_page=pad==12?1:pad==13?2:3;c->view.source_tab=chain?1:0;c->view.selected=0;c->held_tracks=0;c->view.master=0;c->view.page=chain?MIXER_KNOB_FX:MIXER_OVERVIEW;if(chain){c->view.fx_slot=0;open_fx(c);}pickup(c);return 1;
    }
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c->view.source_page&&pad>=8&&pad<12){c->view.source_tab=1;c->view.page=MIXER_KNOB_FX;c->fx_editing=1;}
    if(c->view.source_page&&(pad<8||pad==15))c->view.source_page=0;
#else
    if(c->view.source_page)c->view.source_page=0;
#endif
#endif
    if(c->view.synth_page&&!c->naming&&c->view.synth_pick){if(!external_synth_ref(c)){int pg=mixer_view_synth_pad_page(pad);if(pg>=0)synth_goto_module(c,(unsigned)pg);}return 1;}
    if(c->view.synth_page&&!c->naming&&pad==13&&!c->view.synth_keys){c->owned_pads&=~bit;return 1;} /* unused pad: stay in the synth */
    if(c->view.synth_page&&!c->naming&&pad!=12&&!c->view.synth_keys){synth_release_all(c);c->view.synth_page=0;} /* pads navigate to other entities */
    if(c->view.synth_page&&!c->naming){if(c->view.synth_keys&&am_synth_note){unsigned n=synth_key_note(c,pad);c->synth_pad_note[pad]=(uint8_t)n;c->synth_last=(uint8_t)n;
        if(c->synth_hold&&c->synth_hold_note==n){c->synth_notes|=bit;return 1;}
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
        unsigned audio=workflow_synth_input_midi?!workflow_synth_input_midi():(am_synth_record_mode_get&&am_synth_record_mode_get()!=0);
        if(audio||(music_performance&&(music_performance(1,0)||music_performance(1,2)))){

         int accepted=audio?(workflow_synth_audio_pad_queue&&workflow_synth_audio_pad_queue(pad,n,c->synth_input_velocity?c->synth_input_velocity:100,1)):(workflow_synth_pad_queue&&workflow_synth_pad_queue(pad,n,c->synth_input_velocity?c->synth_input_velocity:100,1));
         if(accepted){c->synth_performance_notes|=bit;if(audio)c->synth_performance_audio|=bit;return 1;}
        }
        if(workflow_synth_pad(pad,n,c->synth_input_velocity?c->synth_input_velocity:100,1)){c->synth_trial_notes|=bit;return 1;}
#endif
        am_synth_note(n,100,1);c->synth_notes|=bit;}return 1;}
    if(pad==12&&!c->naming&&!c->view.fx_delete&&(c->view.page==MIXER_OVERVIEW||c->view.page==MIXER_KNOB_FX)&&am_synth_note){c->view.synth_page=1;c->view.synth_cursor=0;c->view.master=2;c->view.selected=0;c->held_tracks=0;{unsigned l,r,sc,o,t;if(am_synth_keys_get_cfg){am_synth_keys_get_cfg(&l,&r,&sc,&o,&t,NULL);c->view.synth_layout=l%4;c->view.synth_root=r;c->view.synth_scale=sc;c->view.synth_octave=o;c->view.synth_transpose=t;}} /* Record's K knobs may have changed them */c->view.synth_keys=am_synth_keys_get?(unsigned)am_synth_keys_get():0;c->view.synth_keys_setup=0;if(am_synth_keys_cfg)am_synth_keys_cfg(c->view.synth_layout,c->view.synth_root,c->view.synth_scale,c->view.synth_octave,c->view.synth_transpose,c->view.synth_cols);c->owned_pads&=~bit;return 1;}
    if(c->naming){c->name.shift=c->shift;phone_pad(&c->name,pad+1,1,name_time());return 1;}
    int fx_pad=pad>=8&&pad<8+MIXER_FX_SLOTS;
    if(pad==14&&!c->view.fx_delete&&
#ifdef MPC_MULTI_INPUT_STAGE2
       !c->view.source_page&&
#endif
       (c->view.page==MIXER_OVERVIEW||c->view.page==MIXER_KNOB_FX)){
        c->view.master=2;c->view.selected=0;c->held_tracks=0;clear_fx_page(c);c->view.input_tab=1;c->view.input_edit=0;c->view.input_tuner=0;
        c->view.page=MIXER_KNOB_FX;c->temporary=2;c->view.fx_slot=0;open_fx(c);return 1;
    }
    if(c->erase_held&&!c->naming&&!c->view.fx_delete&&fx_pad&&
       (c->view.page==MIXER_OVERVIEW||c->view.page==MIXER_KNOB_FX)){
        c->erase_used=1;
        if(!one(c)){c->message="Select one Track";return 1;}
        unsigned slot=pad-8;
        if(slot>=selected(c)->fx.count){c->message="FX slot is empty";return 1;}
        c->view.page=MIXER_KNOB_FX;c->temporary=2;c->fx_editing=1;c->view.fx_slot=slot;
#ifdef MPC_MULTI_INPUT_STAGE2
        if(c->view.source_page)c->view.source_tab=1;
#endif
        open_fx(c);request_fx_delete(c,1);return 1;
    }
    if(INPUT_PAGE(c)&&c->view.input_tab!=1&&fx_pad)c->view.input_tab=1;
    if(c->view.page==MIXER_KNOB_FX&&c->view.fx_delete)return 1;
    if(c->view.page==MIXER_KNOB_FX&&c->fx_editing&&((pad<8&&!c->shift)||pad==15)){
        c->view.master=pad==15;c->view.selected=pad==15?0:bit;c->held_tracks=0;
        if(pad<8)c->view.primary=pad;
        c->view.fx_slot=0;c->view.input_tuner=0;open_fx(c);pickup(c);c->message="";return 1;
    }
    if(c->view.page==MIXER_INSPECT&&c->view.route_tab){
        if(pad<8||pad==15)route_track(c,pad==15?MIXER_TRACKS:pad);
        else if(c->view.route_tab==MIXER_ROUTE_KEYS&&fx_pad){
            route_value(c,1,(int)(pad-8));c->view.route_focus=1;
        }
        return 1;
    }
    if(c->view.page==MIXER_ASSIGN||c->view.page==MIXER_INSPECT){unsigned sound=c->view.bank*16+pad;c->view.sound=sound;
        if(c->view.page==MIXER_ASSIGN){
            unsigned current=c->desired.output[sound];
            if(!(c->present[sound/64]&(UINT64_C(1)<<(sound%64))))c->message="Empty pad";
            else if(c->view.pad_lock)c->message="Pad Lock: press B2 to unlock";
            else if(one(c)){
                unsigned target=c->view.master?0:c->view.primary+1;
                unsigned next=current==target?0:target;
                if(next!=current){c->desired.output[sound]=(unsigned char)next;changed(c);}
            }
        }
        return 1;
    }
    if(c->fx_editing&&fx_pad&&
       (c->view.page==MIXER_OVERVIEW||c->view.page==MIXER_KNOB_FX)){
        if(!one(c)){c->message="Select one Track";return 1;}
        unsigned slot=pad-8,used=selected(c)->fx.count;
        /* 5i device report: pressing the free slot's pad again (the first pad on an empty chain)
         * reopened Add Effect and reset the K3 filter. The open list now stays as it is. */
        if(c->catalog&&c->view.page==MIXER_KNOB_FX&&c->view.fx_slot==slot&&(slot>=used||selected(c)->fx.stage[slot].kind==FX_STAGE_EMPTY)){c->message="";return 1;}
        c->view.page=MIXER_KNOB_FX;c->temporary=2;c->view.fx_slot=slot;
        open_fx(c);
        if(slot<used&&selected(c)->fx.stage[slot].kind!=FX_STAGE_EMPTY)c->view.fx_parameters=1;
        else{c->catalog=1;c->view.cursor=0;fx_mixer_search_set("");if(c->view.catalog_filter>=fx_mixer_category_count())c->view.catalog_filter=0;}
        c->message="";
        return 1;
    }
    if(c->view.page==MIXER_KNOB_FX&&c->fx_editing){
        c->message="";
        if(pad<8&&!c->shift){c->view.primary=pad;c->view.selected=bit;c->view.master=0;c->view.fx_slot=0;}
        else if(pad<8){clear_fx_page(c);c->view.page=MIXER_OVERVIEW;c->temporary=0;}
        else if(pad==15){c->view.master=1;c->view.selected=0;c->view.fx_slot=0;}
        else return 1;
        if(c->view.page==MIXER_KNOB_FX){open_fx(c);return 1;}
    }
    if(pad<8){
        if(c->shift&&!c->view.master){
            /* Shift: add or remove one Track; the last Track stays selected. */
            unsigned next=c->view.selected^bit;
            if(next){c->view.selected=next;if(next&bit)c->view.primary=pad;
                else if(c->view.primary==pad){for(unsigned i=0;i<8;++i)if(next&(1u<<i)){c->view.primary=i;break;}}}
        }else if(!c->held_tracks||c->view.master){c->view.selected=bit;c->view.primary=pad;}
        else c->view.selected|=bit;
        c->held_tracks|=bit;c->view.master=0;pickup(c);
    }else if(pad==15){
        c->view.master=1;c->view.selected=0;c->held_tracks=0;
        if(c->view.cursor>PARAM_PAN)c->view.cursor=PARAM_LEVEL;
        pickup(c);
    }
    c->view.colour_edit=0;
    if(c->view.page==MIXER_KNOB_FX&&(pad<8||pad==15))open_fx(c);
    return 1;
}
float mixer_fader_db(unsigned value)
{
    if(!value)return -INFINITY;
    if(value>127)value=127;
    return am_fader_curve_db(fader_curve(),value);
}
static void move_fader(struct mixer_control*c,unsigned value)
{
    unsigned mask=c->view.selected;
    float db=mixer_fader_db(value);
    if(c->view.master||!(mask&(mask-1))||c->shift){
        each(c,set_level,db);
        return;
    }
    if(!c->last_fader_valid){
        c->last_fader=value;
        for(unsigned i=0;i<MIXER_TRACKS;++i)
            if(mask&(1u<<i))c->anchors[i]=c->desired.track[i].mix.level_db;
        c->last_fader_valid=1;
        return;
    }
    /* Keep moving the rest of the group when one track reaches its limit.
     * Anchors stay fixed so reversing the fader restores the original balance. */
    float offset=mixer_fader_db(value?value:1)-mixer_fader_db(c->last_fader?c->last_fader:1);
    for(unsigned i=0;i<MIXER_TRACKS;++i)if(mask&(1u<<i)){
        float anchor=c->anchors[i];
        float level=-INFINITY;
        if(value&&(isfinite(anchor)||offset>0))
            level=fmaxf(MIXER_LEVEL_MIN_DB,fminf(MIXER_LEVEL_MAX_DB,
                        fmaxf(MIXER_LEVEL_MIN_DB,anchor)+offset));
        if(c->desired.track[i].mix.level_db!=level){
            c->desired.track[i].mix.level_db=level;
            changed(c);
        }
    }
}
/* ROUTE rows: 0 Tuner, 1 Monitor, 2 Record via, 3 Record track, 4 Record FX, 5 Rear mode.
 * mode 0: delta steps, 1: absolute knob value, 2: reset to default. */
int mixer_control_synth_input(void){return input_fx_mode&&input_fx_mode()==2;}
/* Rear monitoring with Pan/Level runs through the mod's own Rear path, which needs Rear enabled and both channels
 * monitored (set by Rear Routing before). The Mixer controls must switch it on, or only the stock monitor plays. */
static void rear_custom_monitor_on(void){
    if(!rear_native_source||rear_native_source()!=1||!rear_setting||!rear_set_setting)return;
    rear_set_setting(0,REAR_ENABLED,1);
    /* Per-jack monitor switches are independent saved signal controls.
     * Enabling the master monitor or changing record mode must preserve them. */
}
const char*mixer_input_row_apply(unsigned row,int delta,int mode,unsigned value)
{
#ifdef MPC_MULTI_INPUT_STAGE3
    if(row==4){unsigned cur=sample_record_ui_record_tap?sample_record_ui_record_tap():1;int next=mode==2?1:mode==1?(int)(value*3/128):(int)cur+delta;next=next<0?0:next>2?2:next;return sample_record_ui_record_tap_set&&sample_record_ui_record_tap_set((unsigned)next)?NULL:"Stop recording to change Record tap";}
#endif
#ifdef MPC_MULTI_INPUT_STAGE3
    if(row==6){struct mixer_project p;int pending=0;if(!sample_record_mix_snapshot||!sample_record_mix_snapshot(&p,&pending)||pending)return "Wait for Mixer settings";
        int cur=p.source_split?(rear_setting&&rear_setting(0,REAR_MODE)==REAR_MIX?2:1):0;
        int next=mode==2?0:mode==1?(int)(value*3/128):cur+delta;next=next<0?0:next>2?2:next;
        if(rear_native_busy&&rear_native_busy())return "Stop recording to change input mode";
        if(rear_set_setting&&!rear_set_setting(0,REAR_MODE,next==2?REAR_MIX:next?REAR_DUAL:REAR_STEREO))return "Input mode unavailable";
        return sample_record_mix_set&&sample_record_mix_set(0,3,next!=0)?NULL:"Input mode unavailable";
    }
#endif
    if(row>=9&&row<=14){
        if(input_kind()!=1||!rear_setting||!rear_set_setting)return "Select Rear input";
        unsigned ch=(row-9)/3,column=(row-9)%3;
        unsigned field=column==0?REAR_LEVEL:column==1?REAR_PAN:REAR_MONITOR;
        int max=column==2?1:100,cur=(int)rear_setting(ch,field);
        int next=mode==2?(column==0?100:column==1?(ch?100:0):1):
            mode==1?(int)(value*(unsigned)(max+1)/128):cur+delta;
        next=next<0?0:next>max?max:next;
        if(!rear_set_setting(ch,field,(unsigned)next))return "Rear control unavailable";
        if(column==2&&next){
            rear_custom_monitor_on();
            if(!rear_native_monitor_set||!rear_native_monitor_set(2))return "Monitor unavailable";
        }
        return NULL;
    }
    if(row==0)return NULL; /* Tuner: display only */
    if(row==7){
        float cur=-40.f;if(!rear_native_threshold||!rear_native_threshold(&cur)||!rear_native_threshold_set)return "Threshold: not available";
        float next=mode==2?-40.f:mode==1?-60.f+(float)value*60.f/127.f:cur+(float)delta;
#ifdef MPC_MULTI_INPUT_STAGE3
        int choice=cur<=-96?0:(int)lroundf(fmaxf(0,fminf(60,cur+60)))+1;
        choice=mode==2?21:mode==1?(int)(value*62/128):choice+delta;choice=choice<0?0:choice>61?61:choice;next=choice?(float)choice-61:-96;
#endif
        return rear_native_threshold_set(next)?NULL:"Threshold: not available";
    }
    if(row==3&&music_rec_get&&music_rec_get(0)!=1)return "Record track: set Record via to Track";
    if(row==1){
        if(mode==2)return NULL;
        /* Off / Auto / On, for every source including Rear. */
        int cur=rear_native_monitor?rear_native_monitor():0;if(cur<0||cur>2)cur=0;
        int next=mode==1?(int)(value*3/128):cur+delta;next=next<0?0:next>2?2:next;
        if(!rear_native_monitor_set||!rear_native_monitor_set((unsigned)next))return "Monitor: open Sample Record";
        if(next>0)rear_custom_monitor_on();
    }else if(row<5){
        unsigned f=row-2,n=f==0?3u:f==1?8u:2u;
        if(!music_rec_set||!music_rec_get)return NULL;
        unsigned cur=music_rec_get(f),next;
        if(mode==2)next=f==2?1u:0u;
        else if(mode==1)next=value*n/128;
        else{int v=(int)cur+delta;next=(unsigned)(v<0?0:v>(int)n-1?(int)n-1:v);}
        music_rec_set(f,next);
    }else if(row==5||row==15){
        /* Source: Mic, Rear, USB, Resample (stock Input Config) and Synth, in one list. */
        if(!input_fx_set_mode||!input_fx_mode||!rear_native_source)return NULL;
        static const int native_src[4]={0,1,5,4};
        int src=rear_native_source(),fxm=(int)input_fx_mode(),cur=-1;
        if(fxm==2)cur=4;else if(src==6||src==7)cur=2;else for(int i=0;i<4;++i)if(native_src[i]==src)cur=i;
        if(cur<0)cur=0;
        int maximum=4;
#ifdef MPC_MULTI_INPUT_STAGE3
        if(row==5){int current=(int)source_input_menu_choice(src,fxm==2);
         int chosen=mode==2?0:mode==1?(int)(value*4/128):current+delta;
         return select_input_source((unsigned)(chosen<0?0:chosen>3?3:chosen));
        }
#endif
        int next=mode==2?0:mode==1?(int)(value*(unsigned)(maximum+1)/128):cur+delta;
        next=next<0?0:next>maximum?maximum:next;
        if(next==4){if(!rear_native_use_synth||!rear_native_use_synth())return "Source: stop recording first";}
        else{
            int want=native_src[next];if(want==5&&(src==6||src==7))want=src; /* keep the USB L/R choice */
            if(!rear_native_source_set||!rear_native_source_set(want))return "Source: stop recording first";
            if(fxm==2)input_fx_set_mode(1);
            if(want==1){
                /* Choosing Rear starts in Stereo mode. */
                if(src!=1&&rear_setting&&rear_set_setting&&rear_setting(0,REAR_MODE)!=REAR_STEREO&&!(rear_native_busy&&rear_native_busy()))
                    rear_set_setting(0,REAR_MODE,REAR_STEREO);
                rear_custom_monitor_on();
            }
        }
    }else if(row==6&&rear_native_source&&input_kind()==2){
        /* USB mode: stereo (5), left (6), right (7). Stock list: 0 Mic, 1 Rear, 2 Rear L, 3 Rear R, 4 Resample, 5 USB, 6 USB L, 7 USB R. */
        static const int usb[3]={5,6,7};
        int src=rear_native_source(),cur=src==6?1:src==7?2:0;
        int next=mode==2?0:mode==1?(int)(value*3/128):cur+delta;next=next<0?0:next>2?2:next;
        if(!rear_native_source_set||!rear_native_source_set(usb[next]))return "USB mode: stop recording first";
    }else if(row==6&&rear_setting&&rear_set_setting&&rear_native_source&&rear_native_source()==1){
        /* Rear mode: Stereo (0, first), Rear L, Rear R, L+R Split, L+R Mix. */
        int cur=(int)rear_setting(0,REAR_MODE);if(cur<0||cur>4)cur=0;
        int m=mode==2?0:mode==1?(int)(value*5/128):cur+delta;m=m<0?0:m>4?4:m;
        if(m!=cur){
            if(rear_native_busy&&rear_native_busy())return "Stop recording to change mode";
#ifdef MPC_MULTI_INPUT_STAGE2
            if(sample_record_mix_set&&!sample_record_mix_set(0,3,m!=REAR_STEREO))return "Mixer input mode unavailable";
#endif
            if(rear_native_clear)rear_native_clear();
            if(!rear_set_setting(0,REAR_MODE,(unsigned)m))return "Stop recording to change mode";
            if(rear_native_monitor&&rear_native_monitor()>0)rear_custom_monitor_on();
        }
    }
    return NULL;
}
static void input_row_change(struct mixer_control*c,unsigned row,int delta,int mode,unsigned value){
    const char*m=mixer_input_row_apply(row,delta,mode,value);if(m)c->message=m;}
/* These are the same saved controls as Rear Routing. Encoder and FX
 * catalogue/parameter pages retain their ordinary effect navigation. */
static int input_record_control(struct mixer_control*c,unsigned cc,unsigned value,int reset,int shift){
    if(c->view.master!=2||c->view.page!=MIXER_KNOB_FX||c->catalog||c->view.fx_parameters||c->view.fx_delete||cc<0x10||cc>0x12)return 0;
    if(c->view.input_tab!=2)return 0; /* FX tab: ordinary effect knobs */
    if(cc==0x12){input_row_change(c,5,0,reset?2:1,value);c->message="";return 1;} /* K3 Source */
    /* Same layout for every source, Rear included: K1 = Input track Pan, K2 = Threshold.
     * Rear's own L/R pan and level stay in Rear Routing. */
    (void)shift;
    if(cc==0x10){set_pan(&c->desired.input.mix,reset||value==64?0:((float)value-64)/(value<64?64:63));changed(c);}
    else{input_row_change(c,7,0,reset?2:1,value);c->message="";} /* K2 Threshold */
    return 1;
}
static int effect_parameter_index(const struct mixer_control*c,const struct fx_catalog_entry*entry,
                                  unsigned knob,int shift)
{
    if(entry&&AM_EXTERNAL_ID(entry->id)&&am_external_ui_controls){
        const struct mixer_channel*ch=c->view.master==2?&c->desired.input:c->view.master?&c->desired.master:c->desired.track+c->view.primary;
        /* Controller views hold no project pointer: use the UI draft. */
#ifdef MPC_MULTI_INPUT_STAGE2
        if(c->view.source_page)ch=c->desired.source+source_index(c);
#endif
        if(c->view.fx_slot<ch->fx.count){unsigned indices[3];
            if(am_external_ui_controls(ch->fx.stage[c->view.fx_slot].external_state,shift,indices))return knob<3&&indices[knob]!=UINT32_MAX?(int)indices[knob]:-1;
        }
    }
    if(shift&&!fx_catalog_shift_layer(entry,c->parameter_page))shift=0;
    return fx_catalog_parameter_index(entry,c->parameter_page*6+(shift?3:0)+knob);
}
static void reset_fx_parameter(struct mixer_control*c,unsigned knob,int shift)
{
    struct mixer_channel*channel=selected(c);
    if(!c->view.fx_parameters||c->view.fx_slot>=channel->fx.count)return;
    struct fx_stage*stage=channel->fx.stage+c->view.fx_slot;
    if(stage->kind==FX_STAGE_EQ){
        if(!stage->eq.count){
            if(shift&&knob==2){stage->eq.output_db=0;changed(c);}
            return;
        }
        unsigned point=c->parameter_page<stage->eq.count?c->parameter_page:0;
        struct fx_eq_band*b=stage->eq.band+point;
        struct fx_eq_band defaults=mixer_eq_point_default(point,c->rate);
        if(shift){
            if(knob==0)b->enabled=defaults.enabled;
            else if(knob==1)b->q=defaults.q;
            else stage->eq.output_db=0;
        }else if(knob==0)b->hz=defaults.hz;
        else if(knob==1)b->gain_db=defaults.gain_db;
        else b->type=defaults.type;
    }else{
        const struct fx_catalog_entry*entry=fx_catalog_find(stage->native_id);
        int index=effect_parameter_index(c,entry,knob,shift);
        if(index<0)return;
        if(stage->kind==FX_STAGE_EXTERNAL){external_parameter_set(stage,(unsigned)index,0,1);}
        else if(index==FX_CONTROL_AMP_MODEL)fx_amp_model_apply(stage,0);
        else stage->parameter[index]=fx_catalog_parameter_default(stage,(unsigned)index);
    }
    changed(c);
}
int mixer_control_reset(struct mixer_control*c,unsigned cc,int shift,uint64_t ticket)
{
    /* Pad Bank held + control: default value for the whole selection. */
    if(!c||!c->active)return 0;
    if(c->view.plugin_buttons)return 1;
    if(ticket!=c->ticket||c->naming||c->view.fx_delete)return 1;
#ifdef MPC_MULTI_INPUT_STAGE2
    if(source_cc(c,cc,0,1))return 1;
#elif defined(MPC_MULTI_INPUT_STAGE1)
    if(c->view.source_page){unsigned id=source_id(c->view.source_page);if(cc==0x10||cc==0x14)source_channel_set(id,SOURCE_LEVEL,600);else if(cc==0x11)source_channel_set(id,SOURCE_PAN,100);return 1;}
#endif
    if(INPUT_PAGE(c)&&c->view.input_tuner)return 1;
    if(c->view.synth_page){synth_reset(c,cc,shift);return 1;}
    if(INPUT_PAGE(c)&&cc==0x14){c->desired.input.mix.level_db=0;changed(c);return 1;}
    if(input_record_control(c,cc,0,1,shift))return 1;
    if(cc==0x10&&c->view.page==MIXER_KNOB_FX&&!c->catalog&&!c->view.fx_parameters){
        if(c->view.master==2){set_pan(&c->desired.input.mix,0);changed(c);}else each(c,set_pan,0);
        return 1;
    }
    if(c->view.page==MIXER_KNOB_FX&&cc>=0x10&&cc<=0x12){
        if(c->view.fx_parameters&&comp_pinned(c)){if(comp_available()&&comp_ops->reset)comp_ops->reset(shift?1u:0u,cc-0x10);return 1;}
        reset_fx_parameter(c,cc-0x10,shift);return 1;
    }
    if(c->view.page==MIXER_INSPECT&&c->view.route_tab){
        if(c->view.route_tab==MIXER_ROUTE_SENDS&&(cc==0x11||cc==0x12))
            route_value(c,cc-0x10,0);
        else if(c->view.route_tab==MIXER_ROUTE_KEYS&&cc==0x10)route_value(c,0,0);
        return 1;
    }
    if(c->view.page!=MIXER_OVERVIEW&&c->view.page!=MIXER_ASSIGN&&
       !(c->view.page==MIXER_KNOB_FX&&cc==0x14))return 1;
    if(cc==0x14){pickup(c);each(c,set_level,0);if(c->view.page!=MIXER_KNOB_FX)c->view.cursor=PARAM_LEVEL;}
    else if(cc==0x10){each(c,set_pan,0);c->view.cursor=PARAM_PAN;}
    else if(cc==0x11&&!c->view.master){
        if(shift)set_send_destination(c,0);else each(c,set_send,0);
        c->view.cursor=PARAM_SEND;
    }
    else if(cc==0x12&&!c->view.master){set_colour(c,MIXER_DEFAULT_TRACK_COLOUR);c->view.cursor=PARAM_COLOUR;}
    return 1;
}
static int fx_cc(struct mixer_control*c,unsigned cc,unsigned value)
{
    struct mixer_channel*ch=selected(c);
    if(c->view.fx_delete)return 1;
    if(input_record_control(c,cc,value,0,c->shift))return 1;
    if(INPUT_PAGE(c)&&c->view.input_tab!=1&&cc==0x64){
        if(c->view.input_tab==2){
            int delta=value>64?(int)value-128:value==64?0:(int)value;
            if(c->view.input_edit){if(delta)input_row_change(c,mixer_view_input_row(c->view.cursor,input_kind()),delta>0?1:-1,0,0);}
            else{
                int n=(int)c->view.cursor+(delta>0?1:delta<0?-1:0),last=(int)input_rows()-1;
                c->view.cursor=(unsigned)(n<0?0:n>last?last:n);
            }
        }
        return 1;
    }
    if(cc==0x64){int delta=value>64?(int)value-128:value==64?0:(int)value;
        if(!delta)return 1;
        if(c->shift&&!c->catalog&&!c->view.fx_parameters){
            unsigned from=c->view.fx_slot;
            if(from<ch->fx.count){
                int to=(int)from+delta;
                if(to<0)to=0;
                unsigned last=MIXER_FX_SLOTS-1;
                if((unsigned)to>last)to=(int)last;
                if((unsigned)to!=from){
                    unsigned target=(unsigned)to;
                    if(target>=ch->fx.count){memset(ch->fx.stage+ch->fx.count,0,(target+1-ch->fx.count)*sizeof(ch->fx.stage[0]));ch->fx.count=target+1;}
                    struct fx_stage moved=ch->fx.stage[from];ch->fx.stage[from]=ch->fx.stage[target];ch->fx.stage[target]=moved;
                    while(ch->fx.count&&ch->fx.stage[ch->fx.count-1].kind==FX_STAGE_EMPTY)--ch->fx.count;
                    c->view.fx_slot=target;changed(c);
                }
            }
            return 1;
        }
        if(!c->catalog&&!c->view.fx_parameters){
            unsigned last=MIXER_FX_SLOTS-1;
            int top=(int)last+(comp_visible(c)?1:0);
            int next=(c->view.fx_slot==MIXER_COMP_SLOT?(int)last+1:(int)c->view.fx_slot)+delta;
            if(next<0)next=0;
            if(next>top)next=top;
            c->view.fx_slot=next>(int)last?MIXER_COMP_SLOT:(unsigned)next;
            open_fx(c);return 1;
        }
        if(c->catalog){
            int next=(int)c->view.cursor+delta;
            int last=(int)fx_mixer_filtered_count(c->view.catalog_filter)-1;
            c->view.cursor=(unsigned)(next<0?0:next>last?last:next);
        }else if(c->view.fx_slot<ch->fx.count){
            const struct fx_stage*stage=ch->fx.stage+c->view.fx_slot;
            select_fx_page(c,stage,delta,stage->kind==FX_STAGE_EQ);
        }
        return 1;
    }
    if(cc==0x10&&!c->catalog&&!c->view.fx_parameters&&c->view.page==MIXER_KNOB_FX){
        /* FX chain: K1 = Pan of the selected channel, as on the Mixer page (also Input and Master). */
        float pan=value==64?0:((float)value-64)/(value<64?64:63);
        if(c->view.master==2){set_pan(&c->desired.input.mix,pan);changed(c);}else each(c,set_pan,pan);
        return 1;
    }
    if(!one(c)){c->message="Select one Track";return 1;}
    if(c->catalog){
        if(cc==0x10)c->view.cursor=value*fx_mixer_filtered_count(c->view.catalog_filter)/128;
        else if(cc==0x12){ /* K3: category filter (All, Filter, Dynamics ...) */
            unsigned f=value*fx_mixer_category_count()/128;
            if(f!=c->view.catalog_filter){c->view.catalog_filter=f;c->view.cursor=0;fx_mixer_search_set("");}
        }
        return 1;
    }
    if(c->view.fx_parameters&&comp_pinned(c)){
        if(cc>=0x10&&cc<=0x12&&comp_available()&&comp_ops->knob)comp_ops->knob(c->shift?1u:0u,cc-0x10,value);
        return 1;
    }
    if(!c->view.fx_parameters||c->view.fx_slot>=ch->fx.count)return 1;
    struct fx_stage*s=ch->fx.stage+c->view.fx_slot;
    if(s->kind!=FX_STAGE_EQ){
        int index=effect_parameter_index(c,fx_catalog_find(s->native_id),cc-0x10,c->shift);
        if(index==FX_CONTROL_AMP_MODEL&&s->kind!=FX_STAGE_EXTERNAL){
            unsigned next=(unsigned)lroundf(value/127.f*(fx_amp_model_count()-1));
            if(next!=fx_amp_model_index(s)&&fx_amp_model_apply(s,next))changed(c);
            return 1;
        }
        if(index>=0){
            float v=value/127.f;
            if(s->kind==FX_STAGE_EXTERNAL){if(external_parameter_set(s,(unsigned)index,v,0))changed(c);return 1;}
            if(s->kind==FX_STAGE_SIDECHAIN&&index==0){unsigned excluded=c->view.master?0:1u<<c->view.primary;
                v=mixer_routing_source(excluded,value*mixer_routing_choice_count(excluded)/128)/8.f;
                s->parameter[index]=v;changed(c);return 1;}
            unsigned n=fx_catalog_choice_count(fx_catalog_find(s->native_id),(unsigned)index);
            if(n>1)v=roundf(v*(float)(n-1))/(float)(n-1); /* named choices: whole steps only */
            s->parameter[index]=v;changed(c);}
    }else{
        if(!s->eq.count){
            if(c->shift&&cc==0x12){s->eq.output_db=-24+value*36./127;changed(c);}
            return 1;
        }
        struct fx_eq_band*b=s->eq.band+(c->parameter_page<s->eq.count?c->parameter_page:0);
        if(c->shift&&cc==0x10)b->enabled=value>=64;
        else if(c->shift&&cc==0x11)b->q=.2*pow(80,value/127.);
        else if(c->shift&&cc==0x12)s->eq.output_db=-24+value*36./127;
        else if(cc==0x10)b->hz=20*pow(1000,value/127.);
        else if(cc==0x11)b->gain_db=-18+value*36./127;
        else b->type=value*6/128;
        if(b->hz>c->rate*.45)b->hz=c->rate*.45;
        if(fx_eq_valid(&s->eq,c->rate))changed(c);
    }
    return 1;
}
static int raw_cc(struct mixer_control*c,unsigned cc,unsigned value,uint64_t ticket)
{
    if(!c||!c->active)return 0;
    if(cc!=0x10&&cc!=0x11&&cc!=0x12&&cc!=0x14&&cc!=0x64)return 0;
    if(ticket!=c->ticket||value>127)return 1;
    if(c->view.plugin_buttons){
        if(cc==0x64){int delta=value>64?(int)value-128:value==64?0:(int)value;
            unsigned total=am_external_ui_button_count?am_external_ui_button_count(c->view.plugin_button_ref):0,pages=(total+15)/16;if(!pages)pages=1;
            int page=(int)c->view.plugin_button_page+delta;unsigned next=page<0?0:(unsigned)page>=pages?pages-1:(unsigned)page;
            if(next!=c->view.plugin_button_page){external_buttons_release(c);c->view.plugin_button_page=next;}}
        return 1;
    }
#ifdef MPC_MULTI_INPUT_STAGE2
    if(source_cc(c,cc,value,0))return 1;
#elif defined(MPC_MULTI_INPUT_STAGE1)
    if(c->view.source_page){unsigned id=source_id(c->view.source_page);
        if(cc==0x10||cc==0x14)source_channel_set(id,SOURCE_LEVEL,(value*720+63)/127);
        else if(cc==0x11)source_channel_set(id,SOURCE_PAN,(value*200+63)/127);
        else if(cc==0x12)source_channel_set(id,SOURCE_MONITOR,value>=64);
        return 1;
    }
#endif
    if(c->view.synth_page){synth_control(c,cc,value);return 1;}
    if(INPUT_PAGE(c)&&c->view.input_tuner)return 1;
    if(c->naming){
        if(cc==0x10&&c->name.enabled!=(value>=64))phone_enable(&c->name,value>=64);
        if(cc==0x64){
            int delta=value>64?(int)value-128:value==64?0:(int)value;
            if(c->name.enabled||c->shift)phone_move(&c->name,delta);
            else phone_turn_character(&c->name,delta);
        }
        return 1;
    }
    if(c->view.page==MIXER_INSPECT){
        if(c->view.route_tab)return route_control(c,cc,value);
        if(cc==0x12){c->view.bank=value*8/128;c->view.sound=c->view.bank*16+c->view.sound%16;}
        else if(cc==0x64){int delta=value>64?(int)value-128:(int)value;
            int sound=(int)c->view.sound+delta;if(sound<0)sound=0;if(sound>127)sound=127;c->view.sound=(unsigned)sound;c->view.bank=(unsigned)sound/16;}
        return 1; /* Inspect is read-only, including Fader and K1. */
    }
    /* PAD FX (Select pads): the enlarged Track on the left keeps Fader, K1,
     * K3 and the encoder exactly as on the Mixer page; banks via Bank/+/-. */
    if(cc==0x14&&!c->view.fx_delete){
        if(c->view.master==2){
            if(INPUT_PAGE(c)){c->desired.input.mix.level_db=mixer_fader_db(value);changed(c);}
            return 1;
        }
        move_fader(c,value);
        if(c->view.page!=MIXER_KNOB_FX)c->view.cursor=PARAM_LEVEL;
        return 1;
    }
    if(c->view.page==MIXER_KNOB_FX&&c->fx_editing)return fx_cc(c,cc,value);
    if(c->view.page!=MIXER_OVERVIEW&&c->view.page!=MIXER_ASSIGN)return 1;
    if(cc==0x10){each(c,set_pan,value==64?0:((float)value-64)/(value<64?64:63));c->view.cursor=PARAM_PAN;return 1;}
    if(cc==0x12){set_colour(c,value*mixer_colour_count()/128);if(!c->view.master)c->view.cursor=PARAM_COLOUR;return 1;}
    if(cc==0x11){
        if(c->view.master)return 1;
        c->view.cursor=PARAM_SEND;
        if(c->shift)set_send_destination(c,mixer_routing_source(mixer_send_excluded(&c->desired,c->view.selected),value*mixer_routing_choice_count(mixer_send_excluded(&c->desired,c->view.selected))/128));
        else each(c,set_send,value/127.f);
        return 1;
    }
    int delta=value>64?(int)value-128:value==64?0:(int)value;if(!delta)return 1;
    const struct mixer_mix*m=primary_mix(c);
    if(c->view.cursor==PARAM_LEVEL){
        pickup(c);
        if(one(c)||c->shift){
            each(c,set_level,step_level(m->level_db,delta));
        }else for(unsigned i=0;i<MIXER_TRACKS;++i)if(c->view.selected&(1u<<i)){
            float *level=&c->desired.track[i].mix.level_db;
            float next=step_level(*level,delta);
            if(next!=*level){*level=next;changed(c);}
        }
    }
    else if(c->view.cursor==PARAM_PAN)each(c,set_pan,m->pan+delta*.02f);
    else if(c->view.cursor==PARAM_SEND&&!c->view.master){
        if(c->shift){
            int to=(int)mixer_routing_index(mixer_send_excluded(&c->desired,c->view.selected),c->desired.send_to[c->view.primary])+delta;
            int last=(int)mixer_routing_choice_count(mixer_send_excluded(&c->desired,c->view.selected))-1;
            set_send_destination(c,mixer_routing_source(mixer_send_excluded(&c->desired,c->view.selected),(unsigned)(to<0?0:to>last?last:to)));
        }else each(c,set_send,m->send+delta*.01f);
    }
    else if(c->view.cursor==PARAM_COLOUR&&!c->view.master){int index=mixer_colour_index(c->desired.track[c->view.primary].colour);
        int next=index<0?0:index+delta;if(next<0)next=0;if(next>=(int)mixer_colour_count())next=mixer_colour_count()-1;set_colour(c,(unsigned)next);}
    return 1;
}

void mixer_control_takeover(struct mixer_control*c,unsigned parameter,unsigned fx,unsigned fader){
 if(!c)return;
 c->takeover_mode[0]=parameter<=2?parameter:2;c->takeover_mode[1]=fx<=2?fx:2;c->takeover_mode[2]=fader<=2?fader:2;
}
static float takeover_target(struct mixer_control*c,unsigned cc){
#ifdef MPC_MULTI_INPUT_STAGE2
 if(c->view.source_page&&c->view.source_tab!=1){unsigned id=source_index(c);const struct mixer_mix*m=&c->desired.source[id].mix;
  if(cc==0x14)return am_fader_curve_position(fader_curve(),m->level_db);
  if(cc==0x10)return 64+m->pan*(m->pan<0?64:63);
  if(cc==0x11)return (c->desired.source_output[id]+.5f)*128/9;
  if(cc==0x12)return c->view.source_tab==2&&c->shift&&c->view.source_page!=1?source_mode_choice(c)*63.5f:c->desired.source_monitor[id]*127.f;
  return -1.f;
 }
#elif defined(MPC_MULTI_INPUT_STAGE1)
 if(c->view.source_page){unsigned id=source_id(c->view.source_page);return cc==0x10||cc==0x14?source_channel_get(id,SOURCE_LEVEL)*127.f/720.f:cc==0x11?source_channel_get(id,SOURCE_PAN)*127.f/200.f:cc==0x12?source_channel_get(id,SOURCE_MONITOR)*127.f:-1.f;}
#endif
 if(c->view.synth_page){
  uint64_t ref=external_synth_ref(c);
  if(ref&&!c->view.synth_keys_setup&&cc>=0x10&&cc<=0x12){int i=external_synth_index(c,ref,cc-0x10,c->shift);return i<0?-1.f:am_external_stage_value(ref,(unsigned)i)*127.f;}
  int id=cc>=0x10&&cc<=0x12?mixer_view_synth_slot(mixer_view_synth_knob_page(&c->view),cc-0x10,c->shift?1:0):-1;return id<0||!mixer_view_synth_frac?-1.f:mixer_view_synth_frac(&c->view,id)*127.f;
 } /* synth K knobs follow the MIDI config takeover too */
 if(c->naming||c->view.fx_delete||c->view.page==MIXER_INSPECT||c->view.input_tuner)return -1;
 struct mixer_channel*ch=selected(c);unsigned k=cc-0x10;
 if(cc==0x14){float db=ch->mix.level_db;return am_fader_curve_position(fader_curve(),db);}
 if(c->view.page==MIXER_KNOB_FX&&c->fx_editing){
  if(INPUT_PAGE(c))return -1;
  if(c->catalog){if(k==0)return (c->view.cursor+.5f)*128/fx_mixer_filtered_count(c->view.catalog_filter);
   if(k==2)return (c->view.catalog_filter+.5f)*128/fx_mixer_category_count();
   return -1;}
  if(!c->view.fx_parameters)return -1;
  if(comp_pinned(c)){
   struct mixer_sample_comp v={0};if(!comp_ops->state(&v)||!v.available)return -1;
   if(c->shift)return k==0?logf(v.attack)/logf(100)*127:k==1?logf(v.release/100)/logf(40)*127:v.knee/12*127;
   return k==0?(v.threshold+48)/48*127:k==1?(v.ratio-1)/7*127:(v.gain+6)/12*127;
  }
  if(c->view.fx_slot>=ch->fx.count)return -1;
  struct fx_stage*s=ch->fx.stage+c->view.fx_slot;
  if(s->kind!=FX_STAGE_EQ){int index=effect_parameter_index(c,fx_catalog_find(s->native_id),k,c->shift);
   if(s->kind==FX_STAGE_SIDECHAIN&&index==0){unsigned excluded=c->view.master?0:1u<<c->view.primary;
    return (mixer_routing_index(excluded,(unsigned)fx_sidechain_value(0,s->parameter[0]))+.5f)*128/mixer_routing_choice_count(excluded);}
   return index<0?-1:fx_catalog_parameter_value(s,(unsigned)index)*127;}
  if(c->shift&&k==2)return (s->eq.output_db+24)/36*127;
  if(!s->eq.count)return -1;
  struct fx_eq_band*b=s->eq.band+(c->parameter_page<s->eq.count?c->parameter_page:0);
  if(c->shift)return k==0?(b->enabled?127:0):log(b->q/.2)/log(80)*127;
  return k==0?log(b->hz/20)/log(1000)*127:k==1?(b->gain_db+18)/36*127:(b->type+.5f)*128/6;
 }
 if(c->view.page!=MIXER_OVERVIEW&&c->view.page!=MIXER_ASSIGN)return -1;
 if(k==0)return 64+ch->mix.pan*(ch->mix.pan<0?64:63);
 if(c->view.master)return -1;
 if(k==1)return c->shift?(mixer_routing_index(mixer_send_excluded(&c->desired,c->view.selected),c->desired.send_to[c->view.primary])+.5f)*128/mixer_routing_choice_count(mixer_send_excluded(&c->desired,c->view.selected)):ch->mix.send*127;
 if(k==2)return (mixer_colour_index(ch->colour)+.5f)*128/mixer_colour_count();
 return -1;
}
int mixer_control_cc(struct mixer_control*c,unsigned cc,unsigned value,uint64_t ticket){
 if(c&&c->active&&ticket==c->ticket&&c->view.synth_page&&value<=127&&(cc==0x14||cc==0x64)){synth_control(c,cc,value);return 1;}
 if(!c||!c->active||ticket!=c->ticket||value>127||!(cc==0x14||(cc>=0x10&&cc<=0x12)))return raw_cc(c,cc,value,ticket);
 unsigned slot=cc==0x14?3:cc-0x10;
 unsigned mode=c->takeover_mode[slot==3?2:c->view.page==MIXER_KNOB_FX?1:0];
 float target=takeover_target(c,cc);
 if(mode==2||target<0||!isfinite(target)){c->takeover[slot].valid=0;return raw_cc(c,cc,value,ticket);}
 target=fmaxf(0,fminf(127,target));
 uint64_t key=c->ticket;
 unsigned source_context=c->view.source_page;
#ifdef MPC_MULTI_INPUT_STAGE2
 if(source_context)source_context=1+source_index(c)+8*c->view.source_tab;
#elif defined(MPC_MULTI_INPUT_STAGE1)
 if(source_context)source_context=1+source_id(source_context);
#endif
 const unsigned context[]={c->view.master,c->view.primary,c->view.selected,c->view.page,c->shift,c->view.fx_slot,c->parameter_page,c->catalog,c->view.fx_parameters,c->view.catalog_filter,c->view.synth_page?c->view.synth_cursor+1:0,c->view.synth_keys,c->view.synth_keys_setup,source_context,fader_curve(),am_external_ui_generation?(unsigned)am_external_ui_generation():0};
 for(unsigned i=0;i<sizeof(context)/sizeof(context[0]);++i)key=key*257+context[i]+1;
 // Keep independent histories per physical control and parameter binding.
 unsigned fresh=!c->takeover[slot].valid||c->takeover[slot].key!=key||c->takeover[slot].mode!=mode||fabsf(c->takeover[slot].expected-target)>.01f;
 if(fresh){c->takeover[slot].valid=1;c->takeover[slot].key=key;c->takeover[slot].mode=mode;
  c->takeover[slot].physical=value;c->takeover[slot].position=target;c->takeover[slot].expected=target;c->takeover[slot].picked=0;
  if(mode==1||fabsf(target-value)>.5f)return 1;
  c->takeover[slot].picked=1;
 }
 unsigned previous=c->takeover[slot].physical;c->takeover[slot].physical=value;
 unsigned mapped=value;
 if(mode==0&&!c->takeover[slot].picked){
  if((previous<target&&value<target)||(previous>target&&value>target))return 1;
  c->takeover[slot].picked=1;
 }
 if(mode==1){
  if(value==previous)return 1;
  float pos=c->takeover[slot].position,span=value>previous?127.f-previous:(float)previous,room=value>previous?127.f-pos:pos;
  pos=fmaxf(0,fminf(127,pos+((float)value-previous)*fmaxf(.15f,room/span)));
  if(value==0)pos=0;
  if(value==127)pos=127;
  c->takeover[slot].position=pos;mapped=(unsigned)lroundf(pos);
 }
 int handled=raw_cc(c,cc,mapped,ticket);
 c->takeover[slot].expected=takeover_target(c,cc);return handled;
}
int mixer_control_exit_requested(struct mixer_control*c)
{
    if(!c||!c->exit_requested)return 0;
    c->exit_requested=0;return 1;
}
void mixer_control_tick(struct mixer_control*c)
{
    if(!c||c->submitted)return;
    if(am_external_instrument_select)for(unsigned slot=0;slot<9;++slot){uint64_t id=external_synth_id(slot),ref=0;uint64_t selected_id=slot&&am_synth_track_follows_input&&am_synth_track_follows_input(id)?0:id;
        if(!slot||id)for(unsigned i=0;i<c->desired.external_instrument_count;++i)if(c->desired.external_instrument[i].id==selected_id){ref=c->desired.external_instrument[i].state;break;}
        if(ref&&selected_id==id&&am_external_stage_feedback){struct fx_stage stage={0};stage.kind=FX_STAGE_EXTERNAL;stage.external_state=ref;
            if(am_external_stage_feedback(&stage)){for(unsigned i=0;i<c->desired.external_instrument_count;++i)if(c->desired.external_instrument[i].id==id)c->desired.external_instrument[i].state=stage.external_state;ref=stage.external_state;changed(c);}}
        if(!am_external_instrument_select(slot,id,ref))c->message="Instrument preparation failed";
    }
    if(am_external_stage_feedback){
        struct mixer_channel*channels[14];unsigned n=0;
        for(unsigned i=0;i<8;++i)channels[n++]=c->desired.track+i;
        channels[n++]=&c->desired.master;channels[n++]=&c->desired.input;
        for(unsigned i=0;i<4;++i)channels[n++]=c->desired.source+i;
        for(unsigned i=0;i<n;++i)for(unsigned j=0;j<channels[i]->fx.count;++j)
            if(am_external_stage_feedback(channels[i]->fx.stage+j))changed(c);
    }
#ifdef MPC_MULTI_INPUT_STAGE2
    if(rear_native_monitor){int mode=rear_native_monitor();if(mode>=0&&mode<=2){
        for(unsigned i=SOURCE_REAR_STEREO;i<MIXER_SOURCES;++i)if(c->desired.source_monitor[i]!=(mode!=0)){
            c->desired.source_monitor[i]=(unsigned char)(mode!=0);changed(c);
        }
    }}
#endif
    if(c->synth_hold&&am_synth_hold_get&&am_synth_hold_get()<0)c->synth_hold=0;
    if(!c->dirty&&c->history_request){
        int next=(int)c->history_pos+c->history_request;
        if(next<0||next>=(int)c->history_count)c->message=c->history_request<0?"Nothing to undo":"Nothing to redo";
        else{
            c->history_step=c->history_request;
            c->desired=c->history[history_index(c,(unsigned)next)];c->dirty=1;pickup(c);
            if(c->view.page==MIXER_KNOB_FX)open_fx(c);
            c->message=c->history_step<0?"Mixer undo":"Mixer redo";
        }
        c->history_request=0;
    }
    if(!c->dirty)return;
    uint64_t revision=0;
    if(c->ops.submit(c->ops.user,&c->desired,c->revision,&revision)&&revision>c->revision){c->submitted=revision;c->dirty=0;}
    else c->message="Audio update pending";
}
void mixer_control_presence(struct mixer_control*c,uint64_t lo,uint64_t hi,unsigned bank)
{
    if(c&&bank<8){c->present[0]=lo;c->present[1]=hi;
        if(c->view.bank!=bank)c->view.sound=bank*16+c->view.sound%16;
        c->view.bank=bank;}
}
int mixer_control_led(const struct mixer_control*c,unsigned pad,uint32_t*rgb)
{
    if(!c||!c->active||pad>=16||!rgb||!mixer_view_sound_pads(&c->view))return 0;
    unsigned sound=c->view.bank*16+pad,output=c->model.output[sound];
    if(!(c->present[sound/64]&(UINT64_C(1)<<(sound%64))))*rgb=0;
    else if(!output)*rgb=0x181818;
    else{uint32_t colour=c->model.track[output-1].colour;
        *rgb=!c->view.master&&output==c->view.primary+1?colour:((colour&0xfcfcfc)>>2);}
    return 1;
}
int mixer_control_cursor(const struct mixer_control*c,unsigned pad)
{
    /* Device feedback: no Track colours on the pads. 2 = sound on the selected
     * Track (Master when Master is selected), shown as the blinking white
     * cursor; 1 = other loaded sound; 0 = empty. Uses the desired routing so
     * several quick presses all show before audio confirms them. */
    if(!c||!c->active||pad>=16||!mixer_view_sound_pads(&c->view))return -1;
    unsigned sound=c->view.bank*16+pad,output=c->desired.output[sound];
    unsigned target=c->view.master?0:c->view.primary+1;
    if(!(c->present[sound/64]&(UINT64_C(1)<<(sound%64))))return 0;
    return output==target?2:1;
}
int mixer_control_output(const struct mixer_control*c,unsigned sound)
{
    return c&&sound<MIXER_PADS?(int)c->desired.output[sound]:-1;
}
int mixer_control_set_output(struct mixer_control*c,unsigned sound,unsigned output)
{
    if(!c||sound>=MIXER_PADS||output>8||
       (c->active&&c->view.page==MIXER_ASSIGN&&c->view.pad_lock))return 0;
    if(c->desired.output[sound]!=output){c->desired.output[sound]=(unsigned char)output;changed(c);}
    return 1;
}
void mixer_control_fx_monitor(struct mixer_control*c,const struct mixer_fx_monitor*signal,uint64_t now)
{
    c->fx_signal=*signal;c->fx_signal_ms=now;
}
int mixer_control_source_snapshot(const struct mixer_control*c,struct mixer_project*p,int*pending){
    if(!c||!p||!pending)return 0;
    *p=c->desired;*pending=c->dirty||c->submitted;return 1;
}
int mixer_control_source_set(struct mixer_control*c,unsigned source,unsigned field,float value){
#ifdef MPC_MULTI_INPUT_STAGE2
    if(!c||source>=MIXER_SOURCES||!isfinite(value))return 0;
    struct mixer_mix*m=&c->desired.source[source].mix;
    if(field==0){if(value<MIXER_LEVEL_MIN_DB||value>MIXER_LEVEL_MAX_DB)return 0;m->level_db=value;}
    else if(field==1){if(value<-1||value>1)return 0;m->pan=value;}
    else if(field==2){if(value<0||value>8||value!=floorf(value))return 0;c->desired.source_output[source]=(unsigned char)value;}
    else if(field==3){if((value!=0&&value!=1)||(rear_native_busy&&rear_native_busy()))return 0;source_mode(c,(unsigned)value);return 1;}
    else return 0;
    changed(c);return 1;
#else
    (void)c;(void)source;(void)field;(void)value;return 0;
#endif
}
void mixer_control_meter(struct mixer_control*c,const struct mixer_meter_snapshot*m,uint64_t now)
{
    if(c&&m&&m->epoch==c->epoch){c->meter=*m;c->view.meter_ms=now;}
}
void mixer_control_view(struct mixer_control*c,uint64_t now,struct mixer_view_state*out)
{
    if(c&&out){*out=c->view;memset(&out->comp,0,sizeof(out->comp));out->synth_hold=c->synth_hold;out->synth_hold_note=c->synth_hold_note;out->synth_shift=c->shift;
        out->synth_external=external_synth_ref(c);
        if(comp_visible(c)){out->comp.visible=1;comp_ops->state(&out->comp);out->comp.visible=1;}
        out->fx_signal=c->fx_signal_ms&&now>=c->fx_signal_ms&&now-c->fx_signal_ms<=250?&c->fx_signal:NULL;out->project=c->view.page==MIXER_KNOB_FX||(c->view.page==MIXER_INSPECT&&c->view.route_tab)||c->view.cursor==PARAM_SEND?&c->desired:&c->model;out->meter=&c->meter;out->epoch=c->epoch;out->now_ms=now;
        out->revision=c->revision;out->pending=c->submitted||c->dirty;out->fx_catalog=c->catalog;out->parameter_page=c->parameter_page;
        out->message=c->message;out->pickup=!c->pickup;out->present[0]=c->present[0];out->present[1]=c->present[1];}
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c&&out&&c->view.source_page){out->project=&c->desired;if(out->fx_signal&&(out->fx_signal->channel!=10+source_index(c)||out->fx_signal->slot!=c->view.fx_slot))out->fx_signal=NULL;}
#endif
    if(c&&out){
        unsigned target=(unsigned)c->view.page*9+(c->view.master?8:c->view.primary);
        if(now&&(!c->name_since||target!=c->name_target||now<c->name_since)){
            c->name_since=now;c->name_target=target;
        }
        out->name_elapsed=now>=c->name_since?now-c->name_since:0;
        if(c->naming){
            phone_tick(&c->name,name_time());
            phone_view(&c->name,13,c->name_preview,sizeof(c->name_preview));
            out->name_edit=c->name_preview;out->name_title=c->naming==2?"Find effect":"Track name";out->name_pads=c->name.enabled;
        }
        out->shifted=c->shift;out->fx_editing=c->fx_editing;out->rate=c->rate;}
}
const char*mixer_control_message(const struct mixer_control*c){return c?c->message:"";}

int mixer_control_pad_velocity(struct mixer_control*c,unsigned pad,int down,unsigned velocity,uint64_t ticket){
 if(!c)return 0;
 c->synth_input_velocity=velocity>0&&velocity<=127?velocity:100;
 int result=mixer_control_pad(c,pad,down,ticket);c->synth_input_velocity=0;return result;
}
/* 1 on the Synth source page (Mixer pad for the Synth input): 16 Levels opens the instrument there. */
int mixer_control_synth_source(const struct mixer_control*c){return c&&c->active&&!c->view.synth_page&&c->view.source_page==1&&!c->naming;}
int mixer_control_synth_state(const struct mixer_control*c,unsigned*keys,unsigned*pick)
{
    if(!c||!c->active||!c->view.synth_page)return 0;
    if(keys)*keys=c->view.synth_keys;
    if(pick)*pick=c->view.synth_pick;
    return 1;
}
