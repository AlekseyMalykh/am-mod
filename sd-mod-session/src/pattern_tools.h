#ifndef AM_PATTERN_TOOLS_H
#define AM_PATTERN_TOOLS_H
#include "synth_channel.h"
#include "piano_roll.h"
#include "arrange_tempo_map.h"
#include "arrange_audio_edit.h"
#ifdef __cplusplus
extern "C" {
#endif
struct pt_entry {char name[64];uint64_t id,revision;int64_t length;unsigned count,part;};
void pt_init(uintptr_t);
void pt_reset(void);
uint64_t pt_epoch(void);
/* Monotonic value receipt across edits/history/load; not a native lease. */
uint64_t pt_serial(void);
/* UI owner. Empty legacy map is inherited; edits are one Store/Undo transaction. */
int pt_arr_tempo_points(struct am_arrange_tempo_point*,unsigned capacity,unsigned*count);
int pt_arr_tempo_set(const struct am_arrange_tempo_point*,unsigned count,uint64_t epoch,uint64_t receipt);
int pt_arr_tempo_at(int64_t tick,double*bpm);
/* Bind the current UI owner's operations to the project shown on screen. */
void pt_expect_epoch(uint64_t);
unsigned pt_count(void);
unsigned pt_pattern_limit(void);
/* UI/control dry run of the same safe cleanup as a new pattern transaction: 1 yes, 0 full, -1 unavailable. No Store/history writes. */
int pt_arr_pattern_room(unsigned needed);
int pt_info(unsigned,struct pt_entry*);
/* UI-owned copied pr_notes only. No native pointer/reader enters this API.
 * mode 0 pads,1 mixer,2 selected/manual,3 empty with supplied route catalog. */
int pt_capture(const struct pr_note*,unsigned,int64_t,uint64_t,const char*,const int[128],const int[128],unsigned);
int pt_extract(unsigned,int64_t,int64_t);
int pt_variation(unsigned);
int pt_remove(unsigned);
int pt_remove_checked(unsigned,uint64_t);
int pt_extract_checked(unsigned,int64_t,int64_t,uint64_t);
/* Library actions use the displayed Store receipt; all edits are one Undo. */
struct pt_library_item {struct pt_entry entry;unsigned uses,keep,cleanup;};
int pt_library_info(unsigned,struct pt_library_item*);
int pt_library_keep(uint64_t,int,uint64_t);
int pt_library_delete(uint64_t,uint64_t);
int pt_library_cleanup(uint64_t); /* Working entries only; protects Keep and Parts. */
int pt_library_cleanup_unused(uint64_t); /* Explicit confirmed removal includes Keep/Parts, protects song references. */
int pt_library_save(uint64_t clip,const char*,uint64_t,uint64_t*);
int pt_library_insert(uint64_t pattern,uint64_t track,int64_t start,int linked,uint64_t,uint64_t*);
int pt_library_export(uint64_t pattern,uint64_t receipt,char*,size_t);
int pt_library_files(char names[][96],unsigned);
int pt_library_import(const char*filename,int current_kit,uint64_t receipt,uint64_t*);

int pt_history(int direction);
int pt_notes(unsigned,struct pr_note*,unsigned,unsigned char[128]);
/* Pads used by actual library events; unused route-catalog entries stay free. */
int pt_pattern_source_pads(uint64_t mask[2]);
int pt_pad_targets(unsigned,int[128]); /* Known routes plus verified current Program mapping; UI only. */
int pt_note_number(unsigned,int pad);
int pt_pad_number(unsigned,int note);
/* Return the single Synth carrier only when every stored route matches its binding. */
int pt_pattern_synth_pad(unsigned,const char*program,unsigned carrier);
int pt_encode(unsigned,const struct pr_note*,struct step_event*);
int pt_commit(unsigned,const struct pr_plan*);
int pt_commit_clip(unsigned,const struct pr_plan*,uint64_t clip,uint64_t receipt);
int pt_clip_notes(uint64_t clip,struct pr_note*,unsigned,unsigned char loaded[128]);
int pt_clip_row_toggle(uint64_t clip,uint64_t pattern,uint64_t revision,uint64_t receipt,unsigned pad,int *muted);
struct pt_arrangement {uint64_t revision;int64_t length;unsigned tracks,clips,read_only;};
struct pt_arr_track {uint64_t id;char name[32];unsigned muted,solo;unsigned out;int level,pan;unsigned through_source;unsigned synth_slot;unsigned missing_instrument;};
/* UI preflight: 1 active MIDI uses Synth, 0 none, -1 unavailable. */
int pt_arr_requires_synth(void);
struct pt_arr_clip {uint64_t id,track,pattern;int64_t start,length,offset;unsigned muted,audio,frozen;int64_t audio_ticks;uint64_t audio_frames;
    /* Clipboard-owned route survives deleting its source block, within this project. */
    uint64_t instrument,epoch;unsigned bound,pad;char program[128];double source_bpm;unsigned audio_rate;};
int pt_arr_duplicate(const uint64_t*,unsigned,uint64_t*); /* One transaction, with new tracks on overlap. */
uint32_t pt_pattern_colour(unsigned); /* Zero: automatic colour. */
int pt_arr_colours(const uint64_t*,unsigned,uint32_t);
struct pt_arr_audio_take {unsigned track,pad,sources,tap,rate;uint64_t frames;int64_t start,length;char asset[128];double bpm;};
/* Freeze uses immutable rendered files, one atomic Store/history publication.
 * takes are in the same order as ids; no native sample/pad is overwritten. */
int pt_arr_freeze_commit(const uint64_t*ids,const struct pt_arr_audio_take*takes,unsigned count,
 uint64_t epoch,uint64_t receipt);
int pt_arr_unfreeze(const uint64_t*ids,unsigned count,uint64_t epoch,uint64_t receipt);
/* Audio owner: 1 only when all references are frozen; live voices checked separately. */
int pt_arr_synth_frozen(uint64_t id,uint64_t epoch);
/* UI owner. Begin captures copied values; poll commits all results together.
 * directory is the current project's data directory. No audio callback I/O. */
int pt_freeze_begin(const uint64_t*,unsigned,double fallback_bpm,const char*directory);
int pt_freeze_poll(unsigned*percent); /* 0 idle, 1 working, 2 committed, -1 failed */
int pt_freeze_busy(void);
/* UI owner: one batch, including sample registration and the final Store commit. */
struct pt_freeze_view {unsigned stage,part,total,percent;}; /* stage 1 render, 2 register, 3 commit */
int pt_freeze_status(struct pt_freeze_view*);
void pt_freeze_cancel(void);
const char*pt_freeze_error(void);
int pt_arr_audio_reserved(uint64_t mask[2]);
int pt_arr_audio_reserved_for_synth(uint64_t mask[2]); /* allocator adds its own persistent Synth reservations */
int pt_arr_add_audio(const struct pt_arr_audio_take*,unsigned,uint64_t epoch,uint64_t revision,uint64_t*first_clip,unsigned resolved_tracks[3]);
int pt_arr_info(struct pt_arrangement*);
int pt_arr_track_at(unsigned,struct pt_arr_track*);
int pt_arr_clip_at(unsigned,struct pt_arr_clip*);
int pt_arr_clip_by_id(uint64_t,struct pt_arr_clip*);
int pt_arr_clip_asset(uint64_t,char*,size_t);
int pt_arr_clips_mute(const uint64_t*ids,unsigned n,int muted);
/* Unique track IDs; one history step, keeps Solo and block Mute unchanged. */
int pt_arr_tracks_toggle_mute(const uint64_t*ids,unsigned n,int*muted);
int pt_pattern_index(uint64_t);
int pt_arr_import_audio(const struct pt_arr_audio_take*,uint64_t,uint64_t,uint64_t*);
int pt_arr_add_track(const char*,uint64_t*);
int pt_arr_add_clip(uint64_t,unsigned,int64_t,int64_t,uint64_t*);
int pt_arr_copy_independent(uint64_t source,uint64_t track,int64_t start,uint64_t *clip);
int pt_arr_paste_independent(const struct pt_arr_clip*,uint64_t track,int64_t start,uint64_t *clip);
int pt_arr_copy(uint64_t,uint64_t,int64_t,uint64_t*);
int pt_arr_paste(const struct pt_arr_clip*,uint64_t,int64_t,uint64_t*);
int pt_arr_move(uint64_t,uint64_t,int64_t);
int pt_arr_resize(uint64_t,int64_t);
int pt_arr_edit_audio_clip(uint64_t,uint64_t,int64_t start,int64_t length,int64_t offset,uint64_t revision);
int pt_arr_audio_parameters(uint64_t,struct pt_audio_edit*);
int pt_arr_set_audio_parameters(uint64_t,const struct pt_audio_edit*,int64_t offset,int64_t length,double source_bpm,uint64_t revision);
int pt_arr_set_audio_placement(uint64_t,const struct pt_audio_edit*,int64_t start,int64_t offset,int64_t length,double source_bpm,uint64_t revision);
int pt_arr_cut(uint64_t,int64_t,uint64_t*);
int pt_arr_join(uint64_t,uint64_t);
/* Entire adjacent selection: one atomic Undo, including failure on a later pair. */
int pt_arr_join_many(const uint64_t*,unsigned,uint64_t epoch,uint64_t receipt,uint64_t*);
int pt_arr_remove(uint64_t);
int pt_arr_remove_track(uint64_t);
int pt_arr_multi(const uint64_t*ids,unsigned n,int64_t dt,int drow,int mode);
/* Names: pattern (1..63 bytes) and track (1..31 bytes); one history step each. */
int pt_rename(uint64_t pattern,const char*name);
int pt_arr_rename_track(uint64_t track,const char*name);
int pt_arr_track_state(uint64_t,int,int);
int pt_arr_tracks_clear(int solo); /* 0 unmute all, 1 unsolo all; one Undo. */
/* Row mix (out 0 Master, 1-8 A-H, 255 pad route; level dB*10, -600 off; pan -50..50): live, no Undo/serial. */
int pt_arr_track_mix(uint64_t,unsigned,int,int);
/* Reorder rows: one Undo step. */
int pt_arr_track_move(uint64_t,unsigned);
/* Push every row mix to the Arrange audio player (control owner). */
void pt_arr_mix_sync(void);
uint64_t pt_arr_mix_serial(void); /* Separate from edit/record receipt. */
struct pt_track_instrument {char program[128];unsigned pad,synth,output;unsigned char parameters[36];uint64_t id;unsigned follow_input;};
int pt_arr_add_instrument_track(const char*,const struct pt_track_instrument*,uint64_t*); /* Atomic empty track + optional Synth instrument. */
struct pt_track_synth {uint64_t id;unsigned output;int level,pan;unsigned char parameters[36];unsigned follow_input;};
/* Permanent project slots, blocks and row/Seq sources retain DSP definitions. */
int pt_arr_synths(struct pt_track_synth*,unsigned capacity);
/* Read-only preflight: stale unreferenced definitions can be reclaimed on
 * the eventual take commit, in its existing Undo transaction. 1/0/-1. */
int pt_arr_synth_room(void);
int pt_arr_input_synth(struct pt_track_instrument*);
int pt_arr_synth_by_id(uint64_t,struct pt_track_instrument*,char*name,unsigned capacity);
int pt_arr_set_synth_parameter(uint64_t id,unsigned parameter,unsigned value,uint64_t epoch,uint64_t receipt);
/* Lock-free render gate: every MIDI placement of this instrument is muted. */
int pt_arr_synth_muted(uint64_t instrument,uint64_t epoch);
/* Control owner: protect external state used by current song or Undo/Redo.
 * 1 retained, 0 unreachable, -1 unavailable. Slot 0 input is always retained. */
int pt_arr_synth_retained(uint64_t instrument);
int pt_arr_synth_channels(struct am_synth_channel*,unsigned capacity,uint64_t*epoch);
/* All serialized instrument definitions, including currently unused ones. */
int pt_arr_synth_external_states(uint64_t*,unsigned capacity);
int pt_arr_set_synth_channel(const struct am_synth_channel*,uint64_t epoch,uint64_t serial);
/* Row source for the next take; existing blocks have their own binding. */
int pt_arr_instrument(uint64_t,struct pt_track_instrument*);
int pt_arr_clip_instrument(uint64_t,struct pt_track_instrument*);
int pt_arr_set_clip_instrument(uint64_t,const struct pt_track_instrument*,uint64_t epoch,uint64_t serial);
int pt_arr_assign_synth(uint64_t clip,uint64_t instrument,uint64_t epoch,uint64_t serial);
int pt_arr_assign_playback_synth(uint64_t row,uint64_t clip,const struct pt_track_instrument*,
                                 uint64_t epoch,uint64_t serial);
int pt_arr_copy_synth(uint64_t instrument,const char*name,uint64_t epoch,uint64_t serial,uint64_t*out);
#define PT_SYNTH_SLOTS 3u
/* Project owner: stable instrument IDs, never transient runtime voice slots.
 * Read all owners and their guards from one Store snapshot; failure preserves outputs. */
int pt_synth_slots(uint64_t owners[PT_SYNTH_SLOTS],uint64_t*epoch,uint64_t*serial);
int pt_synth_slots_initialized(void);
/* UI migration: preserves independent IDs, freezes shared-input definitions in
 * place, separates aliases, creates missing slots without rows. Caller clones
 * plugin states for new/shared seeds before committing the Mixer mirror. */
int pt_synth_slots_adopt(const struct pt_track_instrument[PT_SYNTH_SLOTS],const struct am_synth_channel[PT_SYNTH_SLOTS],
                        uint64_t epoch,uint64_t serial,uint64_t owners[PT_SYNTH_SLOTS]);
/* slot 1..3 routes all MIDI on the row; 0 restores legacy block routes. */
int pt_arr_track_synth_output(uint64_t row,unsigned slot,uint64_t epoch,uint64_t serial);
/* Slot indices 0..2. Binding does not redirect existing blocks. Empty = ID 0.
 * Rejects duplicate owners and legacy follow-input aliases. */
int pt_synth_slot_bind(unsigned slot,uint64_t instrument,uint64_t epoch,uint64_t serial);
/* Atomically create an independent instrument in an EMPTY permanent slot.
 * Creates no Arrange row. FX/plugin state must already be independently cloned. */
int pt_synth_slot_create(unsigned slot,const char*name,const struct pt_track_instrument*,const struct am_synth_channel*,
                          uint64_t epoch,uint64_t serial,uint64_t*instrument);
/* A new independent instrument AND its owning row, in one Undo transaction.
 * Caller supplies already cloned external state identities, never live DSP. */
int pt_arr_new_synth_track(const char*name,const struct pt_track_instrument*,const struct am_synth_channel*,
                           uint64_t epoch,uint64_t serial,uint64_t*instrument);
int pt_arr_delete_synth(uint64_t instrument,uint64_t epoch,uint64_t serial);
int pt_arr_source_synth(uint64_t row,uint64_t instrument,uint64_t epoch,uint64_t serial);
int pt_arr_set_instrument(uint64_t,const struct pt_track_instrument*,uint64_t epoch,uint64_t serial);
/* Block route: 1 explicit pad / 2 pattern routes / 3 Synth slot / 0 unavailable. */
int pt_arr_audition_target(uint64_t clip,unsigned original_pad,const char*program,unsigned*out);
int pt_arr_length(int64_t);
/* One Store/history transaction. track=0 creates a track; template=0 makes
 * an explicitly unassigned draft. Other templates copy only owned routes. */
int pt_arr_new_pattern(uint64_t track,uint64_t route_template,int64_t start,int64_t length,uint64_t*clip);
/* One MIDI take, one history transaction; no native sequence or WAV is created. */
int pt_arr_record_synth(uint64_t track,int64_t start,int64_t length,const struct step_event*,unsigned,
                      const char*program,unsigned carrier,uint64_t epoch,uint64_t revision,uint64_t*clip);
/* Capture a new Synth row and its settings atomically with the MIDI take. */
int pt_arr_record_synth_setup(uint64_t,int64_t,int64_t,const struct step_event*,unsigned,const char*,unsigned,const struct pt_track_instrument*,uint64_t,uint64_t,uint64_t*);
int pt_arr_record_pads(uint64_t track,int64_t start,int64_t length,const struct step_event*,unsigned,
 const char*program,const int source_notes[128],uint64_t epoch,uint64_t revision,uint64_t*clip);
/* Existing clip, song-time half-open punch range. replace=0 appends;
 * replace=1 removes old onsets in that range, including a silent take.
 * Receipt protects both library and arrangement. Other clip references stay unchanged. */
int pt_arr_record_into(uint64_t clip,int64_t start,int64_t end,const struct step_event*,unsigned,
 const char*program,const int source_notes[128],unsigned replace,uint64_t epoch,uint64_t receipt);
/* Joint audio/MIDI take; copied values, one atomic Store publication. */
int pt_arr_record_bundle(unsigned lane,int64_t start,int64_t length,const struct step_event*,unsigned,
 const char*program,unsigned carrier,const struct pt_arr_audio_take*,unsigned,uint64_t epoch,uint64_t revision,uint64_t*first,unsigned resolved[3]);
int pt_arr_record_bundle_setup(unsigned,int64_t,int64_t,const struct step_event*,unsigned,const char*,unsigned,const struct pt_track_instrument*,const struct pt_arr_audio_take*,unsigned,uint64_t,uint64_t,uint64_t*,unsigned[3]);
int pt_arr_record_pads_bundle(unsigned,int64_t,int64_t,const struct step_event*,unsigned,const char*,const int[128],const struct pt_arr_audio_take*,unsigned,uint64_t,uint64_t,uint64_t*,unsigned[3]);
int pt_arr_variation(uint64_t clip);
int pt_arr_edit_clip(uint64_t clip,uint64_t track,int64_t start,int64_t length,uint64_t expected_revision);
int pt_pattern_assigned(unsigned index);
int pt_pattern_pad_matches(unsigned index,unsigned pad,const char *program);
int pt_pattern_mutes_get(unsigned index,uint64_t out[2]);
int pt_pattern_row_toggle(unsigned index,unsigned pad,uint64_t revision,int *muted);
/* Refresh derived source-sequence masks; 1 changed, 2 unchanged, 0 refused. */
int pt_sequence_mutes_refresh(void);
/* Snapshot must match the displayed complete Pattern, including duplicates.
 * copy=0 removes selected events from only this clip's new remainder.
 * copy=1 leaves the original clip intact. One history transaction. */
int pt_arr_separate(uint64_t clip,uint64_t pattern,uint64_t serial,
    const struct pr_note*,unsigned count,int copy,uint64_t*result_clip);
int pt_arr_separate_clip(uint64_t clip,uint64_t pattern,uint64_t serial,
    const struct pr_note*,unsigned count,int copy,uint64_t*result_clip);
/* Live Seq blocks (Arrange v2 stage 2). UI owner. Events are copied stock notes. */
int pt_link_seq(unsigned index);
int pt_arr_add_sequence_copy(uint64_t track,int64_t start,int seq,const struct step_event*,unsigned,int64_t length,const char*key,const int pad_note[128],uint64_t*clip);
int pt_arr_add_sequence_copy_tempo(uint64_t track,int64_t start,int seq,const struct step_event*,unsigned,int64_t length,const char*key,const int pad_note[128],double bpm,uint64_t*clip);
/* Freeze the source Seq colour together with the independent MIDI copy; one Undo. */
int pt_arr_add_sequence_copy_coloured(uint64_t track,int64_t start,int seq,const struct step_event*,unsigned,int64_t length,const char*key,const int pad_note[128],double bpm,uint32_t colour,uint64_t*clip);
int pt_arr_add_link(uint64_t track,int64_t start,int seq,const struct step_event*,unsigned,int64_t length,const char*key,const int pad_note[128],uint64_t*clip);
int pt_link_sync(unsigned index,const struct step_event*,unsigned,int64_t length,const char*key,const int pad_note[128]);
const char*pt_error(void);
void pt_archive_save(void*,void*,void(*)(void*,void*));
void pt_archive_load(void*,void*,void(*)(void*,void*));
int pt_archive_read(void*,void*,int(*)(void*,void*));
#ifdef __cplusplus
}
#include "arrangement.h"
#include "arrangement_native_plan.h"
namespace am_pattern {
class NativePlaybackMaterial;
int pt_prepare_song(PreparedArrangement&);
int pt_prepare_song_all(PreparedArrangement&);
bool pt_prepared_current(const PreparedArrangement&);
int pt_prepare_native_plan(const NativeDestination&,NativeArrangementPlan&);
bool pt_native_plan_current(const NativeArrangementPlan&,const NativeDestination&);
/* Control owner only; independent native Events, no transport/destination lease.
 * Rechecks Store currency after native preparation. Failure preserves out;
 * replacement destroys previous native material outside the Store mutex. */
int pt_prepare_native_material(const NativeDestination&,std::shared_ptr<const NativePlaybackMaterial>&);
}
#endif
#endif
