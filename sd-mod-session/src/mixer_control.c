#include "mixer_control.h"
#include "arrange_playback_live.h"
#pragma weak pt_arr_auto_armed
#pragma weak pt_arr_auto_record
#pragma weak pt_arr_auto_mix
#pragma weak pt_arr_auto_plugin_record
#pragma weak pt_arr_auto_learning
#pragma weak pt_arr_auto_learn_target
#pragma weak pt_arr_auto_target_values
#pragma weak mixer_view_synth_name
#include "synth_values.h"
#include "music_settings.h"
#pragma weak music_get_key
#include "fx_automation.h"
#include "synth_automation.h"
#include "pattern_tools.h"
#include "mixer_runtime.h"
#pragma weak pt_arr_synth_by_id
#pragma weak pt_serial
#pragma weak pt_synth_slots
#pragma weak pt_synth_slots_initialized
#pragma weak pt_synth_slots_adopt
#pragma weak mixer_runtime_synth_parameter_set
#include "fx_catalog.h"
#include "external_plugin_runtime.h"
#include "external_plugin_ui.h"
#include "fader_curve.h"
#include "control_takeover.h"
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
extern int workflow_synth_seq_select(uint64_t) __attribute__((weak));
extern void workflow_synth_pad_queue_cancel(void) __attribute__((weak));
extern int workflow_synth_preview_target(uint64_t,uint64_t) __attribute__((weak));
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
#include "synth_channel.h"
struct mixer_control {
    struct mixer_control_ops ops;
    struct mixer_project model,desired,history[MIXER_HISTORY];
    unsigned history_start,history_count,history_pos;
    int history_request,history_step;
    struct phone_input name;
    unsigned naming;
    unsigned source_original;
    unsigned synth_browser_from_source;
    uint64_t synth_editor_id,synth_editor_epoch;
    unsigned synth_editor_return;
    char name_preview[80];
    struct mixer_view_state view,back;
    struct mixer_meter_snapshot meter;
    struct mixer_fx_monitor fx_signal;
    uint64_t fx_signal_ms,name_since;
    unsigned name_target;
    uint64_t revision,epoch,ticket,submitted,present[2];
    unsigned project_slots;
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
    unsigned quick_bus,quick_fx_slot,quick_exit,quick_overlay;
    uint64_t quick_instrument,quick_synth_epoch,quick_synth_receipt;
    struct am_synth_channel quick_synth_base;
    struct mixer_channel quick_synth_edit;
    struct am_control_takeover quick_takeover[MIXER_QUICK_SLOTS];
#ifdef MPC_MULTI_INPUT_STAGE2
    struct mixer_synth_shortcut synth_shortcut_choice;
    struct am_control_takeover synth_shortcut_takeover[MIXER_SYNTH_SHORTCUTS][3];
    struct am_synth_channel synth_fx_base;
    struct mixer_channel synth_fx_display;
    struct mixer_channel synth_fx_edit;
    uint64_t synth_fx_epoch;
    unsigned synth_fx_active,synth_fx_return;
    uint64_t synth_feedback_epoch;
    uint64_t synth_slots_attempt_epoch,synth_slots_attempt_receipt;
    struct {uint64_t id,base,state;uint32_t plugin;unsigned slot;} synth_feedback[AM_SYNTH_CHANNELS*FX_CHAIN_MAX];
#endif
    unsigned plugin_loop_owned,plugin_owned_pads,plugin_momentary,plugin_auto_owned;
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
 if(c->synth_fx_active)return &c->synth_fx_edit;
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
static int input_kind(void){
#ifdef MPC_MULTI_INPUT_STAGE3
 if(input_fx_mode&&input_fx_mode()==2)return 0;
#endif
 int v=rear_native_source?rear_native_source():-1;return v==1?1:(v==5||v==6||v==7)?2:0;}
static unsigned input_rows(void){return mixer_view_input_rows(input_kind());}
extern void phone_native_open_midi_in(void) __attribute__((weak));
#define INPUT_PAGE(c) ((c)->view.master==2&&(c)->view.page==MIXER_KNOB_FX&&!(c)->catalog&&!(c)->view.fx_parameters&&!(c)->view.fx_delete)
static unsigned sidechain_excluded(const struct mixer_control*c){
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c->synth_fx_active)return 0;
#endif
    return c->view.master?0:1u<<c->view.primary;
}
static void pickup(struct mixer_control*c){c->pickup=0;c->last_fader_valid=0;}
#ifdef MPC_MULTI_INPUT_STAGE2
static void synth_fx_commit(struct mixer_control*);
static int synth_fx_different(const struct mixer_control*c){
 const struct mixer_mix*m=&c->synth_fx_edit.mix;const struct am_synth_channel*b=&c->synth_fx_base;
 return !am_synth_fx_same(&c->synth_fx_edit.fx,&b->fx)||c->synth_fx_edit.fx_bypass!=b->fx_bypass||
        m->level_db!=b->level/10.f||m->pan!=b->pan/50.f||m->mute!=b->mute||m->solo!=b->solo;
}
#endif
static void synth_keyboard_toggle(struct mixer_control*);
static void changed(struct mixer_control*c){
#ifdef MPC_MULTI_INPUT_STAGE2
 if(c->synth_fx_active&&synth_fx_different(c)){synth_fx_commit(c);return;}
#endif
 c->dirty=1;c->message="";
}
static int external_button_record(struct mixer_control*,uint64_t,unsigned,int);
static void external_buttons_release(struct mixer_control*c){
    for(unsigned i=0;i<16;++i)if(c->plugin_auto_owned&(1u<<i))external_button_record(c,c->plugin_pad_ref[i],c->plugin_pad_parameter[i],0);
    c->plugin_auto_owned=0;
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
static int automation_clock(uint64_t *epoch,int64_t *tick,uint64_t *lap){
    if(pt_arr_auto_learning&&pt_arr_auto_learning()&&pt_arr_auto_learn_target){
        *epoch=*lap=0;*tick=-1;return 1;
    }
    if(!pt_arr_auto_armed||!pt_arr_auto_armed()||!pt_arr_auto_plugin_record||
       !am_arrange_playback_automation_clock)return 0;
    *tick=am_arrange_playback_automation_clock(epoch,lap);
    return *tick>=0;
}
static void record_parameter(struct mixer_control*c,const struct am_auto_plugin_target*target,
                             float value,float base,uint64_t epoch,int64_t tick,uint64_t lap){
    if(tick<0){
        c->message=pt_arr_auto_learn_target(target)?"Parameter selected / return to Arrange":"Parameter could not be selected";
        return;
    }
    struct am_auto_plugin_value current[AM_AUTO_PLUGIN_LANES];
    unsigned count=pt_arr_auto_target_values?
        pt_arr_auto_target_values(epoch,target->kind,target->instance,tick,current):0;
    unsigned found=0;
    for(unsigned i=0;i<count;++i)if(current[i].parameter==target->parameter){base=current[i].value;found=1;break;}
    if(fabsf(value-base)>1e-6f){
        if(!found&&tick>0&&am_auto_target_step(target->kind,target->parameter)&&
           pt_arr_auto_plugin_record(target,base,epoch,0,lap)<=0){c->message="Automation base not recorded";return;}
        int recorded=pt_arr_auto_plugin_record(target,value,epoch,tick,lap);
        c->message=recorded>0?"Recording automation":"Automation point not recorded";
    }
}
#include "mixer_quick_fx.inc"
static void label_plugin_lane(const struct mixer_control*c,struct am_auto_plugin_target*target){
    char context[24],name[AM_AUTO_PLUGIN_LABEL];
    memcpy(name,target->label,sizeof name);
    if(c->view.synth_page)snprintf(context,sizeof context,"Synth");
    else if(c->view.source_page)snprintf(context,sizeof context,"Src %u FX%u",c->view.source_page,c->view.fx_slot+1);
    else if(c->view.master)snprintf(context,sizeof context,"%s FX%u",c->view.master==2?"Input":"Master",c->view.fx_slot+1);
    else snprintf(context,sizeof context,"%c FX%u",'A'+c->view.primary,c->view.fx_slot+1);
    snprintf(target->label,sizeof target->label,"%.15s %.38s",context,name);
}
static int external_parameter_set(struct mixer_control*c,struct fx_stage*stage,unsigned index,float value,int reset){
    struct am_external_button b={0};uint64_t ref=stage->external_state;
    int mapped=am_external_ui_button_parameter&&am_external_ui_button_parameter(ref,index,&b)&&b.kind==AM_EXTERNAL_TOGGLE;
    if(reset&&am_external_parameter_default)value=am_external_parameter_default(ref,index);
    if(mapped)value=roundf(value*(b.steps-1))/(b.steps-1);
    uint64_t epoch,lap;int64_t tick;
    if(!reset&&automation_clock(&epoch,&tick,&lap)){
        struct am_auto_plugin_target target={0};
        float base=0;
        if(!am_external_automation_target||!am_external_automation_target(ref,index,&value,&base,&target)){
            c->message="Parameter cannot be automated";
            return 0;
        }
        label_plugin_lane(c,&target);
        if(mapped)target.kind=AM_AUTO_EXTERNAL_SWITCH;
        record_parameter(c,&target,value,base,epoch,tick,lap);
        return 0;
    }
    struct fx_stage next=*stage;
    int ok=reset&&!mapped?(am_external_stage_reset&&am_external_stage_reset(&next,index)):(am_external_stage_set&&am_external_stage_set(&next,index,value));
    if(!ok)return 0;
    if(mapped&&fabsf(value-b.value)>1e-6f&&am_external_fx_button_set&&!am_external_fx_button_set(ref,index,value))return 0;
    *stage=next;return 1;
}
extern unsigned workflow_synth_live_slot(void) __attribute__((weak));
static int external_button_record(struct mixer_control*c,uint64_t ref,unsigned parameter,int down){
    uint64_t epoch,lap;int64_t tick;
    if(!automation_clock(&epoch,&tick,&lap))return 0;
    struct am_auto_plugin_target target={0};float value=(float)down,base=0;
    if(!am_external_automation_target||!am_external_automation_target(ref,parameter,&value,&base,&target)){
        c->message="Plugin button cannot be automated";return -1;
    }
    target.kind=AM_AUTO_EXTERNAL_SWITCH;label_plugin_lane(c,&target);
    record_parameter(c,&target,value,base,epoch,tick,lap);return 1;
}
extern uint64_t am_synth_track_slot_id(unsigned) __attribute__((weak));
extern int am_synth_track_follows_input(uint64_t) __attribute__((weak));
static unsigned external_synth_slot(void){unsigned s=workflow_synth_live_slot?workflow_synth_live_slot():0;return s<9?s:0;}
static uint64_t external_synth_id(unsigned slot){return slot?(am_synth_track_slot_id?am_synth_track_slot_id(slot):0):0;}
static uint64_t external_synth_ref(const struct mixer_control*c){
    if(c->synth_editor_return){
        for(unsigned i=0;i<c->desired.external_instrument_count;++i)if(c->desired.external_instrument[i].id==c->synth_editor_id)return c->desired.external_instrument[i].state;
        return 0;
    }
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
    unsigned slot=external_synth_slot();uint64_t id=c->synth_editor_return?c->synth_editor_id:external_synth_id(slot);if(slot&&!id&&!c->synth_editor_return){c->message="Instrument route unavailable";return;}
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
static struct fx_stage*builtin_editor(struct mixer_control*c){
    if(!c||!c->active||c->naming||c->catalog||c->view.fx_delete||c->view.quick.open||
       c->view.synth_page||c->view.page!=MIXER_KNOB_FX||!c->view.fx_parameters)return NULL;
    struct fx_chain_config*fx=&selected(c)->fx;
    if(c->view.fx_slot>=fx->count)return NULL;
    struct fx_stage*s=fx->stage+c->view.fx_slot;
    return s->kind==FX_STAGE_NATIVE?s:NULL;
}
struct builtin_key {unsigned index;float value;};
static unsigned builtin_keys(const struct fx_stage*s,struct mixer_view_state*out,unsigned position,struct builtin_key*key){
    if(!s)return 0;
    const struct fx_catalog_entry*e=fx_catalog_find(s->native_id);if(!e)return 0;
    unsigned count=0;struct fx_grid_map m;fx_grid_map_build(e,&m);
    for(unsigned i=0;i<m.count;++i){
        unsigned index=m.index[i],steps=fx_catalog_choice_count(e,index);
        int head=e->id==0x41435658u&&(index==13||index==9||index==5||index==1);
        if(!head&&steps<2)continue;
        float value=fx_catalog_parameter_value(s,index);
        const char*name=fx_catalog_parameter_label(e,index);
        unsigned choices=head?1:steps;
        for(unsigned j=0;j<choices;++j,++count){
            float next=head?(value>=.5f?0.f:1.f):(float)j/(steps-1);
            if(key&&position==count){key->index=index;key->value=next;}
            if(!out||count/16!=out->plugin_button_page)continue;
            unsigned pad=count%16;
            out->builtin_group[pad]=head?"Toggle":name;
            out->builtin_label[pad]=head?name:fx_catalog_choice_name(e,index,next);
            if(head?value>=.5f:!strcmp(out->builtin_label[pad],fx_catalog_choice_name(e,index,value)))
                out->builtin_active|=1u<<pad;
        }
    }
    return count;
}
static int record_builtin_fx(struct mixer_control*,const struct fx_stage*,unsigned,float,const char*);
int mixer_control_plugin_editor(const struct mixer_control*c){
    return external_editor_ref(c)!=0||builtin_keys(builtin_editor((struct mixer_control*)c),NULL,0,NULL)!=0;
}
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
    int ok=external_parameter_set(c,&stage,(unsigned)index,value/127.f,reset);
    if(ok)external_synth_put(c,stage.external_state);
    return 1;
}
#ifdef MPC_MULTI_INPUT_STAGE2
static void source_monitor_set(struct mixer_control*,unsigned,unsigned);
#endif
static int one(const struct mixer_control*c){
#ifdef MPC_MULTI_INPUT_STAGE2
 if(c->synth_fx_active)return 1;
#endif
 return c->view.source_page||c->view.master||count(c->view.selected)==1;
}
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
    c->view.fx_grid=c->view.fx_grid_row=0;c->catalog=c->view.fx_parameters=c->view.fx_delete=0;c->fx_signal_ms=0;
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
static int mixer_control_open_mode(struct mixer_control*c,int ready,int blocked,int overlay)
{
    if(!c||!ready||blocked||!c->epoch)return 0;
    c->quick_overlay=overlay!=0;
    c->synth_editor_id=c->synth_editor_epoch=0;c->synth_editor_return=0;
#ifdef MPC_MULTI_INPUT_STAGE2
    c->synth_fx_active=c->synth_fx_return=0;
#endif
    if(!c->view.master&&!c->view.selected){
        if(c->view.primary>=MIXER_TRACKS)c->view.primary=0;
        c->view.selected=1u<<c->view.primary;
    }
    if(!c->quick_overlay&&am_synth_keys_set)am_synth_keys_set(0);
    clear_fx_page(c);c->view.quick.open=0;c->name_since=0;
    c->view.route_tab=c->view.route_focus=0;
    if(c->view.master==2)c->view.master=1;
    c->view.source_page=0;c->view.synth_page=0;c->view.synth_audition=0;c->view.synth_keys=0;c->view.synth_keys_setup=0;c->view.synth_pick=0;c->active=1;c->erase_held=c->erase_used=0;c->view.page=MIXER_OVERVIEW;c->temporary=0;c->held_tracks=0;
    c->view.cursor=c->view.scroll=c->view.colour_edit=c->view.fx_delete=0;c->message="";++c->ticket;pickup(c);return 1;
}
int mixer_control_open(struct mixer_control*c,int ready,int blocked){return mixer_control_open_mode(c,ready,blocked,0);}
int mixer_control_quick_overlay_open(struct mixer_control*c,int ready){
    if(!c||c->active||!mixer_control_open_mode(c,ready,0,1))return 0;
    return mixer_control_quick_open(c,1);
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
static void synth_set_parameter(struct mixer_control*c,int id,unsigned index,unsigned value){
    if(c->synth_editor_id){
        struct pt_track_instrument instrument;
        if(!pt_arr_synth_by_id||!pt_arr_synth_by_id(c->synth_editor_id,&instrument,NULL,0)||instrument.follow_input){c->message="Synth instrument changed / choose it again";return;}
        uint64_t epoch,lap;int64_t tick;
        if(!am_synth_auto_parameter(index)){c->message="Use slot MIDI and Mixer output settings";return;}
        if(automation_clock(&epoch,&tick,&lap)){
            struct am_auto_plugin_target target={.instance=c->synth_editor_id,.parameter=index,.kind=AM_AUTO_SYNTH_INSTANCE};
            snprintf(target.label,sizeof target.label,"Synth / %.36s",mixer_view_synth_name?mixer_view_synth_name(id):"Parameter");
            float max=(float)am_synth_parameter_max(index);
            record_parameter(c,&target,value/max,instrument.parameters[index]/max,epoch,tick,lap);return;
        }
        if(!mixer_runtime_synth_parameter_set||!mixer_runtime_synth_parameter_set(c->synth_editor_id,index,value,c->synth_editor_epoch,pt_serial?pt_serial():0))c->message="Synth edit not applied / finish recording or retry";
        return;
    }
    if(!am_synth_param_set)return;
    uint64_t epoch,lap;int64_t tick;
    if(am_synth_auto_parameter(index)&&am_synth_param_get&&automation_clock(&epoch,&tick,&lap)){
        struct am_auto_plugin_target target={.instance=1,.parameter=index,.kind=AM_AUTO_SYNTH};
        const char*name=mixer_view_synth_name?mixer_view_synth_name(id):"Parameter";
        snprintf(target.label,sizeof target.label,"AM Synth / %.36s",name);
        const float max=(float)am_synth_parameter_max(index);
        record_parameter(c,&target,value/max,am_synth_param_get(index)/max,epoch,tick,lap);
        return;
    }
    am_synth_param_set(index,value);
}
static void synth_set_slot(struct mixer_control*c,int id,unsigned value){
    if(id<0)return;
    if(id<10){
        if(!am_synth_param_set&&!c->synth_editor_id)return;
        unsigned v=id==0?value*4/128:id==7?value*16/128:id==8?value*2/128:id==9?value*3/128:value;
        synth_set_parameter(c,id,(unsigned)id,v);
    }else if(id>=17&&id<=41){
        if(am_synth_param_set||c->synth_editor_id){unsigned v=id==17||id==22?value*3/128:id==23||id==28||id==41?value*4/128:value;synth_set_parameter(c,id,(unsigned)id-6u,v);}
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
    if(id<10){synth_set_parameter(c,id,(unsigned)id,am_synth_parameter_default((unsigned)id));return;}
    if(id==50||id==51){if(music_set_performance)music_set_performance(1,id==50?0:1,id==50?0:1);return;}
    if(id>=17){if(id<=41)synth_set_parameter(c,id,(unsigned)id-6u,am_synth_parameter_default((unsigned)id-6u));return;}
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
    if(c->synth_editor_id&&cc==0x14){c->message="Level: use the Synth strip fader";return;}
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
    if(c&&c->view.synth_audition){
        if(workflow_synth_pad_queue_cancel)workflow_synth_pad_queue_cancel();
        if(chords_active&&chords_active()&&chords_ui_enable)chords_ui_enable(0);
    }
    if(c){c->synth_editor_id=c->synth_editor_epoch=0;c->synth_editor_return=0;}
    if(c&&workflow_synth_preview_target)workflow_synth_preview_target(0,0);
    if(c){external_buttons_end(c);c->view.quick.open=0;
#ifdef MPC_MULTI_INPUT_STAGE2
        c->synth_fx_active=c->synth_fx_return=0;
        c->view.synth_shortcuts=0;c->view.synth_shortcut_row=0;
#endif
    }
    if(c){
        /* The drawer never owns the underlying keyboard or its MIDI take. */
        if(!c->quick_overlay){synth_release_all(c);if(am_synth_keys_set)am_synth_keys_set(0);}
        c->quick_overlay=0;c->erase_held=c->erase_used=0;c->view.synth_page=0;c->view.synth_audition=0;c->view.synth_keys=0;c->view.synth_keys_setup=0;c->view.synth_pick=0;c->active=0;c->naming=0;c->temporary=0;c->held_tracks=0;c->shift=c->view.colour_edit=0;++c->ticket;pickup(c);
    }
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
    if(c->view.source_page||c->synth_fx_active){struct mixer_mix*m=&selected(c)->mix;if(solo)m->solo^=1;else m->mute^=1;changed(c);return;}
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
    if(c->view.fx_grid&&stage->kind==FX_STAGE_NATIVE){
        struct fx_grid_map m;fx_grid_map_build(fx_catalog_find(stage->native_id),&m);
        int rows=(int)(m.count+2)/3;if(!rows)return;
        int r=(int)c->view.fx_grid_row;
        int graph=fx_has_level_graph(stage->native_id);
        int last=rows-1+graph;
        if(c->shift){
            int page=(r==rows?(rows+3)/4:r/4)+delta;
            r=page<0?0:page*4>=rows?(graph?rows:(rows-1)/4*4):page*4;
        }else r+=delta;
        if(wrap)r=(r%(last+1)+last+1)%(last+1);
        else r=r<0?0:r>last?last:r;
        c->view.fx_grid_row=(unsigned)r;
        c->parameter_page=c->view.cursor=m.page[r==rows?0:r*3];pickup(c);return;
    }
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
    if(c->view.source_page||c->synth_fx_active){apply(&selected(c)->mix,value);changed(c);return;}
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
    if(!c->synth_editor_return&&pt_synth_slots&&pt_synth_slots_initialized&&pt_synth_slots_initialized()){
        uint64_t ids[3],epoch,receipt;if(pt_synth_slots(ids,&epoch,&receipt)){
            uint64_t id=external_synth_id(external_synth_slot());int found=0;
            for(unsigned k=0;k<3;++k)found|=id&&ids[k]==id;
            if(!found)id=ids[0];
            if(id){if(workflow_synth_seq_select)(void)workflow_synth_seq_select(id);
                if(workflow_synth_preview_target)(void)workflow_synth_preview_target(id,epoch);
                c->synth_editor_id=id;c->synth_editor_epoch=epoch;c->synth_editor_return=1;}
        }
    }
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
 struct fx_chain_config*chain=&selected(c)->fx;
 if(c->view.page!=MIXER_KNOB_FX||!c->fx_editing||c->catalog||c->view.fx_slot>=chain->count)return;
 struct fx_stage*stage=&chain->stage[c->view.fx_slot];
 if(stage->kind==FX_STAGE_EMPTY)return;
 if(!whole_effect&&c->view.fx_parameters&&stage->kind==FX_STAGE_EQ){
     if(c->parameter_page<stage->eq.count)c->view.fx_delete=MIXER_DELETE_POINT;
     return;
 }
 memset(stage,0,sizeof *stage);
 while(chain->count&&chain->stage[chain->count-1].kind==FX_STAGE_EMPTY)--chain->count;
 open_fx(c);changed(c);
}
#ifdef MPC_MULTI_INPUT_STAGE2
#include "mixer_synth_shortcuts.inc"
#endif
int mixer_control_focus_synth_fx(struct mixer_control*c,uint64_t id){
#ifdef MPC_MULTI_INPUT_STAGE2
    if(!c||!c->active)return 0;
    struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
    unsigned n=synth_shortcut_channels(rows,&epoch);
    struct am_synth_channel*channel=id?synth_shortcut_find(rows,n,id):NULL;
    if(id&&!channel){c->message="Synth instrument unavailable";return 0;}
    return synth_fx_open(c,channel,epoch);
#else
    (void)c;(void)id;return 0;
#endif
}
static int mixer_button_base(struct mixer_control*c,enum mixer_action action,int down,uint64_t ticket)
{
    if(!c||(unsigned)action>MIXER_SAMPLE_RECORD)return 0;
    unsigned bit=1u<<action;
#ifdef MPC_MULTI_INPUT_STAGE2
    if(action==MIXER_LEVELS){
        if(!down&&(c->owned_buttons&bit)){c->owned_buttons&=~bit;return 1;}
        if(down&&c->active&&!c->naming&&(c->view.synth_shortcuts||c->synth_fx_return)){
            if(ticket!=c->ticket||(c->owned_buttons&bit))return 1;
            c->owned_buttons|=bit;
            if(!c->view.plugin_buttons&&!c->view.synth_shortcut_assign&&!c->view.synth_shortcut_midi)
                synth_audition_toggle(c);
            return 1;
        }
    }
#endif
    if(action==MIXER_CHORDS){
        /* Own both Chop edges here even before Chords' next availability poll.
         * Otherwise the first press can reach stock Sample and leave the Synth. */
        if(!down&&(c->owned_buttons&bit)){c->owned_buttons&=~bit;return 1;}
        if(!down||!c->active||!(c->view.synth_page||c->view.synth_audition)||c->naming||c->shift||!chords_ui_enable)return 0;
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
#ifdef MPC_MULTI_INPUT_STAGE2
        if(down&&c->active&&c->view.synth_shortcuts&&!c->naming){
            if(step_native_transport_state()&4u)return 0;
            const struct mixer_synth_shortcut*s=c->desired.synth_shortcut+c->view.synth_shortcut_row;
            if(!s->kind||!workflow_synth_seq_select||!am_synth_record_mode_set||!am_synth_record_mode_set(0)||
               !workflow_synth_seq_select(s->instrument)||!workflow_synth_record_ensure||workflow_synth_record_ensure()<=0){
                c->message="Synth MIDI target unavailable / finish the current take";c->owned_buttons|=bit;return 1;
            }
            unsigned pad;
            if(workflow_synth_record_target&&workflow_synth_record_target(&pad)&&pad<128){
                snprintf(c->synth_record_message,sizeof c->synth_record_message,
                         "Seq MIDI > %c%02u | Play to record | Piano Roll",'A'+pad/16,pad%16+1);
                c->message=c->synth_record_message;
            }else c->message="Selected Synth MIDI -> current Seq / Play to record";
            return 0;
        }
#endif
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
        struct fx_stage*st=builtin_editor(c);
        if(down&&!c->plugin_loop_owned&&st&&builtin_keys(st,NULL,0,NULL)){
            if(ticket!=c->ticket)return 1;
            c->plugin_loop_owned=1;c->message="";c->view.plugin_buttons=2;
            c->view.plugin_button_page=0;c->view.plugin_button_ref=st->native_id;return 1;
        }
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
        if(c->shift!=(down!=0)){
            pickup(c);
            if(c->view.quick.open)for(unsigned i=0;i<3;++i)c->quick_takeover[(down?3:0)+i].valid=0;
        }
        c->shift=down!=0;
        return 0;
    }
    if(c->view.plugin_buttons&&action!=MIXER_NATIVE_MODE){
        if(down)c->owned_buttons|=bit;else c->owned_buttons&=~bit;return 1;
    }
    if(action==MIXER_ERASE&&!c->view.quick.open&&!c->naming&&c->active&&(c->erase_held||(!c->shift&&!c->view.synth_keys&&!c->view.synth_pick))){
        if(ticket!=c->ticket)return 1;
        if(down){if(!c->erase_held){c->erase_held=1;c->erase_used=0;}c->owned_buttons|=bit;}
        else{int used=c->erase_used;c->erase_held=c->erase_used=0;c->owned_buttons&=~bit;
            if(!used&&c->view.page==MIXER_KNOB_FX&&c->fx_editing&&!c->view.fx_delete)request_fx_delete(c,0);}
        return 1;
    }
    if(!down&&(c->owned_buttons&bit)){c->owned_buttons&=~bit;return 1;}
    if(down&&(c->owned_buttons&bit))return 1;
    int bank_action=action>=MIXER_BANK&&action<=MIXER_BANK_PREVIOUS;
    if(action==MIXER_ERASE&&!c->view.quick.open&&!c->naming&&(c->view.page!=MIXER_KNOB_FX||!c->fx_editing)){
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
    if(c->view.quick.open){
        int handled=quick_button(c,action);
        if(!handled)c->owned_buttons&=~bit;
        return handled;
    }
    if(action==MIXER_KNOB&&c->shift&&!c->naming&&mixer_control_quick_open(c,0))return 1;
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c->view.synth_shortcuts){
        int handled=synth_shortcut_button(c,action);
        if(!handled)c->owned_buttons&=~bit;
        return handled;
    }
    if(c->synth_fx_return&&synth_fx_button(c,action))return 1;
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
#ifdef MPC_MULTI_INPUT_STAGE2
        if(c->synth_editor_return&&!c->view.synth_plugin_browser&&(action==MIXER_B1||action==MIXER_KNOB)){
            uint64_t id=c->synth_editor_id;
            unsigned resume_keys=c->view.synth_keys&&action==MIXER_KNOB;
            synth_release_all(c);c->view.synth_page=0;c->view.synth_keys_setup=0;
            if(workflow_synth_preview_target)workflow_synth_preview_target(0,0);
            c->synth_editor_id=c->synth_editor_epoch=0;c->synth_editor_return=0;
            synth_shortcuts_open(c);
            if(action==MIXER_KNOB){
                struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
                unsigned n=synth_shortcut_channels(rows,&epoch);
                struct am_synth_channel*channel=id?synth_shortcut_find(rows,n,id):NULL;
                if(!id||channel){if(synth_fx_open(c,channel,epoch)&&resume_keys)synth_audition_toggle(c);}
                else c->message="Synth instrument unavailable";
            }
            pickup(c);return 1;
        }
#endif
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
                if((rear_native_busy&&rear_native_busy())||(song_ui_arrange_midi_status&&song_ui_arrange_midi_status(NULL))||(step_native_transport_state&&(step_native_transport_state()&4u))){c->message="Finish recording before changing instrument";return 1;}
                synth_release_all(c);external_synth_put(c,ref);c->parameter_page=0;c->view.synth_plugin_browser=0;c->synth_browser_from_source=0;c->view.synth_keys_setup=0;pickup(c);}
            return 1;
        }
        uint64_t external_ref=external_synth_ref(c);
        if(c->synth_editor_id&&action==MIXER_B3&&!c->shift){
#ifdef MPC_MULTI_INPUT_STAGE2
            synth_editor_solo(c,1);
#endif
            return 1;
        }
        /* 16 Levels owns octave keys even when B2 hides key setup.
         * DATA still pages through the instrument controls. */
        if(c->view.synth_keys&&!c->shift&&
           (action==MIXER_BANK_NEXT||action==MIXER_BANK_PREVIOUS)){
            unsigned other=action==MIXER_BANK_NEXT?MIXER_BANK_PREVIOUS:MIXER_BANK_NEXT;
            int dir=(c->owned_buttons&(1u<<other))?0:action==MIXER_BANK_NEXT?1:-1;
            int tonic=0,scale=0;
            if(music_get_key)music_get_key(&tonic,&scale);
            if(c->view.synth_scale)scale=(int)c->view.synth_scale-1;
            int shift=music_octave_step((int)c->view.synth_transpose-24,dir,c->view.synth_layout==3,scale);
            c->view.synth_transpose=(unsigned)(24+shift);
            if(am_synth_keys_cfg)am_synth_keys_cfg(c->view.synth_layout,c->view.synth_root,c->view.synth_scale,
                c->view.synth_octave,c->view.synth_transpose,c->view.synth_cols);
            pickup(c);return 1;
        }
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
        static unsigned session=1;
        if(action==MIXER_B1)c->view.input_tuner=0;
        else if(action==MIXER_B2)c->view.input_tuner=c->view.input_tuner>1?1:(session+=2);
        else if(action==MIXER_B3&&c->view.input_tuner>1)c->view.input_tuner=(session+=2);
        return 1;
    }
    if(c->naming){
        if(action==MIXER_B1)c->naming=0;
        else if(action==MIXER_B3&&c->naming==2){
            char text[MIXER_NAME_BYTES]={0};
            if(c->name.length&&!phone_utf8(&c->name,text,sizeof(text))){c->message="Bad text";return 1;}
            char previous[MIXER_NAME_BYTES];snprintf(previous,sizeof previous,"%s",fx_mixer_search_get());
            fx_mixer_search_set(text);
            if(!fx_mixer_filtered_count(0)){fx_mixer_search_set(previous);c->message="No effect found";return 1;}
            c->view.catalog_filter=0;c->view.cursor=0;c->naming=0;c->message="";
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
        if(action==MIXER_B3&&!c->shift&&c->view.fx_slot<ch->fx.count&&ch->fx.stage[c->view.fx_slot].kind==FX_STAGE_NATIVE){
            struct fx_grid_map m;fx_grid_map_build(fx_catalog_find(ch->fx.stage[c->view.fx_slot].native_id),&m);
            if(!m.count)return 1;
            c->view.fx_grid^=1u;
            if(c->view.fx_grid){
                unsigned i=0;while(i+1<m.count&&m.page[i]<c->parameter_page)i++;
                c->view.fx_grid_row=i/3;
            }
            pickup(c);return 1;
        }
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
                if(c->view.cursor>=fx_mixer_filtered_count(c->view.catalog_filter)){c->message="No effect found";return 1;}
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
static int synth_keyboard_pad(struct mixer_control*c,unsigned pad,unsigned bit)
{if(c->view.synth_keys&&am_synth_note){unsigned n=synth_key_note(c,pad);c->synth_pad_note[pad]=(uint8_t)n;c->synth_last=(uint8_t)n;
        if(c->synth_hold&&c->synth_hold_note==n){c->synth_notes|=bit;return 1;}
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
        unsigned audio=workflow_synth_input_midi?!workflow_synth_input_midi():(am_synth_record_mode_get&&am_synth_record_mode_get()!=0);
        if(audio||(music_performance&&(music_performance(1,0)||music_performance(1,2)))){

         int accepted=audio?(workflow_synth_audio_pad_queue&&workflow_synth_audio_pad_queue(pad,n,c->synth_input_velocity?c->synth_input_velocity:100,1)):(workflow_synth_pad_queue&&workflow_synth_pad_queue(pad,n,c->synth_input_velocity?c->synth_input_velocity:100,1));
         if(accepted){c->synth_performance_notes|=bit;if(audio)c->synth_performance_audio|=bit;return 1;}
        }
        if(c->synth_editor_id){
            if(audio||!workflow_synth_record_ensure||workflow_synth_record_ensure()<=0){
                c->message="Synth keys unavailable / check recording";return 1;
            }
        }
        if(workflow_synth_pad(pad,n,c->synth_input_velocity?c->synth_input_velocity:100,1)){c->synth_trial_notes|=bit;return 1;}
        if(c->synth_editor_id){c->message="Synth note unavailable";return 1;}
#endif
        am_synth_note(n,100,1);c->synth_notes|=bit;}return 1;}

static int mixer_pad_base(struct mixer_control*c,unsigned pad,int down,uint64_t ticket)
{
    if(!c||pad>=16)return 0;
    unsigned bit=1u<<pad;
    if(!down&&(c->plugin_owned_pads&bit)){
        if(c->plugin_auto_owned&bit)external_button_record(c,c->plugin_pad_ref[pad],c->plugin_pad_parameter[pad],0);
        c->plugin_auto_owned&=~bit;
        if((c->plugin_momentary&bit)&&am_external_fx_button)am_external_fx_button(c->plugin_pad_ref[pad],c->plugin_pad_parameter[pad],AM_EXTERNAL_MOMENTARY,0);
        c->plugin_momentary&=~bit;c->plugin_owned_pads&=~bit;c->view.plugin_button_held&=~bit;return 1;
    }
    if(down&&(c->plugin_owned_pads&bit))return 1;
    if(c->view.quick.open&&ticket==c->ticket&&!(c->owned_pads&bit)){
        /* A drawer over Mixer keeps Mixer pads; only detached Sample/Seq/Arrange
         * drawers leave physical pads with the underlying native owner. */
        if(c->quick_overlay)return 0;
        if(!c->view.synth_audition&&(!c->view.synth_page||!c->view.synth_keys)){if(down)c->owned_pads|=bit;return 1;}
        /* An already open Synth keyboard retains its pad On/Off owner while
         * the drawer takes only K controls and its own buttons. */
    }
    if(down&&c->active&&c->view.plugin_buttons){
        if(ticket!=c->ticket)return 1;
        c->plugin_owned_pads|=bit;
        if(c->view.plugin_buttons==2){
            struct fx_stage*st=builtin_editor(c);
            if(!st||st->native_id!=c->view.plugin_button_ref)return 1;
            unsigned pos=c->view.plugin_button_page*16+pad;
            struct builtin_key key={0};if(pos>=builtin_keys(st,NULL,pos,&key))return 1;
            c->view.plugin_button_held|=bit;c->message="";
            if(key.index==FX_CONTROL_AMP_MODEL){
                unsigned model=(unsigned)lroundf(key.value*(fx_amp_model_count()-1));
                if(model!=fx_amp_model_index(st)&&fx_amp_model_apply(st,model))changed(c);
            }else if(key.index<FX_CHAIN_PARAMETERS){
                const char*name=fx_catalog_parameter_label(fx_catalog_find(st->native_id),key.index);
                if(!record_builtin_fx(c,st,key.index,key.value,name)&&st->parameter[key.index]!=key.value){
                    st->parameter[key.index]=key.value;changed(c);
                }
            }
            return 1;
        }
        struct am_external_button b={0};uint64_t ref=c->view.plugin_button_ref;
        if(!am_external_ui_button_info||!am_external_ui_button_info(ref,c->view.plugin_button_page*16+pad,&b))return 1;
        if(!b.enabled){c->message="Plugin action unavailable";return 1;}
        if(b.kind!=AM_EXTERNAL_TOGGLE){
            if(b.kind==AM_EXTERNAL_MOMENTARY){
                int recorded=external_button_record(c,ref,b.parameter,1);
                if(recorded){if(recorded>0){c->plugin_auto_owned|=bit;c->plugin_pad_ref[pad]=ref;c->plugin_pad_parameter[pad]=b.parameter;c->view.plugin_button_held|=bit;}return 1;}
            }
            if(!am_external_fx_button||!am_external_fx_button(ref,b.parameter,b.kind,1)){c->message="Plugin action queue full";return 1;}
            if(b.kind==AM_EXTERNAL_MOMENTARY){c->plugin_momentary|=bit;c->plugin_pad_ref[pad]=ref;c->plugin_pad_parameter[pad]=b.parameter;}
        }else{
            if(b.release_held&&(c->plugin_momentary||c->plugin_auto_owned))external_buttons_release(c);
            int step=(int)lroundf(b.value*(b.steps-1))+(c->shift?-1:1);step=(step%(int)b.steps+(int)b.steps)%(int)b.steps;
            struct fx_stage stage={0};stage.kind=FX_STAGE_EXTERNAL;stage.external_state=ref;
            uint64_t epoch,lap;int64_t tick;
            if(automation_clock(&epoch,&tick,&lap)){
                external_parameter_set(c,&stage,b.parameter,(float)step/(b.steps-1),0);
                c->view.plugin_button_held|=bit;
                return 1;
            }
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
    if(INPUT_PAGE(c)&&c->view.input_tuner)return 1;
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c->view.synth_shortcuts&&(c->view.synth_shortcut_assign||c->view.synth_shortcut_midi))return 1;
    if(c->view.synth_audition&&!c->naming)return synth_keyboard_pad(c,pad,bit);
    if(c->view.synth_shortcuts&&!c->naming&&pad>=12&&pad<=15){
        struct mixer_synth_shortcut*s=c->desired.synth_shortcut+c->view.synth_shortcut_row;
        struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
        unsigned n=synth_shortcut_channels(rows,&epoch);struct am_synth_channel*v=synth_shortcut_find(rows,n,s->instrument);
        if(!s->kind||(s->kind==MIXER_SYNTH_INSTRUMENT&&!v))return 1;
        if(!synth_fx_open(c,v,epoch))return 1;
    }
    if(c->synth_fx_return&&!c->naming&&(pad<12||pad>15)){
        c->synth_fx_active=c->synth_fx_return=0;clear_fx_page(c);c->view.source_page=c->view.synth_page=0;c->view.page=MIXER_OVERVIEW;
    }
    /* A keyboard/module chooser owns physical pads. Leaving the plain
     * instrument editor restores the mixer surface before interpreting them. */
    if(c->view.synth_page&&!c->naming&&!c->view.synth_keys&&!c->view.synth_pick){
        synth_release_all(c);c->view.synth_page=0;c->view.master=0;c->view.source_page=1;c->view.source_tab=0;c->view.page=MIXER_OVERVIEW;
    }
    if(c->view.synth_shortcuts){
        if(c->view.quick.open)return 1;
        c->view.synth_shortcuts=c->view.synth_shortcut_assign=c->view.synth_shortcut_midi=c->view.synth_shortcut_fx=0;
        if(pad==8)return 1;
    }
    /* Resolve physical Pad 9 before the legacy logical Synth Input map. */
    if(pad==8&&!c->naming&&!c->view.quick.open&&!c->view.synth_page&&!c->view.fx_delete&&
       !c->view.input_tuner&&!c->view.plugin_buttons&&
       (c->view.page==MIXER_OVERVIEW||c->view.page==MIXER_KNOB_FX)){
        c->temporary=0;c->view.source_tab=0;c->view.fx_slot=0;c->message="";
        if(!c->view.selected)c->view.selected=1u<<c->view.primary;
        synth_shortcuts_open(c);pickup(c);return 1;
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
    if(c->synth_editor_return&&c->view.synth_page&&!c->view.synth_keys)return 1;
    if(c->view.synth_page&&!c->naming&&pad==13&&!c->view.synth_keys){c->owned_pads&=~bit;return 1;} /* unused pad: stay in the synth */
    if(c->view.synth_page&&!c->naming&&pad!=12&&!c->view.synth_keys){synth_release_all(c);c->view.synth_page=0;} /* pads navigate to other entities */
    if(c->view.synth_page&&!c->naming)return synth_keyboard_pad(c,pad,bit);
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
        if(row==15){
            int choice=mode==2?0:mode==1?(int)(value*5/128):cur+delta;
            choice=choice<0?0:choice>4?4:choice;
            if(choice!=3)return select_input_source(choice==4?3u:(unsigned)choice);
            if((rear_native_busy&&rear_native_busy())||!rear_native_source_set||!rear_native_source_set(4))return "Stop recording to resample";
            input_fx_set_mode(1);
            if(sample_record_ui_input_source&&!sample_record_ui_input_source(0))return "Finish recording before resampling";
            return NULL;
        }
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
    if(cc==0x12){
        c->message="";
        unsigned id=mixer_view_input_row(c->view.cursor,input_kind());
        input_row_change(c,mixer_view_input_row(0,input_kind()),0,reset?2:1,value);
        unsigned pos=0;while(pos<input_rows()&&mixer_view_input_row(pos,input_kind())!=id)++pos;
        if(pos==input_rows()){pos=0;c->view.input_edit=0;}
        c->view.cursor=pos;return 1;
    } /* K3 Source */
    /* Same layout for every source, Rear included: K1 = Input track Pan, K2 = Threshold.
     * Rear's own L/R pan and level stay in Rear Routing. */
    (void)shift;
    if(cc==0x10){set_pan(&c->desired.input.mix,reset||value==64?0:((float)value-64)/(value<64?64:63));changed(c);}
    else{c->message="";input_row_change(c,7,0,reset?2:1,value);} /* K2 Threshold */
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
        if(c->synth_fx_active)ch=&c->synth_fx_edit;
#endif
        if(c->view.fx_slot<ch->fx.count){unsigned indices[3];
            if(am_external_ui_controls(ch->fx.stage[c->view.fx_slot].external_state,shift,indices))return knob<3&&indices[knob]!=UINT32_MAX?(int)indices[knob]:-1;
        }
    }
    if(c->view.fx_grid){
        struct fx_grid_map m;fx_grid_map_build(entry,&m);
        unsigned row=c->view.fx_grid_row;
        if(entry&&fx_has_level_graph(entry->id)&&row==(m.count+2)/3)
            row=shift&&(entry->id==FX_OWN_OPTO||entry->id==0x4143564au);
        unsigned i=row*3+knob;
        return i<m.count?(int)m.index[i]:-1;
    }
    if(shift&&!fx_catalog_shift_layer(entry,c->parameter_page))shift=0;
    return fx_catalog_parameter_index(entry,c->parameter_page*6+(shift?3:0)+knob);
}
static void reset_eq_parameter(struct fx_eq_config*eq,unsigned index,double rate)
{
    if(index==FX_AUTO_OUTPUT){eq->output_db=0;return;}
    unsigned point=index/FX_AUTO_BAND_FIELDS;
    if(point>=eq->count)return;
    struct fx_eq_band defaults=mixer_eq_point_default(point,rate),*band=eq->band+point;
    switch(index%FX_AUTO_BAND_FIELDS){
    case FX_AUTO_HZ:band->hz=defaults.hz;break;
    case FX_AUTO_GAIN:band->gain_db=defaults.gain_db;break;
    case FX_AUTO_TYPE:band->type=defaults.type;break;
    case FX_AUTO_Q:band->q=defaults.q;break;
    case FX_AUTO_ENABLED:band->enabled=defaults.enabled;break;
    }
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
        static const unsigned normal[]={FX_AUTO_HZ,FX_AUTO_GAIN,FX_AUTO_TYPE};
        static const unsigned shifted[]={FX_AUTO_ENABLED,FX_AUTO_Q,FX_AUTO_OUTPUT};
        unsigned field=shift?shifted[knob]:normal[knob];
        reset_eq_parameter(&stage->eq,field==FX_AUTO_OUTPUT?field:point*FX_AUTO_BAND_FIELDS+field,c->rate);
    }else{
        const struct fx_catalog_entry*entry=fx_catalog_find(stage->native_id);
        int index=effect_parameter_index(c,entry,knob,shift);
        if(index<0)return;
        if(stage->kind==FX_STAGE_EXTERNAL){external_parameter_set(c,stage,(unsigned)index,0,1);}
        else if(index==FX_CONTROL_AMP_MODEL)fx_amp_model_apply(stage,0);
        else stage->parameter[index]=fx_catalog_parameter_default(stage,(unsigned)index);
    }
    changed(c);
}
int mixer_control_reset(struct mixer_control*c,unsigned cc,int shift,uint64_t ticket)
{
    /* Pad Bank held + control: default value for the whole selection. */
    if(!c||!c->active)return 0;
    if(c->view.plugin_buttons||c->view.quick.open)return 1;
    if(ticket!=c->ticket||c->naming||c->view.fx_delete)return 1;
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c->view.synth_shortcuts)return synth_shortcut_reset(c,cc,shift);
    if(source_cc(c,cc,0,1))return 1;
#elif defined(MPC_MULTI_INPUT_STAGE1)
    if(c->view.source_page){unsigned id=source_id(c->view.source_page);if(cc==0x10||cc==0x14)source_channel_set(id,SOURCE_LEVEL,600);else if(cc==0x11)source_channel_set(id,SOURCE_PAN,100);return 1;}
#endif
    if(INPUT_PAGE(c)&&c->view.input_tuner)return 1;
    if(c->catalog&&!c->naming&&cc==0x12){
        c->view.catalog_filter=c->view.cursor=0;c->takeover[2].valid=0;
        return 1;
    }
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
static int record_builtin_fx(struct mixer_control*c,const struct fx_stage*s,unsigned index,
                             float value,const char*name){
    uint64_t epoch,lap;int64_t tick;
    if(c->view.source_page||c->view.master==2||!automation_clock(&epoch,&tick,&lap))return 0;
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c->synth_fx_active){
        unsigned parameter=0;
        if(!am_synth_fx_parameter(s,c->view.fx_slot,index,&parameter)){c->message="FX parameter cannot be automated";return 1;}
        struct am_auto_plugin_target target={.instance=c->synth_fx_base.id,.parameter=parameter,.kind=AM_AUTO_SYNTH_FX};
        snprintf(target.label,sizeof target.label,"%.25s FX%u / %.19s",c->synth_fx_base.name,c->view.fx_slot+1,name);
        record_parameter(c,&target,value,s->kind==FX_STAGE_EQ?fx_auto_eq_value(&s->eq,index):s->parameter[index],epoch,tick,lap);return 1;
    }
#endif
    if(!fx_auto_parameter(s,index)){c->message="FX parameter cannot be automated";return 1;}
    unsigned bus=c->view.master?9:c->view.primary+1;
    struct am_auto_plugin_target target={
        .instance=am_auto_fx_address(bus,c->view.fx_slot,fx_auto_effect(s)),
        .parameter=index,.kind=AM_AUTO_BUILTIN_FX
    };
    const struct fx_catalog_entry *effect=s->kind==FX_STAGE_EQ?NULL:fx_catalog_find(s->native_id);
    const char*effect_name=s->kind==FX_STAGE_EQ?"EQ":effect?effect->name:"FX";
    if(c->view.master)snprintf(target.label,sizeof target.label,"Master FX%u %.14s / %.19s",c->view.fx_slot+1,effect_name,name);
    else snprintf(target.label,sizeof target.label,"%c FX%u %.16s / %.21s",'A'+c->view.primary,c->view.fx_slot+1,effect_name,name);
    const float base=s->kind==FX_STAGE_EQ?fx_auto_eq_value(&s->eq,index):s->parameter[index];
    record_parameter(c,&target,value,base,epoch,tick,lap);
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
            c->view.cursor=(unsigned)(next<0||last<0?0:next>last?last:next);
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
            unsigned count=fx_mixer_category_count(),f=value*count/128;
            /* One MIDI step of hysteresis either side of a category boundary. */
            unsigned old=c->view.catalog_filter;
            if((f>old&&value&&(value-1)*count/128==old)||
               (f<old&&value<127&&(value+1)*count/128==old))return 1;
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
            if(s->kind==FX_STAGE_EXTERNAL){if(external_parameter_set(c,s,(unsigned)index,v,0))changed(c);return 1;}
            if(s->kind==FX_STAGE_SIDECHAIN&&index==0){unsigned excluded=sidechain_excluded(c);
                v=mixer_routing_source(excluded,value*mixer_routing_choice_count(excluded)/128)/8.f;
                if(!record_builtin_fx(c,s,(unsigned)index,v,"Detector")){
                    s->parameter[index]=v;changed(c);
                }
                return 1;}
            unsigned n=fx_catalog_choice_count(fx_catalog_find(s->native_id),(unsigned)index);
            if(n>1)v=roundf(v*(float)(n-1))/(float)(n-1); /* named choices: whole steps only */
            const struct fx_catalog_entry*entry=fx_catalog_find(s->native_id);
            const char*name=entry?fx_catalog_parameter_label(entry,(unsigned)index):NULL;
            if(!record_builtin_fx(c,s,(unsigned)index,v,name&&*name?name:"Parameter")){
                s->parameter[index]=v;changed(c);
            }
        }
    }else{
        if(!s->eq.count){
            if(c->shift&&cc==0x12&&!record_builtin_fx(c,s,FX_AUTO_OUTPUT,value/127.f,"Output")){
                s->eq.output_db=-24+value*36./127;changed(c);
            }
            return 1;
        }
        const unsigned band=c->parameter_page<s->eq.count?c->parameter_page:0;
        const unsigned knob=cc-0x10;
        const unsigned normal[]={FX_AUTO_HZ,FX_AUTO_GAIN,FX_AUTO_TYPE};
        const unsigned shift[]={FX_AUTO_ENABLED,FX_AUTO_Q,FX_AUTO_OUTPUT};
        const unsigned field=c->shift?shift[knob]:normal[knob];
        const unsigned index=field==FX_AUTO_OUTPUT?field:band*FX_AUTO_BAND_FIELDS+field;
        const char*names[]={"Freq","Gain","Type","Q","Enable"};
        char name[24];
        if(field==FX_AUTO_OUTPUT)snprintf(name,sizeof name,"Output");
        else snprintf(name,sizeof name,"Band %u %s",band+1,names[field]);
        const float input=field==FX_AUTO_TYPE?(float)(value*6/128)/5:
            field==FX_AUTO_ENABLED?(float)(value>=64):value/127.f;
        if(record_builtin_fx(c,s,index,input,name))return 1;
        struct fx_eq_band*b=s->eq.band+band;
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
            unsigned total=c->view.plugin_buttons==2?builtin_keys(builtin_editor(c),NULL,0,NULL):am_external_ui_button_count?am_external_ui_button_count(c->view.plugin_button_ref):0,pages=(total+15)/16;if(!pages)pages=1;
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
#ifdef MPC_MULTI_INPUT_STAGE2
        if(c->synth_fx_active&&record_synth_mix(c,c->synth_fx_base.id,c->synth_fx_base.name,AM_AUTO_LEVEL,mixer_fader_db(value),selected(c)->mix.level_db))return 1;
#endif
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
 if(cc==0x14){float db=ch->mix.level_db;
#ifdef MPC_MULTI_INPUT_STAGE2
  if(c->synth_fx_active)db=synth_mix_current(c->synth_fx_base.id,AM_AUTO_LEVEL,db);
#endif
  return am_fader_curve_position(fader_curve(),db);}
 if(c->view.page==MIXER_KNOB_FX&&c->fx_editing){
  if(INPUT_PAGE(c))return -1;
  if(c->catalog){if(k==0){unsigned n=fx_mixer_filtered_count(c->view.catalog_filter);return n?(c->view.cursor+.5f)*128/n:-1.f;}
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
   if(s->kind==FX_STAGE_SIDECHAIN&&index==0){unsigned excluded=sidechain_excluded(c);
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
static int mixer_cc_with_takeover(struct mixer_control*c,unsigned cc,unsigned value,uint64_t ticket){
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
 const unsigned context[]={c->view.master,c->view.primary,c->view.selected,c->view.page,c->shift,c->view.fx_slot,c->parameter_page,c->view.fx_grid,c->view.fx_grid_row,c->catalog,c->view.fx_parameters,(c->catalog&&cc==0x12)?0:c->view.catalog_filter,c->view.synth_page?c->view.synth_cursor+1:0,c->view.synth_keys,c->view.synth_keys_setup,source_context,fader_curve(),am_external_ui_generation?(unsigned)am_external_ui_generation():0};
 for(unsigned i=0;i<sizeof(context)/sizeof(context[0]);++i)key=key*257+context[i]+1;
 // Keep independent histories per physical control and parameter binding.
 unsigned fresh=!c->takeover[slot].valid||c->takeover[slot].key!=key||c->takeover[slot].mode!=mode||fabsf(c->takeover[slot].expected-target)>.01f;
 if(fresh){c->takeover[slot].valid=1;c->takeover[slot].key=key;c->takeover[slot].mode=mode;
  c->takeover[slot].physical=value;c->takeover[slot].position=target;c->takeover[slot].expected=target;c->takeover[slot].picked=0;
  /* A selector is picked up throughout the selected bin, including All at zero. */
  int in_bin=c->catalog&&cc==0x12&&value*fx_mixer_category_count()/128==c->view.catalog_filter;
  if(mode==1||(!in_bin&&fabsf(target-value)>.5f))return 1;
  c->takeover[slot].picked=1;
 }
 unsigned previous=c->takeover[slot].physical;c->takeover[slot].physical=value;
 unsigned mapped=value;
 if(mode==0&&!c->takeover[slot].picked){
  int in_bin=c->catalog&&cc==0x12&&value*fx_mixer_category_count()/128==c->view.catalog_filter;
  if(!in_bin&&((previous<target&&value<target)||(previous>target&&value>target)))return 1;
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
int mixer_control_cc(struct mixer_control*c,unsigned cc,unsigned value,uint64_t ticket)
{
    if(c&&c->active&&c->view.quick.open&&ticket==c->ticket&&value<=127&&
       ((cc>=0x10&&cc<=0x12)||cc==0x14||cc==0x64))return quick_cc(c,cc,value);
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c&&c->active&&c->view.synth_shortcuts&&ticket==c->ticket&&value<=127&&
       ((cc>=0x10&&cc<=0x12)||cc==0x14||cc==0x64))return synth_shortcut_cc(c,cc,value);
#endif
    const unsigned field=cc==0x10?AM_AUTO_PAN:AM_AUTO_LEVEL;
    if(!c||!c->active||ticket!=c->ticket||value>127||(cc!=0x10&&cc!=0x14)||
       !c->view.selected||c->view.master||c->view.source_page||c->view.synth_page||
       c->naming||(c->view.page!=MIXER_OVERVIEW&&c->view.page!=MIXER_ASSIGN)||
       !pt_arr_auto_armed||!pt_arr_auto_armed()||!pt_arr_auto_record||!am_arrange_playback_automation_clock)
        return mixer_cc_with_takeover(c,cc,value,ticket);

    uint64_t epoch=0,lap=0;
    const int64_t tick=am_arrange_playback_automation_clock(&epoch,&lap);
    if(tick<0)return mixer_cc_with_takeover(c,cc,value,ticket);

    struct am_auto_mix automation[AM_AUTO_TRACKS]={0};
    if(pt_arr_auto_mix&&!pt_arr_auto_mix(epoch,tick,automation))
        memset(automation,0,sizeof automation);
    float base[AM_AUTO_TRACKS],before[AM_AUTO_TRACKS],after[AM_AUTO_TRACKS];
    for(unsigned i=0;i<AM_AUTO_TRACKS;++i){
        struct mixer_mix *mix=&c->desired.track[i].mix;
        float *parameter=field==AM_AUTO_PAN?&mix->pan:&mix->level_db;
        base[i]=*parameter;
        if(automation[i].mask&(1u<<field))*parameter=automation[i].value[field];
        before[i]=*parameter;
    }
    const unsigned dirty=c->dirty;
    int handled=mixer_cc_with_takeover(c,cc,value,ticket);
    unsigned changed_tracks=0;
    for(unsigned i=0;i<AM_AUTO_TRACKS;++i){
        struct mixer_mix *mix=&c->desired.track[i].mix;
        float *parameter=field==AM_AUTO_PAN?&mix->pan:&mix->level_db;
        after[i]=*parameter;
        if(after[i]!=before[i])changed_tracks|=1u<<i;
        *parameter=base[i];
    }
    c->dirty=dirty;
    if(changed_tracks){
        const int result=pt_arr_auto_record(field,changed_tracks,after,epoch,tick,lap);
        c->message=result>0?"Recording automation":"Automation point not recorded";
    }
    return handled;
}

int mixer_control_exit_requested(struct mixer_control*c)
{
    if(!c||!c->exit_requested)return 0;
    c->exit_requested=0;return 1;
}
void mixer_control_project_slots_enable(struct mixer_control*c){if(c)c->project_slots=1;}
void mixer_control_tick(struct mixer_control*c)
{
    if(!c||c->submitted)return;
#ifdef MPC_MULTI_INPUT_STAGE2
    synth_slots_sync(c);
    synth_fx_feedback(c);
#endif
    if(am_external_instrument_select)for(unsigned slot=0;slot<9;++slot){
        uint64_t id=external_synth_id(slot),ref=0;
        uint64_t owner=slot&&id&&am_synth_track_follows_input&&am_synth_track_follows_input(id)?0:id;
        if(!slot||id)for(unsigned i=0;i<c->desired.external_instrument_count;++i)
            if(c->desired.external_instrument[i].id==owner){ref=c->desired.external_instrument[i].state;break;}
        if(ref&&owner==id&&am_external_stage_feedback){struct fx_stage stage={0};stage.kind=FX_STAGE_EXTERNAL;stage.external_state=ref;
            if(am_external_stage_feedback(&stage)){for(unsigned i=0;i<c->desired.external_instrument_count;++i)if(c->desired.external_instrument[i].id==owner)c->desired.external_instrument[i].state=stage.external_state;ref=stage.external_state;changed(c);}}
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
int mixer_control_synth_midi_snapshot(const struct mixer_control*c,
                                      struct mixer_synth_shortcut slots[MIXER_SYNTH_SHORTCUTS],
                                      uint8_t channel[MIXER_SYNTH_SHORTCUTS])
{
    if(!c||!c->epoch||!slots||!channel)return 0;
    memcpy(slots,c->model.synth_shortcut,sizeof c->model.synth_shortcut);
    if(pt_synth_slots&&pt_synth_slots_initialized&&pt_synth_slots_initialized()){
        uint64_t ids[3],epoch,receipt;if(!pt_synth_slots(ids,&epoch,&receipt))return 0;
        for(unsigned k=0;k<3;++k)slots[k]=(struct mixer_synth_shortcut){.kind=ids[k]?MIXER_SYNTH_INSTRUMENT:MIXER_SYNTH_EMPTY,.instrument=ids[k]};
    }
    memcpy(channel,c->model.synth_midi_channel,sizeof c->model.synth_midi_channel);
    return 1;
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
/* Reset by the recorded target, independent of the currently selected channel
 * or parameter page. A removed/replaced effect has no live parameter to reset. */
int mixer_control_automation_reset(struct mixer_control*c,unsigned lane,const struct am_auto_plugin_target*target)
{
    if(!c)return 0;
    if(lane<AM_AUTO_MIX_LANES){
        struct mixer_mix*m=&c->desired.track[lane/AM_AUTO_FIELDS].mix;
        if(lane%AM_AUTO_FIELDS==AM_AUTO_LEVEL)m->level_db=0;
        else m->pan=0;
        changed(c);return 1;
    }
    if(!target||!target->instance)return 0;
    unsigned index=target->parameter;
    if(target->kind==AM_AUTO_MIX_SWITCH||target->kind==AM_AUTO_FX_SWITCH||target->kind==AM_AUTO_PERFORMANCE)return 1;
    if(target->kind==AM_AUTO_SYNTH_MIX||target->kind==AM_AUTO_SYNTH_FX){
        struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
        unsigned count=pt_arr_synth_channels?pt_arr_synth_channels(rows,AM_SYNTH_CHANNELS,&epoch):0;
        for(unsigned i=0;i<count&&i<AM_SYNTH_CHANNELS;++i)if(rows[i].id==target->instance){
            struct am_synth_channel*channel=rows+i;
            if(target->kind==AM_AUTO_SYNTH_MIX){if(index>=AM_AUTO_FIELDS)return 1;if(index==AM_AUTO_LEVEL)channel->level=0;else channel->pan=0;}
            else{unsigned slot=(index>>6)&7u,field=0;
                if(channel->shared_source||slot>=channel->fx.count||!am_synth_fx_field(channel->fx.stage+slot,slot,index,&field))return 1;
                struct fx_stage*s=channel->fx.stage+slot;
                if(s->kind==FX_STAGE_EQ)reset_eq_parameter(&s->eq,field,c->rate);
                else s->parameter[field]=fx_catalog_parameter_default(s,field);
            }
            return mixer_runtime_synth_channel_set&&pt_serial&&mixer_runtime_synth_channel_set(channel,epoch,pt_serial());
        }
        return 1;
    }
    if(target->kind==AM_AUTO_SYNTH_INSTANCE){
        if(!am_synth_auto_parameter(index))return 1;
        return mixer_runtime_synth_parameter_set&&pt_epoch&&pt_serial&&
            mixer_runtime_synth_parameter_set(target->instance,index,am_synth_parameter_default(index),pt_epoch(),pt_serial());
    }
    if(target->kind==AM_AUTO_SYNTH){
        if(target->instance!=1||!am_synth_auto_parameter(index))return 1;
        if(!am_synth_param_set)return 0;
        am_synth_param_set(index,am_synth_parameter_default(index));return 1;
    }
    if(target->kind==AM_AUTO_BUILTIN_FX){
        unsigned bus=(unsigned)((target->instance>>8)&255u),slot=(unsigned)(target->instance&255u);
        if(!bus||bus>9||!slot||slot>MIXER_FX_SLOTS)return 1;
        struct mixer_channel*ch=bus==9?&c->desired.master:&c->desired.track[bus-1];
        if(slot>ch->fx.count)return 1;
        struct fx_stage*stage=&ch->fx.stage[slot-1];
        if(am_auto_fx_address(bus,slot-1,fx_auto_effect(stage))!=target->instance||!fx_auto_parameter(stage,index))return 1;
        if(stage->kind==FX_STAGE_EQ)reset_eq_parameter(&stage->eq,index,c->rate);
        else stage->parameter[index]=fx_catalog_parameter_default(stage,index);
        changed(c);return 1;
    }
    if(target->kind==AM_AUTO_EXTERNAL_SWITCH)return 1;
    if(target->kind!=AM_AUTO_EXTERNAL||!am_external_automation_target)return 0;
    struct mixer_channel*channels[14];unsigned n=0;
    for(unsigned i=0;i<MIXER_TRACKS;++i)channels[n++]=&c->desired.track[i];
    channels[n++]=&c->desired.master;channels[n++]=&c->desired.input;
    for(unsigned i=0;i<MIXER_SOURCES;++i)channels[n++]=&c->desired.source[i];
    for(unsigned i=0;i<n;++i)for(unsigned j=0;j<channels[i]->fx.count;++j){
        struct fx_stage*stage=&channels[i]->fx.stage[j];
        if(stage->kind!=FX_STAGE_EXTERNAL)continue;
        struct am_auto_plugin_target candidate={0};float value=.5f,base=0;
        if(am_external_automation_target(stage->external_state,index,&value,&base,&candidate)&&candidate.instance==target->instance){
            if(!external_parameter_set(c,stage,index,0,1))return 0;
            changed(c);return 1;
        }
    }
    for(unsigned i=0;i<c->desired.external_instrument_count;++i){
        struct fx_stage stage={0};stage.kind=FX_STAGE_EXTERNAL;stage.external_state=c->desired.external_instrument[i].state;
        struct am_auto_plugin_target candidate={0};float value=.5f,base=0;
        if(am_external_automation_target(stage.external_state,index,&value,&base,&candidate)&&candidate.instance==target->instance){
            if(!external_parameter_set(c,&stage,index,0,1))return 0;
            c->desired.external_instrument[i].state=stage.external_state;changed(c);return 1;
        }
    }
    return 1;
}
void mixer_control_meter(struct mixer_control*c,const struct mixer_meter_snapshot*m,uint64_t now)
{
    if(c&&m&&m->epoch==c->epoch){c->meter=*m;c->view.meter_ms=now;}
}
void mixer_control_view(struct mixer_control*c,uint64_t now,struct mixer_view_state*out)
{
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c&&c->synth_fx_active)synth_fx_refresh(c);
#endif
    if(c&&out){*out=c->view;quick_view(c,&out->quick);memset(&out->comp,0,sizeof(out->comp));out->synth_hold=c->synth_hold;out->synth_hold_note=c->synth_hold_note;out->synth_shift=c->shift;
        if(out->plugin_buttons==2){
            const struct fx_stage*st=builtin_editor(c);
            if(st&&st->native_id==out->plugin_button_ref)out->builtin_count=builtin_keys(st,out,0,NULL);
        }
        out->synth_external=external_synth_ref(c);
        out->synth_instrument=c->synth_editor_id;
        memset(out->synth_parameters,0,sizeof out->synth_parameters);
        if(c->synth_editor_id&&pt_arr_synth_by_id){struct pt_track_instrument instrument;
            if(pt_arr_synth_by_id(c->synth_editor_id,&instrument,NULL,0))memcpy(out->synth_parameters,instrument.parameters,sizeof out->synth_parameters);
        }
        if(comp_visible(c)){out->comp.visible=1;comp_ops->state(&out->comp);out->comp.visible=1;}
        out->fx_signal=c->fx_signal_ms&&now>=c->fx_signal_ms&&now-c->fx_signal_ms<=250?&c->fx_signal:NULL;out->project=c->view.page==MIXER_KNOB_FX||(c->view.page==MIXER_INSPECT&&c->view.route_tab)||c->view.cursor==PARAM_SEND?&c->desired:&c->model;out->meter=&c->meter;out->epoch=c->epoch;out->now_ms=now;
        /* UI clock is published by Arrange; the audio-owner clock is thread local. */
        out->automation_armed=c->active&&pt_arr_auto_armed&&pt_arr_auto_armed();
        memset(out->automation,0,sizeof out->automation);
        out->automation_epoch=0;
        out->automation_tick=-1;
        if(c->active&&am_arrange_playback_automation_clock){
            uint64_t generation=0,lap=0;
            const int64_t tick=am_arrange_playback_automation_clock(&generation,&lap);
            out->automation_epoch=generation;
            out->automation_tick=tick;
            if(tick>=0&&pt_arr_auto_mix&&!pt_arr_auto_mix(generation,tick,out->automation))
                memset(out->automation,0,sizeof out->automation);
        }
        out->revision=c->revision;out->pending=c->submitted||c->dirty;out->fx_catalog=c->catalog;out->parameter_page=c->parameter_page;
        out->message=c->message;out->pickup=!c->pickup;out->present[0]=c->present[0];out->present[1]=c->present[1];}
#ifdef MPC_MULTI_INPUT_STAGE2
    if(c&&out){
        out->synth_fx_channel=NULL;out->synth_fx_shared=c->synth_fx_return&&!c->synth_fx_active;
        if(out->synth_fx_shared)out->synth_fx_output=c->desired.source_output[0];
        if(c->synth_fx_active){
            c->synth_fx_display=c->synth_fx_edit;
            c->synth_fx_display.mix.level_db=synth_mix_current(c->synth_fx_base.id,AM_AUTO_LEVEL,c->synth_fx_edit.mix.level_db);
            c->synth_fx_display.mix.pan=synth_mix_current(c->synth_fx_base.id,AM_AUTO_PAN,c->synth_fx_edit.mix.pan);
            out->synth_fx_channel=&c->synth_fx_display;
            out->synth_fx_id=c->synth_fx_base.id;out->synth_fx_epoch=c->synth_fx_epoch;
            if(out->fx_signal&&(out->fx_signal->channel!=14||out->fx_signal->synth_id!=out->synth_fx_id||
                out->fx_signal->synth_epoch!=out->synth_fx_epoch))out->fx_signal=NULL;
            out->synth_fx_output=c->synth_fx_base.output;out->synth_fx_peak=0;
            if(mixer_runtime_synth_peak)mixer_runtime_synth_peak(c->synth_fx_base.id,c->synth_fx_epoch,&out->synth_fx_peak);
        }
    }
    if(c&&out&&out->synth_page&&out->synth_instrument)out->synth_solo=synth_editor_solo(c,0);
    if(c&&out)synth_shortcuts_view(c,out);
    if(c&&out&&c->view.source_page){out->project=&c->desired;if(out->fx_signal&&(out->fx_signal->channel!=10+source_index(c)||out->fx_signal->slot!=c->view.fx_slot))out->fx_signal=NULL;}
#endif
    if(c&&out){
        if(out->fx_signal){
            unsigned bus=out->master==2?9:out->master?8:out->primary;
#ifdef MPC_MULTI_INPUT_STAGE2
            if(out->source_page)bus=10+source_index(c);
            if(out->synth_fx_channel)bus=14;
#endif
            if(out->fx_signal->channel!=bus||out->fx_signal->slot!=out->fx_slot)out->fx_signal=NULL;
        }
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
    if(!c||!c->active||c->naming)return 0;
    if(!c->view.synth_page){
#ifdef MPC_MULTI_INPUT_STAGE2
        if(!c->view.synth_shortcuts&&!c->synth_fx_return)return 0;
        if(keys)*keys=c->view.synth_audition;
        if(pick)*pick=0;
        return 1;
#else
        return 0;
#endif
    }
    if(keys)*keys=c->view.synth_keys;
    if(pick)*pick=c->view.synth_pick;
    return 1;
}
#include "mixer_switch_automation.inc"
