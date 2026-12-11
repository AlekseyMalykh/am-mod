/* Real Recorder/Arrange state machine; physical producer/monitor is checked separately. */
static unsigned pads_program_valid=1;
int workflow_pads_record_prepare(char *key,unsigned capacity,int notes[128]){
 snprintf(key,capacity,"program");for(unsigned i=0;i<128;++i)notes[i]=-1;
 notes[0]=36;notes[17]=42;notes[127]=75;return (int)pads_program_valid;
}
int workflow_pads_record_valid(void){return (int)pads_program_valid;}
static void select_pads_source(unsigned enabled){
 for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 press_record(0x6f,0); /* First source row: direct Record source selector. */
 for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 if(!enabled)sample_record_ui_control(0x64,1,0);
 press_record(0x6f,0);
 press_record(B2,0);assert(sample_record_ui_pads_requested()==(int)enabled);
 /* The full Settings path remains available, with the same selected value. */
 press_record(B2,0);
 for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 for(unsigned i=0;i<3;++i)sample_record_ui_control(0x64,1,0);
 press_record(0x6f,0);for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);if(!enabled)sample_record_ui_control(0x64,1,0);press_record(0x6f,0);
 press_record(B2,0);assert(sample_record_ui_pads_requested()==(int)enabled);
}
static void check_pads_record(void){
 tr=2;arrange_play_stop(0);sample_record_arrange_close();pt_reset();arrange_epoch=pt_epoch();pt_expect_epoch(pt_epoch());arrange_open();
 sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);assert(sample_record_ui_track_setup(1,0,32));assert(sample_record_ui_midi_requested()&&!sample_record_ui_audio_requested());
 synth_mode=1;select_pads_source(1);assert(!synth_mode&&sample_record_ui_midi_requested()&&!sample_record_ui_audio_requested()&&song_ui_arrange_pads_monitoring());
 unsigned old_occupied=occupied;occupied=0x8001;sample_record_ui_tick(1);uint64_t pad_colour=0,empty_colour=1;
 atomic_store(&pads_shown,1);assert(!song_ui_pads_active()&&!song_ui_pattern_pads());
 assert(sample_record_ui_light(0,&pad_colour)&&pad_colour&&sample_record_ui_light(1,&empty_colour)&&!empty_colour);
 sample_record_ui_minimize(1);assert(sample_record_ui_light(15,&pad_colour)&&pad_colour&&!song_ui_pattern_pads());sample_record_ui_minimize(0);
 occupied=old_occupied;
 atomic_store(&arrange_naming,1);assert(!song_ui_arrange_pads_monitoring());atomic_store(&arrange_naming,0);
 atomic_store(&arrangement_editor,1);assert(!song_ui_arrange_pads_monitoring());atomic_store(&arrangement_editor,0);
 atomic_store(&shown,0);assert(!song_ui_arrange_pads_monitoring()&&!sample_record_ui_light(0,&pad_colour));atomic_store(&shown,1);
 assert(record_count_in_set(0));arrange_play_forward_until=0;
 unsigned auto_lane=sample_record_ui_midi_lane();sample_record_ui_control(0x12,127,0);assert(sample_record_ui_midi_lane()==auto_lane);
 unsigned starts=native_starts;uint64_t before=pt_serial();press_record(0x50,0);assert(sample_record_ui_armed());press_record(0x52,0);
 arrange_play_ready_at=0;arrange_play_tick();tick_record=0;arrange_midi_tick();assert(arrange_midi_pads&&song_ui_arrange_midi_status(NULL)==2);
 struct step_event note={0};note.type=3;float velocity=.63f;memcpy(note.data,&velocity,4);note.data[34]=80;
 tick_record=120;note.data[32]=36;assert(song_ui_arrange_midi_input(0,&note));
 tick_record=240;note.data[32]=42;assert(song_ui_arrange_midi_input(1,&note));
 tick_record=360;assert(song_ui_arrange_midi_input(0,NULL));
 tick_record=480;note.data[32]=75;assert(song_ui_arrange_midi_input(15,&note));
 tick_record=600;assert(song_ui_arrange_midi_input(1,NULL));tick_record=960;
 assert(pt_serial()==before);press_record(0x50,0);assert(native_starts==starts&&pt_serial()==before+1&&arrange_play_state==2);
 struct pt_arrangement a;struct pt_arr_clip clip;assert(pt_arr_info(&a)&&a.clips==1&&a.tracks==1&&pt_arr_clip_at(0,&clip)&&!clip.audio);
 int index=pt_pattern_index(clip.pattern);struct pr_note notes[3];assert(index>=0&&pt_notes((unsigned)index,notes,3,NULL)==3);
 assert(notes[0].sound==0&&notes[1].sound==17&&notes[2].sound==127);assert(!memcmp(notes[2].event.data,&velocity,4));
 int64_t duration;memcpy(&duration,notes[2].event.data+24,8);assert(duration==480); /* held pad closes at Stop */
 assert(pt_history(-1)&&!pt_count());assert(pt_arr_info(&a)&&!a.tracks&&!a.clips);assert(pt_history(1)&&pt_count()==1);
 tick_record=0;arrange_row=0;before=pt_serial();assert(arrange_midi_start(0)&&arrange_midi_lane==1&&!arrange_midi_track&&pt_serial()==before);
 arrange_midi_tick();note.data[32]=36;tick_record=120;assert(song_ui_arrange_midi_input(0,&note));tick_record=480;arrange_midi_finish();
 assert(pt_arr_info(&a)&&a.tracks==2&&a.clips==2&&pt_serial()==before+1);struct pt_arr_clip moved;assert(pt_arr_clip_by_id(arrange_selected,&moved)&&moved.start==0&&moved.track!=clip.track);
 assert(pt_history(-1)&&pt_arr_info(&a)&&a.tracks==1&&a.clips==1);arrange_row=0;
 struct pt_track_instrument other={.synth=1};uint64_t synth_track;assert(pt_arr_add_instrument_track("Synth test",&other,&synth_track));arrange_row=1;tick_record=1200;before=pt_serial();
 assert(arrange_midi_start(-1)&&arrange_midi_lane==1&&arrange_midi_track==synth_track&&pt_serial()==before);arrange_midi_tick();note.data[32]=36;tick_record=1320;assert(song_ui_arrange_midi_input(0,&note));tick_record=1440;arrange_midi_finish();
 struct pt_track_instrument block_sound;assert(pt_arr_clip_by_id(arrange_selected,&moved)&&moved.track==synth_track&&pt_arr_clip_instrument(moved.id,&block_sound)&&!block_sound.synth&&!block_sound.program[0]);
 assert(pt_arr_info(&a)&&a.tracks==2&&a.clips==2&&pt_arr_instrument(synth_track,&other)&&other.synth);
 assert(pt_history(-1)&&pt_history(-1)&&pt_arr_info(&a)&&a.tracks==1&&a.clips==1);arrange_row=0;before=pt_serial();
 tick_record=960;assert(arrange_midi_start(960));arrange_midi_tick();tick_record=1080;note.data[32]=36;assert(song_ui_arrange_midi_input(0,&note));
 pads_program_valid=0;tick_record=1200;arrange_midi_finish();assert(pt_serial()==before&&pt_count()==1);pads_program_valid=1;
 tr=2;arrange_play_stop(0);sample_record_ui_minimize(0);select_pads_source(0);
 puts("PASS Pads MIDI Arrange: source selection, real arm/Play/Seq Rec punch-out, A/B/H pad routes, velocity and held duration, no WAV/Store writes during take, one Undo/Redo, playback continues, occupied MIDI uses new lane, Pads on Synth-preferred row retain their own sound and the row's Synth, project/program fault refusal");
}
