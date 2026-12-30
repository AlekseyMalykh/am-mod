/* Included in Arrange's UI owner. The audio worker still monitors the Synth;
 * only copied native note values enter this take and the Pattern Store. */
extern uint64_t workflow_synth_record_fault_serial(void) __attribute__((weak));
#include "synth_midi_input.h"
#pragma weak am_synth_midi_record_begin
#pragma weak am_synth_midi_record_end
#pragma weak am_synth_midi_record_pop
#pragma weak am_synth_archive_generation
extern int workflow_synth_record_note_value(unsigned,unsigned,struct step_event*) __attribute__((weak));
static uint64_t arrange_midi_external_keys[16];
static unsigned arrange_midi_external_draining;
static void arrange_midi_external_tick(void);
static uint64_t arrange_midi_input_serial;
extern int workflow_pads_record_prepare(char*,unsigned,int[128]) __attribute__((weak));
extern int workflow_pads_record_valid(void) __attribute__((weak));
static struct pt_track_instrument arrange_midi_instrument;static uint64_t arrange_midi_source_track;
extern int sample_record_instrument_snapshot(unsigned,uint64_t*) __attribute__((weak));
extern int sample_record_instrument_bind(uint64_t,uint64_t) __attribute__((weak));
static uint64_t arrange_midi_external;
static int arrange_midi_bind_plugin(uint64_t clip){
 if(!arrange_midi_external)return 1;
 struct pt_track_instrument sound;
 if(pt_arr_clip_instrument(clip,&sound)&&sound.synth&&sound.id&&sample_record_instrument_bind&&sample_record_instrument_bind(sound.id,arrange_midi_external))return 1;
 /* This is called immediately after the new Store transaction, on its UI
  * owner. Never leave a successful-looking block playing the builtin synth. */
 pt_expect_epoch(arrange_midi.epoch);(void)pt_history(-1);return 0;
}
static unsigned arrange_midi_pads;static int arrange_midi_pad_notes[128];
static unsigned arrange_midi_mode,arrange_midi_once;static struct pt_arr_clip arrange_midi_target;
static uint64_t arrange_midi_receipt;
#include "arrange_loop_clock.h"
static struct am_arrange_loop_clock arrange_loop_clock;
static unsigned arrange_loop_commits,arrange_loop_limit;
static int64_t arrange_loop_from,arrange_loop_to;
static unsigned arrange_loop_created;static uint64_t arrange_loop_initial_track;
static uint64_t arrange_loop_ms;static double arrange_loop_half_ms;
static int arrange_loop_sync(void);
unsigned song_ui_arrange_midi_focus(void){
 struct pt_arr_clip c;if(!arrange_selected||!pt_arr_clip_by_id(arrange_selected,&c)||c.audio)return 32;
 struct pt_arrangement a;if(!pt_arr_info(&a))return 32;
 for(unsigned i=0;i<a.tracks;++i){struct pt_arr_track t;if(pt_arr_track_at(i,&t)&&t.id==c.track)return i;}return 32;
}
int song_ui_arrange_midi_range(char*out,unsigned capacity){
 if(!out||!capacity)return 0;
 struct pt_arr_clip c;unsigned phase=atomic_load(&arrange_midi_phase),lane=sample_record_ui_midi_lane();
 if(phase&&arrange_midi_mode){c=arrange_midi_target;lane=arrange_midi_lane;}
 else if(!arrange_selected||!pt_arr_clip_by_id(arrange_selected,&c)||c.audio||song_ui_arrange_midi_focus()!=lane){snprintf(out,capacity,"Auto destination / Seq Rec: Arm");return 1;}
 char begin[24],end[24];arrange_bbt(phase?arrange_midi.from:c.start,begin,sizeof begin);arrange_bbt(phase&&arrange_midi_mode==3?arrange_loop_to:c.start+c.length,end,sizeof end);
 snprintf(out,capacity,"T%02u %s to %s / %s",lane+1,begin,end,phase?"Stop: finish":sample_record_ui_armed()?"Armed":"Seq Rec: Arm");return 1;
}
static struct step_event arrange_midi_early[AM_ARRANGE_MIDI_KEYS];static unsigned arrange_midi_early_keys;
static unsigned arrange_midi_punch,arrange_midi_early_gates;static uint64_t arrange_midi_start_ms,arrange_midi_gate_ms[AM_ARRANGE_MIDI_KEYS];
static unsigned arrange_midi_punch_count,arrange_midi_punch_ticks;
static int64_t arrange_midi_punch_until;
struct arrange_midi_early_event{unsigned key,down;uint64_t at;struct step_event note;};
static struct arrange_midi_early_event arrange_midi_buffer[64];static unsigned arrange_midi_buffer_count;

