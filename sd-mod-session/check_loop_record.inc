static void check_loop_record(void){
 tr=2;arrange_play_stop(0);sample_record_arrange_close();pt_reset();arrange_epoch=pt_epoch();pt_expect_epoch(pt_epoch());arrange_open();
 struct pt_arrangement a;assert(pt_arr_info(&a));struct step_event base_note={0};base_note.type=3;base_note.data[32]=36;base_note.data[34]=100;float velocity=.72f;memcpy(base_note.data,&velocity,4);int64_t gate=120;memcpy(base_note.data+24,&gate,8);
 int map[128];char key[128];assert(workflow_pads_record_prepare(key,sizeof key,map));uint64_t id=0;assert(pt_arr_record_pads(0,0,1920,&base_note,1,key,map,pt_epoch(),a.revision,&id));
 arrange_selected=id;arrange_row=0;sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);select_pads_source(1);select_midi_mode(3);assert(record_count_in_set(0));arrange_play_forward_until=0;
 unsigned starts=native_starts,plays=play_injections;uint64_t receipt=pt_serial();press_record(0x50,0);
 int64_t visible_from,visible_to;assert(arrange_visible_loop(&visible_from,&visible_to)&&visible_from==0&&visible_to==1920);
 press_record(0x52,0);
 assert(arrange_play_looping&&requested_render_from==0&&requested_render_to==1920&&arrange_midi_mode==3);
 arrange_play_ready_at=0;arrange_play_tick();tick_record=0;arrange_midi_tick();assert(song_ui_arrange_midi_status(NULL)==2);
 struct step_event note=base_note;note.data[32]=42;tick_record=240;assert(song_ui_arrange_midi_input(1,&note));tick_record=480;assert(song_ui_arrange_midi_input(1,NULL));
 assert(pt_serial()==receipt);tick_record=1800;arrange_midi_tick();tick_record=1920;arrange_midi_tick();assert(pt_serial()==receipt+1&&arrange_loop_clock.pass==1&&!arrange_midi.count&&arrange_midi.active&&arrange_play_state==2);
 struct pt_arr_clip clip;struct pr_note notes[8];assert(pt_arr_clip_by_id(id,&clip)&&pt_notes((unsigned)pt_pattern_index(clip.pattern),notes,8,NULL)==2);
 unsigned live=live_render_calls;arrange_live_retry_after=0;arrange_live_update();assert(live_render_calls==live+1&&native_starts==starts&&play_injections==plays+1);
 note.data[32]=75;tick_record=2160;assert(song_ui_arrange_midi_input(15,&note));tick_record=3700;arrange_midi_tick();tick_record=3840;arrange_midi_tick();
 assert(arrange_loop_clock.pass==2&&pt_arr_clip_by_id(id,&clip)&&pt_notes((unsigned)pt_pattern_index(clip.pattern),notes,8,NULL)==3);memcpy(&gate,notes[2].event.data+24,8);assert(gate==1680);
 assert(song_ui_arrange_midi_input(15,NULL));
 press_record(MINUS,1);assert(pt_arr_clip_by_id(id,&clip)&&pt_notes((unsigned)pt_pattern_index(clip.pattern),notes,8,NULL)==2&&song_ui_arrange_midi_status(NULL)==2);
 note.data[32]=42;tick_record=4080;assert(song_ui_arrange_midi_input(1,&note));receipt=pt_serial();press_record(MINUS,1);assert(!arrange_midi.count&&pt_serial()==receipt);
 press_record(MINUS,1);assert(pt_arr_clip_by_id(id,&clip)&&pt_notes((unsigned)pt_pattern_index(clip.pattern),notes,8,NULL)==1);
 tick_record=5500;arrange_midi_tick();receipt=pt_serial();tick_record=5760;arrange_midi_tick();assert(pt_serial()==receipt);
 note.data[32]=42;tick_record=6000;assert(song_ui_arrange_midi_input(1,&note));tick_record=6240;press_record(0x51,0);
 assert(!song_ui_arrange_midi_status(NULL)&&arrange_play_state==2&&pt_arr_clip_by_id(id,&clip)&&pt_notes((unsigned)pt_pattern_index(clip.pattern),notes,8,NULL)==2);
 assert(pt_history(-1)&&pt_arr_clip_by_id(id,&clip)&&pt_notes((unsigned)pt_pattern_index(clip.pattern),notes,8,NULL)==1);assert(pt_history(1));
 /* 4 Dec 2026: Seq Rec while the loop keeps playing records passes again, no Stop or mode change. */
 select_midi_mode(0);receipt=pt_serial();press_record(0x50,0);assert(song_ui_arrange_midi_status(NULL)>=1&&arrange_midi_mode==3);tick_record=6300;arrange_midi_tick();assert(song_ui_arrange_midi_status(NULL)==2);
 note.data[32]=42;tick_record=6400;assert(song_ui_arrange_midi_input(1,&note));tick_record=6500;assert(song_ui_arrange_midi_input(1,NULL));
 tick_record=7600;arrange_midi_tick();tick_record=7680;arrange_midi_tick();assert(pt_serial()>receipt&&pt_arr_clip_by_id(id,&clip)&&pt_notes((unsigned)pt_pattern_index(clip.pattern),notes,8,NULL)==3);
 press_record(0x51,0);assert(!song_ui_arrange_midi_status(NULL)&&arrange_play_state==2);assert(pt_history(-1));
 tr=2;arrange_play_stop(0);sample_record_ui_minimize(0);select_midi_mode(3);arrange_play_forward_until=0;press_record(0x50,0);press_record(0x52,0);arrange_play_ready_at=0;arrange_play_tick();tick_record=0;arrange_midi_tick();tick_record=240;assert(song_ui_arrange_midi_input(1,&note));receipt=pt_serial();tick_record=200;arrange_midi_tick();assert(!song_ui_arrange_midi_status(NULL)&&pt_serial()==receipt);
 tr=2;arrange_play_stop(0);assert(pt_arr_clip_by_id(id,&clip)&&pt_arr_length(5760));uint64_t shifted=0;assert(pt_arr_copy(id,clip.track,3840,&shifted));arrange_selected=shifted;sample_record_ui_minimize(0);select_midi_mode(3);arrange_play_forward_until=0;
 press_record(0x50,0);press_record(0x52,1);assert(requested_render_from==3840&&requested_render_to==5760);arrange_play_ready_at=0;arrange_play_tick();tick_record=0;arrange_midi_tick();
 tick_record=240;assert(song_ui_arrange_midi_input(1,&note));tick_record=1800;arrange_midi_tick();tick_record=0;arrange_midi_tick();assert(arrange_loop_clock.pass==1&&song_ui_arrange_midi_status(NULL)==2);
 assert(pt_arr_clip_by_id(shifted,&clip)&&pt_notes((unsigned)pt_pattern_index(clip.pattern),notes,8,NULL)==3);receipt=pt_serial();tick_record=50;assert(song_ui_arrange_midi_input(1,NULL));assert(!arrange_midi.count);
 /* Terminal playback-update failure ends input, preserving completed Store passes. */
 live_render_result=-1;arrange_live_retry_after=arrange_live_failed_serial=0;arrange_live_update();assert(!song_ui_arrange_midi_status(NULL)&&pt_serial()==receipt);live_render_result=0;
 tr=2;arrange_play_stop(0);select_midi_mode(0);select_pads_source(0);arrange_midi_mode=0;arrange_loop=arrange_play_looping=0;arrange_record_loop_to=0;
 puts("PASS Loop Overdub Recorder: re-arm by Seq Rec while the loop plays (auto Loop mode), fixed block loop, cumulative clock, per-lap additions and one Undo, live rerender without Play restart, held boundary/late Off, current-lap clear, empty laps, partial Stop, rollback preserves completed passes and zero WAV starts");
}
