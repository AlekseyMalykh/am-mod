#include "ui_controls.h"
#include "control_takeover.h"
#include "resample_fault.h"
#pragma weak resample_fault_install
#pragma weak resample_fault_checkpoint
static struct am_control_takeover arrange_mix_takeover[3];
#pragma weak pt_freeze_begin
#pragma weak pt_freeze_poll
#pragma weak pt_freeze_busy
#pragma weak pt_freeze_cancel
#pragma weak pt_freeze_error
#pragma weak pt_arr_unfreeze
extern int music_lighting_chop_toggle(void) __attribute__((weak));
extern void phone_native_levels_changed(void) __attribute__((weak));
extern int music_lighting_levels_tune_toggle(void) __attribute__((weak));
extern int note_native_performance_source(int) __attribute__((weak));
extern int note_native_pad_index(unsigned*) __attribute__((weak));
extern int note_native_tick(void) __attribute__((weak));
#ifdef MPC_MULTI_INPUT_STAGE4
#ifdef MPC_CHORDS
#include "chords.h"
#include "chords_ui.h"
#pragma weak chords_ui_paint
#endif
extern void workflow_performance_cancel(unsigned) __attribute__((weak));
static unsigned arrange_source_mode,arrange_source_pad;
static void arrange_source_picker_apply(void){
 if(workflow_performance_cancel)workflow_performance_cancel(0);
 if(!note_native_performance_source||!note_native_performance_source((int)arrange_source_pad)){say("Choose a loaded sample pad");return;}
 atomic_store(&arrange_last_pad,arrange_source_pad);atomic_store(&arrange_last_pad_epoch,pt_epoch());
 unsigned mode=sample_record_ui_pad_layout_mode();
 if(mode!=arrange_source_mode){int ok=arrange_source_mode==1?(music_lighting_levels_tune_toggle&&music_lighting_levels_tune_toggle()):(music_lighting_chop_toggle&&music_lighting_chop_toggle());if(!ok){say("Sample layout unavailable");return;}}
 atomic_store(&arrange_source_picking,0);if(note_native_tick)note_native_tick();
 if(phone_native_levels_changed)phone_native_levels_changed();
 sample_record_ui_performance_show();sample_record_ui_performance_refresh();
#ifdef MPC_CHORDS
 chords_close();
#endif
 say("Source selected / Shift + 16 Levels or Chop: choose again");repaint(screen);
}
static void arrange_source_choose(unsigned pad){
 int bank=step_native_browser_bank(-1);if(pad>=16||bank<0||bank>7)return;
 arrange_source_pad=(unsigned)bank*16+pad;arrange_source_picker_apply();
}
#else
static void arrange_source_choose(unsigned pad){(void)pad;}
#endif
extern int step_native_arrange_audio_export(void) __attribute__((weak));
extern void step_native_set_audio_direct(int) __attribute__((weak));
extern void step_native_arrange_audio_enable(int) __attribute__((weak));
extern float step_native_selected_tempo(void) __attribute__((weak));
extern float step_native_read_seq_tempo(void) __attribute__((weak));
/* SongScreen UI owner only. Producer sees arrangement_active, never these
 * values or native pointers. Timeline units are quarter-note beats (960). */
#include "ui_list_geometry.h"
#include "arrange_audio_asset.h"
#ifdef MPC_ARRANGE_SHADOW_TRIAL
#include "arrange_frame_shadow.h"
#endif
static int arrange_bpm(float*);
static int arrange_x(int64_t);
static void arrange_grid_lines(void*,int,int);
static void arrange_tempo_tick(void);
static void arrange_tempo_release(void);
static void arrange_tempo_reset(void);
static uint64_t arrange_missing_ids[512],arrange_missing_epoch,arrange_missing_serial,arrange_missing_at;
static unsigned arrange_missing_count;
static int arrange_audio_missing(uint64_t id){for(unsigned i=0;i<arrange_missing_count;++i)if(arrange_missing_ids[i]==id)return 1;return 0;}
static void arrange_missing_refresh(const struct pt_arrangement*a){
 uint64_t now=now_ms(),epoch=pt_epoch(),serial=pt_serial();
 if(arrange_missing_epoch==epoch&&arrange_missing_serial==serial&&now<arrange_missing_at)return;
 arrange_missing_epoch=epoch;arrange_missing_serial=serial;arrange_missing_at=now+1000;unsigned count=0;uint64_t ids[512];
 for(unsigned i=0;i<a->clips;++i){struct pt_arr_clip c;char asset[128];if(pt_arr_clip_at(i,&c)&&c.audio&&pt_arr_clip_asset(c.id,asset,sizeof asset)&&arrange_audio_asset_missing(AM_ARRANGE_AUDIO_DIRECTORY,asset)&&count<512)ids[count++]=c.id;}
 int changed=count!=arrange_missing_count||memcmp(ids,arrange_missing_ids,count*sizeof *ids);memcpy(arrange_missing_ids,ids,count*sizeof *ids);arrange_missing_count=count;if(changed)repaint(screen);
}
#include "record_count_in.h"
#include "repeat_toolbar.h"
#include "native_meter.h"
#include "phone_input.h"
#include <math.h>
static _Atomic unsigned arrange_repeat_allowed;
int song_ui_arrange_repeat_enabled(void){return atomic_load(&arrange_repeat_allowed)!=0;}
static int arrange_repeat_visible(void){return song_ui_arrange_repeat_enabled()&&(atomic_load(&arrange_repeat_down)||(music_ui_repeat_held&&music_ui_repeat_held()));}
static void arrange_nr_rect(void*g,int x,int y,int w,int h,uint32_t ink){colour(g,ink);rect(g,x,y,w,h);}
static void arrange_nr_text(void*g,const char*s,int x,int y,int w,int h,unsigned size,uint32_t ink,int center){
 (void)center;colour(g,ink);text(g,s,x,y,w,h,(float)size);
}
static void arrange_repeat_paint(void*g){
 if(!arrange_repeat_visible())return;
 const struct resample_painter p={g,arrange_nr_rect,arrange_nr_text};
 am_repeat_toolbar_draw(&p,atomic_load(&export_shift)!=0,38,music_ui_repeat_ticks?music_ui_repeat_ticks():240);
}
static int arrange_name_return;
static struct phone_input arrange_name;static int arrange_name_kind;static uint64_t arrange_name_target; /* menu 7: 1 pattern, 2 track */
static uint64_t arrange_epoch,arrange_selected;
static struct pt_arr_clip arrange_clipboard;
static int arrange_row,arrange_top,arrange_rows=4,arrange_menu,arrange_pick;
static unsigned arrange_inline_editor;
int song_ui_quick_available(void){
#ifdef MPC_MULTI_INPUT_STAGE4
 if(sample_record_ui_arranging()&&!sample_record_ui_minimized())return 0;
#endif
 return atomic_load(&shown)&&atomic_load(&arrangement_active)&&!atomic_load(&arrangement_editor)&&!arrange_menu&&!arrange_inline_editor&&
  !atomic_load(&arrange_naming)&&!atomic_load(&arrange_source_picking)&&!atomic_load(&export_menu_active);
}
static unsigned arrange_track_focus,arrange_focus_button;
static unsigned arrange_auto_visible,arrange_auto_lane,arrange_auto_selected,arrange_auto_erase_held;
static void arrange_curve_reset(void);
static void arrange_auto_select_recorded(void);
extern int step_native_arrange_instrument(unsigned,struct pt_track_instrument*,char*,unsigned) __attribute__((weak));
extern int step_native_arrange_synth_prepare(void) __attribute__((weak));
#include "synth_values.h"
extern unsigned am_synth_instance_param_get(unsigned,unsigned) __attribute__((weak));
static uint64_t arrange_instrument_track,arrange_instrument_clip,arrange_instrument_epoch,arrange_instrument_serial;
static int arrange_instrument_slots;
#ifdef MPC_MULTI_INPUT_STAGE4
static int arrange_instrument_prev_pick;
#endif
static int arrange_instrument_get(struct pt_track_instrument*out){return arrange_instrument_clip?pt_arr_clip_instrument(arrange_instrument_clip,out):pt_arr_instrument(arrange_instrument_track,out);}
static int arrange_instrument_apply(const struct pt_track_instrument*in){return arrange_instrument_clip?pt_arr_set_clip_instrument(arrange_instrument_clip,in,arrange_instrument_epoch,arrange_instrument_serial):pt_arr_set_instrument(arrange_instrument_track,in,arrange_instrument_epoch,arrange_instrument_serial);}
static struct pt_track_instrument arrange_synth_draft;
static unsigned arrange_synth_edit;
static const char*const arrange_synth_names[36]={"Wave","Cutoff","Attack","Decay","Sustain","Release","Level","MIDI channel","Mic","Fader","Direct out","Filter type","Resonance","Filter envelope","LFO rate","LFO depth","LFO target","Unison","Detune","Spread","Glide","Velocity","Osc2 wave","Osc2 mix","Osc2 semitone","Sub","Noise","Drive","Osc2 fine","Bend range","Filter attack","Filter decay","Filter sustain","Filter release","Key track","LFO shape"};
static unsigned arrange_synth_parameter(unsigned pick){return pick<=7?pick-1:pick+3;}
static void arrange_synth_label(unsigned pick,char*text,unsigned size){if(!pick){snprintf(text,size,"Output / %s",arrange_synth_draft.output?"Mixer track":"Master Direct");if(arrange_synth_draft.output)snprintf(text,size,"Output / Track %c",'A'+arrange_synth_draft.output-1);return;}unsigned p=arrange_synth_parameter(pick);snprintf(text,size,"%s / %u",arrange_synth_names[p],arrange_synth_draft.parameters[p]);}

static void arrange_instrument_label(unsigned pick,char*text,unsigned size){
 if(!pick){snprintf(text,size,"Synth / create or edit");return;}
 if(pick==1){snprintf(text,size,"Original pattern instruments");return;}
 struct pt_track_instrument value;char name[48]={0};
 int available=step_native_arrange_instrument&&step_native_arrange_instrument(pick-2,&value,name,sizeof name);
 snprintf(text,size,"%c%02u / %.42s",'A'+(pick-2)/16,(pick-2)%16+1,available?name:"Unavailable");
}
static int64_t arrange_cursor,arrange_left,arrange_span=30720,arrange_grid=960;
/* Keep the yellow cursor at the same screen fraction while changing time scale. */
static void arrange_zoom_to(int64_t span,int64_t length){
 if(length<=0)return;
 int64_t previous=arrange_span>0?arrange_span:1,offset=arrange_cursor-arrange_left;
 if(offset<0||offset>previous)offset=previous/2;
 if(span<960)span=960;
 if(span>length)span=length;
 int64_t left=arrange_cursor-(int64_t)((__int128)offset*span/previous);
 if(left<0)left=0;
 if(left>length-span)left=length-span;
 arrange_span=span;arrange_left=left;
}
static void arrange_zoom_turn(int delta,int64_t length){
 int n=delta>0?delta:-delta;if(n>8)n=8;int64_t span=arrange_span;
 while(n--){if(delta>0&&span>960)span/=2;else if(delta<0&&span<length)span*=2;}
 arrange_zoom_to(span,length);
}
static unsigned arrange_loop_explicit,arrange_loop_edit,arrange_loop_focus;
static int64_t arrange_loop_start,arrange_loop_end,arrange_loop_draft_start,arrange_loop_draft_end;
static int arrange_range,arrange_data_held,arrange_data_moved,arrange_editing;
static unsigned arrange_edit_length;
static unsigned arrange_length_conflict;
static int64_t arrange_anchor,arrange_new_length=3840;
static int64_t arrange_length_draft,arrange_length_min;
static uint64_t arrange_length_receipt,arrange_length_epoch;
static struct pt_arr_clip arrange_draft;
static uint64_t arrange_edit_revision;
static int arrange_edit_row;
static int64_t arrange_edit_cursor,arrange_edit_left;
static const int64_t arrange_grids[]={240,480,960,1920,3840};
/* Labels by action id; arrange_order is the grouped display order (Add / Block / Track / Song). */
static const char*const arrange_actions[]={"Track: new track","Pattern library","Block: copy","Block: paste at cursor",
    "Block: move selection here","Block: extend one cycle","Block: trim end to cursor","Block: combine selected / next",
    "Track: mute","Track: solo","Block: delete","Song: length","Song: length","Block: open editor","Add: empty pattern","Block: make variation","Song: render to current seq","Add: current sequence","Track: delete","Block: rename pattern","Track: rename","Block: colour","Track: MIDI instrument","Track: new audio track","Block: save to library","Song: tempo lane","Block: change length","Block: Freeze selected","Block: Unfreeze selected","Audio: save sample","Audio: to pad","Automation: arm recording","Automation: edit curve","Automation: recorded curves","Automation: hide automation curves","Automation: add or edit LFO","Automation: learn plugin parameter","Automation: browse parameters","Automation: make block from range","Automation: repeat block","Automation: convert LFO to points"};
static const int arrange_order[]={
    0,23,17,14,1,
    13,19,21,15,24,
    2,3,4,26,5,6,7,10,
    20,22,8,9,18,
    27,28,29,30,
    34,31,37,36,33,32,38,39,35,40,
    11,25,16
};
static const uint32_t arrange_colours[]={0,0xffc247,0x00c8ff,0xff70b8,0x98ff00,0x8830ff,0xff6000,0x00ffb0,0xffe000,0xff4747,0x4080ff,0xffffff};
static const char*const arrange_colour_names[]={"Automatic","Amber","Cyan","Pink","Lime","Purple","Orange","Mint","Yellow","Red","Blue","White"};
#define ARRANGE_COLOURS ((int)(sizeof arrange_colours/sizeof *arrange_colours))
#define ARRANGE_ORDER_COUNT ((int)(sizeof arrange_order/sizeof *arrange_order))
/* 5i (device request): Actions is a list of groups; a group row opens or closes its items. */
static const char*const arrange_group_name[]={"Add","Pattern","Blocks","Tracks","Audio","Automation","Song"};
enum { ARRANGE_GROUP_AUTOMATION=5, ARRANGE_GROUP_SONG, ARRANGE_GROUP_COUNT };
static const int arrange_group_from[]={0,5,10,18,23,27,37,ARRANGE_ORDER_COUNT};
static unsigned arrange_groups_open;
static _Atomic unsigned arrange_wave_dirty;
/* Visible rows: -1-g = group header, >= 0 = position in arrange_order. */
static int arrange_action_rows(int*out){int n=0;
    for(int g=0;g<ARRANGE_GROUP_COUNT;++g){
        if(arrange_auto_selected&&g<ARRANGE_GROUP_AUTOMATION)continue;
        out[n++]=-1-g;
        if(arrange_groups_open&(1u<<g))
            for(int i=arrange_group_from[g];i<arrange_group_from[g+1];++i)out[n++]=i;
    }
    return n;}
static int arrange_action_count(void){int rows[ARRANGE_ORDER_COUNT+ARRANGE_GROUP_COUNT];return arrange_action_rows(rows);}
static uint64_t arrange_multi[512];static unsigned arrange_multi_count;static int arrange_anchor_row;
static unsigned arrange_shift_click_held;
static int arrange_track_index(uint64_t track){struct pt_arrangement a;if(!pt_arr_info(&a))return -1;for(unsigned i=0;i<a.tracks;++i){struct pt_arr_track t;if(pt_arr_track_at(i,&t)&&t.id==track)return (int)i;}return -1;}
static int arrange_is_multi(uint64_t id){for(unsigned i=0;i<arrange_multi_count;++i)if(arrange_multi[i]==id)return 1;return 0;}
static uint32_t arrange_block_rgb(uint64_t pattern){
    int p=pt_pattern_index(pattern),s=p>=0?pt_link_seq((unsigned)p):-1;
    uint32_t colour=p>=0?pt_pattern_colour((unsigned)p):0;if(colour)return colour;
    if(s>=0)return music_identity_rgb((unsigned)music_sequence_colour((unsigned)s));
    static const uint32_t pal[]={0xffc247u,0x00c8ffu,0xff70b8u,0x98ff00u,0x8830ffu,0xff6000u,0x00ffb0u,0xffe000u};return pal[pattern%8];}
static void arrange_bbt(int64_t t,char*out,size_t n){if(t<0)t=0;snprintf(out,n,"%lld.%lld",(long long)(t/3840+1),(long long)(t%3840/960+1));}
extern int phone_native_stop_held(void) __attribute__((weak));
/* Stage 1 of Arrange v2: whole song into the current stock sequence (one Undo). */
extern int step_native_render_arrangement(int,char*,unsigned) __attribute__((weak));
static uint64_t arrange_render_confirm_until;
#define ARRANGE_ACTIONS ARRANGE_ORDER_COUNT
/* Arrange owns its independent transport and immutable event plan. */
#include "arrange_transport.h"
#include "arrange_playback_live.h"
#pragma weak pt_arr_auto_arm
#pragma weak pt_arr_auto_armed
#pragma weak pt_arr_auto_finish
#pragma weak pt_arr_auto_finish_lane
#pragma weak pt_arr_manual_switches
#pragma weak pt_arr_auto_learn_arm
#pragma weak pt_arr_auto_learning
#pragma weak pt_arr_auto_learn_cancel
#pragma weak pt_arr_auto_learned_lane
static uint64_t arrange_own_receipt;
static int arrange_automation_finish(void){
 if(pt_arr_manual_switches)pt_arr_manual_switches(0,0,0);
 if(!pt_arr_auto_armed||!pt_arr_auto_armed()||!pt_arr_auto_finish)return 0;
 unsigned lane=arrange_auto_lane;
 uint64_t before=pt_serial();
 int result=pt_arr_auto_finish_lane?pt_arr_auto_finish_lane(&lane):pt_arr_auto_finish();
 if(result>0){
    arrange_auto_lane=lane;
    if(arrange_own_receipt==before)arrange_own_receipt=before+1;
 }
 if(result)say(result>0?"Automation recorded / save project":"Automation could not be saved");
 return result;
}
static int arrange_automation_toggle(void){
 if(pt_arr_auto_armed&&pt_arr_auto_armed()){
    if(!arrange_automation_finish())say("Automation disarmed");
 }else{
    if(pt_arr_auto_arm&&pt_arr_auto_arm())say("Automation armed / Play to record");
    else say("Cannot arm automation");
 }
 repaint(screen);return 1;
}
static unsigned arrange_own,arrange_restart_own;
static uint64_t arrange_own_painted_frame,arrange_own_diag_at;
#ifdef MPC_MULTI_INPUT_STAGE4
/* UI-owned proof that a receipt came from this recorder, not a routing edit. */
static uint64_t arrange_record_content_epoch,arrange_record_content_receipt;
#endif
extern int64_t step_native_arrange_clock_ticks(uint64_t*,unsigned*) __attribute__((weak));
static void arrange_play_start(int64_t);
static unsigned arrange_cursor_request,arrange_restart_cursor;
static int64_t arrange_play_offset;
static void arrange_play_stop(int);
#include "arrange_transport_native.inc"
extern void phone_native_inject_button(unsigned,unsigned) __attribute__((weak));
static int arrange_play_state; /* idle, starting, playing, stopping, preparing independent audio */
void song_ui_prepare_editor(void){} /* Navigation never replaces the user's selection. */
int song_ui_arrange_service_active(void){return 0;}
int song_ui_arrange_playback(void){return arrange_own&&arrange_play_state;}
static void arrange_sequence_restore_tick(void){}
static uint64_t arrange_play_forward_until; /* our injected Play passes to the stock Song */
static unsigned arrange_levels_owned;
static unsigned arrange_forwarded; /* 1 Play, 2 Stop, 4 Minus, 8 Plus: press forwarded, let its release through too */
static uint64_t arrange_undo_forward_until,arrange_resync_at;
static int arrange_forwarded_release(unsigned code){
    /* 2 means consume the focus chord's release even if the visible owner
     * changed after its down; 1 forwards an original transport release. */
    unsigned layout_bit=code==0x28?1u:code==0x4b?2u:0u;
    if(arrange_levels_owned&layout_bit){arrange_levels_owned&=~layout_bit;return 2;}
    if(code==B1&&arrange_focus_button){arrange_focus_button=0;return 2;}
    if(code==0x09&&arrange_auto_erase_held){arrange_auto_erase_held=0;return 2;}
    unsigned bit=code==0x52?1u:code==0x51?2u:code==MINUS?4u:code==PLUS?8u:code==0x0b?16u:code==0x28?32u:0u;
    if(!bit||!(arrange_forwarded&bit))return 0;
    arrange_forwarded&=~bit;return 1;
}
static uint64_t arrange_play_deadline;
static int arrange_ss_held,arrange_detached;
/* Note Repeat moves one or many blocks through the same held-only preview. */
static int arrange_nr_multi,arrange_nr_drow,arrange_nr_top;static int64_t arrange_nr_dt,arrange_nr_first;
static uint64_t arrange_nr_epoch,arrange_nr_serial;
/* Tracks: hold Note Repeat and move the selected row with the fader / DATA; release applies (one Undo). */
static int arrange_track_moving,arrange_track_move_from,arrange_track_move_to;
static uint64_t arrange_track_move_epoch,arrange_track_move_receipt;
static uint32_t arrange_track_move_lanes;
static void arrange_mix_text(const struct pt_arr_track*t,char*level,char*pan,char*out,size_t n){
    if(t->level<=-600)snprintf(level,n,"Off");else snprintf(level,n,"%+.1f dB",t->level/10.);
    if(!t->pan)snprintf(pan,n,"Centre");else snprintf(pan,n,"%c%d",t->pan<0?'L':'R',(t->pan<0?-t->pan:t->pan)*2);
    if(t->out==255)snprintf(out,n,t->through_source?"Synth source":"Pad route");else if(t->out)snprintf(out,n,"Mixer %c",'A'+(int)t->out-1);else snprintf(out,n,"Master");}
static void arrange_mix_short(const struct pt_arr_track*t,char*s,size_t n){char o[16],l[16],p[16];
    if(t->missing_instrument){snprintf(s,n,"No instr.");return;}
    if(t->synth_slot)snprintf(o,sizeof o,"S%u>%c",t->synth_slot,t->out?'A'+(int)t->out-1:'M');else if(t->out==255)snprintf(o,sizeof o,t->through_source?"Src":"Pad");else if(t->out)snprintf(o,sizeof o,"%c",'A'+(int)t->out-1);else snprintf(o,sizeof o,"M");
    if(t->level<=-600)snprintf(l,sizeof l,"off");else if(!t->level)snprintf(l,sizeof l,"0");else snprintf(l,sizeof l,"%+d",(t->level>0?t->level+5:t->level-5)/10);
    if(!t->pan)snprintf(p,sizeof p,"C");else snprintf(p,sizeof p,"%c%d",t->pan<0?'L':'R',(t->pan<0?-t->pan:t->pan)*2);
    snprintf(s,n,"%s %s %s",o,l,p);}
static int64_t arrange_play_from,arrange_play_to;
static uint64_t arrange_own_countin_frame;
static int64_t arrange_own_clock(uint64_t*serial,unsigned*running){
 uint64_t lap=0;int64_t tick=am_arrange_playback_clock_lap?am_arrange_playback_clock_lap(serial,running,&lap):am_arrange_playback_clock?am_arrange_playback_clock(serial,running):-1;
 if(tick<arrange_play_from)return -1;
 int64_t length=arrange_play_to-arrange_play_from,raw=tick-arrange_play_from;
 if(length>0){if(lap>(uint64_t)((INT64_MAX-raw)/length))return -1;raw+=(int64_t)lap*length;}
 return raw;
}

static unsigned arrange_follow=1;
static int64_t arrange_restart_from;static uint64_t arrange_restart_at,arrange_restart_deadline; /* Play while playing */
#ifdef MPC_MULTI_INPUT_STAGE4
#include "arrange_midi_take.h"
#include "synth_archive.h"
extern int workflow_synth_record_ensure(void) __attribute__((weak));
extern int am_synth_archive_snapshot(struct am_synth_binding*,uint64_t*,unsigned*) __attribute__((weak));
extern unsigned am_synth_record_mode_get(void) __attribute__((weak));
static struct am_arrange_midi_take arrange_midi;
static _Atomic unsigned arrange_midi_phase;
static uint64_t arrange_midi_track,arrange_midi_revision;
static unsigned arrange_midi_lane;
static unsigned char arrange_midi_pitch[AM_ARRANGE_MIDI_CAPACITY];
static unsigned arrange_midi_low,arrange_midi_high;
static unsigned arrange_midi_audio,arrange_midi_pending;
static int arrange_joint_complete(const struct sample_record_take_info*,const unsigned*);
static void arrange_joint_audio_missing(void);
static struct am_synth_binding arrange_midi_binding;
static void arrange_midi_finish(void);
static unsigned arrange_record_take,arrange_record_mini_was;
static int64_t arrange_record_loop_from,arrange_record_loop_to;
static unsigned arrange_audio_once_pending,arrange_audio_once;
static unsigned arrange_audio_loop_pending,arrange_audio_loop,arrange_audio_loop_commits,arrange_audio_loop_running;
static int64_t arrange_audio_loop_from,arrange_audio_loop_to;
static uint64_t arrange_audio_loop_receipt;
/* Session-only preparation, keyed by stable track IDs, never the browsed row. */
static uint64_t arrange_arm_epoch,arrange_arm_midi,arrange_arm_audio,arrange_arm_setup;
static unsigned arrange_arm_source,arrange_arm_owned;
static int arrange_track_record_prepare(void);
static void arrange_track_record_tick(void);
static int arrange_track_record_button(unsigned);
static unsigned arrange_track_record_kind(uint64_t);
static void arrange_track_record_hint(uint64_t,unsigned);
static int arrange_track_record_synth(uint64_t,struct pt_track_instrument*);
static int arrange_track_record_synth_arm(void);
static void arrange_track_record_synth_armed_label(char*,unsigned);
static int64_t arrange_record_start_at=-1;   /* Play: 0, Shift+Play: cursor; -1 = punch-in while playing */
static uint64_t arrange_record_epoch,arrange_record_revision;
static int64_t arrange_record_from;
#endif
static int arrange_loop,arrange_roll_loop,arrange_play_looping; /* lane / block editor; independent */
static uint64_t arrange_editor_clip;
extern void step_native_set_render_range(int64_t,int64_t) __attribute__((weak));
extern void step_native_set_sequencer(void*) __attribute__((weak));

static void arrange_live_update(void) __attribute__((unused));static int arrange_clip(uint64_t,struct pt_arr_clip*);static int arrange_target(struct pt_arr_clip*);
static int64_t arrange_song_tick(int64_t tick){return arrange_play_from+(arrange_play_to>arrange_play_from?tick%(arrange_play_to-arrange_play_from):tick);}
static int arrange_loop_lit(void){return atomic_load(&arrangement_editor)?arrange_roll_loop:arrange_loop;}
extern void step_native_set_render_from(int64_t) __attribute__((weak));
#ifdef MPC_MULTI_INPUT_STAGE4
static uint64_t arrange_live_retry_after,arrange_live_failed_serial;
#endif
static int64_t arrange_play_end;
/* ---- Arrange v2 stage 2: live Seq blocks. Refreshed from the stock sequence before
 * Play and before opening the block, so a re-recorded sequence sounds in Arrange. ---- */
