static unsigned own_distinct_sources;
static void own_audio_feed(unsigned first,unsigned count){
 static const struct am_arrange_tempo_segment tempo={0,0,120,0};float l[128],r[128];
 for(unsigned at=first;at<first+count;){unsigned frames=first+count-at;if(frames>128)frames=128;
  for(unsigned n=0;n<frames;++n){l[n]=.2f;r[n]=-.1f;}
  if(sample_record_audio_begin(frames,44100)){
   for(unsigned row=0;row<3;++row)if(captured.row[row].enabled){
    if(own_distinct_sources)for(unsigned n=0;n<frames;++n)l[n]=r[n]=.25f*row;
    sample_record_audio_source(captured.row[row].source,captured.tap,l,r,1,1);
   }
   struct am_arrange_capture_span s={0};s.epoch=pt_epoch();s.frame=at;s.frames=frames;s.rate=44100;s.looping=captured.loop_count!=0;s.from=own_record_start_tick;s.to=s.looping?own_record_to:15360;
   s.begin_seconds=s.from/1920.L;s.end_seconds=s.to/1920.L;s.tempo=(struct am_arrange_tempo_prepared){&tempo,1};
   sample_record_audio_timeline(&s);sample_record_audio_commit(1,0,-1);
  }
  at+=frames;own_record_tick=own_record_start_tick+(int64_t)((uint64_t)at*1920/44100);independent_frame+=frames;
  arrange_tick();usleep(50);
 }
}
static void finish_own_audio(void){for(unsigned n=0;n<2000&&rear_native_busy();++n){arrange_tick();usleep(1000);}assert(!rear_native_busy());}
static void check_own_joint_punch(void){
 sample_record_arrange_close();arrange_close();pt_reset();arrange_epoch=pt_epoch();tr=2;arrange_open();record_mix.source_split=0;
 sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);assert(sample_record_ui_track_setup(1,0,1));select_midi_mode(0);assert(record_count_in_arrange_set(0));
 arrange_loop=arrange_loop_explicit=0;arrange_play_forward_until=0;
 assert(arrange_midi_start(480)&&arrange_own&&arrange_midi_audio);wait_state(SAMPLE_RECORD_WAITING);independent_status=2;arrange_play_tick();arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==1);
 own_audio_feed(0,128);assert(atomic_load(&arrange_midi_phase)==2&&arrange_midi.from==480);
 struct step_event note={0};note.type=3;note.data[32]=15;note.data[34]=100;float velocity=.75f;memcpy(note.data,&velocity,4);assert(song_ui_arrange_midi_input(0,&note));
 own_audio_feed(128,11025-128);assert(song_ui_arrange_midi_input(0,NULL));press_record(0x51,0);wait_state(SAMPLE_RECORD_READY);complete_record=1;finish_own_audio();
 struct pt_arrangement a;assert(pt_arr_info(&a)&&a.clips==2&&a.tracks==2);
 for(unsigned i=0;i<2;++i){struct pt_arr_clip clip;assert(pt_arr_clip_at(i,&clip)&&clip.start==480&&clip.length==480);}
 assert(pt_history(-1)&&pt_arr_info(&a)&&!a.clips&&pt_history(1));
 /* Audio punch into own playback waits four musical beats before writing. */
 assert(sample_record_ui_track_setup(1,0,32));arrange_play_forward_until=0;assert(arrange_midi_start(4000));independent_status=2;own_record_tick=4000;arrange_play_tick();arrange_midi_tick();press_record(0x50,0);assert(arrange_play_state==2);
 assert(sample_record_ui_track_setup(2,32,1)&&record_count_in_arrange_set(1));press_record(0x50,0);wait_state(SAMPLE_RECORD_WAITING);assert(captured.arrange_count_in_ticks==3840&&record_count_in_active()==RCI_ARRANGE);
 own_audio_feed(0,88200);assert(!sample_record_frames()&&sample_record_state()==SAMPLE_RECORD_WAITING);
 own_audio_feed(88200,11025);assert(sample_record_start_tick()==3840&&!record_count_in_active());press_record(0x51,0);wait_state(SAMPLE_RECORD_READY);complete_record=1;finish_own_audio();
 struct pt_arr_clip clip;assert(pt_arr_info(&a)&&a.clips==3&&pt_arr_clip_by_id(arrange_selected,&clip)&&clip.audio&&clip.start==7840&&clip.length==480);
 assert(record_count_in_arrange_set(0));
 puts("PASS own joint/punch UI: audio defines shared first sample for Synth MIDI + WAV, a single Undo restores the take; repeated audio Rec waits four own-clock beats and places WAV at the actual punch position");
}
static void check_own_pads_overdub(void){
 sample_record_arrange_close();arrange_close();pt_reset();arrange_epoch=pt_epoch();tr=2;arrange_own=arrange_play_state=0;arrange_play_forward_until=0;
 arrange_open();sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);assert(sample_record_ui_track_setup(0,0,32));
 select_pads_source(1);select_midi_mode(1);assert(record_count_in_arrange_set(0));arrange_loop=arrange_loop_explicit=0;
 int map[128];char key[128];assert(workflow_pads_record_prepare(key,sizeof key,map));
 struct step_event note={0};note.type=3;note.data[32]=36;note.data[34]=100;float velocity=.75f;memcpy(note.data,&velocity,4);int64_t gate=120;memcpy(note.data+24,&gate,8);
 struct pt_arrangement a;assert(pt_arr_info(&a));uint64_t id=0,other=0;assert(pt_arr_record_pads(0,0,3840,&note,1,key,map,pt_epoch(),a.revision,&id));
 struct pt_arr_clip clip,original;assert(pt_arr_clip_by_id(id,&original)&&pt_arr_copy(id,original.track,3840,&other));
 arrange_selected=id;arrange_row=0;assert(arrange_midi_start(0)&&arrange_own);independent_status=2;own_record_tick=0;arrange_play_tick();arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==2);
 own_record_tick=240;note.data[32]=42;assert(song_ui_arrange_midi_input(1,&note));own_record_tick=480;assert(song_ui_arrange_midi_input(1,NULL));
 unsigned refreshed=own_record_refreshes,stopped=independent_stops;own_record_tick=720;press_record(0x50,0);arrange_play_tick();
 assert(!atomic_load(&arrange_midi_phase)&&arrange_play_state==2&&own_record_refreshes>refreshed&&independent_stops==stopped&&arrange_own_receipt==pt_serial());
 struct pr_note notes[8];assert(pt_arr_clip_by_id(id,&clip)&&clip.pattern!=original.pattern&&pt_notes((unsigned)pt_pattern_index(clip.pattern),notes,8,NULL)==2);
 assert(notes[0].event.time==0&&notes[0].event.data[32]==36&&notes[1].event.time==240&&notes[1].event.data[32]==42);
 assert(pt_arr_clip_by_id(other,&clip)&&clip.pattern==original.pattern&&pt_notes((unsigned)pt_pattern_index(clip.pattern),notes,8,NULL)==1);
 /* The recorder receipt must not authorize unrelated edits. */
 uint64_t unrelated=0;assert(pt_arr_add_track("Unrelated edit",&unrelated));arrange_live_update();arrange_play_tick();assert(!arrange_play_state&&independent_stops>stopped);
 puts("PASS ordinary Pads Overdub own UI: old+new notes retained, shared copy untouched, Record punch-out publishes content and preserves Play; unrelated Store edit still stops safely");
}
static void check_own_audio_loop(void){
 sample_record_arrange_close();arrange_close();pt_reset();arrange_epoch=pt_epoch();tr=2;arrange_own=arrange_play_state=0;occupied=complete_record=0;arrange_open();
 record_mix.source_split=0;sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);assert(sample_record_ui_track_setup(2,32,0));
 select_loop_once(0);assert(record_count_in_arrange_set(0));arrange_loop=arrange_loop_explicit=1;arrange_loop_start=1920;arrange_loop_end=2880;arrange_play_forward_until=0;
 own_record_test=1;unsigned renders=render_calls,plays=play_injections;int mutations=ops;
 press_record(0x50,0);press_record(0x52,0);wait_state(SAMPLE_RECORD_WAITING);
 assert(arrange_own&&arrange_record_take&&captured.loop_count>2&&own_record_to==2880&&tr==2);
 independent_status=2;arrange_play_tick();own_audio_feed(0,45100);
 press_record(0x51,0);wait_state(SAMPLE_RECORD_READY);finish_own_audio();
 struct pt_arrangement a;assert(pt_arr_info(&a)&&a.clips==3&&a.tracks==3&&!arrange_play_state);
 for(unsigned i=0;i<3;++i){struct pt_arr_clip c;assert(pt_arr_clip_at(i,&c)&&c.audio&&c.start==1920&&c.length==(i<2?960:44));}
 assert(pt_history(-1)&&pt_arr_info(&a)&&a.clips==2&&pt_history(1));
 /* One pass closes the WAV on its exact right sample, then UI stops Play. */
 select_loop_once(1);arrange_play_forward_until=0;press_record(0x50,0);press_record(0x52,0);wait_state(SAMPLE_RECORD_WAITING);assert(arrange_own&&captured.loop_count==1);
 independent_status=2;arrange_play_tick();own_audio_feed(0,22050);finish_own_audio();arrange_play_tick();
 assert(pt_arr_info(&a)&&a.clips==4&&!arrange_play_state);struct pt_arr_clip last;assert(pt_arr_clip_by_id(arrange_selected,&last)&&last.audio&&last.start==1920&&last.length==960);
 assert(renders==render_calls&&plays==play_injections&&ops==mutations&&tr==2);
 sample_record_arrange_close();arrange_close();pt_reset();arrange_epoch=pt_epoch();arrange_open();sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);
 assert(sample_record_ui_track_setup(0,0,32));select_pads_source(1);select_midi_mode(3);select_loop_once(0);assert(record_count_in_arrange_set(0));
 arrange_loop=arrange_loop_explicit=1;arrange_loop_start=1920;arrange_loop_end=3840;arrange_play_forward_until=0;
 assert(arrange_midi_start(1920)&&arrange_own&&arrange_play_looping);independent_status=2;own_record_tick=1920;arrange_play_tick();arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==2);
 struct step_event note={0};note.type=3;note.data[32]=36;note.data[34]=100;float velocity=.75f;memcpy(note.data,&velocity,4);
 own_record_tick=2160;assert(song_ui_arrange_midi_input(0,&note));own_record_tick=2400;assert(song_ui_arrange_midi_input(0,NULL));
 unsigned refreshed=own_record_refreshes;
 own_record_tick=3840;count_wall+=50000;arrange_midi_tick();assert(arrange_loop_clock.pass==1&&pt_arr_info(&a)&&a.clips==1);
 arrange_play_tick();assert(own_record_refreshes>refreshed&&arrange_own_receipt==pt_serial()&&arrange_play_state==2);refreshed=own_record_refreshes;
 own_record_tick=4080;note.data[32]=42;assert(song_ui_arrange_midi_input(1,&note));own_record_tick=5760;arrange_midi_tick();assert(arrange_loop_clock.pass==2);
 struct pr_note notes[8];assert(pt_arr_clip_by_id(arrange_selected,&last)&&pt_notes((unsigned)pt_pattern_index(last.pattern),notes,8,NULL)==2);
 press_record(0x50,0);arrange_play_tick();assert(!atomic_load(&arrange_midi_phase)&&arrange_play_state==2&&own_record_refreshes>refreshed&&arrange_own_receipt==pt_serial());
 /* Re-arm inside an already running own Loop: wait for its next boundary. */
 own_record_tick=6000;assert(arrange_midi_start(-1));arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==1);
 own_record_tick=7680;arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==2&&arrange_midi.from==1920);
 own_record_tick=7920;note.data[32]=36;assert(song_ui_arrange_midi_input(0,&note));own_record_tick=8040;press_record(0x51,0);arrange_play_tick();
 assert(!arrange_play_state&&renders==render_calls&&plays==play_injections&&ops==mutations&&tr==2);
 check_own_joint_punch();assert(renders==render_calls&&plays==play_injections&&ops==mutations&&tr==2);
 check_own_pads_overdub();
 own_record_test=0;select_midi_mode(0);arrange_loop=arrange_loop_explicit=0;
 puts("PASS own audio/Loop UI: real WAV writer -> durable full/partial passes -> separate Store rows/Undo, exact One pass, native stopped; MIDI Loop Overdub uses cumulative own lap instead of UI time and supports re-arm while Loop plays; no Seq128/native Play/Song mutation");
}