int song_ui_arrange_midi_monitoring(void){return atomic_load(&arrangement_active)&&sample_record_ui_arranging()&&(!am_synth_record_mode_get||am_synth_record_mode_get()==AM_SYNTH_RECORD_MIDI);}
#include "synth_tracks.h"
#pragma weak am_synth_track_slot
extern unsigned workflow_synth_preferred_number(void) __attribute__((weak));
static unsigned arrange_preferred_number(void){
 unsigned n=workflow_synth_preferred_number?workflow_synth_preferred_number():0;
 return n&&n<=3?n:1;
}
unsigned song_ui_arrange_synth_slot(void){
 if(!atomic_load(&arrangement_active)||!am_synth_track_slot)return 0;
 struct pt_track_instrument instrument={0};
 struct pt_arr_track row;
 if(atomic_load(&arrange_midi_phase))instrument=arrange_midi_instrument;
 else if(!arrange_auto_selected){
  struct pt_arr_clip clip;
  if(arrange_arm_owned&&arrange_arm_midi){
   if(!arrange_track_record_synth(arrange_arm_midi,&instrument))pt_arr_instrument(arrange_arm_midi,&instrument);
  }else if(!arrange_track_focus&&arrange_selected&&pt_arr_clip_by_id(arrange_selected,&clip)&&
     arrange_track_index(clip.track)==arrange_row&&!clip.audio)pt_arr_clip_instrument(clip.id,&instrument);
  else if(pt_arr_track_at((unsigned)arrange_row,&row))pt_arr_instrument(row.id,&instrument);
 }
 unsigned slot=0;
 if(instrument.synth&&instrument.id&&!instrument.follow_input)
  (void)am_synth_track_slot(instrument.id,pt_epoch(),&slot);
 if(!slot&&pt_arr_track_at((unsigned)arrange_row,&row)&&row.synth_slot)return AM_SYNTH_INSTANCES;
 if(!slot&&pt_synth_slots_initialized()){
  uint64_t ids[3],epoch,receipt;unsigned k=arrange_preferred_number()-1;if(pt_synth_slots(ids,&epoch,&receipt)&&ids[k])(void)am_synth_track_slot(ids[k],epoch,&slot);
  if(!slot)return AM_SYNTH_INSTANCES;
 }
 return slot;
}
static void arrange_midi_tick(void);
static void arrange_midi_check_input(void){
 if(arrange_midi_pads&&workflow_pads_record_valid&&!workflow_pads_record_valid())arrange_midi.fault=1;
 if(workflow_synth_record_fault_serial&&workflow_synth_record_fault_serial()!=arrange_midi_input_serial)arrange_midi.fault=1;
}
static void arrange_midi_check_clock(int64_t tick){
 /* A normal transport Stop may clear its clock. A running transport may not
  * lose time or move backwards during this non-looping take. */
 if((arrange_transport_state()&1u)&&(tick<0||tick<arrange_midi.last))arrange_midi.fault=1;
}
unsigned song_ui_arrange_midi_status(unsigned*notes){
 if(notes)*notes=arrange_midi.count;
 return atomic_load(&arrange_midi_phase);
}
static int64_t arrange_midi_clock(void){
 unsigned running=0;int64_t tick=arrange_transport_clock(NULL,&running);
 /* Preserve the final independent position while its last buffer retires,
  * so a natural end closes held gates at the actual song boundary. */
 return (running||arrange_own)&&tick>=0?arrange_song_tick(tick):-1;
}
static int arrange_midi_pattern_room(void){
 int room=pt_arr_pattern_room(1);if(room>0)return 1;
 say(room<0?"Pattern capacity unavailable: retry":"Pattern library full (32): remove unused patterns");return 0;
}
static int arrange_midi_start(int64_t from){
 struct pt_arrangement a;unsigned mode;uint64_t revision;
 if(arrange_midi_audio||arrange_midi_pending||rear_native_busy()){say("Wait for the current take to save");return 0;}
 arrange_midi_mode=sample_record_ui_midi_mode();memset(&arrange_midi_target,0,sizeof arrange_midi_target);
 arrange_record_loop_to=0;
 /* 4 Dec 2026: with Loop on, Seq Rec records loop passes without choosing a MIDI mode,
  * and can be switched on again while the loop keeps playing. */
 int playing_loop=arrange_play_state==2&&arrange_play_looping&&arrange_play_to>arrange_play_from;
 arrange_midi_once=sample_record_ui_loop_once()&&(arrange_loop||playing_loop);
 if(arrange_midi_once&&arrange_play_state){say("Stop playback before One pass recording");return 0;}
 if(arrange_midi_once)arrange_midi_mode=3;
 if(arrange_midi_mode!=3&&arrange_midi_mode!=2&&(arrange_loop||arrange_play_looping)&&!sample_record_ui_audio_requested())arrange_midi_mode=3;
 if(arrange_midi_mode!=3&&(arrange_loop||arrange_play_looping)){say("Loop on: Settings > MIDI mode > Loop Overdub");return 0;}
 if(arrange_midi_mode==3&&arrange_play_state&&!playing_loop){say("Turn Loop on, then Seq Rec records loop passes");return 0;}
 if(arrange_midi_mode&&sample_record_ui_audio_requested()){if(arrange_midi_mode==3){say("Loop MIDI + audio is not enabled yet");return 0;}arrange_midi_mode=0;}
 arrange_midi_pads=sample_record_ui_pads_requested();
 if(arrange_midi_pads){
  if(!pt_arr_info(&a)||a.read_only||!workflow_pads_record_prepare||!workflow_pads_record_prepare(arrange_midi_binding.program_key,sizeof arrange_midi_binding.program_key,arrange_midi_pad_notes)){say("Pads program unavailable");return 0;}
 }else if(!pt_arr_info(&a)||a.read_only||!workflow_synth_record_ensure||workflow_synth_record_ensure()<=0||
    !am_synth_archive_snapshot||!am_synth_archive_snapshot(&arrange_midi_binding,&revision,&mode)||mode!=AM_SYNTH_ARCHIVE_KNOWN){say("Synth MIDI binding unavailable");return 0;}
 /* Loop on an empty prepared row uses the visible Loop bounds. A selected
  * MIDI block on that same row keeps its own implicit block loop. Selection
  * on another row cannot make this free destination look occupied. */
 struct pt_arr_clip loop_selected;struct pt_arr_track loop_row;
 uint64_t loop_track=arrange_arm_owned&&arrange_arm_midi?arrange_arm_midi:pt_arr_track_at((unsigned)arrange_row,&loop_row)?loop_row.id:0;
 unsigned selected_loop=arrange_selected&&pt_arr_clip_by_id(arrange_selected,&loop_selected)&&!loop_selected.audio&&loop_selected.track==loop_track;
 unsigned range_loop=arrange_midi_mode==3&&(arrange_loop_explicit||arrange_range||playing_loop||((arrange_loop||arrange_play_looping)&&!selected_loop));
 if(range_loop){if(playing_loop){arrange_loop_from=arrange_play_from;arrange_loop_to=arrange_play_to;}else arrange_loop_bounds(&arrange_loop_from,&arrange_loop_to);from=arrange_loop_from;if(from<0||arrange_loop_to<=from||arrange_loop_to>a.length){say("Loop range is outside the song");return 0;}}
 else if(arrange_midi_mode==3){struct pt_arr_clip selected;if(arrange_selected&&pt_arr_clip_by_id(arrange_selected,&selected))from=selected.start;}
 if(from<0)from=arrange_midi_clock();
 if(from<0||from>=a.length){say("MIDI clock unavailable or past song end");return 0;}
 unsigned joint=sample_record_ui_audio_requested();if(joint)arrange_record_retarget(from);
 unsigned lane=arrange_arm_owned&&arrange_arm_midi?(unsigned)arrange_track_index(arrange_arm_midi):(unsigned)arrange_row;struct pt_arr_track track;struct pt_track_instrument instrument={0};arrange_midi_source_track=0;
 arrange_midi_track=pt_arr_track_at(lane,&track)?track.id:0;
 if(arrange_arm_owned&&arrange_arm_midi&&(arrange_midi_mode==1||arrange_midi_mode==2)){
  struct pt_arr_clip selected;if(!arrange_selected||!pt_arr_clip_by_id(arrange_selected,&selected)||selected.audio||selected.track!=arrange_midi_track||from<selected.start||from>=selected.start+selected.length)arrange_midi_mode=0;
 }
 memset(&arrange_midi_instrument,0,sizeof arrange_midi_instrument);arrange_midi_instrument.synth=1;memcpy(arrange_midi_instrument.parameters,arrange_midi_binding.parameters,36);
 int have_instrument=pt_arr_instrument(arrange_midi_track,&instrument),editing_target=0;
 if(arrange_midi_mode){struct pt_arr_clip selected;
  if(range_loop){for(unsigned i=0;i<a.clips;++i)if(pt_arr_clip_at(i,&selected)&&!selected.audio&&selected.track==arrange_midi_track&&selected.start<=from&&selected.start+selected.length>=arrange_loop_to){editing_target=1;break;}}
  else editing_target=arrange_selected&&pt_arr_clip_by_id(arrange_selected,&selected)&&selected.track==arrange_midi_track&&!selected.audio;
  if(editing_target)have_instrument=pt_arr_clip_instrument(selected.id,&instrument);
 }
 /* A new block owns its sound. Only editing an existing MIDI block needs
  * compatibility with that block's instrument; the row is universal. */
 if(!arrange_midi_pads&&!editing_target){
  int selected=arrange_track_record_synth(arrange_midi_track,&arrange_midi_instrument);
  if(selected<0){say("Assigned Synth is unavailable");return 0;}
  if(!selected&&pt_synth_slots_initialized()){
   uint64_t ids[3],epoch,receipt;unsigned k=arrange_preferred_number()-1;
   if(!pt_synth_slots(ids,&epoch,&receipt)||!ids[k]||!pt_arr_synth_by_id(ids[k],&arrange_midi_instrument,NULL,0)){
    say("Select a loaded Synth in Mixer");return 0;
   }
  }else if(!selected&&have_instrument&&instrument.synth)arrange_midi_instrument=instrument;
  else if(!selected){
   struct pt_track_instrument shared;if(pt_arr_input_synth(&shared))arrange_midi_instrument=shared;
   arrange_midi_instrument.follow_input=1;
  }
 }
 int unsuitable=0;
 if(arrange_midi_track){
  if(!arrange_midi_pads&&editing_target&&have_instrument&&instrument.synth){arrange_midi_instrument=instrument;arrange_midi_source_track=arrange_midi_track;}
  if(editing_target){
   if(!have_instrument)unsuitable=1;
   else if(arrange_midi_pads)unsuitable=instrument.synth||instrument.program[0];
   else if(!instrument.synth){struct pt_arr_clip selected;int p=-1;
    if(arrange_selected&&pt_arr_clip_by_id(arrange_selected,&selected)&&selected.track==arrange_midi_track&&!selected.audio)p=pt_pattern_index(selected.pattern);
    unsuitable=p<0||pt_pattern_synth_pad((unsigned)p,arrange_midi_binding.program_key,arrange_midi_binding.carrier)<0;
   }
  }
 }
 for(unsigned i=0;arrange_midi_track&&i<a.clips;++i){struct pt_arr_clip c;if(!pt_arr_clip_at(i,&c)||c.track!=arrange_midi_track)continue;
  if(c.audio)continue; /* Audio and MIDI may share the same recording row. */
  if(!arrange_midi_mode&&c.start+c.length>from)unsuitable=1;
  if(range_loop&&c.start<arrange_loop_to&&c.start+c.length>from&&(c.id!=arrange_selected||c.audio||c.start>from||c.start+c.length<arrange_loop_to))unsuitable=1;
 }
 if(arrange_midi_mode&&!range_loop){struct pt_arr_clip c;if(!arrange_selected||!pt_arr_clip_by_id(arrange_selected,&c)||c.audio||c.track!=arrange_midi_track||(arrange_midi_mode!=3&&(from<c.start||from>=c.start+c.length)))unsuitable=1;}
 if(arrange_arm_owned&&arrange_arm_midi&&(unsuitable||!arrange_midi_track)){say("Prepared track occupied: choose its block / Overdub or a free position");return 0;}
 if(unsuitable||!arrange_midi_track){if(a.tracks>=32){say("Free a track before recording");return 0;}lane=a.tracks;arrange_midi_track=0;if(arrange_midi_mode==3&&!range_loop){arrange_loop_bounds(&arrange_loop_from,&arrange_loop_to);from=arrange_loop_from;range_loop=1;}arrange_midi_mode=range_loop?3:0;}
 if(!arrange_midi_pads&&!arrange_midi_instrument.id&&(!arrange_midi_track||(!arrange_midi_mode&&!instrument.synth))){int room=pt_arr_synth_room();if(room<=0){say(room<0?"Synth capacity unavailable: retry":"Synth instrument limit (8): use an existing Synth track");return 0;}}
 sample_record_ui_midi_destination(lane);if(joint&&!sample_record_ui_joint_routes()){say(sample_record_ui_notice());return 0;}
 arrange_midi_lane=lane;
 arrange_loop_initial_track=arrange_midi_track;arrange_loop_created=0;
 if(arrange_midi_mode){
  if(range_loop){
   for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip c;if(!pt_arr_clip_at(i,&c)||c.audio||c.track!=arrange_midi_track||c.start>=arrange_loop_to||c.start+c.length<=from)continue;
    if(c.audio||c.start>from||c.start+c.length<arrange_loop_to){say("Loop overlaps blocks: choose a free MIDI track");return 0;}
    arrange_midi_target=c;
   }
   if(!arrange_midi_target.id){if(a.clips>=512||(!arrange_midi_track&&a.tracks>=32)){say("Free a block / track for Loop");return 0;}if(!arrange_midi_pattern_room())return 0;arrange_loop_created=1;arrange_midi_target.start=from;arrange_midi_target.length=arrange_loop_to-from;arrange_midi_target.track=arrange_midi_track;}
  }else if(!arrange_selected||!pt_arr_clip_by_id(arrange_selected,&arrange_midi_target)||arrange_midi_target.audio||arrange_midi_target.track!=arrange_midi_track){say("Select a MIDI block and its MIDI track");return 0;}
  if((arrange_midi_mode==3&&!range_loop)||from<arrange_midi_target.start)from=arrange_midi_target.start;
  if(from>=arrange_midi_target.start+arrange_midi_target.length){say("Start inside the selected MIDI block");return 0;}
  if(arrange_midi_target.id&&pt_count()>=32){int shared=pt_link_seq((unsigned)pt_pattern_index(arrange_midi_target.pattern))>=0;for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip c;if(pt_arr_clip_at(i,&c)&&c.id!=arrange_midi_target.id&&!c.audio&&c.pattern==arrange_midi_target.pattern)shared=1;}if(shared&&!arrange_midi_pattern_room())return 0;}
  if(!arrange_midi_pads&&arrange_midi_target.id){struct pt_track_instrument instrument;int p=pt_pattern_index(arrange_midi_target.pattern);
   if(!pt_arr_clip_instrument(arrange_midi_target.id,&instrument)||(!instrument.synth&&(p<0||pt_pattern_synth_pad((unsigned)p,arrange_midi_binding.program_key,arrange_midi_binding.carrier)<0))){say("Synth take needs a Synth MIDI block");return 0;}}
 }
 if(arrange_midi_pads&&!arrange_midi_mode&&arrange_midi_track)for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip clip;if(!pt_arr_clip_at(i,&clip))return 0;if(!clip.audio&&clip.track==arrange_midi_track&&clip.start+clip.length>from){say("Pads MIDI: choose a free track or its free tail");return 0;}}
 /* Pads take destinations were resolved above; original instruments are retained. */
 if(!arrange_midi_mode){if(a.clips>=512||(!arrange_midi_track&&a.tracks>=32)){say("Free a block / track before MIDI recording");return 0;}if(!arrange_midi_pattern_room())return 0;}
 if(arrange_midi_mode==3){
  if(!range_loop){arrange_loop_from=arrange_midi_target.start;arrange_loop_to=arrange_loop_from+arrange_midi_target.length;}
  float bpm=record_count_in_tempo?record_count_in_tempo():120.f;if(bpm<20||bpm>999)bpm=120;
  double duration=(arrange_loop_to-arrange_loop_from)*60000./(bpm*960.);
  if(duration<400){say("Loop block is too short at this tempo");return 0;}
  from=arrange_loop_from;arrange_loop=1;
  arrange_record_loop_from=from;arrange_record_loop_to=arrange_loop_to;
  memset(&arrange_loop_clock,0,sizeof arrange_loop_clock);arrange_loop_clock.length=arrange_loop_to-from;
  arrange_loop_commits=arrange_loop_limit=0;arrange_loop_ms=0;arrange_loop_half_ms=duration/2;
 }
 arrange_midi_external=0;
 if(!arrange_midi_pads&&!arrange_midi_instrument.id&&!arrange_midi_instrument.follow_input){
  unsigned slot=song_ui_arrange_synth_slot();
  if(slot>=AM_SYNTH_INSTANCES||(sample_record_instrument_snapshot&&!sample_record_instrument_snapshot(slot,&arrange_midi_external))){say("Played instrument unavailable; retry");return 0;}
  if(am_synth_instance_param_get)for(unsigned i=0;i<36;++i)arrange_midi_instrument.parameters[i]=(unsigned char)am_synth_instance_param_get(slot,i);
 }
 if(!arrange_midi_pads&&arrange_midi_instrument.follow_input&&am_synth_instance_param_get)for(unsigned i=0;i<36;++i)arrange_midi_instrument.parameters[i]=(unsigned char)am_synth_instance_param_get(0,i);
 am_arrange_midi_begin(&arrange_midi,from,pt_epoch());arrange_midi.active=0;
 arrange_midi.grid=sample_record_ui_midi_grid();arrange_midi_early_keys=arrange_midi_buffer_count=arrange_midi_early_gates=0;arrange_midi_punch=!joint&&arrange_play_state==2;arrange_midi_audio=joint;arrange_midi_pending=0;
 arrange_midi_punch_count=arrange_midi_punch_ticks=0;arrange_midi_punch_until=0;
 arrange_midi_low=127;arrange_midi_high=0;
 arrange_midi_input_serial=workflow_synth_record_fault_serial?workflow_synth_record_fault_serial():0;
 arrange_midi_revision=a.revision;arrange_midi_receipt=pt_serial();atomic_store(&arrange_midi_phase,1);sample_record_ui_arm(0);
 if(joint){
  arrange_record_start_at=from;int ok=sample_record_ui_start_joint();arrange_record_start_at=-1;
  if(!ok){atomic_store(&arrange_midi_phase,0);arrange_midi_audio=0;say(sample_record_ui_notice()[0]?sample_record_ui_notice():"Audio recorder unavailable");return 0;}
 }else if(!arrange_play_state)arrange_transport_play(from);
 if(!arrange_play_state&&!joint){atomic_store(&arrange_midi_phase,0);say("Could not start MIDI transport");return 0;}
 memset(arrange_midi_external_keys,0,sizeof arrange_midi_external_keys);
 if(!arrange_midi_pads&&am_synth_midi_record_begin&&am_synth_archive_generation)
  am_synth_midi_record_begin(am_synth_archive_generation(),pt_epoch(),arrange_midi_instrument.id);
 say(arrange_midi_once?"One pass: record the Loop range / auto Stop":arrange_midi_mode==3?"Loop Overdub: add notes / Shift-minus undoes pass":arrange_midi_mode==1?"Overdub: Stop adds this take":arrange_midi_mode==2?"Replace: Stop replaces recorded range":arrange_midi_pads?"Pads MIDI take: play pads / Stop saves notes":"MIDI take: keys / external MIDI; Stop saves notes");return 1;
}
static int arrange_midi_commit_target(int64_t end){
 int map[128];if(arrange_midi_pads)memcpy(map,arrange_midi_pad_notes,sizeof map);else{for(unsigned i=0;i<128;++i)map[i]=-1;map[arrange_midi_binding.carrier]=arrange_midi.count?arrange_midi.events[0].data[32]:0;}
 if(arrange_midi_mode==3&&!arrange_midi_target.id){
  struct pt_arrangement a;uint64_t id=0;if(!pt_arr_info(&a)||arrange_midi_receipt!=pt_serial())return 0;
  int ok=arrange_midi_pads?pt_arr_record_pads(arrange_midi_track,arrange_loop_from,arrange_loop_to-arrange_loop_from,arrange_midi.events,arrange_midi.count,arrange_midi_binding.program_key,map,arrange_midi.epoch,a.revision,&id):pt_arr_record_synth_setup(arrange_midi_track,arrange_loop_from,arrange_loop_to-arrange_loop_from,arrange_midi.events,arrange_midi.count,arrange_midi_binding.program_key,arrange_midi_binding.carrier,&arrange_midi_instrument,arrange_midi.epoch,a.revision,&id);
  if(ok&&arrange_midi_bind_plugin(id)&&pt_arr_clip_by_id(id,&arrange_midi_target)){arrange_midi_track=arrange_midi_target.track;arrange_selected=id;if(pt_arr_info(&a))sample_record_ui_arrange_track_count(a.tracks);arrange_record_content_epoch=pt_epoch();arrange_record_content_receipt=pt_serial();return 1;}return 0;
 }
 int ok=pt_arr_record_into(arrange_midi_target.id,arrange_midi.from,end,arrange_midi.events,arrange_midi.count,
      arrange_midi_binding.program_key,map,arrange_midi_mode==2,arrange_midi.epoch,arrange_midi_receipt);
 if(ok&&step_pattern_recorded)step_pattern_recorded(arrange_midi_target.id);
 if(ok){arrange_record_content_epoch=pt_epoch();arrange_record_content_receipt=pt_serial();}
 return ok;
}
#include "arrange_loop_record.inc"
static void arrange_midi_publish(void){
 if(!arrange_midi_pending)return;
 arrange_midi_pending=0;uint64_t clip=0;pt_expect_epoch(arrange_midi.epoch);
 int64_t length=arrange_midi.last-arrange_midi.from;if(length<1)length=1;
 if(arrange_midi_mode){
  if(arrange_midi_commit_target(arrange_midi.last)){
   arrange_selected=arrange_midi_target.id;say(arrange_midi_mode==3?"Loop take saved / Undo by pass":arrange_midi_mode==1?"Overdub saved / one Undo":"Replace saved / one Undo");
  }else say(pt_error()[0]?pt_error():"MIDI block changed: take not saved");
  return;
 }
 if(arrange_midi_pads?pt_arr_record_pads(arrange_midi_track,arrange_midi.from,length,arrange_midi.events,arrange_midi.count,
      arrange_midi_binding.program_key,arrange_midi_pad_notes,arrange_midi.epoch,arrange_midi_revision,&clip):pt_arr_record_synth_setup(arrange_midi_track,arrange_midi.from,length,arrange_midi.events,arrange_midi.count,
      arrange_midi_binding.program_key,arrange_midi_binding.carrier,&arrange_midi_instrument,arrange_midi.epoch,arrange_midi_revision,&clip)){
  if(!arrange_midi_bind_plugin(clip)){say("MIDI not added: plugin binding failed");return;}
  arrange_record_content_epoch=pt_epoch();arrange_record_content_receipt=pt_serial();
  arrange_selected=clip;struct pt_arr_clip saved_clip;if(pt_arr_clip_by_id(clip,&saved_clip))arrange_row=arrange_track_index(saved_clip.track);struct pt_arrangement a;if(pt_arr_info(&a))sample_record_ui_arrange_track_count(a.tracks);
  say(arrange_midi_pads?"Pads MIDI block saved; save project":"Synth MIDI block saved; save project");
 }else say(pt_error()[0]?pt_error():"MIDI take not added; retry");
}
static void arrange_midi_finish(void){
 arrange_midi_external_tick();
 if(arrange_midi_mode==3&&atomic_load(&arrange_midi_phase)==2&&!arrange_midi.fault)(void)arrange_loop_sync();
 unsigned phase=atomic_exchange(&arrange_midi_phase,0);if(!phase)return;
 if(am_synth_midi_record_end)am_synth_midi_record_end();
 unsigned once_complete=arrange_midi_once&&arrange_midi_mode==3&&arrange_loop_limit&&!arrange_midi.fault;
 if(once_complete){sample_record_ui_arm(0);if(arrange_play_state)arrange_transport_stop(1);}
 arrange_record_loop_to=0;
 arrange_midi_early_keys=arrange_midi_buffer_count=0;
 if(record_count_in_active&&record_count_in_active())record_count_in_cancel();
 if(phase==1){arrange_midi.active=0;arrange_midi_pending=0;
  if(arrange_midi_audio){sample_record_native_cancel();arrange_record_take=0;arrange_midi_audio=0;}
  if(arrange_play_state==1||arrange_play_state==4)arrange_transport_stop(0);
  say("MIDI take cancelled before Play");return;
 }
 arrange_midi_check_input();int64_t end=arrange_midi_mode==3?arrange_midi.last:arrange_midi_clock();if(arrange_midi_mode!=3)arrange_midi_check_clock(end);if(end<arrange_midi.last)end=arrange_midi.last;
 if(arrange_midi_mode==3&&arrange_midi.count&&end<=arrange_midi.from)end=arrange_midi.from+1;
 if(arrange_midi_mode&&end>arrange_midi_target.start+arrange_midi_target.length)end=arrange_midi_target.start+arrange_midi_target.length;
 am_arrange_midi_finish(&arrange_midi,end);
 struct pt_arrangement limits;int valid=arrange_midi.epoch==pt_epoch()&&!arrange_midi.fault&&pt_arr_info(&limits);
 arrange_midi_pending=valid&&(arrange_midi.count||(arrange_midi_mode==2&&end>arrange_midi.from));
 if(arrange_midi_pending){int64_t limit=arrange_midi_mode?end:limits.length;am_arrange_midi_quantize(&arrange_midi,limit);}
 if(arrange_midi_audio){if(rear_native_busy())rear_native_stop();say("Saving audio + MIDI take");return;}
 if(!valid){say("MIDI input / project / clock error: take not saved");return;}
 if(!arrange_midi_pending){say(once_complete?"One pass finished; take saved":arrange_midi_mode==3?"Loop finished; completed passes kept":"No MIDI notes played; nothing changed");return;}
 arrange_midi_publish();
}
static int arrange_joint_complete(const struct sample_record_take_info*info,const unsigned*tracks){
 if(atomic_load(&arrange_midi_phase))arrange_midi_finish();
 arrange_midi_audio=0;arrange_record_take=0;
 if(pt_epoch()!=arrange_record_epoch||!info->count||info->count>3||info->start<0||info->end<=info->start){arrange_midi_pending=0;return 0;}
 struct pt_arr_audio_take takes[3]={0};
 for(unsigned i=0;i<info->count;++i){takes[i].track=tracks[i];takes[i].pad=info->pads[i];takes[i].sources=info->sources[i];takes[i].tap=info->tap;takes[i].rate=info->rate;takes[i].frames=info->frames;takes[i].start=arrange_record_from+info->start;takes[i].length=info->end-info->start;snprintf(takes[i].asset,sizeof takes[i].asset,"%s",info->assets[i]);}
 unsigned notes=arrange_midi_pending?arrange_midi.count:0;arrange_midi_pending=0;uint64_t first=0;unsigned resolved[3];
 int64_t length=arrange_midi.last-arrange_midi.from;if(length<1)length=1;pt_expect_epoch(arrange_record_epoch);
 int ok=arrange_midi_pads?pt_arr_record_pads_bundle(arrange_midi_lane,arrange_midi.from,length,arrange_midi.events,notes,arrange_midi_binding.program_key,arrange_midi_pad_notes,
  takes,info->count,arrange_record_epoch,arrange_midi_revision,&first,resolved):pt_arr_record_bundle_setup(arrange_midi_lane,arrange_midi.from,length,arrange_midi.events,notes,arrange_midi_binding.program_key,arrange_midi_binding.carrier,&arrange_midi_instrument,
  takes,info->count,arrange_record_epoch,arrange_midi_revision,&first,resolved);
 /* Bundle's first receipt is an audio clip. Its MIDI clip is appended last. */
 uint64_t midi_clip=0;if(ok&&notes&&arrange_midi_external){struct pt_arrangement a;struct pt_arr_clip c;
  if(pt_arr_info(&a)&&a.clips&&pt_arr_clip_at(a.clips-1,&c)&&!c.audio)midi_clip=c.id;}
 if(ok&&notes&&!arrange_midi_bind_plugin(midi_clip)){ok=0;say("Take not added: plugin failed; WAV pads retained");}
 else if(ok){struct pt_arrangement a;sample_record_ui_arrange_committed(resolved,info->count);arrange_selected=first;if(pt_arr_info(&a))sample_record_ui_arrange_track_count(a.tracks);say(notes?"Audio + MIDI saved; save project":"Audio saved; no valid MIDI notes");}
 else{say(pt_error()[0]?pt_error():"Take not added; WAV pads retained");report("ARRANGE_JOINT commit refused; WAV pads retained");}
 repaint(screen);return ok;
}
static void arrange_joint_audio_missing(void){
 if(atomic_load(&arrange_midi_phase))arrange_midi_finish();
 arrange_midi_audio=0;arrange_midi_publish();
}
static void arrange_midi_tick(void){
 unsigned phase=atomic_load(&arrange_midi_phase);if(!phase)return;
 /* Input can arrive before the next painter/heartbeat. Admit the first short
  * tap from the audio acknowledgement, not from stale UI Play state. */
 if(phase==1&&arrange_own&&am_arrange_playback_state&&am_arrange_playback_state()==2)arrange_play_state=2;
 if(arrange_midi.epoch!=pt_epoch()){arrange_midi.active=0;atomic_store(&arrange_midi_phase,0);arrange_midi_audio=arrange_midi_pending=0;return;}
 int64_t tick=arrange_midi_clock();
 arrange_midi_check_input();if(phase==2&&arrange_midi_mode!=3)arrange_midi_check_clock(tick);
 if(phase==2&&arrange_midi_mode==3){int r=arrange_loop_sync();if(r<0||r==2||!arrange_play_state||(arrange_transport_state()&3u)!=3u){arrange_midi_finish();if(r==2)say(arrange_midi_once?"One pass finished; take saved":"64 loop passes finished");}return;}
 if(phase==1){
  if(arrange_midi_audio&&!arrange_record_take)return;
  if(arrange_midi_audio&&arrange_own){
   if(sample_record_state()!=SAMPLE_RECORD_RUNNING)return;
   int64_t start=sample_record_start_tick();if(start<0)return;
   arrange_midi.from=arrange_midi.last=arrange_record_from+start;
  }
  if(arrange_play_state==2&&tick>=arrange_midi.from){
   if(arrange_midi_mode&&(pt_serial()!=arrange_midi_receipt||tick>=arrange_midi_target.start+arrange_midi_target.length)){arrange_midi_finish();say("Target changed or ended: take cancelled");return;}
   if(arrange_midi_punch&&arrange_own){
    if(!arrange_midi_punch_count){
     unsigned beats=0,ticks=960,per_bar=4;
     if(!record_count_in_audio_prepare||record_count_in_audio_prepare(RCI_ARRANGE,&beats,&ticks,&per_bar)<0){arrange_midi_finish();say("Count-in: choose tempo / meter");return;}
     arrange_midi_punch_count=1;arrange_midi_punch_ticks=ticks;
     int64_t clock=tick;if(arrange_midi_mode==3){unsigned run=0;clock=arrange_transport_clock(NULL,&run);if(!run||clock<0){arrange_midi_finish();return;}}
     arrange_midi_punch_until=clock+(int64_t)beats*ticks;
     if(arrange_midi_mode==3){int64_t length=arrange_loop_to-arrange_loop_from,next=(clock/length+1)*length;arrange_midi_punch_until=(arrange_midi_punch_until+length-1)/length*length;if(arrange_midi_punch_until<next)arrange_midi_punch_until=next;}
    }
    int64_t clock=tick;if(arrange_midi_mode==3){unsigned run=0;clock=arrange_transport_clock(NULL,&run);if(!run||clock<0)return;}
    if(clock<arrange_midi_punch_until){
     if(record_count_in_audio_progress)record_count_in_audio_progress(RCI_ARRANGE,(unsigned)((arrange_midi_punch_until-clock+arrange_midi_punch_ticks-1)/arrange_midi_punch_ticks));
     return;
    }
    arrange_midi.from=arrange_midi_mode==3?arrange_loop_from:tick;arrange_midi.last=tick;if(record_count_in_finish)record_count_in_finish(RCI_ARRANGE);
   }else if(arrange_midi_punch&&record_count_in_wait){float bpm=record_count_in_tempo?record_count_in_tempo():120.f;int wait=record_count_in_wait(RCI_MIDI_PUNCH,bpm);if(wait<0){arrange_midi_finish();say("Count-in: choose tempo / meter");return;}if(wait)return;
    if(record_count_in_active&&record_count_in_active()==RCI_MIDI_PUNCH){arrange_midi.from=arrange_midi.last=tick;record_count_in_finish(RCI_MIDI_PUNCH);}}

   if(arrange_midi_mode&&arrange_midi.from>=arrange_midi_target.start+arrange_midi_target.length){arrange_midi_finish();say("Count-in passed block end: take cancelled");return;}
   struct pt_arrangement a;if(!pt_arr_info(&a)){arrange_midi_finish();return;}
   arrange_midi_revision=a.revision;if(arrange_midi_audio)arrange_record_revision=a.revision;
   if(arrange_midi_mode==3&&arrange_loop_clock.length>0){unsigned run=0;int64_t raw=arrange_transport_clock(NULL,&run);
    if(run&&raw>=0){arrange_loop_clock.seen=1;arrange_loop_clock.raw=raw;arrange_loop_clock.phase=raw%arrange_loop_clock.length;}arrange_loop_ms=0;}
   arrange_midi.active=1;atomic_store(&arrange_midi_phase,2);
   arrange_midi_start_ms=now_ms();
   sample_record_ui_minimize(1);arrange_row=(int)arrange_midi_lane;
   if(record_count_in_finish)record_count_in_finish(RCI_ARRANGE);
   uint64_t held_at[AM_ARRANGE_MIDI_KEYS]={0};unsigned buffered=arrange_midi_buffer_count;arrange_midi_buffer_count=0;
   float bpm=record_count_in_tempo?record_count_in_tempo():120.f;if(bpm<20||bpm>999)bpm=120;
   for(unsigned i=0;i<buffered;++i){const struct arrange_midi_early_event*e=arrange_midi_buffer+i;unsigned key=e->key;
    if(arrange_midi.held[key]){unsigned n=arrange_midi.held[key]-1;int64_t duration=(int64_t)((e->at-held_at[key])*bpm*960./60000.);if(duration<1)duration=1;memcpy(arrange_midi.events[n].data+24,&duration,8);arrange_midi.held[key]=0;arrange_midi_early_gates&=~(1u<<key);}
    if(e->down){unsigned index=arrange_midi.count;song_ui_arrange_midi_input(key,&e->note);if(arrange_midi.count>index)arrange_midi.events[index].time=0;held_at[key]=e->at;arrange_midi_gate_ms[key]=e->at;arrange_midi_early_gates|=1u<<key;}
   }
   unsigned early=arrange_midi_early_keys;arrange_midi_early_keys=0;
   for(unsigned key=0;key<AM_ARRANGE_MIDI_KEYS;++key)if(early&(1u<<key)){unsigned index=arrange_midi.count;song_ui_arrange_midi_input(key,arrange_midi_early+key);if(arrange_midi.count>index)arrange_midi.events[index].time=0;}

  }else if(!arrange_play_state)arrange_midi_finish();
 }else if(arrange_midi_mode&&tick>=arrange_midi_target.start+arrange_midi_target.length)arrange_midi_finish();
 else if(tick>=arrange_midi.last)arrange_midi.last=tick;
 else if(!arrange_play_state||(arrange_transport_state()&3u)!=3u)arrange_midi_finish();
}
int64_t song_ui_arrange_repeat_clock(void){return arrange_midi_clock();}
static int arrange_midi_input_impl(unsigned key,const struct step_event*on,uint64_t at,int64_t scheduled_tick){
 int timestamped=at!=0;if(!at)at=now_ms();
 unsigned phase=atomic_load(&arrange_midi_phase);
 if(arrange_midi_mode&&phase==1){int64_t tick=arrange_midi_clock();if(tick>=0&&tick<arrange_midi.from)return 0;}
 if(phase==1){arrange_midi_tick();phase=atomic_load(&arrange_midi_phase);
  /* Once Play was sent after the count-in, preserve a complete short tap
   * while waiting for the native clock, even with Count-in still configured. */
  if(phase==1&&key<AM_ARRANGE_MIDI_KEYS&&(!record_count_in_arrange_get||!record_count_in_arrange_get()||(arrange_play_state==2&&!arrange_midi_punch))){
   if(arrange_midi_buffer_count>=64){arrange_midi.fault=1;return 0;}
   struct arrange_midi_early_event*e=arrange_midi_buffer+arrange_midi_buffer_count++;e->key=key;e->down=on!=NULL;e->at=at;if(on)e->note=*on;return 1;
  }
  if(phase==1&&key<AM_ARRANGE_MIDI_KEYS){if(on){arrange_midi_early[key]=*on;arrange_midi_early_keys|=1u<<key;}else arrange_midi_early_keys&=~(1u<<key);return 1;}}
 if(phase!=2||arrange_midi.epoch!=pt_epoch())return 0;
 arrange_midi_check_input();
 if(arrange_midi_mode==3){int r=arrange_loop_sync();if(r<0||r==2||(arrange_transport_state()&3u)!=3u){arrange_midi_finish();return 0;}}
 int64_t tick=arrange_midi_mode==3?arrange_loop_from+arrange_loop_clock.phase:arrange_midi_clock();if(scheduled_tick>=0){if(scheduled_tick<arrange_midi.from)return 0;tick=scheduled_tick<arrange_midi.last?arrange_midi.last:scheduled_tick;}if(tick<0){arrange_midi.fault=1;return 0;}
 if(arrange_midi_mode&&arrange_midi_mode!=3&&tick>=arrange_midi_target.start+arrange_midi_target.length){arrange_midi_finish();return 0;}
 unsigned previous=key<AM_ARRANGE_MIDI_KEYS?arrange_midi.held[key]:0;
 unsigned before=arrange_midi.count;int result=am_arrange_midi_input(&arrange_midi,key,on,tick);
 if(result&&!on&&key<AM_ARRANGE_MIDI_KEYS&&(arrange_midi_early_gates&(1u<<key))&&previous){float bpm=record_count_in_tempo?record_count_in_tempo():120.f;if(bpm<20||bpm>999)bpm=120;
  int64_t duration=(int64_t)((at-arrange_midi_gate_ms[key])*bpm*960./60000.);if(duration<1)duration=1;memcpy(arrange_midi.events[previous-1].data+24,&duration,8);arrange_midi_early_gates&=~(1u<<key);}
 if(result&&on&&arrange_midi.count>before){
  if(timestamped&&key<AM_ARRANGE_MIDI_KEYS&&at<arrange_midi_start_ms&&(!record_count_in_arrange_get||!record_count_in_arrange_get())){arrange_midi.events[before].time=0;arrange_midi_gate_ms[key]=at;arrange_midi_early_gates|=1u<<key;}

  uint16_t mask;memcpy(&mask,on->data+4,2);int pitch=arrange_midi_pads?(int)key:60+((mask&1)?FN(0x27e4230,int(*)(const void*,int,int))(on->data+4,0,0):0);
  if(pitch<0)pitch=0;
  if(pitch>127)pitch=127;
  arrange_midi_pitch[before]=(unsigned char)pitch;if((unsigned)pitch<arrange_midi_low)arrange_midi_low=(unsigned)pitch;if((unsigned)pitch>arrange_midi_high)arrange_midi_high=(unsigned)pitch;
 }
 return result;
}