int song_ui_arrange_transport_read(struct am_arrange_transport_view*out){
    if(!out)return 0;
    memset(out,0,sizeof *out);out->position=-1;out->backend=arrange_own?AM_ARRANGE_TRANSPORT_INDEPENDENT_SYNTH:arrange_transport_backend.kind;
    out->phase=(unsigned)arrange_play_state;out->flags=arrange_transport_state();
    out->recording=(unsigned)song_ui_arrange_recording();
    if(!song_ui_arrange_playback())return 0;
    unsigned running=0;int64_t raw=arrange_transport_clock(&out->serial,&running);
    if(!running||!(out->flags&AM_ARRANGE_CLOCK_VALID))return 0;
    return am_arrange_transport_position(raw,arrange_play_from,arrange_play_to,arrange_play_end,out);
}
int song_ui_arrange_position(int*bar,int*beat){
    struct am_arrange_transport_view v;if(!bar||!beat||!song_ui_arrange_transport_read(&v))return 0;
    *bar=(int)(v.position/3840);*beat=(int)(v.position%3840/960);return 1;
}
int song_ui_arrange_progress(int64_t*position,int64_t*duration){
    struct am_arrange_transport_view v;if(!position||!duration||arrange_play_state!=2||!song_ui_arrange_transport_read(&v)||v.duration<=0)return 0;
    *position=v.progress;*duration=v.duration;return 1;
}
extern int step_native_read_seq(void*,int,struct step_event*,unsigned,unsigned*,int64_t*,const char**,int[128]) __attribute__((weak));
static struct step_event arrange_seq_notes[8192];
static int arrange_sync_links(void*sequencer){
    if(!step_native_read_seq)return 0;
    int changed=0;unsigned n=pt_count();
    for(unsigned i=0;i<n;++i){int seq=pt_link_seq(i);if(seq<0)continue;
        unsigned count=0;int64_t len=0;const char*key=NULL;int map[128];
        int got=step_native_read_seq(sequencer,seq,arrange_seq_notes,8192,&count,&len,&key,map);
        char m[128];
        if(got!=seq){snprintf(m,sizeof m,"ARRANGE_LINK seq=%d unreadable r=%d",seq+1,got);report(m);continue;}
        int r=pt_link_sync(i,arrange_seq_notes,count,len,key,map);
        snprintf(m,sizeof m,"ARRANGE_LINK seq=%d notes=%u len=%lld r=%d %s",seq+1,count,(long long)len,r,r?"":pt_error());report(m);
        changed+=r==1;
    }
    return changed;
}
static void arrange_add_seq_slot(int slot){
    struct pt_arrangement a;struct pt_arr_track t;uint64_t id=0;struct song_ref sr;
    if(!pt_arr_info(&a)||a.read_only){say("Arrangement is read only");return;}
    if(!step_native_read_seq){say("Seq blocks unavailable in this build");return;}
    unsigned count=0;int64_t len=0;const char*key=NULL;int map[128];
    void *sequencer=slot>=0&&song_ref_any(&sr)?sr.sequencer:NULL;
    if(slot>=0&&!sequencer){say("Song unavailable");return;}
    int seq=step_native_read_seq(sequencer,slot,arrange_seq_notes,8192,&count,&len,&key,map);
    if(seq==-2){say("Sequence has too many notes");return;}
    if(seq<0||len<=0){say("No current sequence");return;}
    if(!count){say("Sequence is empty: use New block");return;}
    uint64_t track=pt_arr_track_at((unsigned)arrange_row,&t)?t.id:0;
    double bpm=step_native_read_seq_tempo?step_native_read_seq_tempo():0;
    uint32_t colour=music_identity_rgb((unsigned)music_sequence_colour((unsigned)seq));
    int ok=pt_arr_add_sequence_copy_coloured(track,arrange_cursor,seq,arrange_seq_notes,count,len,key,map,bpm,colour,&id);
    if(!ok&&track)ok=pt_arr_add_sequence_copy_coloured(0,arrange_cursor,seq,arrange_seq_notes,count,len,key,map,bpm,colour,&id);
    if(!ok){say(pt_error()[0]?pt_error():"Seq block unavailable");return;}
    if(!track||!pt_arr_track_at((unsigned)arrange_row,&t)||t.id!=track){struct pt_arrangement b;if(pt_arr_info(&b)&&b.tracks)arrange_row=(int)b.tracks-1;}
    arrange_selected=id;arrange_menu=0;
    if(arrange_cursor+len>arrange_left+arrange_span)arrange_left=arrange_cursor;
    {char m[64];snprintf(m,sizeof m,"Seq %02d added: %u notes, independent",seq+1,count);say(m);}
    arrange_tick();repaint(screen);
}
static void arrange_add_seq(void){arrange_add_seq_slot(-1);}
extern int step_native_browser_bank(int) __attribute__((weak));
static int arrange_pending_seq=-1,arrange_pending_notes;
static void arrange_pad(unsigned pad,int shifted){
    if(!atomic_load(&arrangement_active)||pad>=16)return;
    if(arrange_menu==10)return;
    if(arrange_menu==9){if(arrange_instrument_slots)return;arrange_pick=2+(unsigned)(step_native_browser_bank?step_native_browser_bank(-1):0)*16+pad;if(arrange_pick>129)arrange_pick=129;repaint(screen);return;}
    if(arrange_menu==7){uint64_t t=now_ms();arrange_name.shift=shifted;phone_pad(&arrange_name,pad+1,1,t);phone_pad(&arrange_name,pad+1,0,t);repaint(screen);return;}
    if(arrange_editing||(arrange_menu&&arrange_menu!=5)){repaint(screen);return;}
    int bank=step_native_browser_bank?step_native_browser_bank(-1):0;if(bank<0||bank>7)bank=0;
    int seq=bank*16+(int)pad;
    struct song_ref r;unsigned count=0;int64_t len=0;const char*key=NULL;int map[128];
    int got=step_native_read_seq&&song_ref_any(&r)?step_native_read_seq(r.sequencer,seq,arrange_seq_notes,8192,&count,&len,&key,map):-1;
    if((got!=seq&&got!=-2)||(got==seq&&!count)){char m[48];snprintf(m,sizeof m,"Seq %02d is empty",seq+1);say(m);repaint(screen);return;}
    (void)arrange_pending_notes;arrange_pending_seq=-1;arrange_menu=0;arrange_add_seq_slot(seq); /* 5i: no confirmation */
}
/* B3 New on an empty place: menu 4 lists sequences that have notes, then Empty pattern. */
static int arrange_new_slots[128],arrange_new_notes[128],arrange_new_count,arrange_new_current=-1;
static void arrange_new_open(void){
    arrange_new_count=0;arrange_new_current=-1;
    struct song_ref r;void *sequencer=song_ref_any(&r)?r.sequencer:NULL;
    if(step_native_read_seq){unsigned count=0;int64_t len=0;const char*key=NULL;int map[128];
        arrange_new_current=step_native_read_seq(NULL,-1,arrange_seq_notes,8192,&count,&len,&key,map);
        for(int s=0;sequencer&&s<128;++s){
            int got=step_native_read_seq(sequencer,s,arrange_seq_notes,8192,&count,&len,&key,map);
            if((got==s&&count)||got==-2||s==arrange_new_current){arrange_new_slots[arrange_new_count]=s;arrange_new_notes[arrange_new_count]=got==-2?8192:(int)count;arrange_new_count++;}
        }}
    arrange_menu=4;arrange_pick=0;
    for(int i=0;i<arrange_new_count;++i)if(arrange_new_slots[i]==arrange_new_current)arrange_pick=i;
}
extern unsigned arrange_audio_cache_missing(void) __attribute__((weak));
extern void arrange_audio_cache_abandon(void) __attribute__((weak));
static void arrange_play_stop(int inject_stop){
 if(arrange_own){
#ifdef MPC_MULTI_INPUT_STAGE4
  if(arrange_record_take&&rear_native_busy())rear_native_stop();
#endif
  if(record_count_in_cancel)record_count_in_cancel();
  if(arrange_play_state==3)return;
  arrange_automation_finish();
  if(am_arrange_playback_stop)am_arrange_playback_stop();
  arrange_play_state=3;return;}

#ifdef MPC_ARRANGE_SHADOW_TRIAL
    am_arrange_shadow_stop();
#endif
    if(step_native_set_audio_direct)step_native_set_audio_direct(0);
    if(record_count_in_cancel)record_count_in_cancel();
    if(arrange_audio_cache_abandon)arrange_audio_cache_abandon();
#ifdef MPC_MULTI_INPUT_STAGE4
    if(arrange_record_take&&sample_record_state()==SAMPLE_RECORD_RUNNING)sample_record_stop();
#endif
    if(inject_stop&&(arrange_play_state==2||arrange_play_state==3)){if(phone_native_transport_stop)phone_native_transport_stop();else if(phone_native_inject_button){phone_native_inject_button(0x51,1);phone_native_inject_button(0x51,0);}}
    atomic_store(&arrange_audio_preparing,0);arrange_play_state=0;arrange_play_from=arrange_play_to=0;arrange_play_looping=0;if(step_native_set_render_from)step_native_set_render_from(0);
    atomic_store(&arrange_transport_claim,arrange_switch_kind!=0);
}
#include "arrange_export_ui.inc"
static void arrange_play_tick(void);
/* One source of truth for the next Play window and its stopped preview. */
static void arrange_selection_loop_bounds(int64_t*from,int64_t*to){
    int64_t ls=-1,le=-1;struct pt_arr_clip c;struct pt_arrangement a={0};pt_arr_info(&a);
    if(atomic_load(&arrangement_editor)){if(arrange_clip(arrange_editor_clip,&c)){ls=c.start;le=c.start+c.length;}}
    else if(arrange_range){ls=arrange_anchor<arrange_cursor?arrange_anchor:arrange_cursor;le=(arrange_anchor>arrange_cursor?arrange_anchor:arrange_cursor)+arrange_grid;}
    else if(arrange_multi_count){for(unsigned i=0;i<arrange_multi_count;++i)if(arrange_clip(arrange_multi[i],&c)){if(ls<0||c.start<ls)ls=c.start;if(c.start+c.length>le)le=c.start+c.length;}}
    else if(arrange_selected&&arrange_clip(arrange_selected,&c)){ls=c.start;le=c.start+c.length;}
    if(ls<0){le=0;for(unsigned j=0;j<a.clips;++j)if(pt_arr_clip_at(j,&c)){if(ls<0||c.start<ls)ls=c.start;if(c.start+c.length>le)le=c.start+c.length;}if(ls<0)ls=0;}
    ls=ls/3840*3840;le=(le+3839)/3840*3840;if(le<=ls)le=ls+3840;
    *from=ls;*to=le;
}
static void arrange_loop_bounds(int64_t*from,int64_t*to){
    if(arrange_loop_explicit){*from=arrange_loop_start;*to=arrange_loop_end;return;}
    arrange_selection_loop_bounds(from,to);
}
/* UI focus follows the edited edge, independent of Playhead Follow. */
static void arrange_loop_follow(void){
 struct pt_arrangement a;if(!pt_arr_info(&a))return;
 int64_t at=arrange_loop_focus?arrange_loop_draft_end:arrange_loop_draft_start;
 if(at<0)at=0;
 if(at>a.length)at=a.length;
 arrange_cursor=at;
 int64_t margin=arrange_span/8;if(margin<arrange_grid)margin=arrange_grid;if(margin>arrange_span/3)margin=arrange_span/3;
 if(at<arrange_left+margin)arrange_left=at-margin;
 else if(at>arrange_left+arrange_span-margin)arrange_left=at-arrange_span+margin;
 int64_t max=a.length>arrange_span?a.length-arrange_span:0;
 if(arrange_left<0)arrange_left=0;
 if(arrange_left>max)arrange_left=max;
}
static int arrange_visible_loop(int64_t*from,int64_t*to){
    if(arrange_loop_edit){*from=arrange_loop_draft_start;*to=arrange_loop_draft_end;return 1;}
    /* A running/preparing loop keeps its actual window when selection changes. */
    if(arrange_play_state){if(!arrange_play_looping)return 0;*from=arrange_play_from;*to=arrange_play_to;return *to>*from;}
#ifdef MPC_MULTI_INPUT_STAGE4
    if(!arrange_loop_explicit&&!arrange_range&&sample_record_ui_armed()&&sample_record_ui_midi_requested()&&sample_record_ui_midi_mode()==3){
        struct pt_arr_clip c;if(arrange_selected&&arrange_clip(arrange_selected,&c)&&!c.audio){*from=c.start;*to=c.start+c.length;return 1;}}
#endif
    if(!arrange_loop)return 0;
    arrange_loop_bounds(from,to);return 1;
}
static void arrange_play_start(int64_t from){
    if(resample_fault_install)(void)resample_fault_install(base);
    if(resample_fault_checkpoint)resample_fault_checkpoint(100);
    if(arrange_export_pending){say("Wait for Export to finish");return;}
    atomic_store(&arrange_transport_claim,1);
    unsigned from_cursor=arrange_cursor_request;arrange_cursor_request=0;
    int64_t requested=from;arrange_play_offset=0;
    if(am_arrange_playback_start
#ifdef MPC_MULTI_INPUT_STAGE4
       &&(!rear_native_busy()||arrange_record_take||arrange_midi_audio)
       &&(!arrange_record_take||am_arrange_playback_capture_start)
       &&(!(arrange_record_take||atomic_load(&arrange_midi_phase))||(am_arrange_playback_record_start&&record_count_in_audio_prepare))
#endif
       &&!(arrange_transport_state()&5u)){
        struct song_ref link;if(song_ref_any(&link))arrange_sync_links(link.sequencer);
        int loop=atomic_load(&arrangement_editor)?arrange_roll_loop:arrange_loop;
        int64_t left=0,right=0,at=from_cursor?requested:0;
#ifdef MPC_MULTI_INPUT_STAGE4
        unsigned midi_record=atomic_load(&arrange_midi_phase)!=0||arrange_record_take;
        if(midi_record){at=requested;left=at;}
#endif
        if(loop){arrange_loop_bounds(&left,&right);if(!from_cursor||at<left||at>=right)at=left;}
#ifdef MPC_MULTI_INPUT_STAGE4
        if(midi_record&&arrange_record_loop_to>arrange_record_loop_from){left=arrange_record_loop_from;right=arrange_record_loop_to;loop=1;at=left;}
#endif
        if(resample_fault_checkpoint)resample_fault_checkpoint(110);
        unsigned require_synth=pt_arr_requires_synth()!=0;
#ifdef MPC_MULTI_INPUT_STAGE4
        if(midi_record&&!sample_record_ui_pads_requested())require_synth=1;
#endif
        if(require_synth&&(!step_native_arrange_synth_prepare||!step_native_arrange_synth_prepare())){say("Synth routing unavailable");return;}
        if(resample_fault_checkpoint)resample_fault_checkpoint(111);
        float bpm=120.f;(void)arrange_bpm(&bpm);
        int own;
#ifdef MPC_MULTI_INPUT_STAGE4
        unsigned beats=0,ticks=960,per_bar=4;
        if(midi_record){
            if(record_count_in_audio_prepare(RCI_ARRANGE,&beats,&ticks,&per_bar)<0){say("Count-in: choose tempo / meter");return;}
            own=arrange_record_take?am_arrange_playback_capture_start(left,right,at,loop,bpm,beats,ticks,per_bar):am_arrange_playback_record_start(left,right,at,loop,bpm,beats,ticks,per_bar);
            if(own<=0&&record_count_in_cancel)record_count_in_cancel();
        }else
#endif
        own=am_arrange_playback_start(left,right,at,loop,bpm);
        if(resample_fault_checkpoint)resample_fault_checkpoint(121);
        if(own<0){say("Independent Arrange could not start");return;}
        if(own>0){
            if(am_arrange_independent_clear)am_arrange_independent_clear();
            arrange_own=1;arrange_own_receipt=pt_serial();arrange_own_painted_frame=0;arrange_own_countin_frame=0;arrange_play_state=1;
            arrange_play_from=left;arrange_play_to=right;arrange_play_looping=loop;arrange_play_offset=at-left;
            struct pt_arrangement own_song;arrange_play_end=pt_arr_info(&own_song)?own_song.length:0;
            if(am_arrange_playback_state&&am_arrange_playback_state()==4){arrange_play_state=4;arrange_play_deadline=now_ms()+60000;atomic_store(&arrange_audio_preparing,1);say("Preparing Arrange audio...");}
            else {arrange_play_deadline=now_ms()+3000;
#ifdef MPC_MULTI_INPUT_STAGE4
                if(arrange_record_take)arrange_play_deadline=now_ms()+60000;
#endif
                say("Arrange independent Play");}
            report("ARRANGE_PLAY independent; no Song swap or Seq128");return;
        }
    }
    atomic_store(&arrange_transport_claim,arrange_switch_kind!=0);
    say("Independent Arrange is busy or unavailable");
}

#ifdef MPC_MULTI_INPUT_STAGE4
static void arrange_record_retarget(int64_t start){
 if(arrange_arm_owned&&arrange_arm_audio)return; /* explicitly prepared audio row */
 struct pt_arrangement a;if(!pt_arr_info(&a))return;uint32_t busy=0;
 for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip c;if(!pt_arr_clip_at(i,&c)||!c.audio||c.start+c.length<=start)continue;
  for(unsigned k=0;k<a.tracks&&k<32;++k){struct pt_arr_track t;if(pt_arr_track_at(k,&t)&&t.id==c.track){busy|=1u<<k;break;}}}
 if(busy)sample_record_ui_arrange_avoid(busy,a.tracks);
}
int song_ui_arrange_audio_monitoring(void){
 if(!atomic_load(&arrangement_active)||pt_epoch()!=arrange_epoch||!sample_record_ui_arranging()||!sample_record_ui_audio_requested())return 0;
 return (arrange_arm_epoch==pt_epoch()&&arrange_arm_owned&&arrange_arm_audio)||sample_record_ui_armed()||arrange_record_take||arrange_midi_audio;
}
static int arrange_record_lit(void){
 if(atomic_load(&arrange_midi_phase)==2)return 2;
 if(arrange_record_take&&rear_native_busy()){unsigned state=sample_record_state();return state==SAMPLE_RECORD_RUNNING?2:state==SAMPLE_RECORD_WAITING||state==SAMPLE_RECORD_PREPARING?((now_ms()/250)&1u?2:0):0;}
 if(sample_record_ui_armed())return (now_ms()/250)&1u?2:0;
 return 0;
}
static void arrange_record_stop_capture(void){
 rear_native_stop();sample_record_ui_arm(0);
 if(record_count_in_cancel)record_count_in_cancel();
 if(arrange_play_state==1||arrange_play_state==4)arrange_transport_stop(0);
 say("Capture stopped; saving take");
}
static void sample_record_arrange_close_keep(void){
 if(atomic_load(&arrange_midi_phase))arrange_midi_finish();
 arrange_record_take=0;sample_record_ui_arrange(0,0,0);sample_record_ui_tick(0);atomic_store(&arrange_performance_input,0);repaint(screen);
}
void sample_record_arrange_release_idle(void){sample_record_arrange_close_keep();}
void sample_record_arrange_close(void){
 if(atomic_load(&arrange_midi_phase))arrange_midi_finish();
 if(rear_native_busy())return;
 if(arrange_play_state)arrange_transport_stop(1);
 arrange_record_take=0;sample_record_ui_arrange(0,0,0);sample_record_ui_tick(0);repaint(screen);
}
int sample_record_arrange_prepare(struct sample_record_config*c){
 arrange_audio_loop_pending=arrange_audio_once_pending=0;
 if(c)c->arrange_punch=sample_record_ui_arranging()&&arrange_play_state==2&&!arrange_play_looping;
 if(c){c->arrange_count_in_ticks=0;c->arrange_count_in_unit=960;}
 if(c&&arrange_play_state==2&&arrange_own){
  unsigned beats=0,ticks=960,per_bar=4;
  if(!record_count_in_audio_prepare||record_count_in_audio_prepare(RCI_ARRANGE,&beats,&ticks,&per_bar)<0){say("Count-in: choose tempo / meter");return 0;}
  c->arrange_count_in_ticks=beats*ticks;c->arrange_count_in_unit=ticks;
 }
 /* 4 Dec 2026: Resample (Input Config) is not an Arrange input; Bounce will cover it. */
 if(c&&sample_record_ui_arranging()&&(c->row[1].enabled||c->row[2].enabled)){int src=rear_native_source();if(!(src==0||src==1||(src>=5&&src<=7))){say("Resample is not an Arrange input: Settings > Input");return 0;}}if(!c||!sample_record_ui_arranging()||(!arrange_loop&&!arrange_play_looping))return 1;
 if(sample_record_ui_loop_once()&&arrange_play_state){say("Stop playback before One pass recording");return 0;}
 struct pt_arrangement a;if(!pt_arr_info(&a)||a.read_only||atomic_load(&arrange_midi_phase)||c->row[0].enabled){say("Loop audio: disable Synth/MIDI row; select Rear inputs");return 0;}
 if(arrange_play_state&&!arrange_play_looping){say("Stop playback before starting an audio loop");return 0;}
 int64_t from,to;if(arrange_play_state){from=arrange_play_from;to=arrange_play_to;}else arrange_loop_bounds(&from,&to);
 float bpm=record_count_in_tempo?record_count_in_tempo():120.f;
 if(from<0||to<=from||to>a.length||bpm<20||bpm>999||(to-from)*60000./(bpm*960.)<400||a.tracks>=32||a.clips>=512){say("Loop range / free track unavailable");return 0;}
 unsigned pads[3],count=sample_record_groups(c,pads);if(!count)return 0;
 c->loop_count=sample_record_ui_loop_once()?1:32-a.tracks;if(c->loop_count>SAMPLE_RECORD_LOOP_PASSES)c->loop_count=SAMPLE_RECORD_LOOP_PASSES;
 c->loop_wait_wrap=arrange_play_state==2;c->loop_ticks=to-from;c->loop_bpm=bpm;c->threshold=0;
 /* One mixed input WAV per lap; source FX / dedicated Mixer buses remain independent before this sum. */
 for(unsigned i=0;i<3;++i)if(c->row[i].enabled)c->row[i].pad=pads[0];
 arrange_audio_once_pending=sample_record_ui_loop_once();arrange_audio_loop_from=from;arrange_audio_loop_to=to;arrange_audio_loop_pending=1;return 1;
}
int sample_record_arrange_begin(void){
 if(!sample_record_ui_arranging()||arrange_epoch!=pt_epoch())return 0;
 struct pt_arrangement a;if(!pt_arr_info(&a)||a.read_only)return 0;
 if(arrange_audio_loop_pending){
  arrange_audio_loop=1;arrange_audio_once=arrange_audio_once_pending;arrange_audio_loop_pending=0;arrange_audio_loop_commits=0;arrange_audio_loop_receipt=pt_serial();
  arrange_audio_loop_running=(arrange_transport_state()&1u)!=0;
  arrange_record_loop_from=arrange_audio_loop_from;arrange_record_loop_to=arrange_audio_loop_to;
  arrange_record_take=1;arrange_record_epoch=pt_epoch();arrange_record_revision=a.revision;arrange_record_from=arrange_audio_loop_from;
  if(!arrange_play_state)arrange_transport_play(arrange_audio_loop_from);
  if(!arrange_play_state){arrange_audio_loop=arrange_record_take=0;return 0;}
  /* The last saved pass becomes selected and can be shorter than the loop.
   * Keep the accepted recording window after transport Stop and on next Play. */
  arrange_loop_start=arrange_audio_loop_from;arrange_loop_end=arrange_audio_loop_to;arrange_loop_explicit=1;
  sample_record_ui_minimize(1);say(arrange_audio_once?"REC One pass: Loop range / auto Stop":"REC audio loop: new track per lap / Stop saves now");return 1;
 }
 if(arrange_play_state==2){ /* punch-in: playback goes on, the take starts at the current position */
  if(arrange_play_looping)return 0;
  if(arrange_midi_audio&&atomic_load(&arrange_midi_phase)==1){unsigned run=0;int64_t tick=arrange_transport_clock(NULL,&run);if(!run||tick<0)return 0;arrange_midi.from=arrange_midi.last=arrange_song_tick(tick);}
  arrange_record_take=1;arrange_record_epoch=pt_epoch();arrange_record_revision=a.revision;arrange_record_from=arrange_play_from;return 1;}
 if(arrange_play_state)return 0;
 int64_t at=arrange_record_start_at<0?arrange_cursor:arrange_record_start_at;if(at>=a.length)return 0;
 arrange_record_take=1;int saved_loop=arrange_loop;arrange_loop=0;arrange_transport_play(at);arrange_loop=saved_loop;
 if(arrange_play_state!=1&&arrange_play_state!=4){arrange_record_take=0;return 0;}
 if(!pt_arr_info(&a))return 0;
 arrange_record_epoch=pt_epoch();arrange_record_revision=a.revision;arrange_record_from=arrange_play_from;return 1;
}
int sample_record_arrange_complete(const struct sample_record_take_info*info,const unsigned*tracks){
 if(!info||!tracks||!arrange_record_take)return 0;
 if(arrange_midi_audio)return arrange_joint_complete(info,tracks);
 if(arrange_audio_loop&&info->loop_pass){
  struct pt_arrangement a;if(pt_epoch()!=arrange_record_epoch||pt_serial()!=arrange_audio_loop_receipt||!pt_arr_info(&a)||info->count!=1||info->end<=info->start||info->end-info->start>arrange_audio_loop_to-arrange_audio_loop_from){sample_record_native_cancel();say("Loop project changed; WAV retained");return 0;}
  struct pt_arr_audio_take take={0};take.track=a.tracks;take.pad=info->pads[0];take.sources=info->sources[0];take.tap=info->tap;take.rate=info->rate;take.frames=info->frames;take.start=arrange_audio_loop_from;take.length=info->end-info->start;snprintf(take.asset,sizeof take.asset,"%s",info->assets[0]);
  pt_expect_epoch(arrange_record_epoch);uint64_t first=0;unsigned resolved[3];int ok=pt_arr_add_audio(&take,1,arrange_record_epoch,a.revision,&first,resolved);
  if(ok){arrange_audio_loop_receipt=pt_serial();if(arrange_audio_loop_commits<4)++arrange_audio_loop_commits;arrange_selected=first;sample_record_ui_arrange_track_count(a.tracks+1);arrange_live_retry_after=arrange_live_failed_serial=0;say(sample_record_state()==SAMPLE_RECORD_RUNNING?"Loop pass added on a new track; recording continues":"Loop take saved on a new track");}
  else{sample_record_native_cancel();say("Loop block not added; WAV retained");}
  if(arrange_audio_once){sample_record_ui_arm(0);arrange_record_take=0;if(arrange_play_state)arrange_transport_stop(1);if(ok)say("One pass finished; audio saved");}
  repaint(screen);return ok;
 }
 arrange_record_take=0;
 if(pt_epoch()!=arrange_record_epoch||!info->count||info->count>3||info->start<0||info->end<=info->start)return 0;
 struct pt_arr_audio_take takes[3]={0};
 for(unsigned i=0;i<info->count;++i){takes[i].track=tracks[i];takes[i].pad=info->pads[i];takes[i].sources=info->sources[i];takes[i].tap=info->tap;takes[i].rate=info->rate;takes[i].frames=info->frames;takes[i].start=arrange_record_from+info->start;takes[i].length=info->end-info->start;snprintf(takes[i].asset,sizeof takes[i].asset,"%s",info->assets[i]);}
 pt_expect_epoch(arrange_record_epoch);uint64_t first=0;unsigned resolved[3];int ok=pt_arr_add_audio(takes,info->count,arrange_record_epoch,arrange_record_revision,&first,resolved);
 if(ok){struct pt_arrangement a;sample_record_ui_arrange_committed(resolved,info->count);arrange_selected=first;arrange_cursor=takes[0].start+takes[0].length;if(pt_arr_info(&a))sample_record_ui_arrange_track_count(a.tracks);say("Audio clips added; save project");}else{say(pt_error()[0]?pt_error():"Audio clips not added; WAV pads retained");report("ARRANGE_AUDIO commit refused; native pads and WAV files retained");}
 repaint(screen);return ok;
}
static void arrange_record_open(void){
 struct pt_arrangement a;if(arrange_menu||arrange_editing||(arrange_play_state&&arrange_play_state!=2)||!pt_arr_info(&a)||a.read_only){say("Arrange busy: try again");return;}
 if(rear_native_busy()){say("Finish other recording first");return;}
 unsigned first=(unsigned)arrange_row;struct pt_arr_track track;if(!sample_record_ui_midi_mode()&&pt_arr_track_at(first,&track)){for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip c;if(pt_arr_clip_at(i,&c)&&c.audio&&c.track==track.id&&c.start<=arrange_cursor&&c.start+c.length>arrange_cursor){first=a.tracks;break;}}}
 arrange_record_mini_was=1;sample_record_ui_arrange(1,first,a.tracks);sample_record_ui_tick(1);sample_record_ui_arm(0);sample_record_ui_minimize(1);repaint(screen);
}
static unsigned arrange_lane_track_count(unsigned existing){
 if(atomic_load(&arrange_midi_phase)&&arrange_midi_lane>=existing)existing=arrange_midi_lane+1;
 if(sample_record_ui_minimized()){struct sample_record_arrange_preview preview;sample_record_ui_preview(&preview);for(unsigned i=0;i<preview.count;++i)if(preview.group[i].track>=existing)existing=preview.group[i].track+1;}
 return existing>32?32:existing;
}
static int arrange_lane_track(unsigned index,struct pt_arr_track*out){
 if(pt_arr_track_at(index,out))return 1;
 if(!sample_record_ui_minimized()||index>=32)return 0;
 struct pt_arrangement a;if(!pt_arr_info(&a)||index>=arrange_lane_track_count(a.tracks))return 0;
 memset(out,0,sizeof *out);snprintf(out->name,sizeof out->name,atomic_load(&arrange_midi_phase)&&index==arrange_midi_lane?"Synth MIDI":"Audio %u",index+1);return 1;
}
static void arrange_record_rect(void*u,int x,int y,int w,int h,uint32_t ink){colour(u,ink);rect(u,x,y,w,h);}
static void arrange_record_text(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t ink,int centre){colour(u,ink);text_at(u,s,x,y,w,h,(float)size,centre?0x24:0x21);}
#endif
#ifdef MPC_MULTI_INPUT_STAGE4
#include "arrange_midi_ui.inc"
#include "arrange_track_record.inc"
/* Conflicting simultaneous clip meters have no implicit conductor. Auto must
 * refuse rather than silently choose 4/4 or whichever track is visited first. */
