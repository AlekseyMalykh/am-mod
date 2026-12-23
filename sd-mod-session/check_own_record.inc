/* Real Recorder/Store/UI with a value-only independent audio boundary. */
static void check_own_record(void){
 sample_record_arrange_close();arrange_close();pt_reset();arrange_epoch=pt_epoch();tr=2;arrange_own=0;arrange_play_state=0;arrange_play_forward_until=0;
 atomic_store(&shown,1);arrange_open();sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);
 assert(sample_record_ui_track_setup(1,0,32));select_midi_mode(0);select_pads_source(0);assert(record_count_in_arrange_set(1));
 own_record_test=1;arrange_loop=0;arrange_cursor=480;arrange_cursor_request=0;
 unsigned renders=render_calls,plays=play_injections;int mutations=ops;
 assert(arrange_midi_start(480));
 assert(arrange_own&&arrange_play_state==1&&tr==2&&own_record_starts==1&&own_record_start_tick==480&&own_record_beats==4);
 assert(record_count_in_active()==RCI_ARRANGE&&record_count_in_left()==4);
 struct step_event note={0};note.type=3;note.data[32]=15;note.data[34]=100;float velocity=.75f;memcpy(note.data,&velocity,4);
 assert(song_ui_arrange_midi_input(0,&note)&&song_ui_arrange_midi_input(0,NULL));assert(!arrange_midi.count);
 count_wall+=10000;independent_frame=128;arrange_play_tick();assert(arrange_play_state==1&&record_count_in_left()==4);
 /* Audio completion, not the wall timer, admits MIDI. */
 record_count_in_audio_progress(RCI_ARRANGE,0);independent_status=2;own_record_tick=720;
 assert(arrange_play_state==1&&song_ui_arrange_midi_input(0,&note));
 assert(atomic_load(&arrange_midi_phase)==2&&!record_count_in_active()&&arrange_midi.count==1);
 own_record_tick=960;assert(song_ui_arrange_midi_input(0,NULL));
 press_record(0x51,0);arrange_play_tick();assert(!arrange_play_state&&!arrange_own&&tr==2);
 struct pt_arrangement a;struct pt_arr_clip clip;assert(pt_arr_info(&a)&&a.clips==1&&pt_arr_clip_by_id(arrange_selected,&clip));
 assert(clip.start==480&&clip.length==480&&renders==render_calls&&plays==play_injections&&ops==mutations);
 uint64_t first_clip=clip.id;
 assert(pt_history(-1)&&pt_arr_info(&a)&&!a.clips&&pt_history(1));
 /* Repeated take and natural end retain the last independent position. */
 assert(record_count_in_arrange_set(0));arrange_play_forward_until=0;assert(arrange_midi_start(1200));
 assert(arrange_own&&own_record_starts==2&&!own_record_beats);independent_status=2;own_record_tick=1200;arrange_play_tick();arrange_midi_tick();
 assert(song_ui_arrange_midi_input(0,&note));own_record_tick=1680;independent_status=0;arrange_play_tick();
 assert(!atomic_load(&arrange_midi_phase)&&!arrange_own&&pt_arr_info(&a)&&a.clips==2);
 assert(pt_arr_clip_by_id(arrange_selected,&clip)&&clip.start==1200&&clip.length==480);
 /* Stop during pre-roll cancels the shared display without creating data. */
 assert(record_count_in_arrange_set(1));arrange_play_forward_until=0;uint64_t before=pt_serial();assert(arrange_midi_start(2000));
 assert(record_count_in_active());press_record(0x51,0);arrange_play_tick();assert(!record_count_in_active()&&!atomic_load(&arrange_midi_phase)&&pt_serial()==before);
 assert(renders==render_calls&&plays==play_injections&&ops==mutations&&tr==2);
 assert(record_count_in_arrange_set(0));
 for(unsigned mode=1;mode<=2;++mode){
  assert(pt_arr_clip_by_id(first_clip,&clip));arrange_selected=clip.id;arrange_row=arrange_track_index(clip.track);arrange_play_forward_until=0;
  select_midi_mode(mode);assert(arrange_midi_start(480)&&arrange_own);independent_status=2;own_record_tick=480;arrange_play_tick();arrange_midi_tick();
  own_record_tick=600;if(mode==1)assert(song_ui_arrange_midi_input(0,&note));
  own_record_tick=720;if(mode==1)assert(song_ui_arrange_midi_input(0,NULL));
  unsigned refreshed=own_record_refreshes,stopped=independent_stops;
  before=pt_serial();press_record(0x50,0);assert(!atomic_load(&arrange_midi_phase)&&arrange_play_state==2&&pt_serial()!=before);
  arrange_play_tick();assert(own_record_refreshes>refreshed&&independent_stops==stopped&&arrange_play_state==2&&arrange_own_receipt==pt_serial());
  assert(pt_arr_clip_by_id(first_clip,&clip)&&clip.start==480&&clip.length==480);
  arrange_transport_stop(0);arrange_play_tick();
 }
 /* Pads retain a Pads instrument; they do not become Synth takes. */
 select_midi_mode(0);assert(sample_record_ui_track_setup(0,0,32));select_pads_source(1);arrange_play_forward_until=0;
 assert(arrange_midi_start(2500)&&arrange_own&&arrange_midi_pads);independent_status=2;own_record_tick=2500;arrange_play_tick();arrange_midi_tick();
 note.data[32]=36;assert(song_ui_arrange_midi_input(0,&note));own_record_tick=2740;assert(song_ui_arrange_midi_input(0,NULL));press_record(0x51,0);arrange_play_tick();
 struct pt_track_instrument instrument;assert(pt_arr_clip_by_id(arrange_selected,&clip)&&pt_arr_clip_instrument(clip.id,&instrument)&&!instrument.synth);
 /* Punch-out leaves own playback running. A repeated Rec counts musical
  * ticks from its audio clock, even when wall time does not advance. */
 assert(sample_record_ui_track_setup(1,0,32));select_pads_source(0);note.data[32]=15;arrange_play_forward_until=0;
 assert(arrange_midi_start(4000)&&arrange_own);independent_status=2;own_record_tick=4000;arrange_play_tick();arrange_midi_tick();
 press_record(0x50,0);assert(!atomic_load(&arrange_midi_phase)&&arrange_play_state==2);
 assert(record_count_in_arrange_set(1)&&arrange_midi_start(-1));arrange_midi_tick();assert(record_count_in_left()==4);
 count_wall+=10000;arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==1&&record_count_in_left()==4);
 own_record_tick=7840;arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==2&&arrange_midi.from==7840&&!record_count_in_active());
 assert(song_ui_arrange_midi_input(0,&note));own_record_tick=8080;press_record(0x51,0);arrange_play_tick();
 assert(!arrange_play_state&&renders==render_calls&&plays==play_injections&&ops==mutations&&tr==2);
 own_record_test=0;assert(record_count_in_arrange_set(0));
 puts("PASS own MIDI recording: real UI/Store, Synth/Pads, Overdub/silent Replace, nonzero start, PCM countdown display immune to wall time, excludes pre-count taps, Stop saves with Undo/Redo, repeated punch Rec with musical count-in, natural-end held note, cancel during count-in; zero Seq128 renders/Song edits/native Play");
}