int song_ui_arrange_midi_input_at(unsigned key,const struct step_event*on,uint64_t at){return arrange_midi_input_impl(key,on,at,-1);}
int song_ui_arrange_midi_input_tick(unsigned key,const struct step_event*on,int64_t tick){return arrange_midi_input_impl(key,on,now_ms(),tick);}
int song_ui_arrange_midi_input(unsigned key,const struct step_event*on){return song_ui_arrange_midi_input_at(key,on,0);}

/* Preserve the selected take's instrument and destination. The input thread
 * has already monitored the note, so the UI only adds native note values. */
static void arrange_midi_external_tick(void){
 if(arrange_midi_external_draining||!am_synth_midi_record_pop)return;
 if(!atomic_load(&arrange_midi_phase)){
  if(am_synth_midi_record_end)am_synth_midi_record_end();
  return;
 }
 if(arrange_midi_pads)return;
 arrange_midi_external_draining=1;
 struct am_synth_midi_record_event e;int result=0;
 for(unsigned n=0;n<256&&atomic_load(&arrange_midi_phase)&&(result=am_synth_midi_record_pop(&e))>0;++n){
  unsigned key=0;for(;key<16&&arrange_midi_external_keys[key]!=e.id;++key){}
  if(e.down){
   if(key==16)for(key=0;key<16&&arrange_midi_external_keys[key];++key){}
   struct step_event note;
   if(key==16||!workflow_synth_record_note_value||!workflow_synth_record_note_value(e.note,e.velocity,&note)){
    result=-1;break;
   }
   if(song_ui_arrange_midi_input_at(16+key,&note,e.at))arrange_midi_external_keys[key]=e.id;
  }else if(key<16){
   (void)song_ui_arrange_midi_input_at(16+key,NULL,e.at);arrange_midi_external_keys[key]=0;
  }
 }
 if(result<0){arrange_midi.fault=1;arrange_midi_finish();say("External MIDI capture overflow / take not saved");}
 arrange_midi_external_draining=0;
}

int song_ui_arrange_joint_audio(void){return arrange_midi_audio!=0;}