int song_ui_record_meter(unsigned*beats,unsigned*unit){
 if(!atomic_load(&arrangement_active)||!atomic_load(&shown))return -2;
 struct song_ref r;struct pt_arrangement a;if(!song_ref_any(&r)||!pt_arr_info(&a))return 0;
 int64_t at=atomic_load(&arrange_midi_phase)?arrange_midi.from:arrange_record_start_at>=0?arrange_record_start_at:arrange_cursor;
 if(arrange_play_state==2&&!atomic_load(&arrange_midi_phase)){unsigned run=0;int64_t tick=arrange_transport_clock(NULL,&run);if(run&&tick>=0)at=arrange_song_tick(tick);}
 unsigned found=0,n=0,d=0,solo=0;for(unsigned i=0;i<a.tracks;++i){struct pt_arr_track t;if(pt_arr_track_at(i,&t)&&t.solo)solo=1;}
 for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip c;struct pt_entry e;if(!pt_arr_clip_at(i,&c)||c.audio||c.muted||at<c.start||at>=c.start+c.length)continue;
  int audible=0;for(unsigned j=0;j<a.tracks;++j){struct pt_arr_track t;if(pt_arr_track_at(j,&t)&&t.id==c.track){audible=!t.muted&&(!solo||t.solo);break;}}if(!audible)continue;
  int p=pt_pattern_index(c.pattern),slot=p>=0?pt_link_seq((unsigned)p):-1;if(slot<0||!pt_info((unsigned)p,&e)||e.length<1)continue;
  void*seq=FN(0x2909be0,void*(*)(void*,int))(r.sequencer,slot);unsigned bn,bd;
  if(!am_native_meter(base,seq,(c.offset+at-c.start)%e.length,&bn,&bd))return 0;
  if(found&&(bn!=n||bd!=d))return 0;
  found=1;n=bn;d=bd;
 }
 if(!found)return -2;
 *beats=n;*unit=d;return 1;
}

#endif
/* Called every UI tick while Arrange is open. */
static void arrange_play_tick(void){
    if(arrange_own){
        if(am_arrange_playback_collect)am_arrange_playback_collect();
        unsigned state=am_arrange_playback_state?am_arrange_playback_state():0;
        if(!state){
#ifdef MPC_MULTI_INPUT_STAGE4
            if(atomic_load(&arrange_midi_phase)){
                if(am_arrange_playback_fault&&am_arrange_playback_fault())arrange_midi.fault=1;
                arrange_midi_finish();
            }
#endif
        }
        if(!state){arrange_automation_finish();if(am_arrange_playback_fault&&am_arrange_playback_fault()){say("Arrange stopped: audio binding changed");report("ARRANGE_PLAY independent fault; inspect route/rate/music-render continuity");}arrange_own=0;atomic_store(&arrange_audio_preparing,0);arrange_play_state=0;arrange_play_from=arrange_play_to=arrange_play_offset=0;arrange_play_looping=0;atomic_store(&arrange_transport_claim,arrange_switch_kind!=0);repaint(screen);return;}
        if(state==1&&am_arrange_playback_count_in_frames){uint64_t f=am_arrange_playback_count_in_frames();if(f!=arrange_own_countin_frame){arrange_own_countin_frame=f;arrange_play_deadline=now_ms()+3000;repaint(screen);}}
        if(arrange_play_state==4&&state!=4&&arrange_play_state!=3){atomic_store(&arrange_audio_preparing,0);arrange_play_state=1;arrange_play_deadline=now_ms()+3000;}
        if(state==4&&now_ms()>arrange_play_deadline){arrange_transport_stop(0);say("Audio preparation timed out");return;}
        if(state==2&&arrange_play_state!=3){
            arrange_play_state=2;
            uint64_t frame=0;unsigned run=0;
            if(am_arrange_playback_clock)am_arrange_playback_clock(&frame,&run);
            if(run&&frame!=arrange_own_painted_frame){arrange_own_painted_frame=frame;repaint(screen);}
        }
#ifdef MPC_MULTI_INPUT_STAGE4
        if(state==2&&pt_serial()!=arrange_own_receipt&&
           ((arrange_midi_mode==3&&atomic_load(&arrange_midi_phase))||
            (arrange_record_content_epoch==pt_epoch()&&arrange_record_content_receipt==pt_serial())))arrange_live_update();
#endif
        if(state==3)arrange_play_state=3;
        if(now_ms()>=arrange_own_diag_at){
            uint64_t frame=0;unsigned run=0;int64_t at=am_arrange_playback_clock?am_arrange_playback_clock(&frame,&run):-1;
            char diagnostic[160];snprintf(diagnostic,sizeof diagnostic,"ARRANGE_OWN state=%u phase=%d frame=%llu tick=%lld run=%u native=%u",state,arrange_play_state,(unsigned long long)frame,(long long)at,run,step_native_transport_state?step_native_transport_state():0);report(diagnostic);arrange_own_diag_at=now_ms()+1000;
        }
        if(arrange_play_state==1&&now_ms()>arrange_play_deadline){arrange_transport_stop(0);say("Arrange music phase unavailable");}
        return;
    }

    /* No fallback native Song/Sequence player is installed. */
    if(arrange_play_state){arrange_play_state=0;atomic_store(&arrange_audio_preparing,0);}
}

static int arrange_clamp(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static void arrange_close(void){
    atomic_store(&arrange_audio_modal,0);
    atomic_store(&arrange_source_picking,0);if(note_native_performance_source)note_native_performance_source(-1);
    if(arrange_own&&am_arrange_playback_state&&!am_arrange_playback_state())arrange_play_tick();
    arrange_restart_at=arrange_restart_own=0;
    arrange_tempo_reset();
    atomic_store(&arrange_repeat_allowed,0);
#ifdef MPC_MULTI_INPUT_STAGE4
    atomic_store(&arrange_performance_input,0);
#endif
#ifdef MPC_MULTI_INPUT_STAGE4
    if(sample_record_ui_arranging()){sample_record_native_cancel();sample_record_ui_arrange(0,0,0);sample_record_ui_tick(0);arrange_record_take=0;}
#endif
    if(arrange_play_state)arrange_transport_stop(1);
    if(atomic_exchange(&arrangement_editor,0)&&step_pattern_close)step_pattern_close();
    atomic_store(&arrange_repeat_down,0);atomic_store(&arrange_repeat_buttons,0);
    if(atomic_exchange(&arrangement_active,0))atomic_fetch_add(&input_epoch,1);
    atomic_store(&arrange_return_available,0);atomic_store(&arrange_return_requested,0);
    arrange_curve_reset();
    arrange_menu=0;arrange_selected=0;arrange_multi_count=arrange_inline_editor=0;memset(&arrange_clipboard,0,sizeof arrange_clipboard);atomic_store(&arrange_naming,0);
#ifdef MPC_MULTI_INPUT_STAGE4
    arrange_octave_held=0;
#endif
    arrange_range=arrange_data_held=arrange_data_moved=arrange_editing=0;arrange_focus_button=arrange_shift_click_held=0;
    arrange_loop_edit=0;arrange_ss_held=arrange_nr_multi=arrange_track_moving=0;
#ifdef MPC_MULTI_INPUT_STAGE4
    arrange_audio_loop=arrange_audio_loop_pending=0;
#endif
}
static void arrange_open(void){
    if(arrange_own)arrange_play_tick();
    arrange_track_focus=arrange_focus_button=0;
    if(atomic_load(&arrangement_active)&&arrange_epoch==pt_epoch()){
        atomic_store(&export_menu_active,0);arrange_detached=0;
        report("ARRANGE returned: existing session");repaint(screen);return;
    }
    unsigned transport=arrange_transport_state();
    if(!(transport&2u)||(transport&4u)){say("Finish recording before Arrange");return;}
    arrange_epoch=pt_epoch();pt_expect_epoch(arrange_epoch);
    arrange_auto_visible=arrange_auto_lane=arrange_auto_selected=0;
    atomic_store(&arrange_audio_modal,0);
    arrange_loop_explicit=arrange_loop_edit=0;
    arrange_row=arrange_top=arrange_menu=arrange_pick=0;arrange_cursor=arrange_left=0;
    arrange_selected=0;memset(&arrange_clipboard,0,sizeof arrange_clipboard);arrange_span=30720;arrange_rows=4;
    arrange_range=arrange_data_held=arrange_data_moved=arrange_editing=0;
#ifdef MPC_MULTI_INPUT_STAGE4
    arrange_track_record_tick();
#endif
    atomic_store(&export_menu_active,0);atomic_fetch_add(&input_epoch,1);arrange_project_ticket_floor=song_ui_ticket();atomic_store(&arrangement_active,1);
    atomic_store(&arrange_return_available,1);
    say("Arrange editor");repaint(screen);
}
static int arrange_clip(uint64_t id,struct pt_arr_clip*out){
    struct pt_arrangement a;if(!id||!pt_arr_info(&a))return 0;
    for(unsigned i=0;i<a.clips;++i)if(pt_arr_clip_at(i,out)&&out->id==id)return 1;
    return 0;
}
static int arrange_target(struct pt_arr_clip*out){
    if(arrange_auto_selected)return 0;
    if(arrange_track_focus)return 0;
    if(arrange_selected)return arrange_clip(arrange_selected,out);
    struct pt_arrangement a;struct pt_arr_track t;
    if(!pt_arr_info(&a)||!pt_arr_track_at((unsigned)arrange_row,&t))return 0;
    for(unsigned i=0;i<a.clips;++i)if(pt_arr_clip_at(i,out)&&out->track==t.id&&arrange_cursor>=out->start&&arrange_cursor<out->start+out->length)return 1;
    return 0;
}
#include "arrange_overlap_ui.inc"
#include "arrange_tempo_ui.inc"

static int arrange_row_zoom_limit(void)
{
    return arrange_track_focus?6:arrange_tempo_visible?8:10;
}
static void arrange_row_zoom(unsigned value)
{
    int limit=arrange_row_zoom_limit();
    /* Both ends are usable: compact multi-row view and full-height one row. */
    arrange_rows=limit-((int)value*(limit-1)+63)/127;
}
#include "arrange_automation_ui.inc"
#include "arrange_freeze_ui.inc"
static void arrange_tick(void){
    if(!arrange_menu)arrange_inline_editor=0;
    arrange_rows=arrange_clamp(arrange_rows,1,arrange_row_zoom_limit());
    static unsigned auto_blink;
    unsigned learned;
    if(pt_arr_auto_learned_lane&&pt_arr_auto_learned_lane(&learned)){
        arrange_auto_lane=learned;
        say("Parameter selected / Automation > Add or edit LFO");
    }
    unsigned blink=pt_arr_auto_armed&&pt_arr_auto_armed()?1u+(unsigned)((now_ms()/300)&1u):0u;
    if(blink!=auto_blink){auto_blink=blink;if(atomic_load(&shown))repaint(screen);}
    arrange_tempo_tick();
#ifdef MPC_MULTI_INPUT_STAGE4
 if(atomic_exchange(&arrange_layout_request,0)&&sample_record_ui_arranging()&&!atomic_load(&arrangement_editor)&&!arrange_menu){arrange_track_focus=0;sample_record_ui_performance_show();}
 arrange_track_record_tick();
 atomic_store(&arrange_repeat_allowed,!arrange_tempo_open&&atomic_load(&arrangement_active)&&!atomic_load(&arrangement_editor)&&!arrange_menu&&!arrange_auto_selected&&!arrange_track_focus&&atomic_load(&arrange_performance_input)&&sample_record_ui_midi_requested()&&
  (!sample_record_ui_minimized()||sample_record_ui_armed()||arrange_record_take||atomic_load(&arrange_midi_phase)||(!arrange_selected&&!arrange_multi_count)));
#endif
    if(step_native_arrange_synth_prepare)(void)step_native_arrange_synth_prepare();
#ifdef MPC_MULTI_INPUT_STAGE4
    if(sample_record_ui_arranging()){
        sample_record_ui_tick(1);repaint(screen);
        unsigned mini_now=sample_record_ui_minimized();if(mini_now&&!arrange_record_mini_was){struct sample_record_arrange_preview p;sample_record_ui_preview(&p);if(p.count)arrange_row=(int)p.group[0].track;}arrange_record_mini_was=mini_now;
        if(arrange_record_take&&!arrange_play_state&&rear_native_busy()&&sample_record_state()<=SAMPLE_RECORD_WAITING)sample_record_native_cancel();
        if(arrange_record_take&&!rear_native_busy()){if(arrange_midi_audio)arrange_joint_audio_missing();arrange_record_take=0;if(rear_native_status()==3)say(rear_native_message());}
        if(sample_record_ui_exit_requested()&&!rear_native_busy()){sample_record_arrange_close_keep();say("Arrange");}
    }
#endif
    if(arrange_play_state)arrange_play_tick();
#ifdef MPC_MULTI_INPUT_STAGE4
 if(arrange_record_take&&arrange_play_state==2&&sample_record_state()==SAMPLE_RECORD_RUNNING&&(arrange_transport_state()&1u)&&record_count_in_finish)record_count_in_finish(RCI_ARRANGE);
#endif
#ifdef MPC_MULTI_INPUT_STAGE4
    arrange_midi_tick();
    arrange_midi_external_tick();
    if(arrange_midi_audio&&!rear_native_busy()&&!arrange_record_take&&!record_count_in_active())arrange_joint_audio_missing();
#endif
    if(arrange_restart_at&&!arrange_play_state&&now_ms()>=arrange_restart_at){unsigned tr=arrange_transport_state();
        if(arrange_restart_own||((tr&2u)&&!(tr&5u))||now_ms()>arrange_restart_deadline){arrange_restart_at=0;arrange_restart_own=0;arrange_cursor_request=arrange_restart_cursor;arrange_transport_play(arrange_restart_from);repaint(screen);}}
    if(arrange_menu==7&&phone_tick(&arrange_name,now_ms()))repaint(screen);
    if(atomic_exchange(&arrange_wave_dirty,0))repaint(screen);
    if(arrange_resync_at&&now_ms()>=arrange_resync_at){struct song_ref r;arrange_resync_at=0;if(song_ref_any(&r))arrange_sync_links(r.sequencer);repaint(screen);}
    if(arrange_epoch!=pt_epoch()){arrange_new_length=3840;arrange_close();say("Project changed: reopen Arrange");repaint(screen);return;}
    struct pt_arrangement a;if(!pt_arr_info(&a)){arrange_close();return;}
    arrange_missing_refresh(&a);
    if(atomic_load(&arrangement_editor)&&(!step_pattern_active||!step_pattern_active())){
        atomic_store(&arrangement_editor,0);atomic_fetch_add(&input_epoch,1);repaint(screen);
    }
    unsigned visible_tracks=a.tracks;
#ifdef MPC_MULTI_INPUT_STAGE4
    if(arrange_audio_loop){
        /* Play injection and the native clock acknowledge on different ticks.
         * A not-yet-started transport is not an unexpected Stop. */
        unsigned running=(arrange_transport_state()&1u)!=0;
        if(running)arrange_audio_loop_running=1;
        if(pt_serial()!=arrange_audio_loop_receipt||(arrange_play_state==2&&arrange_audio_loop_running&&!running))sample_record_native_cancel();
        if(!rear_native_busy()){arrange_audio_loop=arrange_record_take=0;arrange_record_loop_to=0;say(rear_native_status()==3?rear_native_message():"Audio loop finished; saved tracks kept");}
    }
    if(sample_record_ui_arranging()&&!rear_native_busy())sample_record_ui_arrange_track_count(a.tracks);
    visible_tracks=arrange_lane_track_count(visible_tracks);
#endif
    if(arrange_track_focus)visible_tracks+=3; /* Pads MIDI / Synth / Audio creation rows */
    arrange_row=arrange_clamp(arrange_row,0,visible_tracks?(int)visible_tracks-1:0);
    if(arrange_cursor>a.length)arrange_cursor=a.length;
    if(arrange_cursor<0)arrange_cursor=0;
    if(arrange_span>a.length)arrange_span=a.length;
    if(arrange_left>a.length-arrange_span)arrange_left=a.length-arrange_span;
    if(arrange_left<0)arrange_left=0;
    uint32_t auto_rows=arrange_auto_rows();
    if(arrange_auto_selected&&!(auto_rows&(UINT32_C(1)<<(arrange_auto_selected-1))))arrange_auto_selected=0;
    int selected_row=arrange_track_moving?arrange_track_move_to:arrange_row_index(visible_tracks);
    if(selected_row<arrange_top)arrange_top=selected_row;
    if(selected_row>=arrange_top+arrange_rows)arrange_top=selected_row-arrange_rows+1;
    int total=(int)visible_tracks+__builtin_popcount(auto_rows);
    arrange_top=arrange_clamp(arrange_top,0,total>arrange_rows?total-arrange_rows:0);
    struct pt_arr_clip c;if(arrange_selected&&!arrange_clip(arrange_selected,&c))arrange_selected=0;
}
/* Independent playback refreshes its immutable recorded-event plan. */
static void arrange_live_update(void){
    if(arrange_own){
        if(arrange_play_state!=3&&pt_serial()!=arrange_own_receipt){
#ifdef MPC_MULTI_INPUT_STAGE4
            if(((arrange_midi_mode==3&&atomic_load(&arrange_midi_phase))||
                (arrange_record_content_epoch==pt_epoch()&&arrange_record_content_receipt==pt_serial()))&&am_arrange_playback_refresh){
                int result=am_arrange_playback_refresh();
                if(result>0){arrange_own_receipt=pt_serial();arrange_live_retry_after=0;}
                else if(result!=-3){arrange_midi.fault=1;arrange_midi_finish();arrange_transport_stop(0);say("Playback update refused; recorded notes kept");}
                return;
            }
#endif
            arrange_transport_stop(0);say("Arrangement changed; press Play");
        }
        return;
    }

}

static int arrange_create_track(unsigned kind){
 struct pt_arrangement a;if(kind>2||!pt_arr_info(&a)||a.read_only)return 0;
#ifdef MPC_MULTI_INPUT_STAGE4
 if(arrange_record_take||arrange_midi_audio||atomic_load(&arrange_midi_phase)){say("Finish recording before adding tracks");return 0;}
#endif
 const char*names[]={"Pads MIDI","Synth MIDI","Audio"};char name[32];snprintf(name,sizeof name,"%s %u",names[kind],a.tracks+1);
 struct pt_track_instrument instrument={0};if(kind==1){instrument.synth=1;for(unsigned i=0;i<36;++i)instrument.parameters[i]=(unsigned char)(am_synth_instance_param_get?am_synth_instance_param_get(0,i):0);}
 uint64_t id=0;int ok=pt_arr_add_instrument_track(name,kind==1?&instrument:NULL,&id);
 if(ok){arrange_row=(int)a.tracks;arrange_selected=0;
#ifdef MPC_MULTI_INPUT_STAGE4
 arrange_track_record_hint(id,kind+1);
#endif
 }return ok;
}
static void arrange_result(int ok){say(ok?"Arrangement updated; save project":pt_error()[0]?pt_error():"Block operation unavailable");arrange_tick();repaint(screen);}
static void arrange_cut(void){
    struct pt_arr_clip c;uint64_t right=0;
    if(!arrange_target(&c)){say("Select a block before Chop");return;}
    if(arrange_cursor<=c.start||arrange_cursor>=c.start+c.length){say("Chop cursor must be inside block");return;}
    int ok=pt_arr_cut(c.id,arrange_cursor,&right);if(ok)arrange_selected=right;arrange_result(ok);
}
static void arrange_redraw(void){if(screen&&atomic_load(&shown)&&atomic_load(&arrangement_active))repaint(screen);}
static void arrange_separated(uint64_t id){
    if(arrange_epoch!=pt_epoch()||!atomic_load(&arrangement_active))return;
    struct pt_arr_clip c;struct pt_arrangement a;
    if(pt_arr_clip_by_id(id,&c)&&pt_arr_info(&a)){
        arrange_selected=id;arrange_cursor=c.start;
        for(unsigned i=0;i<a.tracks;++i){struct pt_arr_track t;if(pt_arr_track_at(i,&t)&&t.id==c.track){arrange_row=(int)i;break;}}
    }
    arrange_tick();say("Part ready: DATA time / B3 Edit / Chop");repaint(screen);
}
static void arrange_begin_edit(void);
#include "arrange_audio_editor.inc"
#include "arrange_join_ui.inc"
static int arrange_inline_target(struct pt_arr_clip *clip)
{
    if(arrange_menu||arrange_track_focus||arrange_editing||arrange_loop_edit||arrange_tempo_open||
       atomic_load(&arrangement_editor)||arrange_multi_count||arrange_auto_item_count>1)return 0;
    if(arrange_auto_selected)return 1;
    return arrange_target(clip)&&clip->audio;
}
static void arrange_inline_open(const struct pt_arr_clip *clip)
{
    if(arrange_auto_selected){
        arrange_auto_lane=arrange_auto_selected-1;
        arrange_auto_open();
        if(arrange_menu!=ARRANGE_AUTO_MENU)return;
    }else{
        audio_editor_open_at(clip,1);
        if(arrange_menu!=19)return;
        int row=arrange_track_index(clip->track);
        if(row>=0)arrange_row=row;
        if(arrange_cursor<clip->start||arrange_cursor>=clip->start+clip->length)arrange_cursor=clip->start;
        if(arrange_cursor<arrange_left||arrange_cursor>=arrange_left+arrange_span)
            arrange_left=arrange_cursor;
    }
    arrange_range=arrange_data_held=arrange_data_moved=0;
    arrange_inline_editor=1;
    arrange_tick();repaint(screen);
}
static void arrange_edit_pattern(void){
    struct pt_arr_clip c;struct pt_entry p;
    if(!arrange_target(&c)){say("Choose a block to edit");return;}
    if(c.audio){audio_editor_open(&c);return;}
    if(c.frozen){say("Unfreeze the block before editing");return;}
    arrange_editor_clip=c.id;
    {int i=pt_pattern_index(c.pattern);struct song_ref r;if(song_ref_any(&r)){if(step_native_set_sequencer)step_native_set_sequencer(r.sequencer);if(i>=0&&pt_link_seq((unsigned)i)>=0)arrange_sync_links(r.sequencer);}}
    int index=pt_pattern_index(c.pattern);
    if(index<0||!pt_info((unsigned)index,&p)){say("Pattern unavailable");return;}
    int64_t phase=c.offset;
    if(arrange_cursor>=c.start&&arrange_cursor<c.start+c.length)phase=(phase+(arrange_cursor-c.start)%p.length)%p.length;
    if(!step_pattern_open||!step_pattern_active||!step_pattern_close||!step_pattern_button||!step_pattern_control||!step_pattern_pad||!step_pattern_paint||
       !(step_pattern_open_clip?step_pattern_open_clip(c.id,phase,arrange_redraw,arrange_separated):step_pattern_open(c.pattern,phase,arrange_redraw))){
        say("Pattern editor unavailable; stop transport");return;
    }
    arrange_menu=0;arrange_range=arrange_data_held=arrange_data_moved=0;atomic_store(&arrangement_editor,1);atomic_fetch_add(&input_epoch,1);repaint(screen);
}
static void arrange_new_pattern(void){
    struct pt_arrangement a;struct pt_arr_track row;struct pt_entry p;uint64_t route=0,id=0;
    if(!pt_arr_info(&a)||a.read_only){say("Arrangement is read only");return;}
    uint64_t track=pt_arr_track_at((unsigned)arrange_row,&row)?row.id:0;
    int64_t nearest=-1;
    for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip c;if(pt_arr_clip_at(i,&c)&&c.track==track&&c.start<=arrange_cursor&&c.start>=nearest){route=c.pattern;nearest=c.start;}}
    if(!route&&pt_info(0,&p))route=p.id;
    int64_t start=arrange_cursor,length=arrange_new_length;
    if(arrange_range){start=arrange_anchor<arrange_cursor?arrange_anchor:arrange_cursor;length=(arrange_anchor>arrange_cursor?arrange_anchor:arrange_cursor)-start+arrange_grid;}
    /* 5i device report: an empty pattern at the cursor failed ("Invalid pattern operation") when
     * its default length ran into the next block on the track. It now fills the gap up to that
     * block; on a block it says so instead. */
    if(track){int64_t next=-1;
        for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip c;if(!pt_arr_clip_at(i,&c)||c.track!=track)continue;
            if(c.start<=start&&c.start+c.length>start){say("A block is here: move the cursor to a free place");return;}
            if(c.start>start&&(next<0||c.start<next))next=c.start;}
        if(next>=0&&start+length>next){length=next-start;
            if(arrange_range){say("Range overlaps a block: shortened to the free part");}}}
    if(length<=0){say("No free space here");return;}
    if(!pt_arr_new_pattern(track,route,start,length,&id)){arrange_result(0);return;}
    arrange_new_length=length;arrange_cursor=start;arrange_selected=id;arrange_menu=arrange_range=0;
    if(!a.clips){arrange_span=length*2;if(arrange_span<7680)arrange_span=7680;}
    if(start<arrange_left||start+length>arrange_left+arrange_span)arrange_left=start;
    arrange_edit_pattern();arrange_selected=0;arrange_tick();repaint(screen);
}
static void arrange_begin_edit(void){
    struct pt_arrangement a;if(!arrange_target(&arrange_draft)||!pt_arr_info(&a)||a.read_only){say("Select an editable block");return;}
    arrange_selected=arrange_draft.id;arrange_edit_revision=a.revision;arrange_editing=1;arrange_edit_length=arrange_length_conflict=0;
    arrange_edit_row=arrange_row;arrange_edit_cursor=arrange_cursor;arrange_edit_left=arrange_left;
    arrange_range=arrange_data_held=arrange_data_moved=0;
    say(arrange_draft.audio?"Audio: DATA time / K2 In / K3 length":"Preview: DATA time / Fader track / K3 length");repaint(screen);
}
static unsigned arrange_selection_tracks(unsigned tracks)
{
#ifdef MPC_MULTI_INPUT_STAGE4
    tracks=arrange_lane_track_count(tracks);
#endif
    return tracks;
}
static void arrange_data_begin(void)
{
    if(arrange_data_held)return;
    struct pt_arrangement a;
    if(!pt_arr_info(&a))return;
    arrange_data_held=1;arrange_data_moved=0;
    arrange_curve_timeline.extending=0;
    if(!arrange_range){
        arrange_anchor=arrange_cursor;
        arrange_anchor_row=arrange_row_index(arrange_selection_tracks(a.tracks));
    }
}
static void arrange_auto_click(void)
{
    arrange_auto_selection_validate();
    struct arrange_auto_item item;
    int hit=arrange_auto_item_at_cursor(&item);
    int again=hit&&arrange_auto_single&&arrange_auto_item_count==1&&
        !arrange_auto_item_find(item)&&!arrange_multi_count&&!arrange_selected;
    arrange_selected=0;arrange_multi_count=0;arrange_auto_selection_clear();
    if(!hit)return;
    arrange_auto_items[0]=item;arrange_auto_item_count=arrange_auto_single=1;
    arrange_auto_selection_receipt=pt_serial();
    if(again){struct pt_arr_clip clip={0};arrange_inline_open(&clip);}
}
static void arrange_row_move_begin(void)
{
    struct pt_arrangement song;
    struct pt_arr_track track;
#ifdef MPC_MULTI_INPUT_STAGE4
    if(arrange_record_take||arrange_midi_audio||atomic_load(&arrange_midi_phase)){
        say("Finish recording before moving tracks");return;
    }
#endif
    if(!pt_arr_info(&song)||song.read_only||(!arrange_auto_selected&&!pt_arr_track_at((unsigned)arrange_row,&track))){
        say("Select a track first");return;
    }
    arrange_track_move_epoch=pt_epoch();arrange_track_move_receipt=pt_serial();
    arrange_track_move_lanes=arrange_auto_rows();
    arrange_track_move_from=arrange_track_move_to=arrange_row_index(song.tracks);
    arrange_track_moving=1;
    say("Move row: Fader / DATA, release applies");repaint(screen);
}

#ifdef MPC_MULTI_INPUT_STAGE4
static int arrange_sample_keys(void);
extern int rear_ui_keys_octave(int,int) __attribute__((weak));
#endif
static void arrange_release(unsigned code){
    if(code==0x35){arrange_tempo_release();return;}
    if(code==B1&&arrange_focus_button){arrange_focus_button=0;return;}
    if(code==0x0b&&arrange_track_moving){
        arrange_track_moving=0;
        if(arrange_track_move_to==arrange_track_move_from){repaint(screen);return;}
        if(arrange_track_move_lanes!=arrange_auto_rows()||arrange_track_move_epoch!=pt_epoch()||
           arrange_track_move_receipt!=pt_serial()){
            say("Rows changed: move cancelled");repaint(screen);return;
        }
        struct pt_arrangement song;
        if(!pt_arr_info(&song))return;
        int ok=pt_arr_row_move&&pt_arr_row_move((unsigned)arrange_track_move_from,(unsigned)arrange_track_move_to,
            arrange_track_move_lanes,arrange_track_move_epoch,arrange_track_move_receipt);
        if(ok)arrange_select_row(arrange_track_move_to,song.tracks);
        arrange_result(ok);return;
    }
    if(code==0x0b){arrange_ss_held=0;
        if(arrange_nr_multi){arrange_nr_multi=0;if(arrange_nr_dt||arrange_nr_drow){
            if(arrange_nr_epoch!=pt_epoch()||arrange_nr_serial!=pt_serial()){say("Selection changed: move cancelled");repaint(screen);}
            else{int ok=pt_arr_multi(arrange_multi,arrange_multi_count,arrange_nr_dt,arrange_nr_drow,0);arrange_result(ok);}
        }else repaint(screen);}
        return;}
    if(code==0x6f)arrange_shift_click_held=0;
    if(code!=0x6f||!arrange_data_held)return;
    arrange_data_held=0;
    if(!arrange_data_moved&&!arrange_range&&arrange_auto_selected){arrange_auto_click();}
    else if(!arrange_data_moved&&!arrange_range){
        struct pt_arr_clip c;uint64_t previous=arrange_selected;
        unsigned ordinary_group=arrange_multi_count,grouped=ordinary_group+arrange_auto_item_count;arrange_auto_selection_clear();arrange_selected=0;arrange_multi_count=0;
        if(arrange_overlap_open(previous)){arrange_multi_count=ordinary_group;}
        else if(arrange_target(&c)){arrange_selected=c.id;if(!grouped&&previous==c.id)arrange_edit_pattern();}
    }
    else{
        arrange_auto_selection_clear();arrange_multi_count=0;
        struct pt_arrangement a;
        if(pt_arr_info(&a)){
            unsigned tracks=arrange_selection_tracks(a.tracks);
            int row=arrange_row_index(tracks);
            int r0=arrange_anchor_row<row?arrange_anchor_row:row,r1=arrange_anchor_row<row?row:arrange_anchor_row;
            int64_t t0=arrange_anchor<arrange_cursor?arrange_anchor:arrange_cursor;
            int64_t t1=(arrange_anchor>arrange_cursor?arrange_anchor:arrange_cursor)+arrange_grid;
            int rows[AM_ARRANGE_ROW_LIMIT+3],positions[32];
            unsigned row_count=arrange_row_list(rows,a.tracks,tracks);
            for(unsigned j=0;j<row_count;++j){
                if(rows[j]>=0&&rows[j]<32)positions[rows[j]]=(int)j;
                else if(rows[j]<0&&(int)j>=r0&&(int)j<=r1)
                    arrange_auto_rectangle((unsigned)~rows[j],t0,t1,a.length);
            }
            for(unsigned j=0;j<a.clips&&arrange_multi_count<512;++j){
                struct pt_arr_clip c;
                if(!pt_arr_clip_at(j,&c)||c.start>=t1||c.start+c.length<=t0)continue;
                int r=arrange_track_index(c.track);
                if(r>=0&&positions[r]>=r0&&positions[r]<=r1)arrange_multi[arrange_multi_count++]=c.id;
            }
            arrange_auto_selection_receipt=pt_serial();
        }
        arrange_range=0;arrange_selected=0;
        if(arrange_auto_item_count){char m[80];snprintf(m,sizeof m,"%u blocks + %u automation selected",arrange_multi_count,arrange_auto_item_count);say(m);}
        else if(arrange_multi_count){char m[80];snprintf(m,sizeof m,"%u blocks: move cursor, Actions > move here / Erase",arrange_multi_count);say(m);}
    }
    arrange_data_moved=0;repaint(screen);
}
static uint64_t arrange_library_receipt,arrange_library_target;
static void arrange_data_abort(void){arrange_shift_click_held=arrange_data_held=arrange_data_moved=arrange_range=0;}
static int arrange_data_release_owned(void){
 if(arrange_auto_data_release())return 1;
 if(arrange_shift_click_held){arrange_shift_click_held=0;return 1;}
 if(arrange_data_held&&!atomic_load(&arrangement_editor)){arrange_release(0x6f);return 1;}
 return 0;
}
static int arrange_library_selection;
static char arrange_library_files[256][96];static int arrange_library_file_count;
static void arrange_name_begin(int kind,uint64_t target,const char*current){
    phone_init(&arrange_name,kind==2?31:63);arrange_name_return=kind==5?0:arrange_menu>=11?11:0;
    if(!phone_sync(&arrange_name,current?current:"",current?strlen(current):0)){say("Name unavailable");return;}
    phone_enable(&arrange_name,1);arrange_name_kind=kind;arrange_name_target=target;arrange_menu=7;atomic_store(&arrange_naming,1);
    say("Pads: letters / DATA: cursor / B3: save");}
static void arrange_name_end(void){arrange_menu=arrange_name_return;if(arrange_menu==11&&arrange_name_kind==1)arrange_pick=arrange_library_selection;arrange_name_kind=0;atomic_store(&arrange_naming,0);}
static void arrange_name_save(void){
    phone_commit(&arrange_name);char text[96];
    if(!phone_utf8(&arrange_name,text,sizeof text)||!text[0]){say("Name required");return;}
    if(arrange_name_kind==4){arrange_export_name_save(text);return;}
    if(arrange_name_kind==5){arrange_render_name_save(text);return;}
    uint64_t saved=0;int ok=arrange_name_kind==3?pt_library_save(arrange_name_target,text,pt_serial(),&saved):arrange_name_kind==1?pt_rename(arrange_name_target,text):pt_arr_rename_track(arrange_name_target,text);
    if(ok&&saved){arrange_name_return=11;arrange_pick=pt_pattern_index(saved);arrange_library_receipt=pt_serial();}
    if(ok)arrange_name_end();
    arrange_result(ok);}
/* Track removal is immediate and remains one Store Undo transaction. */
static void arrange_delete_track(void){
#ifdef MPC_MULTI_INPUT_STAGE4
    if(arrange_record_take||arrange_midi_audio||atomic_load(&arrange_midi_phase)){say("Finish recording before deleting tracks");return;}
#endif
    struct pt_arr_track t;if(!pt_arr_track_at((unsigned)arrange_row,&t)){say("No track here");return;}
    int ok=pt_arr_remove_track(t.id);
    if(ok){arrange_menu=0;arrange_selected=0;arrange_multi_count=0;arrange_range=arrange_data_held=0;if(arrange_row>0)--arrange_row;}
    arrange_result(ok);
}
static void arrange_execute(void){
    struct pt_arrangement a;struct pt_arr_track t;struct pt_arr_clip c;
    if(!pt_arr_info(&a))return;
    int have_track=pt_arr_track_at((unsigned)arrange_row,&t),have_clip=arrange_target(&c),ok=0;
    uint64_t id=0;
    int display=arrange_pick;arrange_pick=display>=0&&display<ARRANGE_ORDER_COUNT?arrange_order[display]:-1;
    if(arrange_pick==4&&arrange_multi_count){arrange_pick=display;
        int64_t first=-1;int top=1<<30;for(unsigned i=0;i<arrange_multi_count;++i){struct pt_arr_clip m;if(!arrange_clip(arrange_multi[i],&m))continue;if(first<0||m.start<first)first=m.start;
            for(unsigned r=0;r<a.tracks;++r){struct pt_arr_track rt;if(pt_arr_track_at(r,&rt)&&rt.id==m.track&&(int)r<top)top=(int)r;}}
        ok=first>=0&&pt_arr_multi(arrange_multi,arrange_multi_count,arrange_cursor-first,arrange_row-top,0);
        if(ok)arrange_menu=0;
        arrange_result(ok);return;}
    if(arrange_pick==11||arrange_pick==12){
        arrange_pick=display;if(a.read_only||arrange_play_state||(arrange_transport_state()&5u)){say("Stop playback and recording before changing length");return;}
        arrange_length_draft=a.length;arrange_length_min=3840;
        for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip clip;if(pt_arr_clip_at(i,&clip)&&clip.start+clip.length>arrange_length_min)arrange_length_min=clip.start+clip.length;}
        arrange_length_min=(arrange_length_min+3839)/3840*3840;
        arrange_length_receipt=pt_serial();arrange_length_epoch=pt_epoch();arrange_menu=17;toast_until=0;return;
    }
    if(arrange_pick==27||arrange_pick==28){
        int action=arrange_pick;arrange_pick=display;
        if(a.read_only||arrange_play_state||(arrange_transport_state()&5u)){say("Stop playback and recording before Freeze");return;}
        uint64_t ids[512];unsigned count=arrange_multi_count;
        if(count)memcpy(ids,arrange_multi,count*sizeof *ids);else if(have_clip){ids[0]=c.id;count=1;}
        if(!count){say("Select blocks first");return;}
        if(action==28){int result=pt_arr_unfreeze&&pt_arr_unfreeze(ids,count,pt_epoch(),pt_serial());if(result){arrange_menu=0;arrange_multi_count=0;arrange_selected=0;}arrange_result(result);return;}
        if(step_native_arrange_synth_prepare&&!step_native_arrange_synth_prepare()){say("Wait for instrument preparation, then retry Freeze");return;}
        float bpm=0;if(!pt_freeze_begin||!arrange_bpm(&bpm)){say("Freeze unavailable in this build");return;}
        char directory[1200];if(!am_arrange_freeze_directory||!am_arrange_freeze_directory(directory,sizeof directory)){say(am_arrange_audio_error?am_arrange_audio_error():"Freeze storage unavailable");return;}
        if(pt_freeze_begin(ids,count,bpm,directory)){arrange_menu=0;say("Rendering selected blocks / B1: cancel");}
        else say(pt_freeze_error?pt_freeze_error():"Freeze failed");
        return;
    }
    if(arrange_pick==37){arrange_pick=display;arrange_targets_open();repaint(screen);return;}
    if(arrange_pick>=38&&arrange_pick<=40){
        unsigned action=(unsigned)arrange_pick;arrange_pick=display;arrange_menu=0;
        arrange_block_action(action);repaint(screen);return;
    }
    if(arrange_pick==32){arrange_pick=display;arrange_auto_open();repaint(screen);return;}
    if(arrange_pick==36){
        arrange_pick=display;arrange_menu=0;
        if(pt_arr_auto_learning&&pt_arr_auto_learning()&&pt_arr_auto_learn_cancel){
            pt_arr_auto_learn_cancel();say("Plugin learn cancelled");
        }else if(!arrange_auto_busy()&&pt_arr_auto_learn_arm&&pt_arr_auto_learn_arm())
            say("Open Mixer and turn the plugin parameter");
        else say("Stop and disarm automation before learning");
        repaint(screen);return;
    }
    if(arrange_pick==35){arrange_pick=display;arrange_lfo_open(arrange_auto_lane);repaint(screen);return;}
    if(arrange_pick==33){arrange_pick=display;arrange_auto_picker_open();repaint(screen);return;}
    if(arrange_pick==34){arrange_pick=display;arrange_menu=0;
        arrange_auto_visible^=1u;
        if(arrange_auto_visible)arrange_auto_select_recorded();
        else arrange_auto_selected=0;
        arrange_tick();
        repaint(screen);return;}
    if(arrange_pick==31){
        arrange_pick=display;arrange_menu=0;
        arrange_automation_toggle();return;
    }
    if(arrange_pick==25){arrange_tempo_visible^=1u;arrange_pick=display;arrange_menu=0;repaint(screen);return;}
    if(arrange_pick==18){arrange_pick=display;arrange_delete_track();return;}
    if(arrange_pick==22){
        arrange_pick=display;if(!have_track){say("Select a track first");return;}
        if(arrange_play_state||(arrange_transport_state()&5u)){say("Stop playback and recording before routing");return;}
        arrange_instrument_track=t.id;arrange_instrument_clip=have_clip&&!arrange_track_focus&&!c.audio?c.id:0;
        struct pt_track_instrument value;if(!arrange_instrument_get(&value)){say("Instrument changed: retry");return;}
        arrange_instrument_track=t.id;arrange_instrument_epoch=pt_epoch();arrange_instrument_serial=pt_serial();
        arrange_instrument_slots=0;
        arrange_menu=9;arrange_pick=value.synth?0:value.program[0]?(int)value.pad+2:1;return;
    }
    if(arrange_pick==21){arrange_pick=0;if(!arrange_multi_count&&!have_clip){say("Select blocks to colour");return;}if(!arrange_multi_count)arrange_selected=c.id;arrange_menu=8;return;}
    if(arrange_pick==19){arrange_pick=display;struct pt_entry e;int p=have_clip?pt_pattern_index(c.pattern):-1;if(p<0||!pt_info((unsigned)p,&e)){say("Select a block first");return;}arrange_name_begin(1,c.pattern,e.name);return;}
    if(arrange_pick==20){arrange_pick=display;if(!have_track){say("No track here");return;}arrange_name_begin(2,t.id,t.name);return;}
    if(arrange_pick==0||arrange_pick==23){ok=arrange_create_track(arrange_pick==23?2:0);}
    else if(arrange_pick==1){if(arrange_play_state||(arrange_transport_state()&5u)){say("Stop playback and recording before library");return;}
#ifdef MPC_MULTI_INPUT_STAGE4
    if(sample_record_ui_arranging())sample_record_arrange_close_keep();
#endif
arrange_menu=11;arrange_pick=0;toast_until=0;arrange_library_receipt=pt_serial();return;}
    else if(arrange_pick==24){if(arrange_play_state||(arrange_transport_state()&5u)){say("Stop playback and recording before saving");return;}
#ifdef MPC_MULTI_INPUT_STAGE4
    if(sample_record_ui_arranging())sample_record_arrange_close_keep();
#endif
struct pt_entry e;int p=have_clip&&!c.audio?pt_pattern_index(c.pattern):-1;if(p<0||!pt_info((unsigned)p,&e)){say("Select a MIDI block first");return;}arrange_name_begin(3,c.id,e.name);return;}
    else if(arrange_pick==2){if(!have_clip){say("No block to copy");return;}arrange_clipboard=c;arrange_menu=0;say("Copied; move cursor, Actions > Paste");return;}
    else if(arrange_pick==3){if(!have_track||(!arrange_clipboard.pattern&&!arrange_clipboard.audio)){say("Copy a block first");return;}ok=pt_arr_paste_independent(&arrange_clipboard,t.id,arrange_cursor,&id);if(ok)arrange_selected=id;}
    else if(arrange_pick==4){if(!have_clip||!have_track){say("Select a block, then choose destination");return;}ok=pt_arr_move(c.id,t.id,arrange_cursor);}
    else if(arrange_pick==26){arrange_pick=display;arrange_menu=0;arrange_begin_edit();if(arrange_editing){arrange_edit_length=1;say("Length: DATA or K3 / B3 Apply / B1 Cancel");}return;}
    else if(arrange_pick==5){struct pt_entry e;int p=have_clip?pt_pattern_index(c.pattern):-1;if(p<0||!pt_info((unsigned)p,&e)){say("Select a block first");return;}ok=pt_arr_resize(c.id,c.length+e.length);}
    else if(arrange_pick==6){if(!have_clip){say("Select a block first");return;}ok=pt_arr_resize(c.id,arrange_cursor-c.start);}
    else if(arrange_pick==7){arrange_join_open();return;}
    else if(arrange_pick==29||arrange_pick==30){arrange_sample_open(arrange_pick==29?1:2);return;}
    else if(arrange_pick==8||arrange_pick==9){if(!have_track){say("Add a track first");return;}ok=pt_arr_track_state(t.id,arrange_pick==8?!t.muted:t.muted,arrange_pick==9?!t.solo:t.solo);}
    else if(arrange_pick==10){if(!have_clip){say("Select a block first");return;}arrange_selected=c.id;arrange_menu=3;return;}
    else if(arrange_pick==13){arrange_edit_pattern();return;}
    else if(arrange_pick==14){arrange_new_pattern();return;}
    else if(arrange_pick==17){arrange_add_seq();return;}
    else if(arrange_pick==15){if(!have_clip){say("Choose a block first");return;}ok=pt_arr_variation(c.id);}
    else if(arrange_pick==16){
        if(!step_native_render_arrangement){say("Render unavailable in this build");return;}
        struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);uint64_t now=(uint64_t)ts.tv_sec*1000+(uint64_t)ts.tv_nsec/1000000;
        char msg[96];int r=step_native_render_arrangement(arrange_render_confirm_until&&now<arrange_render_confirm_until,msg,sizeof msg);
        arrange_render_confirm_until=r==-2?now+6000:0;
        say(msg);if(r>=0)arrange_menu=0;return;
    }
    else {say("Action unavailable");return;}
    arrange_pick=display;
    if(ok)arrange_menu=0;
    arrange_result(ok);
}
#include "arrange_library_ui.inc"
static int arrange_track_switch(unsigned code,int shifted){
 if(!arrange_track_focus||arrange_menu||arrange_editing||arrange_loop_edit||(code!=B2&&code!=0x2b))return 0;
#ifdef MPC_MULTI_INPUT_STAGE4
 if(sample_record_ui_arranging()&&!sample_record_ui_minimized())return 0;
 if(arrange_record_take||arrange_midi_audio||atomic_load(&arrange_midi_phase)){say("Finish recording before changing track Mute / Solo");return 1;}
#endif
 if(shifted){int ok=pt_arr_tracks_clear(code==B2);if(ok){arrange_tick();say(code==B2?"All tracks unsoloed":"All tracks unmuted");}else arrange_result(0);repaint(screen);return 1;}
 struct pt_arr_track t;if(!pt_arr_track_at((unsigned)arrange_row,&t)){say("Select a track first");return 1;}
 arrange_result(pt_arr_track_state(t.id,code==0x2b?!t.muted:t.muted,code==B2?!t.solo:t.solo));return 1;
}
static int arrange_button_impl(unsigned code,int shifted){
    if(pt_freeze_busy&&pt_freeze_busy()){
        if((code==B1||code==0x51)&&pt_freeze_cancel)pt_freeze_cancel();
        say("Freeze running / B1 or Stop: cancel");return 1;
    }
    /* Stop is a transport gesture even with a modal menu/block editor or
     * hidden/minimized recorder. Commit the take at the still-running clock
     * before transport Stop. Seq Rec alone keeps punch-out playback. */
#ifdef MPC_MULTI_INPUT_STAGE4
    if(code==0x51&&atomic_load(&arrangement_active)&&atomic_load(&arrange_midi_phase)){
        arrange_midi_finish();sample_record_ui_arm(0);arrange_restart_at=0;
        if(arrange_play_state)arrange_transport_stop(1);
        repaint(screen);return 1;
    }
#endif
    if(code==0x50&&shifted&&!atomic_load(&arrangement_editor)){
        if(arrange_menu||arrange_editing||arrange_loop_edit){say("Finish Arrange edit before automation");return 1;}
        return arrange_automation_toggle();
    }
    if(code==0x50&&pt_arr_auto_armed&&pt_arr_auto_armed()){
        say(arrange_play_state==2?"Automation recording / Shift+Seq Rec to stop":"Automation armed / Play to record");
        repaint(screen);return 1;
    }
    if(code==0x51&&pt_arr_auto_learn_cancel)pt_arr_auto_learn_cancel();
    if(code==0x51&&!arrange_play_state&&pt_arr_auto_armed&&pt_arr_auto_armed())arrange_automation_finish();
    if(arrange_menu==ARRANGE_AUTO_MENU)return arrange_auto_button(code,shifted);
    if(arrange_menu==ARRANGE_AUTO_PICKER&&code!=0x51&&code!=0x52)return arrange_auto_picker_button(code);
    if(arrange_menu==ARRANGE_AUTO_TARGETS&&code!=0x51&&code!=0x52)return arrange_targets_button(code);
    if(code==0x51&&arrange_switch_kind==ARRANGE_SWITCH_TO_ARRANGE){
        arrange_switch_kind=0;atomic_store(&arrange_transport_claim,0);
        say("Arrange Play cancelled");repaint(screen);return 1;
    }
    if(code==0x51)arrange_switch_kind=0;
    if(code==0x35||arrange_tempo_open){int owned=arrange_tempo_button(code,shifted);if(owned>=0)return owned;}
    if((code==0x28&&(arrange_levels_owned&1u))||(code==0x4b&&(arrange_levels_owned&2u)))return 1; /* repeated Down keeps its original owner */
    arrange_tick();if(!atomic_load(&arrangement_active))return 1;
    if(arrange_inline_editor&&arrange_menu==19&&audio_edit_tab==AUDIO_POSITION_TAB&&code==B3&&shifted){
        if(audio_preview_active||audio_pending_action){audio_editor_feedback("Stop audition before Combine",2);return 1;}
        if(audio_editor_apply()){
            arrange_join_open();
            if(arrange_menu==20)arrange_inline_editor=0;
            else audio_editor_feedback(toast,2);
        }
        repaint(screen);return 1;
    }
    if(audio_editor_button(code,shifted))return 1;
    if(arrange_join_button(code))return 1;
    if(arrange_overlap_button(code,shifted))return 1;
    pt_expect_epoch(arrange_epoch);
    #ifdef MPC_MULTI_INPUT_STAGE4
    if(atomic_load(&arrange_source_picking)){
     if(code==B1||code==0x51){atomic_store(&arrange_source_picking,0);if(code==B1){repaint(screen);return 1;}}
     else if(code==B3||code==0x6f){arrange_source_picker_apply();return 1;}
     else if(code==0x23)return 0;
     else return 1;
    }
    if(shifted&&(code==0x28||code==0x4b)&&atomic_load(&arrange_performance_input)&&sample_record_ui_pads_source()&&!atomic_load(&arrangement_editor)){
     if(atomic_load(&arrange_midi_phase)||arrange_record_take){say("Finish the take before changing its source");return 1;}
     arrange_source_mode=code==0x28?1:8;unsigned pad=0;if(!arrange_last_pad_selected(&pad)&&note_native_pad_index)note_native_pad_index(&pad);arrange_source_pad=pad;
     arrange_track_focus=0;atomic_store(&arrange_source_picking,1);repaint(screen);return 1;
    }
#endif
    if(arrange_own&&(code==0x50||code==0x53)
#ifdef MPC_MULTI_INPUT_STAGE4
       &&code!=0x50
#endif
       ){say("Stop playback before audio recording");return 1;}
    if(arrange_own&&code==0x51){arrange_restart_at=0;arrange_transport_stop(0);repaint(screen);return 1;}

#ifdef MPC_MULTI_INPUT_STAGE4
    /* The full recorder covers the timeline. Do not edit the selected clip underneath. */
    if(!arrange_menu&&!arrange_tempo_open&&!atomic_load(&arrangement_editor)&&
       sample_record_ui_arranging()&&!sample_record_ui_minimized()){
        if(code==0x09)return 1;
        if(sample_record_ui_owns(2,code)){
            if(code==B1&&!shifted&&(rear_native_busy()||atomic_load(&arrange_midi_phase)==2))say("Recording: Stop finishes first");
            else sample_record_ui_button_at(code,1,(unsigned)shifted);
            repaint(screen);return 1;
        }
    }
#endif
    if(code==0x09&&arrange_auto_erase_held)return 1;
    arrange_auto_selection_validate();
    if(!arrange_menu&&!arrange_track_focus&&!atomic_load(&arrangement_editor)&&
       arrange_auto_item_count&&(arrange_multi_count||arrange_auto_item_count>1||(!arrange_auto_selected&&!arrange_auto_single))&&
       (code==0x09||code==0x0b||code==0x4b||code==0x2b||code==B2||code==B3)){
        say("Select one automation item to edit");repaint(screen);return 1;
    }
    if(code==B2&&!shifted){
        struct pt_arr_clip clip={0};
        if(arrange_inline_target(&clip)){
            if(arrange_auto_selected){arrange_auto_lane=arrange_auto_selected-1;arrange_auto_open();repaint(screen);}
            else arrange_inline_open(&clip);
            return 1;
        }
    }
    if(arrange_auto_selected&&!arrange_menu&&!arrange_editing&&!arrange_loop_edit&&!atomic_load(&arrangement_editor)){
        if(code==0x6f){
            if(arrange_track_focus){
                if(shifted)arrange_curve_timeline_button(code,shifted);
                else{arrange_auto_lane=arrange_auto_selected-1;arrange_auto_open();}
                repaint(screen);return 1;
            }
            if(!shifted){arrange_data_begin();return 1;}
            if(arrange_shift_click_held)return 1;
            arrange_shift_click_held=1;
            arrange_auto_selection_validate();
            struct arrange_auto_item item;
            if(!arrange_auto_item_at_cursor(&item))return 1;
            unsigned i=arrange_auto_item_find(item);
            {
                int range_finish=!item.kind&&arrange_curve_timeline_lane==item.lane+1&&
                    arrange_curve_timeline.extending&&arrange_curve_timeline.other!=arrange_curve_timeline.anchor;
                if(range_finish&&!arrange_multi_count&&!arrange_selected&&arrange_auto_item_count==1){
                    arrange_auto_selection_clear();arrange_curve_timeline_button(code,shifted);
                }else{
                    if(arrange_selected){arrange_multi[arrange_multi_count++]=arrange_selected;arrange_selected=0;}
                    if(i<arrange_auto_item_count){memmove(arrange_auto_items+i,arrange_auto_items+i+1,
                        (--arrange_auto_item_count-i)*sizeof *arrange_auto_items);arrange_curve_timeline.extending=0;}
                    else if(arrange_auto_item_count<512){arrange_auto_items[arrange_auto_item_count++]=item;
                        if(!item.kind&&!arrange_multi_count&&arrange_auto_item_count==1)arrange_curve_timeline_button(code,shifted);}
                    arrange_auto_single=0;arrange_auto_selection_receipt=pt_serial();
                }
            }
            repaint(screen);return 1;
        }
        if(arrange_track_focus&&code==0x09){
            if(!shifted)arrange_curve_track_erase();
            repaint(screen);return 1;
        }
        if(arrange_track_focus&&code==0x0b){
            if(!shifted&&!arrange_track_moving)arrange_row_move_begin();
            return 1;
        }
        if(code==0x2b&&!arrange_track_focus){
            arrange_curve_timeline_button(code,shifted);
            arrange_tick();repaint(screen);return 1;
        }
        if(code==0x2b){
            uint64_t receipt=pt_serial();
            if(pt_arr_auto_toggle_mute&&pt_arr_auto_toggle_mute(arrange_auto_selected-1)){
                if(arrange_own_receipt==receipt)arrange_own_receipt=receipt+1;
                say(pt_arr_auto_muted_lanes&&(pt_arr_auto_muted_lanes()&(UINT32_C(1)<<(arrange_auto_selected-1)))?
                    "Automation muted":"Automation unmuted");
            }else say("Automation mute unavailable");
            repaint(screen);return 1;
        }
        if(code==0x09||code==0x0b||code==0x4b||(code==B2&&shifted)){
            if(code==0x09)arrange_auto_erase_held=1;
            arrange_curve_timeline_button(code,shifted);
            arrange_tick();repaint(screen);return 1;
        }
        if(code==B3&&shifted){
            arrange_auto_lane=arrange_auto_selected-1;
            arrange_lfo_open(arrange_auto_lane);repaint(screen);return 1;
        }
        if((code==0x49&&!shifted)||(code==B2&&arrange_track_focus)){
            say("DATA: edit curve / select a track for track actions");repaint(screen);return 1;
        }
    }
    if(!atomic_load(&arrangement_editor)&&arrange_track_switch(code,shifted))return 1;
#ifdef MPC_MULTI_INPUT_STAGE4
    /* Pads use the real native 16 Levels toggle, including its paired Up.
     * The recorder must not consume this as an unrelated modal button. */
    if((code==0x28||code==0x4b)&&arrange_performance_layout(code)&&!atomic_load(&arrangement_editor)&&!arrange_menu&&!arrange_editing){
        unsigned bit=code==0x28?1u:2u;if(arrange_levels_owned&bit)return 1;
        unsigned source=128,requested=code==0x28?1u:8u;
        if(sample_record_ui_pad_layout_mode()!=requested&&arrange_last_pad_selected(&source)&&
           (!note_native_performance_source||!note_native_performance_source((int)source))){say("Choose a loaded sample pad");return 1;}
        arrange_track_focus=arrange_loop_edit=0;sample_record_ui_performance_show();arrange_levels_owned|=bit;
        int ok=code==0x28?(music_lighting_levels_tune_toggle&&music_lighting_levels_tune_toggle()):(music_lighting_chop_toggle&&music_lighting_chop_toggle());
        if(!ok)say("Sample layout unavailable: select a sample first");
        else{if(phone_native_levels_changed)phone_native_levels_changed();sample_record_ui_performance_refresh();}
        repaint(screen);return 1;
    }
#endif
    if(atomic_load(&arrange_repeat_buttons)&button_bit(code)){
        if(song_ui_arrange_repeat_enabled()&&code>=B1&&code<=B3)am_repeat_toolbar_pick(code-B1,shifted);
        repaint(screen);return 1;
    }
    if(code==0x0b&&song_ui_arrange_repeat_enabled()){atomic_store(&arrange_repeat_down,1);repaint(screen);return 1;}
    if(code==B1&&arrange_focus_button)return 1;
    if(code==B1&&!shifted&&!arrange_menu&&!arrange_editing&&!arrange_loop_edit&&!atomic_load(&arrangement_editor)
#ifdef MPC_MULTI_INPUT_STAGE4
       &&(!sample_record_ui_arranging()||sample_record_ui_minimized())
#endif
    ){
        arrange_focus_button=1;arrange_ss_held=arrange_nr_multi=0;
        arrange_track_focus^=1u;
        arrange_auto_selection_clear();arrange_selected=0;arrange_range=arrange_multi_count=arrange_data_held=0;
        say(arrange_track_focus?"Tracks: DATA selects / K1 Level / K2 Pan / K3 Out":"Blocks: DATA moves time");repaint(screen);return 1;
    }
    if(arrange_menu==18){
#ifdef MPC_MULTI_INPUT_STAGE4
        if(code==B1||code==B2||code==0x51){
            arrange_arm_setup=0;arrange_source_apply=0;arrange_menu=0;
            if(code==B2){
                if(!sample_record_ui_arranging())arrange_record_open();
                if(sample_record_ui_arranging())sample_record_ui_minimize(0);
            }
        }else if(code==B3||code==0x6f||(code==0x49&&shifted)){
            if(arrange_source_pick==ARRANGE_SOURCE_AUTOMATION){
                arrange_arm_setup=0;arrange_source_apply=0;arrange_menu=0;
                return arrange_automation_toggle();
            }
            arrange_source_apply=1;arrange_track_record_tick();
        }
#endif
        repaint(screen);return 1;
    }
    if(arrange_menu==17){
        if(code==B1||code==B2)arrange_menu=1;
        else if(code==B3||code==0x6f){
            if(pt_epoch()!=arrange_length_epoch||pt_serial()!=arrange_length_receipt){say("Song changed: reopen Length");repaint(screen);return 1;}
            struct pt_arrangement current;if(pt_arr_info(&current)&&current.length==arrange_length_draft)say("Song length unchanged");
            else if(pt_arr_length(arrange_length_draft)){arrange_length_receipt=pt_serial();arrange_tick();say("Song length saved; continue editing or B1 Back");}else say(pt_error());
        }
        repaint(screen);return 1;
    }
    if(arrange_menu>=11&&arrange_menu<=16&&arrange_library_button(code,shifted)){repaint(screen);return 1;}
    if(arrange_loop_edit){
        if(code==B1)arrange_loop_edit=0;
        else if(code==B2)arrange_selection_loop_bounds(&arrange_loop_draft_start,&arrange_loop_draft_end);
        else if(code==B3){arrange_loop_start=arrange_loop_draft_start;arrange_loop_end=arrange_loop_draft_end;arrange_loop_explicit=arrange_loop=1;arrange_loop_edit=0;say("Loop range saved; Play uses these bounds");}
        else if(code==0x6f)arrange_loop_focus^=1u;
        if(arrange_loop_edit){arrange_loop_follow();}
        repaint(screen);return 1;
    }
    if(code==0x4a&&shifted&&!atomic_load(&arrangement_editor)&&!arrange_menu&&!arrange_editing){
        if(arrange_play_state
#ifdef MPC_MULTI_INPUT_STAGE4
           ||rear_native_busy()||atomic_load(&arrange_midi_phase)
#endif
        ){say("Stop playback and recording before editing Loop");return 1;}
        arrange_loop_bounds(&arrange_loop_draft_start,&arrange_loop_draft_end);arrange_loop_focus=0;arrange_loop_edit=1;
#ifdef MPC_MULTI_INPUT_STAGE4
        if(sample_record_ui_arranging())sample_record_ui_minimize(1);
#endif
        say("Loop bounds: K1 Start / K3 End / B3 Apply");arrange_loop_follow();repaint(screen);return 1;
    }
    if(code==0x52&&arrange_menu!=7&&!arrange_play_state&&now_ms()>=arrange_play_forward_until){
        if(arrange_switch_kind==ARRANGE_SWITCH_TO_ARRANGE)return 1;
        const unsigned native=step_native_transport_state?step_native_transport_state():0;
        if(native&4u){say("Finish Seq recording before Arrange Play");repaint(screen);return 1;}
        if(native&1u){
            if(!phone_native_transport_stop&&!phone_native_inject_button){
                say("Stop Seq before Arrange Play");repaint(screen);return 1;
            }
            arrange_switch_kind=ARRANGE_SWITCH_TO_ARRANGE;arrange_switch_shift=!!shifted;
            arrange_switch_epoch=arrange_epoch;arrange_switch_deadline=now_ms()+3000;
            arrange_switch_from=arrange_cursor;atomic_store(&arrange_transport_claim,1);
            if(phone_native_transport_stop)phone_native_transport_stop();
            else{phone_native_inject_button(0x51,1);phone_native_inject_button(0x51,0);}
            say("Switching from Seq to Arrange");repaint(screen);return 1;
        }
    }
    /* Inside the open roll, Sample Rec means cursor Write. Seq Rec keeps
     * the Arrange recorder below and first clears cursor Write ownership. */
    if(atomic_load(&arrangement_editor)&&step_pattern_button){
        if(code==0x49){step_pattern_button(code,1,shifted);repaint(screen);return 1;}
        if(code==0x50)step_pattern_button(code,1,shifted);
    }
#ifdef MPC_MULTI_INPUT_STAGE4
    /* Workspace Sample Rec only prepares rows; Shift opens settings without
     * changing a running take. Seq Rec initializes the hidden recorder and the
     * same press below arms/punches it, without exposing a settings pane. */
    if(code==0x49){
        if(!shifted){
            if(!arrange_menu&&!arrange_editing&&
               (!sample_record_ui_arranging()||sample_record_ui_minimized())&&
               !rear_native_busy()&&!atomic_load(&arrange_midi_phase))return arrange_track_record_button(0);
            return 1;
        }
        if(sample_record_ui_arranging()&&!sample_record_ui_minimized()){
            sample_record_ui_minimize(1);arrange_track_record_tick();repaint(screen);return 1;
        }
        if(!arrange_menu&&!arrange_editing&&
           !rear_native_busy()&&!atomic_load(&arrange_midi_phase)){
            struct pt_arr_track t;
            if(!arrange_auto_selected&&pt_arr_track_at((unsigned)arrange_row,&t))return arrange_track_record_button(1);
            arrange_arm_setup=0;arrange_source_apply=0;arrange_source_pick=ARRANGE_SOURCE_AUTOMATION;
            arrange_menu=18;repaint(screen);return 1;
        }
        if(!sample_record_ui_arranging())arrange_record_open();
        if(sample_record_ui_arranging()){sample_record_ui_minimize(0);repaint(screen);}
        return 1;
    }
    if(code==0x50&&atomic_load(&arrangement_editor)&&!atomic_load(&arrange_midi_phase)){
     struct pt_arr_clip clip;struct pt_track_instrument instrument;
     if(!pt_arr_clip_by_id(arrange_editor_clip,&clip)||clip.audio||!pt_arr_clip_instrument(clip.id,&instrument)){say("Open a MIDI block to record notes");return 1;}
     arrange_selected=clip.id;
     if(!arrange_track_record_set(clip.track,instrument.synth?2:1)){repaint(screen);return 1;}
     sample_record_ui_midi_overdub();
    }
    if(code==0x50&&!sample_record_ui_arranging())arrange_record_open();
    if(sample_record_ui_arranging()&&(!atomic_load(&arrangement_editor)||code==0x50||(code==0x52&&sample_record_ui_armed()))){
        if((code==0x50||(code==0x52&&sample_record_ui_armed()))&&(arrange_arm_owned||arrange_arm_setup)&&!arrange_record_take&&!atomic_load(&arrange_midi_phase)&&!arrange_midi_audio){
            if(!arrange_track_record_prepare()){repaint(screen);return 1;}
        }
        if(arrange_audio_loop&&shifted&&(code==MINUS||code==PLUS)){
            if(code==PLUS)say("Finish audio recording before Redo");
            else if(arrange_audio_loop_commits&&pt_serial()==arrange_audio_loop_receipt&&pt_history(-1)){--arrange_audio_loop_commits;arrange_audio_loop_receipt=pt_serial();arrange_live_retry_after=arrange_live_failed_serial=0;say("Last audio pass undone; earlier tracks kept");}
            else say("No saved audio pass to undo");
            repaint(screen);return 1;}
        if(arrange_midi_mode==3&&atomic_load(&arrange_midi_phase)&&shifted&&(code==MINUS||code==PLUS)){if(code==MINUS)arrange_loop_undo();else say("Redo is available after finishing the loop take");repaint(screen);return 1;}
        int busy_rec=rear_native_busy()||atomic_load(&arrange_midi_phase)==2;
        if(code==0x51&&record_count_in_active&&record_count_in_active()){
            record_count_in_cancel();if(atomic_load(&arrange_midi_phase))arrange_midi_finish();
            if(arrange_record_take){sample_record_native_cancel();arrange_record_take=0;}
            if(arrange_play_state==1||arrange_play_state==4)arrange_transport_stop(0);
            sample_record_ui_arm(0);say("Count-in cancelled");repaint(screen);return 1;
        }

        if(sample_record_ui_midi_requested()){
            unsigned phase=atomic_load(&arrange_midi_phase);
            if(code==0x50){
                if(phase)arrange_midi_finish();
                else if(arrange_play_state==2)arrange_midi_start(-1);
                else if(!arrange_play_state){
                    if(sample_record_ui_armed()){sample_record_ui_arm(0);say("MIDI recording disarmed");}
                    else if(arrange_track_record_synth_arm()){
                        sample_record_ui_arm(1);
                        if(sample_record_ui_armed()){char label[64];arrange_track_record_synth_armed_label(label,sizeof label);say(label);}
                    }
                }
                repaint(screen);return 1;
            }
            if(code==0x51&&phase){arrange_midi_finish();sample_record_ui_arm(0);repaint(screen);return 1;}
            if(code==0x52&&!(now_ms()<arrange_play_forward_until)&&!arrange_play_state&&sample_record_ui_armed()){
                arrange_midi_start(shifted?arrange_cursor:0);repaint(screen);return 1;
            }
            if(code==0x52&&phase&&!(now_ms()<arrange_play_forward_until)){say("MIDI take: Stop saves notes");return 1;}
        }
        /* Seq Rec: end the take / punch in while playing / arm-disarm. Stop: end the take or disarm. */
        if(code==0x50){
            if(busy_rec&&arrange_record_take){arrange_record_stop_capture();}
            else if(busy_rec)say("Finish other recording first");
            else if(arrange_play_state==2){{arrange_record_start_at=-1;
                {int64_t now_at=arrange_play_from;if(arrange_transport_backend.clock){unsigned run=0;now_at+=arrange_transport_clock(NULL,&run);}arrange_record_retarget(now_at);}
                if(sample_record_ui_start_take())say("Recording");else say(sample_record_ui_notice()[0]?sample_record_ui_notice():"Recorder not ready");}}
            else if(!arrange_play_state){sample_record_ui_arm(!sample_record_ui_armed());say(sample_record_ui_armed()?"Armed: Play / Shift+Play records":"Recording disarmed");}
            repaint(screen);return 1;}
        if(code==0x51&&busy_rec&&arrange_record_take){arrange_record_stop_capture();if(arrange_play_state)arrange_transport_stop(1);repaint(screen);return 1;}
        if(code==0x51&&!arrange_play_state&&sample_record_ui_armed()){sample_record_ui_arm(0);say("Recording disarmed");repaint(screen);return 1;}
        if(code==0x52&&!(now_ms()<arrange_play_forward_until)&&!arrange_play_state&&sample_record_ui_armed()&&!busy_rec){
            struct pt_arrangement a;arrange_record_start_at=shifted?arrange_cursor:0;
            if(pt_arr_info(&a)&&arrange_record_start_at>=a.length)say("Cursor is past the song end");
            else if((arrange_record_retarget(arrange_record_start_at),sample_record_ui_start_take())){sample_record_ui_arm(0);say("Recording");}
            else say(sample_record_ui_notice()[0]?sample_record_ui_notice():"Recorder not ready");
            arrange_record_start_at=-1;repaint(screen);return 1;}
        if(code==0x52&&busy_rec&&!(now_ms()<arrange_play_forward_until)){say("Recording: Stop or Seq Rec ends the take");return 1;}
        if(sample_record_ui_minimized()&&arrange_menu!=9&&arrange_menu!=10&&arrange_menu<11){
            if(code==B2&&!shifted&&!arrange_track_focus&&!arrange_menu&&!arrange_editing){arrange_follow^=1;say(arrange_follow?"Follow playhead on":"Follow playhead off");repaint(screen);return 1;}
            if(code==B1&&shifted){if(busy_rec){say("Stop recording before Export");repaint(screen);return 1;}sample_record_arrange_close_keep();}
            if(busy_rec&&!(code==0x52&&now_ms()<arrange_play_forward_until)&&code!=0x51&&!((code==PLUS||code==MINUS)&&!shifted)){say("Shift+Sample Rec: settings / Stop finishes");return 1;}
        }else if(code!=0x52&&code!=0x51){
            if(code==B1&&!shifted&&busy_rec){say("Recording: Stop finishes first");return 1;}
            if(sample_record_ui_button_at(code,1,(unsigned)shifted)){repaint(screen);return 1;}
            return 1;}
    }
#endif
    int in_editor=atomic_load(&arrangement_editor);
    /* Injected Shift -/+ for a Seq block: the native Undo/Redo owns that edit. */
    if((code==MINUS||code==PLUS)&&now_ms()<arrange_undo_forward_until){arrange_forwarded|=code==MINUS?4u:8u;arrange_resync_at=now_ms()+250;return 0;}
    if(in_editor&&shifted&&(code==MINUS||code==PLUS)&&phone_native_inject_button){struct pt_arr_clip c;int i;
        if(arrange_clip(arrange_editor_clip,&c)&&(i=pt_pattern_index(c.pattern))>=0&&pt_link_seq((unsigned)i)>=0){
            arrange_undo_forward_until=now_ms()+400;phone_native_inject_button(code,1);phone_native_inject_button(code,0);
            say(code==MINUS?"Undo (sequence)":"Redo (sequence)");return 1;}}
    if(code==0x4a&&!shifted){
#ifdef MPC_MULTI_INPUT_STAGE4
 if((arrange_midi_mode==3&&atomic_load(&arrange_midi_phase))||arrange_audio_loop){say("Finish loop recording before changing Loop");return 1;}
#endif
 int*l=in_editor?&arrange_roll_loop:&arrange_loop;*l=!*l;
        say(*l?(in_editor?"Block loop on: Play loops this block":"Loop on: range / selection / block / song"):"Loop off");
        if(arrange_play_state)say(*l?"Loop applies from the next Play":"Loop off from the next Play");
        repaint(screen);return 1;}
    if(in_editor&&code!=0x52&&code!=0x51){step_pattern_button(code,1,shifted);arrange_tick();repaint(screen);return 1;}
    if(arrange_menu==10&&code==0x6f){arrange_synth_edit^=1u;repaint(screen);return 1;}
    if(arrange_menu==7){ /* rename: the Mod text input (pads multi-tap, DATA cursor / letter) */
        if(code==B1){int exporting=arrange_name_kind==4;arrange_name_end();say(exporting?"Export cancelled":"Name entry cancelled");}
        else if(code==B3)arrange_name_save();
        else if((code==0x09||code==B2)&&shifted){phone_move(&arrange_name,(int)arrange_name.length);while(arrange_name.length&&phone_delete(&arrange_name,0));}
        else if(code==0x09||code==B2)phone_delete(&arrange_name,!arrange_name.enabled&&arrange_name.cursor<arrange_name.length);
        else if(code==0x6f||code==PLUS)phone_move(&arrange_name,1);
        else if(code==MINUS)phone_move(&arrange_name,-1);
        repaint(screen);return 1;}
    if(code==B1&&shifted&&!arrange_menu&&!arrange_editing){
        if(arrange_export_begin()){arrange_close();atomic_store(&export_choice,0u);atomic_store(&export_menu_active,1u);say("Export the arrangement: choose");}
        repaint(screen);return 1;}
    if(code==B3&&shifted&&!arrange_editing&&!arrange_menu&&!arrange_track_focus&&arrange_audio_group()){
        arrange_join_open();repaint(screen);return 1;
    }
    if(code==B3&&shifted&&!arrange_editing&&!arrange_menu){ /* Shift+B3: New block (range: empty pattern over it) */
        arrange_data_held=0;if(arrange_range)arrange_new_pattern();else{arrange_new_open();if(!arrange_new_count){arrange_menu=0;arrange_new_pattern();}}
        repaint(screen);return 1;}
    if(code==0x52&&now_ms()<arrange_play_forward_until){arrange_forwarded|=1u;return 0;} /* our injected Play goes to the stock Song */
    if(code==0x52){
        int64_t start=shifted?arrange_cursor:0;
        if(in_editor&&shifted){
            extern int step_pattern_play_cursor(int64_t*) __attribute__((weak));
            if(!step_pattern_play_cursor||!step_pattern_play_cursor(&start)){say("Cursor is outside this block");return 1;}
        }
        struct pt_arrangement resume_song;if(pt_arr_info(&resume_song)&&start>=resume_song.length)start=0;
        if(arrange_play_state){unsigned tr=arrange_transport_state();
            if((tr&3u)!=3u&&arrange_play_state!=1&&arrange_play_state!=4){report("ARRANGE_PLAY stale state cleared");arrange_transport_stop(0);}}
        if(arrange_own&&arrange_play_state==2){arrange_restart_from=start;arrange_restart_cursor=shifted;arrange_restart_own=1;arrange_restart_at=now_ms()+1;arrange_restart_deadline=now_ms()+3000;arrange_transport_stop(0);}
        else if(arrange_play_state==2&&phone_native_inject_button){arrange_restart_from=start;arrange_restart_cursor=shifted;arrange_restart_at=now_ms()+100;arrange_restart_deadline=now_ms()+3000;
            arrange_play_state=3;arrange_play_deadline=now_ms()+2000;phone_native_inject_button(0x51,1);phone_native_inject_button(0x51,0);say(shifted?"Play from cursor":"Play from start");}
        else if(arrange_play_state)say("Arrange is starting");
        else{arrange_cursor_request=shifted;arrange_transport_play(start);}
        repaint(screen);return 1;}
    if(code==0x51&&(arrange_play_state==1||arrange_play_state==4)){arrange_transport_stop(0);say("Arrange playback cancelled");repaint(screen);return 1;}
    if(code==0x51&&arrange_play_state==2){arrange_restart_at=0;arrange_play_state=3;arrange_play_deadline=now_ms()+2000;arrange_forwarded|=2u;return 0;} /* stock Stop, restore when stopped */
    if(code==0x51){arrange_forwarded|=2u;return 0;} /* second Stop: stock (stops every sound); also our injected Stop */
    if(code==0x50){
#ifndef MPC_MULTI_INPUT_STAGE4
        say("Arrange record not connected yet");
#endif
        return 1;}
    if((code==PLUS||code==MINUS)&&shifted){arrange_editing=0;arrange_result(pt_history(code==MINUS?-1:1));return 1;}
    if(code==B1){if(arrange_editing){arrange_editing=0;arrange_row=arrange_edit_row;arrange_cursor=arrange_edit_cursor;arrange_left=arrange_edit_left;say("Block edit cancelled");}else if(arrange_menu)arrange_menu=0;else if(arrange_selected||arrange_range||arrange_multi_count){arrange_selected=0;arrange_range=0;arrange_multi_count=0;}else{say("Song / Arrange");}arrange_data_held=0;repaint(screen);return 1;}
    if(arrange_editing){if(code==B3){
        if(arrange_edit_length&&arrange_length_conflict){say("MIDI overlap: move the block or Cancel");repaint(screen);return 1;}
        struct pt_arr_clip original;
        if(arrange_clip(arrange_draft.id,&original)&&original.track==arrange_draft.track&&original.start==arrange_draft.start&&original.length==arrange_draft.length&&original.offset==arrange_draft.offset){arrange_editing=0;say("Block unchanged");repaint(screen);return 1;}
        int ok=arrange_draft.audio?pt_arr_edit_audio_clip(arrange_draft.id,arrange_draft.track,arrange_draft.start,arrange_draft.length,arrange_draft.offset,arrange_edit_revision):pt_arr_edit_clip(arrange_draft.id,arrange_draft.track,arrange_draft.start,arrange_draft.length,arrange_edit_revision);if(ok){arrange_editing=0;arrange_new_length=arrange_draft.length;}arrange_result(ok);}return 1;}
    if(code==0x6f&&arrange_menu){code=B3;shifted=0;} /* encoder click chooses */
    if(arrange_track_focus&&!arrange_menu){
        if(code==0x0b){if(!shifted&&!arrange_track_moving)arrange_row_move_begin();return 1;}
        if(code==0x6f){
            struct pt_arrangement a;if(!pt_arr_info(&a))return 1;unsigned lanes=a.tracks;
#ifdef MPC_MULTI_INPUT_STAGE4
            lanes=arrange_lane_track_count(lanes);
#endif
            if((unsigned)arrange_row>=lanes&&(unsigned)arrange_row<lanes+3){
#ifdef MPC_MULTI_INPUT_STAGE4
                if(arrange_record_take||arrange_midi_audio||atomic_load(&arrange_midi_phase)){say("Finish recording before adding tracks");return 1;}
#endif
                unsigned kind=(unsigned)arrange_row-lanes;arrange_result(arrange_create_track(kind));
            }else repaint(screen);return 1;}
        if(code==0x09){if(!shifted&&!arrange_track_moving&&!arrange_multi_count)arrange_delete_track();repaint(screen);return 1;}
    }
    if(code==0x09){ /* Erase deletes the block; Shift+Erase copies it right after itself */
        struct pt_arr_clip c;if(arrange_menu){repaint(screen);return 1;}
        if(arrange_multi_count){int ok;
            if(shifted){uint64_t id=0;ok=pt_arr_duplicate(arrange_multi,arrange_multi_count,&id);if(ok){struct pt_arr_clip copy;if(arrange_clip(id,&copy)){arrange_cursor=copy.start;arrange_row=arrange_track_index(copy.track);}arrange_multi_count=0;}}
            else{ok=pt_arr_multi(arrange_multi,arrange_multi_count,0,0,2);if(ok)arrange_multi_count=0;}
            arrange_selected=0;arrange_result(ok);return 1;}
        /* Plain Erase never infers a destructive target from the cursor. */
        if(!shifted&&(!arrange_selected||!arrange_clip(arrange_selected,&c))){
            say("Select a block first");repaint(screen);return 1;
        }
        if(shifted&&!arrange_target(&c)){say("No block here");repaint(screen);return 1;}
        if(shifted){uint64_t id=0;int ok=pt_arr_duplicate(&c.id,1,&id);
            if(ok){struct pt_arr_clip copy;arrange_selected=id;if(arrange_clip(id,&copy)){arrange_cursor=copy.start;arrange_row=arrange_track_index(copy.track);}if(arrange_cursor+c.length>arrange_left+arrange_span)arrange_left=arrange_cursor;}
            arrange_result(ok);}
        else{int ok=pt_arr_remove(c.id);if(ok&&arrange_selected==c.id)arrange_selected=0;arrange_result(ok);}
        return 1;
    }
    if(code==0x0b){ /* Note Repeat held: move the selection (DATA time / fader track), release applies */
        if(arrange_ss_held||arrange_nr_multi)return 1;
        arrange_ss_held=1;arrange_nr_multi=0;arrange_nr_dt=0;arrange_nr_drow=0;
        /* A single block uses exactly the group move path; never enter Edit. */
        if(!arrange_multi_count){struct pt_arr_clip c;if(arrange_target(&c)){arrange_multi[0]=c.id;arrange_multi_count=1;arrange_selected=c.id;}}
        if(arrange_multi_count){struct pt_arrangement a;pt_arr_info(&a);arrange_nr_first=-1;arrange_nr_top=1<<30;
            for(unsigned i=0;i<arrange_multi_count;++i){struct pt_arr_clip m;if(!arrange_clip(arrange_multi[i],&m))continue;if(arrange_nr_first<0||m.start<arrange_nr_first)arrange_nr_first=m.start;
                for(unsigned r=0;r<a.tracks;++r){struct pt_arr_track rt;if(pt_arr_track_at(r,&rt)&&rt.id==m.track&&(int)r<arrange_nr_top)arrange_nr_top=(int)r;}}
            arrange_nr_epoch=pt_epoch();arrange_nr_serial=pt_serial();arrange_nr_multi=1;say("Move: DATA time / Fader track, release applies");}
        repaint(screen);return 1;}
    if(code==0x6f&&shifted&&!arrange_menu){
        if(arrange_shift_click_held)return 1;
        arrange_shift_click_held=1;
        struct pt_arr_clip c,pinned;uint64_t previous=arrange_selected;arrange_selected=0;
        /* A picker-selected layer at this cursor is the intended target. */
        struct pt_arr_track hit_row;int pinned_hit=previous&&arrange_clip(previous,&pinned)&&pt_arr_track_at((unsigned)arrange_row,&hit_row)&&pinned.track==hit_row.id&&pinned.start<=arrange_cursor&&pinned.start+pinned.length>arrange_cursor;
        int hit=pinned_hit?(c=pinned,1):arrange_target(&c);
        if(hit){
            arrange_auto_single=0;
            if(!arrange_multi_count&&previous&&previous!=c.id&&arrange_clip(previous,&pinned))arrange_multi[arrange_multi_count++]=previous;
            unsigned i=0;while(i<arrange_multi_count&&arrange_multi[i]!=c.id)++i;
            if(i<arrange_multi_count){memmove(arrange_multi+i,arrange_multi+i+1,(arrange_multi_count-i-1)*sizeof *arrange_multi);--arrange_multi_count;}
            else if(previous!=c.id||arrange_multi_count){if(arrange_multi_count<512)arrange_multi[arrange_multi_count++]=c.id;else say("Selection is full");}
        }else arrange_selected=previous;
        arrange_range=arrange_data_held=arrange_data_moved=0;
        repaint(screen);return 1;}
    if(code==0x6f&&!arrange_menu){arrange_data_begin();return 1;}
    if(code==B2&&!shifted&&!arrange_menu){arrange_follow^=1;say(arrange_follow?"Follow playhead on":"Follow playhead off");repaint(screen);return 1;}
#ifdef MPC_MULTI_INPUT_STAGE4
    if(code==B2&&arrange_menu==9&&sample_record_synth_slots){
        if(arrange_instrument_slots){arrange_instrument_slots=0;arrange_pick=arrange_instrument_prev_pick;}
        else{arrange_instrument_prev_pick=arrange_pick;arrange_instrument_slots=1;arrange_pick=0;}
        repaint(screen);return 1;
    }
#endif
    if(code==B2){if(arrange_menu)arrange_menu=0;else{arrange_range=!arrange_range;arrange_anchor=arrange_cursor;arrange_anchor_row=arrange_row;arrange_selected=0;arrange_multi_count=0;}repaint(screen);return 1;}
    if(code==0x4b){if(!arrange_menu)arrange_cut();repaint(screen);return 1;}
    if(code==0x2b){ /* 5i: Mute mutes / unmutes the selected blocks (or the block under the cursor) */
        if(arrange_menu){repaint(screen);return 1;}
        if(shifted){
#ifdef MPC_MULTI_INPUT_STAGE4
            if(arrange_record_take||arrange_midi_audio||atomic_load(&arrange_midi_phase)){say("Finish recording before changing track Mute");return 1;}
#endif
            uint64_t tracks[32];unsigned count=0;
            for(unsigned i=0;i<arrange_multi_count;++i){struct pt_arr_clip selected;if(!arrange_clip(arrange_multi[i],&selected)){say("Selection changed: select blocks again");return 1;}
                unsigned j=0;while(j<count&&tracks[j]!=selected.track)++j;if(j==count&&count<32)tracks[count++]=selected.track;
            }
            if(!count){struct pt_arr_clip selected;struct pt_arr_track row;
                if(arrange_selected&&arrange_clip(arrange_selected,&selected))tracks[count++]=selected.track;
                else if(pt_arr_track_at((unsigned)arrange_row,&row))tracks[count++]=row.id;
            }
            if(!count){say("Select a track first");return 1;}
            int muted=0,ok=pt_arr_tracks_toggle_mute(tracks,count,&muted);
            if(ok){char message[64];snprintf(message,sizeof message,"%u track%s %s",count,count==1?"":"s",muted?"muted":"unmuted");arrange_tick();say(message);repaint(screen);}else arrange_result(ok);
            return 1;
        }
        uint64_t ids[512];unsigned n=0;struct pt_arr_clip c;
        for(unsigned i=0;i<arrange_multi_count&&n<512;++i)ids[n++]=arrange_multi[i];
        if(!n&&arrange_selected&&arrange_clip(arrange_selected,&c))ids[n++]=c.id;
        if(!n&&arrange_target(&c))ids[n++]=c.id;
        if(!n){say("No block here");repaint(screen);return 1;}
        int any_open=0;for(unsigned i=0;i<n;++i)if(arrange_clip(ids[i],&c)&&!c.muted)any_open=1;
        int ok=pt_arr_clips_mute(ids,n,any_open);
        if(ok){char m[48];snprintf(m,sizeof m,"%u block%s %s",n,n==1?"":"s",any_open?"muted":"unmuted");say(m);repaint(screen);}else arrange_result(ok);
        return 1;}
    if(code==B3){
        if(arrange_menu==1){int rows[ARRANGE_ORDER_COUNT+ARRANGE_GROUP_COUNT],n=arrange_action_rows(rows),keep=arrange_pick;
            if(keep<0||keep>=n){}
            else if(rows[keep]<0){unsigned bit=1u<<(-1-rows[keep]);arrange_groups_open^=bit;
                n=arrange_action_rows(rows);for(int i=0;i<n;++i)if(rows[i]==rows[keep]||(rows[i]<0&&(unsigned)(-1-rows[i])==(unsigned)__builtin_ctz(bit))){arrange_pick=i;break;}}
            else{arrange_pick=rows[keep];arrange_execute();if(arrange_menu==1)arrange_pick=keep;}}
        else if(arrange_menu==2){struct pt_arr_track t;struct pt_entry e;uint64_t id=0;
            if(pt_arr_track_at((unsigned)arrange_row,&t)&&pt_info((unsigned)arrange_pick,&e)){
                int ok=pt_arr_add_clip(t.id,(unsigned)arrange_pick,arrange_cursor,e.length,&id);if(ok){arrange_selected=id;arrange_menu=0;}arrange_result(ok);
            }
        }else if(arrange_menu==3){int ok=pt_arr_remove(arrange_selected);if(ok){arrange_selected=0;arrange_menu=0;}arrange_result(ok);}
        else if(arrange_menu==5){int s=arrange_pending_seq;arrange_menu=0;arrange_pending_seq=-1;if(s>=0)arrange_add_seq_slot(s);}
        else if(arrange_menu==4){if(arrange_pick<arrange_new_count){arrange_menu=0;arrange_add_seq_slot(arrange_new_slots[arrange_pick]);}else{arrange_menu=0;arrange_new_pattern();}}
        else if(arrange_menu==10){
            if(arrange_play_state||(arrange_transport_state()&5u)){say("Stop playback and recording before routing");return 1;}
            if(arrange_instrument_apply(&arrange_synth_draft)){arrange_menu=0;arrange_synth_edit=0;arrange_result(1);}else arrange_result(0);
        }
        else if(arrange_menu==9){
#ifdef MPC_MULTI_INPUT_STAGE4
            if(arrange_instrument_slots){
                if(arrange_play_state||(arrange_transport_state()&5u)){say("Stop playback and recording before routing");return 1;}
                struct arrange_record_synth_choice c=arrange_record_synth_from_slot((unsigned)arrange_pick+1);
                struct pt_track_instrument instrument;
                if(arrange_record_synth_resolve(c,&instrument)!=1){say("No instrument in this Synth slot");return 1;}
                int ok=pt_synth_slots_initialized()?
                    pt_arr_track_synth_output(arrange_instrument_track,(unsigned)arrange_pick+1,arrange_instrument_epoch,arrange_instrument_serial):
                    pt_arr_assign_playback_synth(arrange_instrument_track,arrange_instrument_clip,&instrument,arrange_instrument_epoch,arrange_instrument_serial);
                if(ok)arrange_menu=0;
                arrange_result(ok);return 1;
            }
#endif
            if(arrange_pick==0){
                if(!arrange_instrument_get(&arrange_synth_draft)){say("Track changed");return 1;}
                if(!arrange_synth_draft.synth){memset(&arrange_synth_draft,0,sizeof arrange_synth_draft);arrange_synth_draft.synth=1;arrange_synth_draft.output=(unsigned)arrange_row%8+1;for(unsigned p=0;p<36;++p)arrange_synth_draft.parameters[p]=(unsigned char)(am_synth_instance_param_get?am_synth_instance_param_get(0,p):0);}
                arrange_menu=10;arrange_pick=0;arrange_synth_edit=0;repaint(screen);return 1;
            }
            struct pt_track_instrument value={0};char name[48];int ready=arrange_pick==1||(step_native_arrange_instrument&&step_native_arrange_instrument((unsigned)arrange_pick-2,&value,name,sizeof name));
            if(!ready)say("Instrument unavailable");
            else if(arrange_play_state||(arrange_transport_state()&5u))say("Stop playback and recording before routing");
            else {int ok=arrange_instrument_apply(&value);if(ok)arrange_menu=0;arrange_result(ok);}
        }
        else if(arrange_menu==8){uint64_t ids[512];unsigned n=arrange_multi_count;for(unsigned i=0;i<n;++i)ids[i]=arrange_multi[i];if(!n&&arrange_selected)ids[n++]=arrange_selected;int ok=pt_arr_colours(ids,n,arrange_colours[arrange_pick]);if(ok)arrange_menu=0;arrange_result(ok);}
        else{arrange_menu=1;arrange_pick=0;arrange_data_held=0;} /* DATA selects / second click opens; Shift+DATA toggles membership. */
    }else if(!arrange_menu&&(code==PLUS||code==MINUS)){
#ifdef MPC_MULTI_INPUT_STAGE4
        if(!shifted&&!arrange_data_held&&!arrange_track_focus&&!arrange_editing&&!arrange_auto_selected&&
           !arrange_loop_edit&&!arrange_tempo_open&&rear_ui_keys_octave){
            int keys=sample_record_ui_arranging()&&sample_record_ui_keys_mode();
            if(keys||arrange_sample_keys()){
                unsigned key=code==PLUS?1u:2u;
                if(arrange_octave_held&key)return 1;
                if(rear_ui_keys_octave(keys,arrange_octave_held?0:code==PLUS?1:-1)){
                    arrange_octave_held|=key;repaint(screen);return 1;
                }
            }
        }
#endif
        struct pt_arrangement a;if(!pt_arr_info(&a))return 1;
        unsigned tracks=a.tracks;
#ifdef MPC_MULTI_INPUT_STAGE4
        tracks=arrange_lane_track_count(tracks);
#endif
        if(arrange_track_focus)tracks+=3;
        arrange_select_row(arrange_row_index(tracks)+(code==PLUS?1:-1),tracks);
        if(arrange_data_held){arrange_data_moved=1;arrange_range=1;arrange_selected=0;}
    }
    arrange_tick();repaint(screen);return 1;
}
static int arrange_button(unsigned code,int shifted){
 int result=arrange_button_impl(code,shifted);
#ifdef MPC_MULTI_INPUT_STAGE4
 arrange_track_record_sync();
#endif
 return result;
}
#ifdef MPC_MULTI_INPUT_STAGE4
extern int rear_ui_pad_keys_active(void) __attribute__((weak));
extern int rear_ui_pad_keys_control(unsigned,unsigned,unsigned) __attribute__((weak));
extern int rear_ui_keys_control(unsigned,unsigned,unsigned) __attribute__((weak));
extern void rear_ui_pad_keys_paint(const struct resample_painter*,unsigned) __attribute__((weak));
static int arrange_sample_keys(void){return sample_record_ui_arranging()?(atomic_load(&arrange_performance_input)&&sample_record_ui_pad_keys_mode()):rear_ui_pad_keys_active&&rear_ui_pad_keys_active();}
#endif
static int arrange_control(unsigned cc,unsigned value,int shifted){
 if(arrange_inline_editor&&(arrange_menu==19||(arrange_menu==ARRANGE_AUTO_MENU&&!arrange_lfo.active))&&
    cc==0x14&&shifted&&value<=127){arrange_row_zoom(value);arrange_tick();repaint(screen);return 1;}
 if(arrange_menu==ARRANGE_AUTO_MENU)return arrange_auto_control(cc,value,shifted);
 if(arrange_menu==ARRANGE_AUTO_PICKER)return arrange_auto_picker_control(cc,value);
 if(arrange_menu==ARRANGE_AUTO_TARGETS)return arrange_targets_control(cc,value);
 if(arrange_menu==20)return arrange_render_control(cc,value);
 if(arrange_menu==21)return arrange_overlap_control(cc,value);
 if(audio_editor_control(cc,value,shifted))return 1;
#ifdef MPC_MULTI_INPUT_STAGE4
 if(atomic_load(&arrange_source_picking)){
  int next=(int)arrange_source_pad;
  if(cc==DATA_ENCODER)next+=value>64?(int)value-128:value==64?0:(int)value;
  else if(cc==0x10)next=(int)(value*8/128)*16+next%16;
  else if(cc==0x11)next=next/16*16+(int)(value*16/128);
  if(next<0)next=0;
  if(next>127)next=127;
  arrange_source_pad=(unsigned)next;
  step_native_browser_bank(next/16);repaint(screen);return 1;
 }
#endif

    if(arrange_tempo_control(cc,value,shifted))return 1;
    arrange_tick();if(!atomic_load(&arrangement_active))return 1;
    if(arrange_repeat_visible()){
#ifdef MPC_MULTI_INPUT_STAGE4
        /* Repeat owns the division toolbar; the visible Synth keyboard
         * still owns K1-K3 (including Shift Arp / Pattern). */
        if(cc>=0x10&&cc<=0x12&&sample_record_ui_keys_mode()&&
           rear_ui_keys_control&&rear_ui_keys_control(cc,value,(unsigned)shifted))repaint(screen);
#endif
        return 1;
    }
    if(arrange_nr_multi&&cc!=DATA_ENCODER&&cc!=0x14)return 1;
    if(arrange_loop_edit){struct pt_arrangement a;if(!pt_arr_info(&a))return 1;
        int delta=value>64?(int)value-128:value==64?0:(int)value;


        int64_t step=shifted?1:arrange_grid;
        if(cc==0x11)arrange_grid=arrange_grids[value*5/128];
        else if(cc==0x10){arrange_loop_focus=0;arrange_loop_draft_start=(int64_t)value*((a.length-1)/arrange_grid)/127*arrange_grid;}
        else if(cc==0x12){arrange_loop_focus=1;arrange_loop_draft_end=(1+(int64_t)value*((a.length-1)/arrange_grid)/127)*arrange_grid;}
        else if(cc==DATA_ENCODER){if(arrange_loop_focus)arrange_loop_draft_end+=delta*step;else arrange_loop_draft_start+=delta*step;}
        if(arrange_loop_focus){if(arrange_loop_draft_end<1)arrange_loop_draft_end=1;if(arrange_loop_draft_end>a.length)arrange_loop_draft_end=a.length;if(arrange_loop_draft_start>=arrange_loop_draft_end)arrange_loop_draft_start=arrange_loop_draft_end-1;}
        else{if(arrange_loop_draft_start<0)arrange_loop_draft_start=0;if(arrange_loop_draft_start>=a.length)arrange_loop_draft_start=a.length-1;if(arrange_loop_draft_end<=arrange_loop_draft_start)arrange_loop_draft_end=arrange_loop_draft_start+1;}
        arrange_loop_follow();repaint(screen);return 1;
    }
    if(atomic_load(&arrangement_editor)){step_pattern_control(cc,value,shifted);arrange_tick();return 1;}
#ifdef MPC_MULTI_INPUT_STAGE4
    if(sample_record_ui_arranging()&&!sample_record_ui_minimized()){sample_record_ui_control(cc,value,(unsigned)shifted);repaint(screen);return 1;}
    if(!arrange_auto_selected&&!arrange_track_focus&&!arrange_menu&&!arrange_editing&&arrange_sample_keys()&&rear_ui_pad_keys_control&&rear_ui_pad_keys_control(cc,value,(unsigned)shifted)){repaint(screen);return 1;}
    if(sample_record_ui_arranging()&&!arrange_auto_selected&&!arrange_track_focus&&!arrange_menu&&!arrange_editing&&sample_record_ui_keys_mode()&&rear_ui_keys_control&&rear_ui_keys_control(cc,value,(unsigned)shifted)){repaint(screen);return 1;}
#endif
    struct pt_arrangement a;if(!pt_arr_info(&a))return 1;
    unsigned lane_tracks=a.tracks;
#ifdef MPC_MULTI_INPUT_STAGE4
    lane_tracks=arrange_lane_track_count(lane_tracks);
#endif
    if(arrange_track_focus)lane_tracks+=3;
    int delta=value>64?(int)value-128:value==64?0:(int)value;
    if(arrange_curve_timeline_move.held){
        struct arrange_curve_move *move=&arrange_curve_timeline_move;
        if(cc==DATA_ENCODER)move->offset=arrange_auto_limit(move->offset+(int64_t)delta*(shifted?1:arrange_grid),move->low,move->high);
        repaint(screen);return 1;
    }
    if(cc==DATA_ENCODER&&!arrange_data_held&&arrange_auto_selected&&arrange_curve_timeline.extending&&
       arrange_curve_timeline_lane==arrange_auto_selected&&!arrange_menu){
        arrange_cursor=arrange_auto_limit(arrange_cursor+(int64_t)delta*(shifted?1:arrange_grid),0,a.length-1);
        arrange_curve_timeline.other=arrange_cursor;
        if(arrange_cursor<arrange_left)arrange_left=arrange_cursor;
        if(arrange_cursor>=arrange_left+arrange_span)arrange_left=arrange_cursor-arrange_span+1;
        repaint(screen);return 1;
    }
    if(arrange_menu==18){
#ifdef MPC_MULTI_INPUT_STAGE4
        if(arrange_arm_setup){
            if(cc==DATA_ENCODER)arrange_source_pick=(unsigned)arrange_clamp((int)arrange_source_pick+delta,0,ARRANGE_SOURCE_AUTOMATION);
            else if(cc==K1||cc==0x14)arrange_source_pick=cc==K1?(unsigned)value*ARRANGE_SOURCE_AUTOMATION/127:(unsigned)ui_list_fader(value,ARRANGE_SOURCE_AUTOMATION);
            else if(cc==0x11&&(arrange_source_pick==2||arrange_source_pick==6)){
                unsigned slot=(unsigned)value*(MIXER_SYNTH_SHORTCUTS+1)/128;
                struct arrange_record_synth_choice c=arrange_record_synth_from_slot(slot);
                if(slot&&!c.slot)say("No instrument in this Synth slot");
                else arrange_source_synth_draft[arrange_source_pick==6]=c;
            }
        }
#endif
        repaint(screen);return 1;
    }
    if(arrange_menu==17){
        if(cc==DATA_ENCODER)arrange_length_draft+=(int64_t)delta*3840*(shifted?4:1);
        else if(cc==K1)arrange_length_draft=(1+(int64_t)value*2047/127)*3840;
        if(arrange_length_draft<arrange_length_min)arrange_length_draft=arrange_length_min;
        if(arrange_length_draft>INT64_C(7864320))arrange_length_draft=INT64_C(7864320);
        repaint(screen);return 1;
    }
    if(arrange_track_moving&&(cc==DATA_ENCODER||cc==0x14)){
        int last=(int)a.tracks+__builtin_popcount(arrange_track_move_lanes)-1;
        if(cc==DATA_ENCODER)arrange_track_move_to+=delta;
        else arrange_track_move_to=ui_list_fader(value,last);
        arrange_track_move_to=arrange_clamp(arrange_track_move_to,0,last);
        if(arrange_track_move_to<arrange_top){arrange_top=arrange_track_move_to;}
        if(arrange_track_move_to>=arrange_top+arrange_rows){arrange_top=arrange_track_move_to-arrange_rows+1;}
        {char m[64];snprintf(m,sizeof m,"Move track to position %d: release",arrange_track_move_to+1);say(m);}repaint(screen);return 1;}
    if(arrange_track_focus&&!arrange_menu&&!arrange_editing&&!arrange_track_moving&&(cc==0x10||cc==0x11||cc==0x12)){struct pt_arr_track t;
        if(arrange_auto_selected)return 1;
        if(arrange_row<0||(unsigned)arrange_row>=a.tracks||!pt_arr_track_at((unsigned)arrange_row,&t)){say("Select a track first");repaint(screen);return 1;}
        unsigned out=t.out;int level=t.level,pan=t.pan;
        unsigned column=cc-0x10;uint64_t key=t.id*16u+column;int next=0;
        if(cc==0x10){int position=level<=-600?0:1+(int)llround((level+600)*126./660);
            if(!am_control_takeover_input(arrange_mix_takeover+column,am_control_takeover_mode(base,cc),key,value,position,0,127,&next))return 1;
            level=next?-600+(next-1)*660/126:-600;}
        else if(cc==0x11){int position=(int)llround((pan+50)*127./100);
            if(!am_control_takeover_input(arrange_mix_takeover+column,am_control_takeover_mode(base,cc),key,value,position,0,127,&next))return 1;
            pan=next*100/127-50;if(pan>=-1&&pan<=1){pan=0;}}
        else if(shifted&&pt_synth_slots_initialized()){
            if(arrange_play_state||(arrange_transport_state()&5u)
#ifdef MPC_MULTI_INPUT_STAGE4
               ||sample_record_ui_armed()
#endif
            ){say("Stop / disarm before changing instrument");return 1;}
            if(!am_control_takeover_input(arrange_mix_takeover+column,am_control_takeover_mode(base,cc),key+4,value,(int)t.synth_slot,0,3,&next))return 1;
            if((unsigned)next!=t.synth_slot)arrange_result(pt_arr_track_synth_output(t.id,(unsigned)next,pt_epoch(),pt_serial()));
            repaint(screen);return 1;
        }else{
            int current=out==255?0:(int)out,max=8;
            if(current>max)current=max;
            if(!am_control_takeover_input(arrange_mix_takeover+column,am_control_takeover_mode(base,cc),(key<<2)+t.synth_slot+1024u,value,current,0,max,&next))return 1;
            out=(unsigned)next;}
        level=arrange_clamp(level,-600,60);
        if(cc==0x10&&level>-600){level=level/5*5;}
        if(!pt_arr_track_mix(t.id,out,level,pan))say(pt_error()[0]?pt_error():"Track mix unavailable");
        repaint(screen);return 1;}
    if(arrange_track_focus&&!arrange_menu&&!arrange_editing&&cc==DATA_ENCODER&&!shifted){
        arrange_select_row(arrange_row_index(lane_tracks)+delta,lane_tracks);arrange_tick();repaint(screen);return 1;
    }
    if(arrange_menu==7){
        if(cc==K1){if(arrange_name.enabled!=(value>=64))phone_enable(&arrange_name,value>=64);}
        else if(cc==0x12&&(arrange_name_kind==4||arrange_name_kind==5)){arrange_export_external=value>=64;say(arrange_export_external?"Export to SD":"Export to Internal");}
        else if(cc==DATA_ENCODER&&delta){if(arrange_name.enabled||shifted)phone_move(&arrange_name,delta);else phone_turn_character(&arrange_name,delta);}
        repaint(screen);return 1;}
    if(arrange_menu==10&&(cc==K1||(cc==DATA_ENCODER&&arrange_synth_edit))){
        unsigned max=arrange_pick?am_synth_parameter_max(arrange_synth_parameter((unsigned)arrange_pick)):8;
        int current=arrange_pick?arrange_synth_draft.parameters[arrange_synth_parameter((unsigned)arrange_pick)]:(int)arrange_synth_draft.output;
        unsigned v=cc==K1?(unsigned)value*(max+1)/128:(unsigned)arrange_clamp(current+delta,0,(int)max);if(v>max)v=max;
        if(arrange_pick)arrange_synth_draft.parameters[arrange_synth_parameter((unsigned)arrange_pick)]=(unsigned char)v;else arrange_synth_draft.output=v;
        repaint(screen);return 1;
    }
    if(arrange_editing){
        /* 4 Dec 2026: Shift+DATA is zoom on every Arrange view; it never moves the edited block. */
        if(cc==DATA_ENCODER&&shifted){arrange_zoom_turn(delta,a.length);repaint(screen);return 1;}
        if(cc==DATA_ENCODER){if(arrange_edit_length){
            int64_t limit=INT64_C(960)*128*64-arrange_draft.start;
            if(arrange_draft.audio&&limit>arrange_draft.audio_ticks-arrange_draft.offset)limit=arrange_draft.audio_ticks-arrange_draft.offset;
            arrange_draft.length+=(int64_t)delta*arrange_grid;if(arrange_draft.length<1)arrange_draft.length=1;if(arrange_draft.length>limit)arrange_draft.length=limit;
        }else arrange_draft.start+=(int64_t)delta*arrange_grid;}
        else if(cc==0x10)arrange_draft.start=(int64_t)value*(a.length-arrange_draft.length)/127;
        else if(cc==0x11&&arrange_draft.audio){int64_t last=arrange_draft.audio_ticks-1;arrange_draft.offset=(int64_t)((__int128)value*last/127);if(arrange_draft.length>arrange_draft.audio_ticks-arrange_draft.offset)arrange_draft.length=arrange_draft.audio_ticks-arrange_draft.offset;}
        else if(cc==0x14||cc==0x11){int index=cc==0x14?ui_list_fader(value,(int)a.tracks-1):(int)value*((int)a.tracks-1)/127;struct pt_arr_track row;if(pt_arr_track_at((unsigned)index,&row)){arrange_draft.track=row.id;arrange_row=index;}}
        else if(cc==0x12){int64_t available=a.length-arrange_draft.start;if(arrange_draft.audio&&available>arrange_draft.audio_ticks-arrange_draft.offset)available=arrange_draft.audio_ticks-arrange_draft.offset;int64_t units=available/arrange_grid;arrange_draft.length=units>0?(1+(int64_t)value*(units-1)/127)*arrange_grid:available;}
        if(arrange_draft.start<0)arrange_draft.start=0;
        arrange_length_conflict=0;
        if(arrange_edit_length&&!arrange_draft.audio){int64_t limit=INT64_C(960)*128*64-arrange_draft.start;
            for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip next;if(!pt_arr_clip_at(i,&next)||next.audio||next.id==arrange_draft.id||next.track!=arrange_draft.track)continue;
                if(next.start<=arrange_draft.start&&next.start+next.length>arrange_draft.start)arrange_length_conflict=1;
                else if(next.start>arrange_draft.start&&limit>next.start-arrange_draft.start)limit=next.start-arrange_draft.start;}
            if(arrange_draft.length>limit){arrange_draft.length=limit;say("Length limited by next MIDI block");}
            if(arrange_length_conflict)say("MIDI overlap: move the block or Cancel");
        }
        if(!arrange_edit_length&&arrange_draft.start>a.length-arrange_draft.length)arrange_draft.start=a.length-arrange_draft.length;
        arrange_cursor=arrange_draft.start;arrange_tick();
        if(arrange_cursor<arrange_left)arrange_left=arrange_cursor;
        if(arrange_cursor>arrange_left+arrange_span)arrange_left=arrange_cursor-arrange_span;
        repaint(screen);return 1;
    }
    if(arrange_nr_multi&&(cc==DATA_ENCODER||cc==0x14)){
        if(cc==DATA_ENCODER){arrange_nr_dt+=(int64_t)delta*arrange_grid;if(arrange_nr_first+arrange_nr_dt<0)arrange_nr_dt=-arrange_nr_first;}
        else{int bottom=arrange_nr_top;for(unsigned i=0;i<arrange_multi_count;++i){struct pt_arr_clip c;if(arrange_clip(arrange_multi[i],&c)){int r=arrange_track_index(c.track);if(r>bottom)bottom=r;}}
            arrange_nr_drow=arrange_clamp(ui_list_fader(value,(int)a.tracks-1)-arrange_nr_top,-arrange_nr_top,(int)a.tracks-1-bottom);}
        {char m[80],s[24];arrange_bbt(arrange_nr_first+arrange_nr_dt,s,sizeof s);snprintf(m,sizeof m,"Move to bar %s, %+d tracks: release",s,arrange_nr_drow);say(m);}
        repaint(screen);return 1;}
    if(arrange_ss_held&&!arrange_menu&&(cc==DATA_ENCODER||cc==0x14)){
        if(cc==DATA_ENCODER){arrange_left+=(int64_t)delta*(arrange_span/8>0?arrange_span/8:960);if(arrange_left<0)arrange_left=0;if(arrange_left>a.length-arrange_span)arrange_left=a.length-arrange_span>0?a.length-arrange_span:0;}
        else{
            uint32_t auto_rows=arrange_auto_rows();
            int total=(int)lane_tracks+__builtin_popcount(auto_rows);
            int max=total>arrange_rows?total-arrange_rows:0;
            int relative=arrange_clamp(arrange_row_index(lane_tracks)-arrange_top,0,arrange_rows-1);
            arrange_top=max-(int)value*max/127;
            arrange_select_row(arrange_top+relative,lane_tracks);
        }
        repaint(screen);return 1;}
    if(arrange_data_held&&!arrange_menu&&(cc==DATA_ENCODER||cc==0x14)&&!shifted){arrange_data_moved=1;arrange_range=1;arrange_selected=0;}
    if(arrange_menu>=11){int n=arrange_library_count();if(n){if(cc==DATA_ENCODER)arrange_pick=arrange_clamp(arrange_pick+delta,0,n-1);else if(cc==0x14||cc==K1)arrange_pick=cc==K1?(int)value*(n-1)/127:ui_list_fader(value,n-1);}repaint(screen);return 1;}
    if(arrange_menu){int n=arrange_menu==1?arrange_action_count():arrange_menu==2?(int)pt_count():arrange_menu==4?arrange_new_count+1:arrange_menu==8?ARRANGE_COLOURS:arrange_menu==9?(arrange_instrument_slots?3:130):arrange_menu==10?33:0;
        if(n){if(cc==DATA_ENCODER)arrange_pick=arrange_clamp(arrange_pick+delta,0,n-1);else if(cc==0x14)arrange_pick=ui_list_fader(value,n-1);else if(cc==K1)arrange_pick=(int)value*(n-1)/127;}
    }else if(cc==DATA_ENCODER){
        if(shifted){arrange_zoom_turn(delta,a.length);}
        else if(phone_native_stop_held&&phone_native_stop_held()&&delta){
            if(delta<0){arrange_cursor=0;arrange_left=0;}
            else{int64_t end=0;for(unsigned j=0;j<a.clips;++j){struct pt_arr_clip c;if(pt_arr_clip_at(j,&c)&&c.start+c.length>end)end=c.start+c.length;}
                arrange_cursor=end?end:a.length;if(arrange_cursor>arrange_left+arrange_span)arrange_left=arrange_cursor-arrange_span/2;}}
        else arrange_cursor+=(int64_t)delta*arrange_grid;
    }else if(cc==0x14){if(shifted)arrange_row_zoom(value);else arrange_select_row(ui_list_fader(value,(int)lane_tracks+__builtin_popcount(arrange_auto_rows())-1),lane_tracks);}
    else if(cc==0x10&&shifted)arrange_row_zoom(value);
    else if(cc==0x10){
        uint32_t auto_rows=arrange_auto_rows();
        int total=(int)lane_tracks+__builtin_popcount(auto_rows);
        int max=total>arrange_rows?total-arrange_rows:0;
        int relative=arrange_clamp(arrange_row_index(lane_tracks)-arrange_top,0,arrange_rows-1);
        arrange_top=(int)value*max/127;
        arrange_select_row(arrange_top+relative,lane_tracks);
    }
    else if(cc==0x11)arrange_grid=arrange_grids[value*5/128];
    else if(cc==0x12&&shifted){int64_t span=960;for(unsigned i=0;i<value*12/128&&span<a.length;++i)span*=2;arrange_zoom_to(span,a.length);}
    else if(cc==0x12)arrange_left=(int64_t)value*(a.length>arrange_span?a.length-arrange_span:0)/127;
    arrange_tick();
    if(cc==DATA_ENCODER&&!shifted&&!arrange_menu){if(arrange_cursor<arrange_left)arrange_left=arrange_cursor;if(arrange_cursor>arrange_left+arrange_span)arrange_left=arrange_cursor-arrange_span;}
    repaint(screen);return 1;
}
static int arrange_x(int64_t tick){return 72+(int)((tick-arrange_left)*240/arrange_span);}
#include "arrange_preview.inc"
#ifdef MPC_MULTI_INPUT_STAGE4
/* The take is a UI-owned preview until Stop publishes one Store transaction. */
static void arrange_draw_midi_take(void*g,unsigned lane,int y,int h,int64_t limit){
 if(atomic_load(&arrange_midi_phase)!=2||lane!=arrange_midi_lane||arrange_midi.epoch!=pt_epoch()||arrange_span<=0)return;
 int64_t from=arrange_midi.from,to=arrange_midi.last;if(to<=from)to=from+1;if(to>limit)to=limit;
 if(from>=arrange_left+arrange_span||to<=arrange_left)return;
 int x=from<arrange_left?72:arrange_x(from),end=to>arrange_left+arrange_span?312:arrange_x(to);if(end<=x)end=x+1;
 int bh=h-5;colour(g,0xff542626u);rect(g,x,y+2,end-x,bh);
 colour(g,arrange_midi.fault?0xffffa000u:0xffff5050u);rect(g,x,y+2,end-x,1);rect(g,x,y+bh+1,end-x,1);rect(g,x,y+2,1,bh);rect(g,end-1,y+2,1,bh);
 int top=y+(bh>=24?15:4),height=y+bh-top-1;
 if(height>0){unsigned drawn_notes=0,span=arrange_midi_high>arrange_midi_low?arrange_midi_high-arrange_midi_low:1;
  for(unsigned i=0;i<arrange_midi.count&&drawn_notes<512;++i){
   int64_t at=am_arrange_midi_onset(&arrange_midi,i,limit),duration;memcpy(&duration,arrange_midi.events[i].data+24,8);
   for(unsigned key=0;key<16;++key)if(arrange_midi.held[key]==i+1)duration=arrange_midi.last-arrange_midi.from-arrange_midi.events[i].time;
   if(duration<1)duration=1;
   int64_t tail=at+duration;if(at>=to||tail<=arrange_left)continue;
   int nx=at<arrange_left?x+1:arrange_x(at),ne=tail>=to?end-1:arrange_x(tail);
   if(nx<x+1)nx=x+1;
   if(ne>=end)ne=end-1;
   if(ne<=nx)ne=nx+1;
   if(nx>=end-1)continue;
   int py=top+(int)((arrange_midi_high-arrange_midi_pitch[i])*(unsigned)(height-1)/span);
   colour(g,0xffffc247u);rect(g,nx,py,ne-nx,1);++drawn_notes;
  }
 }
 if(bh>=24&&end-x>38){char label[40];snprintf(label,sizeof label,arrange_midi.fault?"REC error":arrange_midi_mode==3?"LOOP %u":arrange_midi_mode==1?"OVERDUB %u":arrange_midi_mode==2?"REPLACE %u":"REC MIDI %u",arrange_midi.count);colour(g,0xffffffffu);text(g,label,x+2,y+3,end-x-4,12,10);}
}
#endif
static int arrange_bpm(float*bpm){
    int64_t at=arrange_cursor;if(arrange_play_state==2){unsigned run=0;int64_t local=arrange_transport_clock(NULL,&run);if(run&&local>=0)at=arrange_song_tick(local);}else if(arrange_play_state)at=arrange_play_from+arrange_play_offset;
    double value;if(pt_arr_tempo_at(at,&value)){*bpm=(float)value;return 1;}
    if(step_native_selected_tempo){float selected=step_native_selected_tempo();if(selected>=20&&selected<=999){*bpm=selected;return 1;}}
    void*app=FIELD((void*)(base+0x71e3dc8),0,void*);if(!app||FIELD(app,0,uintptr_t)!=base+0x6e07288)return 0;
    void*audio=FIELD(app,0xd8,void*);if(!audio||FIELD(audio,0,uintptr_t)!=base+0x6e0c430)return 0;
    void*core=FIELD(audio,0x148,void*);if(!core||FIELD(core,0,uintptr_t)!=base+0x6e0cf38)return 0;
    void*controller=FIELD(core,0x588,void*);if(!controller||FIELD(controller,0,uintptr_t)!=base+0x6d95318)return 0;
    void*sequencer=FIELD(controller,0x28,void*);if(!sequencer)return 0;
    *bpm=FIELD(sequencer,0xac0,float);return *bpm>=20&&*bpm<=999;
}
/* Bar guides stay visible; subdivisions follow K2 Grid, aligned to song time.
 * Suppress subpixel subdivisions when zoomed out instead of drawing a solid fill. */
static int64_t arrange_grid_step(void){int64_t step=3840;while(arrange_span/step>8)step*=2;return step;}
static void arrange_grid_lines(void*g,int y,int h){
    int64_t step=arrange_grid_step(),fine=arrange_grid;
    if(fine*240<arrange_span*2)fine=0;
    if(fine)for(int64_t t=(arrange_left+fine-1)/fine*fine;t<=arrange_left+arrange_span;t+=fine){if(t%step==0)continue;int x=arrange_x(t);if(x>=72&&x<312){colour(g,0xff222222u);rect(g,x,y,1,h);}}
    for(int64_t t=(arrange_left+step-1)/step*step;t<=arrange_left+arrange_span;t+=step){int x=arrange_x(t);if(x>=72&&x<312){colour(g,0xff3a3a3au);rect(g,x,y,1,h);}}
}
#include "ui_native_controls.inc"
/* Keep the row number visible at every zoom. Only shorten generated names. */
static void arrange_row_title(const char *name,int pixels,char title[32]){
    const char *prefix[]={"Pads MIDI ","Synth ","Audio ","Track ","Synth MIDI "};
    const char *short_name[]={"Pads","Synth","Audio","Track","Synth"};
    for(unsigned i=0;i<sizeof prefix/sizeof *prefix;i++){
        size_t n=strlen(prefix[i]);
        if(!strncmp(name,prefix[i],n)&&name[n]&&strspn(name+n,"0123456789")==strlen(name+n)){
            name=short_name[i];break;
        }
    }
    if(!*name)name="Track";
    size_t bytes=0;
    while(bytes<31&&name[bytes]){
        unsigned char c=(unsigned char)name[bytes];
        int width=c>=128||strchr("MW@%",c)?9:strchr("il. ",c)?3:6;
        if(pixels<width)break;
        pixels-=width;
        do{++bytes;}while(bytes<31&&((unsigned char)name[bytes]&0xc0)==0x80);
    }
    memcpy(title,name,bytes);title[bytes]=0;
}
static void arrange_row_source(const struct pt_arr_track *t,char *s,size_t size){
    unsigned types=0;
    for(unsigned i=0;i<arrange_stack_count&&types!=3;++i)types|=arrange_stack_clips[i].audio?1:2;
    if(t->missing_instrument)snprintf(s,size,"No instrument");
    else if(types==3)snprintf(s,size,"Audio + MIDI");
    else if(types==1)snprintf(s,size,"Audio");
    else if(t->synth_slot)snprintf(s,size,"Synth %u",t->synth_slot);
    else{
        struct pt_track_instrument v={0};
        if(t->id&&pt_arr_instrument(t->id,&v)&&v.synth)snprintf(s,size,"Synth MIDI");
        else if(v.program[0])snprintf(s,size,"Pad %c%02u",'A'+v.pad/16,v.pad%16+1);
        else snprintf(s,size,"%s",types?"MIDI":"Empty");
    }
}
static void arrange_paint(void*g){
    arrange_tick();if(!atomic_load(&arrangement_active))return;
    const int inline_audio=arrange_inline_editor&&arrange_menu==19;
    const int inline_auto=arrange_inline_editor&&arrange_menu==ARRANGE_AUTO_MENU&&!arrange_lfo.active;
    if(arrange_menu==19&&!inline_audio){audio_editor_paint(g);return;}
    const int inline_join=arrange_join_inline();
    const int inline_overlap=arrange_menu==21&&arrange_overlap_inline;
    if(arrange_menu==20&&!inline_join){arrange_join_paint(g);return;}
    if(arrange_menu==21&&!inline_overlap){arrange_overlap_paint(g);return;}
    if(arrange_menu==ARRANGE_AUTO_MENU&&!inline_auto){arrange_auto_paint(g);return;}
    if(inline_auto)arrange_auto_inline_sync();
    if(arrange_menu==ARRANGE_AUTO_PICKER){arrange_auto_picker_paint(g);return;}
    if(arrange_menu==ARRANGE_AUTO_TARGETS){arrange_targets_paint(g);return;}
#ifdef MPC_MULTI_INPUT_STAGE4
    if(atomic_load(&arrange_source_picking)){
     colour(g,0xff000000);rect(g,0,0,320,240);AM_UI_NATIVE_BUTTONS(g);text(g,"Back",0,4,106,25,13);text(g,"Apply",214,4,106,25,13);
     char label[96],name[48]={0};struct pt_track_instrument instrument;
     if(step_native_arrange_instrument)step_native_arrange_instrument(arrange_source_pad,&instrument,name,sizeof name);
     snprintf(label,sizeof label,"%c%02u  %.46s",'A'+arrange_source_pad/16,arrange_source_pad%16+1,name);
     colour(g,0xffffc247);text(g,label,8,42,304,28,17);
     unsigned bank=arrange_source_pad/16;
     for(unsigned i=0;i<16;++i){int x=4+(int)(i%4)*79,y=79+(3-(int)(i/4))*31;snprintf(label,sizeof label,"%c%02u",'A'+bank,i+1);
      colour(g,bank*16+i==arrange_source_pad?0xff805800:0xff202020);rect(g,x,y,76,28);colour(g,0xffffffff);text(g,label,x,y,76,28,14);}
     snprintf(label,sizeof label,"%c",'A'+bank);native_k_cell(g,0,"Bank",label);
     snprintf(label,sizeof label,"%02u",arrange_source_pad%16+1);native_k_cell(g,1,"Pad",label);
     colour(g,AM_UI_HINT);text(g,"DATA: select",215,216,102,19,10);return;
    }
#ifdef MPC_CHORDS
    if(chords_ui_paint&&chords_ui_paint(NULL,g))return;
#endif
    if(sample_record_ui_arranging()&&!sample_record_ui_minimized()){const struct resample_painter painter={g,arrange_record_rect,arrange_record_text};sample_record_ui_paint(&painter);arrange_repeat_paint(g);return;}
#endif
    if(atomic_load(&arrangement_editor)&&step_pattern_paint(g,atomic_load(&export_shift)))return;
    const int menu=inline_auto||inline_audio||inline_join||inline_overlap?0:arrange_menu;
    const uint64_t focus=inline_overlap?arrange_overlap_ids[arrange_overlap_pick]:arrange_selected;
    struct pt_arr_clip preview_clip={0};
    if(inline_audio){
        preview_clip=audio_edit_clip;preview_clip.start=audio_edit_start;
        preview_clip.length=audio_edit_length;preview_clip.offset=audio_edit_offset;
    }
    const int shifted=atomic_load(&export_shift)!=0;
    struct pt_arrangement a;if(!pt_arr_info(&a))return;
    colour(g,0xff000000u);rect(g,0,0,320,240);
    struct pt_arr_clip under;
#ifdef MPC_MULTI_INPUT_STAGE4
    struct sample_record_arrange_preview preview;sample_record_ui_preview(&preview);int mini=sample_record_ui_minimized();unsigned visible_tracks=arrange_lane_track_count(a.tracks);
#else
    unsigned visible_tracks=a.tracks;
#endif
    if(arrange_track_focus)visible_tracks+=3;
    AM_UI_NATIVE_BUTTONS(g);
    if(inline_audio){
        text(g,"< Tab",0,4,106,25,13);
        text(g,"Tab >",107,4,106,25,13);
        text(g,shifted?(audio_edit_tab==AUDIO_POSITION_TAB?"Combine":"Reset tab"):"Back",214,4,106,25,13);
    }else if(inline_join){
        text(g,"Cancel",0,4,106,25,13);
        text(g,arrange_render_busy?"Rendering":"Combine",214,4,106,25,13);
    }else if(inline_overlap){
        text(g,"Cancel",0,4,106,25,13);
        text(g,"Edit",107,4,106,25,13);
        text(g,shifted?"Add / remove":"Select",214,4,106,25,13);
    }else if(inline_auto){
        int lfo=arrange_auto_lfo_index()<arrange_auto_editor.region_count;
        text(g,shifted&&arrange_auto_editor.dirty?"Discard":"Back",0,4,106,25,13);
        text(g,shifted?"Paste":lfo?(arrange_auto_editor.resize?"Cursor":"Length"):"Add point",107,4,106,25,13);
        text(g,"LFO setup",214,4,106,25,13);
    }else{
        const int editing=arrange_editing||arrange_loop_edit;
        const int can_edit_inline=arrange_inline_target(&under);
        const int curve_shift=arrange_auto_selected&&!menu&&!editing&&shifted;
        const int in_tracks=arrange_track_focus&&!menu&&!editing;
        const char *b1=editing||menu==7||menu==13||menu==14?"Cancel":menu?"Back":
            shifted?"Export":arrange_track_focus?"Blocks":"Tracks";
        char track_solo[20]="Solo";
        if(in_tracks){
            struct pt_arr_track t;
            if(shifted)snprintf(track_solo,sizeof track_solo,"Unsolo all");
            else if(pt_arr_track_at((unsigned)arrange_row,&t)&&t.solo)
                snprintf(track_solo,sizeof track_solo,"Solo On");
        }
        const char *b2=curve_shift?"Paste":can_edit_inline&&!shifted?"Edit":
            arrange_track_focus&&arrange_auto_selected&&!menu?"":in_tracks?track_solo:
#ifdef MPC_MULTI_INPUT_STAGE4
            menu==9&&sample_record_synth_slots?(arrange_instrument_slots?"Other":"Synth slots"):
#endif
            menu==18?"Recorder":menu==17?"Back":arrange_loop_edit?"Selection":menu==11?"Actions":menu>=12?"":
            menu==7?(shifted?"Clear":"Delete"):arrange_editing?"":menu?"Close":
            shifted?(arrange_range?"Range On":"Range"):arrange_follow?"Follow On":"Follow Off";
        const char *b3=arrange_loop_edit||menu==17?"Apply":menu==13?"Delete one":
            menu==14?(arrange_library_cleanup_all?"Delete all":"Clean"):menu==16?"Import":
            menu==11?((unsigned)arrange_pick<pt_count()?"Insert copy":(unsigned)arrange_pick==pt_count()?"Browse":"Review"):menu==15&&!arrange_library_file_count?"":menu==7&&(arrange_name_kind==4||arrange_name_kind==5)?"Export":menu==7||menu==10?"Save":
            arrange_editing?"Apply":menu==3||menu==6?"Delete":menu?"Choose":
            curve_shift?"LFO setup":shifted?(!in_tracks&&arrange_audio_group()?"Combine":"New block"):"Actions";
        text(g,b1,0,4,106,25,13);text(g,b2,107,4,106,25,13);
        colour(g,0xffffc247u);text(g,b3,214,4,106,25,13);
    }
    char audio_title[48];
    if(inline_audio)snprintf(audio_title,sizeof audio_title,"Audio / %s",audio_tabs[audio_edit_tab]);
    text_at(g,inline_join?"Audio / Combine":inline_overlap?"Blocks / Layers":inline_audio?audio_title:inline_auto?(arrange_auto_lfo_index()<arrange_auto_editor.region_count?
        "Automation / LFO":"Automation / Curve"):menu==18?"Arrange / Record settings":menu==17?"Arrange / Song length":menu==12?"Library actions":menu==13?"Delete selected pattern":menu==14?(arrange_library_cleanup_all?"Delete all unused":"Clean working patterns"):menu>=11?"Pattern library":menu==1?"Arrange / Actions":menu==2?"Insert pattern":menu==4?"New block":menu==5?"Add sequence":menu==6?"Delete track":menu==10?(arrange_instrument_clip?"Block Synth":"Record source"):menu==9?(arrange_instrument_clip?"Block instrument":"Track instrument"):menu==7?(arrange_name_kind==5?"Save audio sample":arrange_name_kind==4?"Export arrangement":arrange_name_kind==3?"Save block to library":arrange_name_kind==1?"Rename pattern":"Rename track"):a.read_only?"Arrange / read only":"Arrange",6,31,menu?236:170,16,12,0x21);
    if(!menu&&pt_arr_auto_armed&&pt_arr_auto_armed()){
        colour(g,(now_ms()/300)&1u?0xffff4747u:0xff613333u);text(g,"A",124,30,17,14,12);
    }
    if(!menu){ /* 5i: playhead (or cursor) position and tempo in the title row */
        int64_t at=arrange_cursor;if(arrange_play_state==2&&arrange_transport_backend.clock){unsigned run=0;int64_t tick=arrange_transport_clock(NULL,&run);if(run&&a.length>0)at=arrange_song_tick(tick)%a.length;}
        char pos[24],info[48];arrange_bbt(at,pos,sizeof pos);float bpm=0;
        if(arrange_bpm(&bpm))snprintf(info,sizeof info,"%s  %.2f BPM",pos,bpm);else snprintf(info,sizeof info,"%s",pos);
        colour(g,arrange_play_state==2?0xffffffffu:0xffaaaaaau);text_at(g,info,150,31,162,16,12,0x22);}
    if(menu==17){char length[80];
        colour(g,0xffaaaaaau);text(g,"Song length",8,61,304,22,15);
        snprintf(length,sizeof length,"%.2f bars",arrange_length_draft/3840.);colour(g,0xffffc247u);text(g,length,8,94,304,36,26);
        snprintf(length,sizeof length,"Minimum: %lld bars (keeps all blocks)",(long long)((arrange_length_min+3839)/3840));colour(g,0xffaaaaaau);text(g,length,8,141,304,22,12);
    }
    else if(menu==18){
#ifdef MPC_MULTI_INPUT_STAGE4
        unsigned first=arrange_arm_setup?(unsigned)ui_list_first((int)arrange_source_pick,ARRANGE_SOURCE_AUTOMATION+1,6):ARRANGE_SOURCE_AUTOMATION;
        for(unsigned i=first;i<first+6&&i<=ARRANGE_SOURCE_AUTOMATION;++i){
            int y=57+(int)(i-first)*23;AM_UI_NATIVE_ROW(g,6,y,308,22,i==arrange_source_pick,0);
            colour(g,i==arrange_source_pick?0xffffc247u:0xffffffffu);
            const char *label=i==ARRANGE_SOURCE_AUTOMATION?
                (pt_arr_auto_armed&&pt_arr_auto_armed()?"Disarm Arrange automation":"Arm Arrange automation"):arrange_source_names[i];
            if((i==2||i==6)&&arrange_source_pick==i){
                char synth[52],row[75];
                arrange_record_synth_label(arrange_source_synth_draft[i==6],synth,sizeof synth);
                snprintf(row,sizeof row,"%s / K2: %.40s",label,synth);
                text_at(g,row,12,y,296,22,12,0x21);
            }else text_at(g,label,12,y,296,22,12,0x21);
        }
        if(arrange_arm_setup){colour(g,0xffffc247u);rect(g,313,57+(int)arrange_source_pick*130/ARRANGE_SOURCE_AUTOMATION,2,6);}
#endif
    }
    else if(menu>=11){arrange_library_paint(g);}
    else if(menu==7){char view[160];phone_view(&arrange_name,22,view,sizeof view);
        for(unsigned i=0;i<16;++i)atomic_store(&arrange_name_lights[i],phone_light(&arrange_name,i+1)); /* pad letters, as in the Mixer rename */
        colour(g,0xff303030u);rect(g,8,84,304,34);colour(g,0xffffffffu);text_at(g,view,14,84,292,34,18,0x21);
        colour(g,0xffaaaaaau);text(g,arrange_name.enabled?"Pads: letters / 12: Caps / Shift: temporary case":"DATA: letter / Shift+DATA: cursor",8,124,304,20,12);
        text(g,"DATA click or +/- moves the cursor",8,144,304,20,12);}
    else if(menu==3){colour(g,0xffffffffu);text(g,"Delete selected block?",8,93,304,27,18);text(g,"Pattern stays in the library",8,126,304,22,13);}
    else if(menu==5){char m[64];struct pt_arr_track t;
        colour(g,0xffffffffu);snprintf(m,sizeof m,"Add Seq %02d here?",arrange_pending_seq+1);text(g,m,8,86,304,27,18);
        char at[24];arrange_bbt(arrange_cursor,at,sizeof at);snprintf(m,sizeof m,"%d notes, live / bar %s / %.16s",arrange_pending_notes,at,pt_arr_track_at((unsigned)arrange_row,&t)?t.name:"new track");text(g,m,8,118,304,22,13);
        colour(g,0xffffc247u);text(g,"Click or B3: add / B1: cancel / pad: other seq",8,146,304,22,12);}
    else if(menu){int rows[ARRANGE_ORDER_COUNT+ARRANGE_GROUP_COUNT];if(menu==1)arrange_action_rows(rows);
        int n=menu==1?arrange_action_count():menu==4?arrange_new_count+1:menu==8?ARRANGE_COLOURS:menu==9?(arrange_instrument_slots?3:130):menu==10?33:(int)pt_count(),first=ui_list_first(arrange_pick,n,6);
        char position[32];snprintf(position,sizeof position,"%d / %d",n?arrange_pick+1:0,n);colour(g,0xffaaaaaau);text_at(g,position,245,36,67,20,12,0x22);
        for(int i=first;i<n&&i<first+6;++i){char label[80];int indent=0,header=-1;
            if(menu==1){if(rows[i]<0){header=-1-rows[i];snprintf(label,sizeof label,"%s",arrange_group_name[header]);}
                else{const char*t=arrange_order[rows[i]]==25?(arrange_tempo_visible?"Song: hide tempo lane":"Song: show tempo lane"):
                    arrange_order[rows[i]]==31&&pt_arr_auto_armed&&pt_arr_auto_armed()?
                    "Song: automation disarm":arrange_order[rows[i]]==36&&pt_arr_auto_learning&&pt_arr_auto_learning()?
                    "Automation: Cancel plugin learn":arrange_order[rows[i]]==34&&!arrange_auto_visible?"Automation: show automation curves":arrange_actions[arrange_order[rows[i]]],*colon=strchr(t,':');snprintf(label,sizeof label,"%s",colon?colon+2:t);if(label[0]>='a'&&label[0]<='z')label[0]=(char)(label[0]-32);indent=14;}}
            else if(menu==10)arrange_synth_label((unsigned)i,label,sizeof label);
            else if(menu==9){
#ifdef MPC_MULTI_INPUT_STAGE4
                if(arrange_instrument_slots){
                    struct arrange_record_synth_choice c=arrange_record_synth_from_slot((unsigned)i+1);
                    if(c.slot)arrange_record_synth_label(c,label,sizeof label);
                    else snprintf(label,sizeof label,"Synth %u / Empty",(unsigned)i+1);
                }else
#endif
                arrange_instrument_label((unsigned)i,label,sizeof label);
            }
            else if(menu==8)snprintf(label,sizeof label,"%s",arrange_colour_names[i]);
            else if(menu==4){if(i<arrange_new_count)snprintf(label,sizeof label,"Seq %02d%s / %d notes, copy",arrange_new_slots[i]+1,arrange_new_slots[i]==arrange_new_current?" (current)":"",arrange_new_notes[i]);else snprintf(label,sizeof label,"Empty pattern");}
            else{struct pt_entry e;if(!pt_info((unsigned)i,&e))continue;snprintf(label,sizeof label,"%.40s / %lld q",e.name,(long long)(e.length/960));}
            int y=62+(i-first)*22;AM_UI_NATIVE_ROW(g,6,y,302,21,i==arrange_pick,0);
            if(menu==8){uint32_t swatch=arrange_colours[i];colour(g,0xff000000u|(swatch?swatch:0xaaaaaau));rect(g,12,y+5,12,12);
                if(!swatch){colour(g,0xff303030u);rect(g,14,y+7,8,8);}indent=21;}
            colour(g,i==arrange_pick?0xffffc247u:header>=0?0xffffffffu:0xffd0d0d0u);text_at(g,label,11+indent,y,280-indent,22,13,0x21);
            if(header>=0){int open=(arrange_groups_open>>header)&1u;colour(g,0xff888888u);  /* triangle: right = closed, down = open */
                for(int k=0;k<5;++k){if(open)rect(g,293+k,y+8+k,9-2*k,1);else rect(g,295+k,y+6+k,1,9-2*k);}}
        }
        int offset,thumb=ui_list_thumb(first,n,6,132,&offset);colour(g,0xff303030u);rect(g,314,62,2,132);colour(g,0xffffc247u);rect(g,314,62+offset,2,thumb);
    }else{
        int tempo_height=arrange_tempo_visible?36:0;
        int track_top=62+tempo_height,track_height=134-tempo_height;
        int rows[AM_ARRANGE_ROW_LIMIT+3];
        int row_count=(int)arrange_row_list(rows,a.tracks,visible_tracks);
        int row_height=track_height/arrange_rows,extra=0,edit_slot=-1;
        if(inline_audio||inline_auto){
            edit_slot=arrange_row_index(visible_tracks)-arrange_top;
            if(edit_slot>=0&&edit_slot<arrange_rows&&arrange_rows>1){
                row_height=arrange_clamp((track_height-22)/arrange_rows,10,row_height);
                extra=track_height-row_height*arrange_rows;
            }
        }
        int64_t loop_from=0,loop_to=0;
        int show_loop=arrange_visible_loop(&loop_from,&loop_to);
        int loop_x=loop_from<arrange_left?72:arrange_x(loop_from),loop_end=loop_to>arrange_left+arrange_span?312:arrange_x(loop_to);
        int loop_overlap=show_loop&&loop_from<arrange_left+arrange_span&&loop_to>arrange_left&&loop_end>loop_x;
        if(loop_overlap){colour(g,0xff172c36u);rect(g,loop_x,47,loop_end-loop_x,150);}
        if(arrange_tempo_visible)arrange_tempo_lane_paint(g,62,36);
        for(int i=0;i<arrange_rows&&arrange_top+i<row_count;++i){
            int position=arrange_top+i,entry=rows[position];
            unsigned index=(unsigned)entry;
            struct pt_arr_track t;
            int y=track_top+i*row_height+(i>edit_slot?extra:0);
            int h=row_height+(i==edit_slot?extra:0);
            if(entry<0){
                unsigned lane=(unsigned)~entry;
                arrange_auto_lane_paint_for(g,y,h,lane,lane+1==arrange_auto_selected);
                if(arrange_track_moving&&position==arrange_track_move_to){
                    colour(g,0xffffc247u);rect(g,0,y,312,2);rect(g,0,y+h-3,312,2);
                }
                continue;
            }
            if(arrange_track_focus&&index>=visible_tracks-3){int selected=!arrange_auto_selected&&index==(unsigned)arrange_row;
                static const char*const choices[]={"+ Pads MIDI track","+ Synth track","+ Audio track"};
                colour(g,selected?0xff3d3422u:0xff101010u);rect(g,0,y,312,h-1);
                colour(g,selected?0xffffc247u:0xffaaaaaau);text_at(g,choices[index-(visible_tracks-3)],5,y,300,h-1,12,0x21);continue;}

#ifdef MPC_MULTI_INPUT_STAGE4
            if(!arrange_lane_track(index,&t))break;
#else
            if(!pt_arr_track_at(index,&t))break;
#endif
            colour(g,!arrange_auto_selected&&index==(unsigned)arrange_row?0xff252525u:0xff101010u);rect(g,0,y,312,h-1);
            if(loop_overlap){colour(g,!arrange_auto_selected&&index==(unsigned)arrange_row?0xff293c46u:0xff172c36u);rect(g,loop_x,y,loop_end-loop_x,h-1);}
            arrange_grid_lines(g,y,h-1);
            if(arrange_track_moving&&position==arrange_track_move_to){colour(g,0xffffc247u);rect(g,0,y,312,2);rect(g,0,y+h-3,312,2);}
            if(arrange_track_focus&&!arrange_auto_selected&&index==(unsigned)arrange_row){colour(g,0xff3d3422u);rect(g,0,y,69,h-1);colour(g,0xffffc247u);rect(g,0,y,2,h-1);rect(g,67,y,2,h-1);}

            arrange_stack_prepare(t.id,h,inline_audio?&preview_clip:NULL,focus);
            int title_h=h>=23?12:h>=20?10:h-1;
            int selected_row=!arrange_auto_selected&&index==(unsigned)arrange_row;
            char number[12],name[32];snprintf(number,sizeof number,"%02u",index+1);
            colour(g,selected_row?0xffffc247u:0xff9caab5u);
            text_at(g,number,3,y,13,title_h,9,0x21);
            int right=67;
#ifdef MPC_MULTI_INPUT_STAGE4
            int prepared=arrange_track_record_prepared(t.id);
            if(prepared||sample_record_ui_minimized()||atomic_load(&arrange_midi_phase))right=58;
            arrange_track_record_paint(g,t.id,index,y);
#endif
            if(t.solo){right-=9;colour(g,0xff40d070u);text_at(g,"S",right,y,9,title_h,10,0x21);}
            if(t.muted){right-=9;colour(g,0xffff4747u);text_at(g,"M",right,y,9,title_h,10,0x21);}
            arrange_row_title(t.name,right-17,name);
            colour(g,selected_row?0xffffc247u:0xffffffffu);
            text_at(g,name,17,y,right-17,title_h,10,0x21);
            if(h>=20){
                char detail[48];arrange_row_source(&t,detail,sizeof detail);
                colour(g,0xff91d8ffu);
#ifdef MPC_MULTI_INPUT_STAGE4
                if(prepared||(!arrange_stack_count&&arrange_track_record_kind(t.id)&&!t.synth_slot)){
                    snprintf(detail,sizeof detail,"%s",arrange_track_record_label(t.id));
                    colour(g,prepared?0xffff7070u:0xffaaaaaau);
                }
#endif
                if(arrange_stack_lanes>1&&h<32)snprintf(detail,sizeof detail,"Layers %u",arrange_stack_lanes);
                text_at(g,detail,3,y+title_h,64,h>=23?10:9,9,0x21);
            }
            if(h>=32&&index<a.tracks){
                char mix[64];arrange_mix_short(&t,mix,sizeof mix);
                colour(g,t.out==255?0xffaaaaaau:0xff7fd8ffu);
                if(arrange_stack_lanes>1){snprintf(mix,sizeof mix,"Layers %u",arrange_stack_lanes);colour(g,0xffffc247u);}
                text_at(g,mix,3,y+22,64,9,8,0x21);
            }
            /* Selected clips paint last, so a later overlapping WAV cannot
             * hide the selected MIDI outline or a multi-selection. */
            for(unsigned pass=0;pass<2;++pass)for(unsigned j=0;j<a.clips;++j){struct pt_arr_clip c;if(!pt_arr_clip_at(j,&c))continue;int selected=inline_join?arrange_join_member(c.id):c.id==focus||arrange_is_multi(c.id);if((unsigned)selected!=pass)continue;if(arrange_editing&&c.id==arrange_draft.id)c=arrange_draft;
                const struct pt_audio_edit *audio_preview=NULL;
                if(inline_audio&&c.id==audio_edit_clip.id){
                    c=preview_clip;
                    audio_preview=&audio_edit_draft;
                }
                if(arrange_nr_multi&&arrange_is_multi(c.id)){struct pt_arr_track nt;int ti=arrange_track_index(c.track)+arrange_nr_drow;c.start+=arrange_nr_dt;if(ti>=0&&pt_arr_track_at((unsigned)ti,&nt))c.track=nt.id;} /* preview of the Note Repeat move */
                if(c.track!=t.id||c.start>=arrange_left+arrange_span||c.start+c.length<=arrange_left)continue;
                int x=c.start<arrange_left?72:arrange_x(c.start),end=c.start+c.length>arrange_left+arrange_span?312:arrange_x(c.start+c.length);if(end<=x)end=x+1;
                int missing=c.audio&&arrange_audio_missing(c.id);
                uint32_t rgb=missing?0xff7070u:c.muted||t.muted?0x555555u:c.audio?0x1fd8a0u:arrange_block_rgb(c.pattern);
                uint32_t fill=((rgb>>16&255)/5)<<16|((rgb>>8&255)/5)<<8|(rgb&255)/5;
                int slot=arrange_stack_slot(c.id);if(slot<0)continue;int block_y=y+slot*(h-5)/(int)arrange_stack_visible;
                int sel=selected,bh=(h-5)/(int)arrange_stack_visible-1,w=end-x;
                colour(g,0xff000000u|fill);rect(g,x,block_y+2,w,bh);
                colour(g,sel?(arrange_editing&&arrange_length_conflict?0xffff5050u:0xffffc247u):0xff000000u|rgb);int line=sel?2:1;
                rect(g,x,block_y+2,w,line);rect(g,x,block_y+2+bh-line,w,line);if(c.start>=arrange_left)rect(g,x,block_y+2,line,bh);if(c.start+c.length<=arrange_left+arrange_span)rect(g,end-line,block_y+2,line,bh);
                int title=w>24&&bh>=12&&h>=26;
                if(missing){colour(g,0xffff7070u);int cy=block_y+2+bh/2;rect(g,x+2,cy,w>4?w-4:1,1);}else if(c.audio)arrange_draw_wave(g,&c,x+1,end-1,block_y+3+(title?11:0),bh-2-(title?11:0),rgb,audio_preview,audio_edit_bpm);else arrange_draw_notes(g,&c,x+1,end-1,block_y+3+(title?11:0),bh-2-(title?11:0),rgb);
                if(c.audio)arrange_crossfade_paint(g,&c,x+1,end-1,block_y+3,bh-2,preview_clip.id,&audio_edit_draft);
                struct pt_entry e;int p=pt_pattern_index(c.pattern);uint64_t muted[2]={0,0};int pm=p>=0&&pt_pattern_mutes_get((unsigned)p,muted);
                if(title){int margin=pm&&w>64?22:2;
                    colour(g,0xffffffffu);
                    if(c.audio)text_at(g,missing?"No audio":c.frozen?"Frozen":"Audio",x+2,block_y+3,w-4,11,10,0x24);
                    else if(p>=0&&pt_info((unsigned)p,&e))text_at(g,e.name,x+margin,block_y+3,w-2*margin,11,10,0x24);
                }
                if(pm&&title&&w>64){colour(g,0xffff7070u);text_at(g,"PM",end-21,block_y+3,19,11,9,0x24);}
            }
#ifdef MPC_MULTI_INPUT_STAGE4
            arrange_draw_midi_take(g,index,y,h,a.length);
            if(mini)for(unsigned group=0;group<preview.count;++group)if(preview.group[group].track==index){
                for(unsigned ch=0;ch<2;++ch){float v=preview.group[group].peak[ch],db=v>0?20*log10f(v):-60;int width=(int)lroundf(fmaxf(0,fminf(1,(db+60)/60))*62);colour(g,0xff343434u);rect(g,3,y+h-6+(int)ch*2,62,1);if(width){colour(g,db>=0?0xffff5050u:0xff1fd8a0u);rect(g,3,y+h-6+(int)ch*2,width,1);}}
                if(arrange_record_take&&preview.frames&&preview.start>=0&&preview.end>preview.start){int64_t from=arrange_record_from+preview.start,to=arrange_record_from+preview.end;
                    if(from<arrange_left+arrange_span&&to>arrange_left){int x=from<arrange_left?72:arrange_x(from),end=to>arrange_left+arrange_span?312:arrange_x(to);if(end<=x)end=x+1;
                        colour(g,0xff542626u);rect(g,x,y+2,end-x,h-5);colour(g,0xffff5050u);rect(g,x,y+2,end-x,1);rect(g,x,y+h-4,end-x,1);if(end-x>32)text(g,preview.state==SAMPLE_RECORD_FINISHING?"Saving":"REC",x+2,y+3,end-x-4,h-7,10);}}
            }
#endif
        }
        if(arrange_range){int row=arrange_row_index(visible_tracks);
            int r0=arrange_anchor_row<row?arrange_anchor_row:row,r1=arrange_anchor_row<row?row:arrange_anchor_row;
            int v0=r0<arrange_top?arrange_top:r0,v1=r1>arrange_top+arrange_rows-1?arrange_top+arrange_rows-1:r1;
            int64_t left=arrange_anchor<arrange_cursor?arrange_anchor:arrange_cursor,right=(arrange_anchor>arrange_cursor?arrange_anchor:arrange_cursor)+arrange_grid;
            int x=left<arrange_left?72:arrange_x(left),end=right>arrange_left+arrange_span?312:arrange_x(right);
            if(v0<=v1&&end>x&&x<312&&end>72){int y0=track_top+(v0-arrange_top)*row_height+(v0-arrange_top>edit_slot?extra:0),
                y1=track_top+(v1-arrange_top+1)*row_height+(v1-arrange_top>=edit_slot?extra:0)-2;colour(g,0xffffc247u);
                if(r0>=arrange_top)rect(g,x,y0,end-x,2);
                if(r1<=arrange_top+arrange_rows-1)rect(g,x,y1-1,end-x,2);
                if(left>=arrange_left)rect(g,x,y0,2,y1-y0+1);
                if(right<=arrange_left+arrange_span)rect(g,end-2,y0,2,y1-y0+1);}}
        { /* Bar labels; the grid lines themselves are drawn under the blocks of each row */
            int64_t step=arrange_grid_step();int last_label=-100;
            for(int64_t t=(arrange_left+step-1)/step*step;t<=arrange_left+arrange_span;t+=step){int x=arrange_x(t);if(x<72||x>=312)continue;
                if(x-last_label>=36&&x<=290){char beat[24];arrange_bbt(t,beat,sizeof beat);colour(g,0xff777777u);text_at(g,beat,x,47,34,14,10,0x21);last_label=x;}}
        }
        if(arrange_cursor>=arrange_left&&arrange_cursor<=arrange_left+arrange_span){colour(g,0xffffc247u);rect(g,arrange_x(arrange_cursor),59,1,138);}
        if(arrange_play_state==2&&arrange_transport_backend.clock){unsigned run=0;int64_t tick=arrange_transport_clock(NULL,&run);
            if(run&&a.length>0){tick=arrange_song_tick(tick)%a.length;if(tick>=arrange_left&&tick<=arrange_left+arrange_span){colour(g,0xffffffffu);rect(g,arrange_x(tick),59,2,138);}}}
        if(show_loop){
            if(loop_from>=arrange_left&&loop_from<=arrange_left+arrange_span){
                int active=arrange_loop_edit&&!arrange_loop_focus,w=active?3:2;
                int x=arrange_x(loop_from);if(x>312-w)x=312-w;
                colour(g,active?0xffffc247u:0xff70c8dfu);rect(g,x,47,w,150);rect(g,x,47,6,3);}
            if(loop_to>=arrange_left&&loop_to<=arrange_left+arrange_span){
                int active=arrange_loop_edit&&arrange_loop_focus,w=active?3:2;
                int x=arrange_x(loop_to);if(x>312-w)x=312-w;
                colour(g,active?0xffffc247u:0xff70c8dfu);rect(g,x,47,w,150);rect(g,x-4,47,6,3);}}
        if(!row_count){colour(g,0xffffffffu);text(g,"Shift+B3 New: create a pattern",8,track_top+8,304,25,16);}
        int offset,thumb=ui_list_thumb(arrange_top,row_count,arrange_rows,track_height,&offset);
        colour(g,0xff303030u);rect(g,315,track_top,2,track_height);colour(g,0xffffc247u);rect(g,315,track_top+offset,2,thumb);
    }
    char now_at[24];arrange_bbt(arrange_cursor,now_at,sizeof now_at);
    char status[96];snprintf(status,sizeof status,"Bar %s / Grid %.2f beat / %u blocks",now_at,arrange_grid/960.,a.clips);
    if(arrange_track_focus&&!menu)snprintf(status,sizeof status,"TRACKS / DATA: select / Click: Add track / Erase: delete");
    if(arrange_multi_count)snprintf(status,sizeof status,"Bar %s / %u blocks selected",now_at,arrange_multi_count);
    if(arrange_track_focus&&!menu){struct pt_arr_track lane;struct pt_track_instrument instrument;if(pt_arr_track_at((unsigned)arrange_row,&lane)&&pt_arr_instrument(lane.id,&instrument)&&(instrument.program[0]||instrument.synth))snprintf(status,sizeof status,"Tracks / %.18s -> %c%02u / pad Mixer",lane.name,'A'+instrument.pad/16,instrument.pad%16+1);}
    if(arrange_track_focus&&!menu){struct pt_arr_track lane;struct pt_track_instrument v;if(pt_arr_track_at((unsigned)arrange_row,&lane)&&pt_arr_instrument(lane.id,&v)&&v.synth)snprintf(status,sizeof status,"Tracks / %.18s / Synth source -> %c",lane.name,v.output?'A'+v.output-1:'M');}
    struct pt_arr_clip selected_clip;struct pt_entry selected_pattern;
    if(!menu&&arrange_target(&selected_clip)){
        int index=pt_pattern_index(selected_clip.pattern);
        if(index>=0&&pt_info((unsigned)index,&selected_pattern))snprintf(status,sizeof status,"Bar %s / Block %.2f bars / Pattern %.2f bars",now_at,selected_clip.length/3840.,selected_pattern.length/3840.);
    }
#ifdef MPC_MULTI_INPUT_STAGE4
    if(mini)snprintf(status,sizeof status,"%s %.1fs / %u tracks / Shift+Sample Rec: settings",arrange_record_take?"REC":sample_record_ui_armed()?"ARMED":"Seq Rec arms",(double)preview.frames/44100.,preview.count);
#endif
#ifdef MPC_MULTI_INPUT_STAGE4
    if(atomic_load(&arrange_midi_phase)==2){if(arrange_midi_mode==3)snprintf(status,sizeof status,"Loop pass %u/64 / %u notes / Shift-minus: Undo",arrange_loop_clock.pass+1,arrange_midi.count);else snprintf(status,sizeof status,"REC MIDI %u notes / Quantize %s / Shift+Sample Rec: settings",arrange_midi.count,arrange_midi.grid?"On":"Off");}
    if(arrange_audio_loop){unsigned state=sample_record_state();snprintf(status,sizeof status,state==SAMPLE_RECORD_RUNNING?"REC Audio Loop %u / Stop: save now":state==SAMPLE_RECORD_WAITING?"ARM Audio Loop / waiting for next loop edge":"Saving Loop WAV / playback continues",sample_record_loop_pass());}
#endif
    if(arrange_auto_visible&&!menu&&!arrange_track_focus&&!arrange_auto_rows())
        snprintf(status,sizeof status,"No recorded automation curves");
    if(pt_arr_auto_armed&&pt_arr_auto_armed()&&!menu)
        snprintf(status,sizeof status,"%s / Mixer and plugins",arrange_play_state==2?"REC Automation":"Automation armed");
    if(arrange_missing_count)snprintf(status,sizeof status,"Missing audio: %u blocks skipped",arrange_missing_count);
    else if(arrange_audio_cache_missing&&arrange_audio_cache_missing())snprintf(status,sizeof status,"Missing audio: %u blocks skipped",arrange_audio_cache_missing());
    if(arrange_play_state==4)snprintf(status,sizeof status,"Preparing audio ranges / Stop cancels");
    if(arrange_editing){char s[24];arrange_bbt(arrange_draft.start,s,sizeof s);if(arrange_draft.audio)snprintf(status,sizeof status,"Audio %s / In %.2fb / Len %.2fb",s,arrange_draft.offset/960.,arrange_draft.length/960.);else snprintf(status,sizeof status,"Preview bar %s / Length %.2f bars",s,arrange_draft.length/3840.);}
    if(inline_auto)arrange_auto_strip(g,1);
    else if(inline_audio){
        colour(g,0xffffc247u);text_at(g,audio_editor_status(),6,195,308,13,10,0x21);
        audio_editor_strip(g,(unsigned)shifted);
    }else if(inline_join||inline_overlap){
        char detail[96];
        if(inline_overlap){
            struct pt_arr_clip clip;char asset[128];
            if(arrange_clip(focus,&clip)&&clip.audio&&pt_arr_clip_asset(focus,asset,sizeof asset)){
                const char *file=strrchr(asset,'/');
                snprintf(detail,sizeof detail,"%u/%u  %.65s",arrange_overlap_pick+1,arrange_overlap_count,file?file+1:asset);
            }else snprintf(detail,sizeof detail,"%u/%u  MIDI block",arrange_overlap_pick+1,arrange_overlap_count);
        }else if(arrange_render_busy)snprintf(detail,sizeof detail,"Rendering %u%% / Cancel",arrange_render_percent);
        else snprintf(detail,sizeof detail,"%u audio blocks / One WAV / Undo restores blocks",arrange_join_count);
        colour(g,0xffffc247u);text_at(g,detail,6,198,308,16,11,0x21);
        if(inline_overlap)text_at(g,"DATA chooses layer / B2 edits",6,217,308,15,11,0x21);
    }else if(!menu){
        int sh=shifted;char value[3][40];
        const char*labels[3]={arrange_editing?"Move":sh?"Row height":"Scroll rows",arrange_editing?(arrange_draft.audio?"Audio In":"Track"):"Grid",arrange_editing?"Length":sh?"Zoom time":"Scroll time"};
        if(arrange_editing){arrange_bbt(arrange_draft.start,value[0],sizeof value[0]);
            if(arrange_draft.audio)snprintf(value[1],sizeof value[1],"%.2f beats",arrange_draft.offset/960.);
            else snprintf(value[1],sizeof value[1],"T%02d",arrange_row+1);
            snprintf(value[2],sizeof value[2],"%.2f bars",arrange_draft.length/3840.);
        }else{
            unsigned row_count=visible_tracks+(unsigned)__builtin_popcount(arrange_auto_rows());
            if(sh)snprintf(value[0],sizeof value[0],"%d row%s",arrange_rows,arrange_rows==1?"":"s");
            else if(row_count)snprintf(value[0],sizeof value[0],"%d / %u",arrange_top+1,row_count);
            else snprintf(value[0],sizeof value[0],"No tracks");
            snprintf(value[1],sizeof value[1],"%.2f beat",arrange_grid/960.);
            if(sh)snprintf(value[2],sizeof value[2],"%.2f bars",arrange_span/3840.);else arrange_bbt(arrange_left,value[2],sizeof value[2]);
        }
        if(arrange_loop_edit){labels[0]="Loop Start";labels[1]="Grid";labels[2]="Loop End";snprintf(value[0],sizeof value[0],"%lld.%lld.%03lld",(long long)(arrange_loop_draft_start/3840+1),(long long)(arrange_loop_draft_start%3840/960+1),(long long)(arrange_loop_draft_start%960));snprintf(value[2],sizeof value[2],"%lld.%lld.%03lld",(long long)(arrange_loop_draft_end/3840+1),(long long)(arrange_loop_draft_end%3840/960+1),(long long)(arrange_loop_draft_end%960));snprintf(status,sizeof status,"DATA: %s / click: switch / Shift: 1 tick",arrange_loop_focus?"End":"Start");toast_until=0;}
        if(arrange_track_focus&&!arrange_editing&&!arrange_loop_edit){struct pt_arr_track tm;
            if(pt_arr_track_at((unsigned)arrange_row,&tm)){labels[0]="Level";labels[1]="Pan";labels[2]="Out";arrange_mix_text(&tm,value[0],value[1],value[2],sizeof value[0]);
                if(sh&&pt_synth_slots_initialized()){
                    labels[2]="Instrument";
                    if(tm.synth_slot)snprintf(value[2],sizeof value[2],"Synth %u",tm.synth_slot);
                    else snprintf(value[2],sizeof value[2],"Per block");
                }
            }
            else{labels[0]=labels[1]=labels[2]="";value[0][0]=value[1][0]=value[2][0]=0;}
            snprintf(status,sizeof status,"%s",arrange_track_moving?"Move track: Fader / DATA, release applies":"Shift+K3: Instrument / Sample Rec: prepare");}
        if(arrange_auto_selected&&!arrange_loop_edit&&!arrange_editing){
            char label[80];arrange_auto_label(arrange_auto_selected-1,label,sizeof label);
            snprintf(status,sizeof status,"DATA: Select / again: Edit / %.35s",label);
            if(arrange_track_focus)for(unsigned i=0;i<3;++i){labels[i]="";value[i][0]=0;}
        }
        if(arrange_auto_item_count&&!arrange_auto_single)snprintf(status,sizeof status,"%u blocks + %u automation selected",arrange_multi_count,arrange_auto_item_count);
        colour(g,0xffffc247u);text_at(g,toast_until&&now_ms()<toast_until?toast:status,6,199,308,10,9,0x21);
        for(unsigned k=0;k<3;++k)native_k_cell(g,k,labels[k],value[k]);
    }else{
        char v[80]="";const char*hint="";
        if(menu==7){
            native_k_cell(g,0,"Input",arrange_name.enabled?"Pads":"Encoder");
            if(arrange_name_kind==4||arrange_name_kind==5)native_k_cell(g,2,"Destination",arrange_export_external?"SD":"Internal");
        }else if(menu==17){
            snprintf(v,sizeof v,"%.2f bars",arrange_length_draft/3840.);
            native_k_cell(g,0,"Length",v);hint="DATA: 1 bar / Shift: 4";
        }else if(menu==10){
            arrange_synth_label((unsigned)arrange_pick,v,sizeof v);
            char*sep=strstr(v," / ");if(sep){*sep=0;native_k_cell(g,0,v,sep+3);}
            hint="DATA: select / click: edit";
#ifdef MPC_MULTI_INPUT_STAGE4
        }else if(menu==18){
            if(arrange_arm_setup){
                native_k_cell(g,0,"Source",arrange_source_names[arrange_source_pick]);
                if(arrange_source_pick==2||arrange_source_pick==6){
                    arrange_record_synth_label(arrange_source_synth_draft[arrange_source_pick==6],v,sizeof v);
                    native_k_cell(g,1,"Synth",v);
                }
            }
#endif
        }else if(menu==1||menu==2||menu==4||menu==8||menu==9||(menu>=11&&menu<=16&&menu!=13)){
            snprintf(v,sizeof v,"%d",arrange_pick+1);native_k_cell(g,0,"Select",v);
            if(menu<11)hint=menu==9?(arrange_instrument_slots?(arrange_instrument_clip?"Assign to this MIDI block":"Assign to Synth blocks on track"):"DATA / Fader: choose instrument"):"DATA / Fader: choose";
            if(menu==11&&(unsigned)arrange_pick<pt_count()){colour(g,AM_UI_HINT);text(g,"Erase: delete one",112,215,200,20,11);}
        }
        if(toast_until&&now_ms()<toast_until)hint=toast;
        if(*hint){colour(g,0xff000000u);rect(g,0,197,320,15);colour(g,AM_UI_ACCENT);text_at(g,hint,6,197,308,14,10,0x21);}
    }
#ifdef MPC_MULTI_INPUT_STAGE4
    extern void rear_ui_keys_paint_compact(const struct resample_painter*) __attribute__((weak));
    if(!arrange_tempo_open&&!arrange_auto_selected&&!arrange_track_focus&&!arrange_loop_edit&&!arrange_menu&&!arrange_editing&&arrange_sample_keys()&&rear_ui_pad_keys_paint){const struct resample_painter painter={g,arrange_record_rect,arrange_record_text};rear_ui_pad_keys_paint(&painter,1);}
    else if(!arrange_tempo_open&&!arrange_auto_selected&&!arrange_track_focus&&!arrange_loop_edit&&mini&&!arrange_menu&&!arrange_editing&&sample_record_ui_keys_mode()&&rear_ui_keys_paint_compact){const struct resample_painter painter={g,arrange_record_rect,arrange_record_text};rear_ui_keys_paint_compact(&painter);}
#endif
    arrange_repeat_paint(g);
    if(arrange_tempo_open&&!menu)arrange_tempo_focus_paint(g);
}

/* Pad Bank + K (common reset gesture) in Arrange > Tracks: K1 Level 0 dB, K2 Pan centre, K3 Out Master. */
int song_ui_reset_knob(unsigned column,unsigned shift){(void)shift;
    if(!atomic_load(&arrangement_active)||!visible(screen)||!arrange_track_focus||arrange_auto_selected||arrange_menu||arrange_editing||arrange_track_moving||column>2)return 0;
    struct pt_arr_track t;if(arrange_row<0||!pt_arr_track_at((unsigned)arrange_row,&t))return 0;
    unsigned out=t.out;int level=t.level,pan=t.pan;
    if(column==0){level=0;}else if(column==1){pan=0;}else{if(shift&&pt_synth_slots_initialized())return 1;out=0;}
    if(pt_arr_track_mix(t.id,out,level,pan))say(column==0?"Level reset: 0 dB":column==1?"Pan reset: centre":"Out reset: Master");
    repaint(screen);return 1;}

static void arrange_slot_guard_tick(void){}

int song_ui_arrange_tempo(float*bpm){return atomic_load(&arrangement_active)&&bpm?arrange_bpm(bpm):0;}
