static void check_track_record(void){
 sample_record_arrange_close();arrange_play_stop(0);tr=2;pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();arrange_open();
 arrange_track_focus=1;arrange_loop=arrange_play_looping=0;arrange_selected=arrange_multi_count=0;assert(record_count_in_set(0));
 struct pt_arr_track pads,other,synth,audio;
 assert(arrange_create_track(0)&&pt_arr_track_at(0,&pads));assert(arrange_create_track(0)&&pt_arr_track_at(1,&other));
 assert(arrange_create_track(1)&&pt_arr_track_at(2,&synth));assert(arrange_create_track(2)&&pt_arr_track_at(3,&audio));
 arrange_row=0;uint64_t before=pt_serial();press_record(0x49,0);
 assert(arrange_arm_midi==pads.id&&!arrange_arm_audio&&arrange_arm_owned&&sample_record_ui_minimized()&&!sample_record_ui_armed()&&sample_record_ui_pads_requested()&&pt_serial()==before);
 unsigned ready_led=0;assert(song_ui_button_light(0x49,&ready_led)&&ready_led==2);
 assert(!strcmp(arrange_track_record_label(pads.id),"In: Pads MIDI"));
 arrange_row=1;assert(song_ui_button_light(0x49,&ready_led)&&ready_led==0);
 arrange_track_focus=0;assert(song_ui_button_light(0x49,&ready_led)&&ready_led==2);arrange_row=0;
 /* The same stable row can be prepared from the block workspace. */
 arrange_track_focus=0;press_record(0x49,0);assert(!arrange_arm_midi);
 assert(!strcmp(arrange_track_record_label(pads.id),"In: Pads MIDI"));
 assert(song_ui_button_light(0x49,&ready_led)&&ready_led==0&&!song_ui_arrange_pads_monitoring()&&song_ui_arrange_lane());
 press_record(0x49,0);assert(arrange_arm_midi==pads.id&&sample_record_ui_pads_requested()&&pt_serial()==before);
 arrange_track_record_paint(NULL,pads.id,0,40);assert(preview_ink==0xff181818u);
 /* Browse another row; the prepared destination still records the first row. */
 arrange_row=1;tick_record=0;arrange_play_forward_until=0;press_record(0x50,0);assert(sample_record_ui_armed());press_record(0x52,0);
 arrange_play_ready_at=0;arrange_play_tick();arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==2&&arrange_midi_track==pads.id&&arrange_midi_lane==0);
 struct step_event note={.type=3};note.data[32]=36;note.data[34]=100;float velocity=.7f;memcpy(note.data,&velocity,4);
 tick_record=120;assert(song_ui_arrange_midi_input(0,&note));tick_record=480;press_record(0x50,0);
 assert(!atomic_load(&arrange_midi_phase)&&arrange_arm_midi==pads.id&&!sample_record_ui_armed()&&pt_serial()==before+1);
 struct pt_arr_clip clip;assert(pt_arr_clip_by_id(arrange_selected,&clip)&&clip.track==pads.id);
 assert(pt_history(-1));arrange_play_stop(0);tr=2;arrange_selected=arrange_multi_count=0;arrange_track_focus=1;
 arrange_row=1;press_record(0x49,0);assert(arrange_arm_midi==other.id); /* replaces first MIDI arm */
 assert(pt_arr_track_move(other.id,0));arrange_row=3;assert(arrange_track_record_prepare()&&sample_record_ui_midi_lane()==0&&arrange_arm_midi==other.id);
 arrange_row=0;press_record(0x49,0);assert(!arrange_arm_midi&&!sample_record_ui_midi_requested()&&!sample_record_ui_audio_requested());
 press_record(0x50,0);assert(!sample_record_ui_armed()); /* no accidental empty capture */
 arrange_tick();assert(!atomic_load(&arrange_performance_input)&&song_ui_arrange_lane());
 arrange_row=2;press_record(0x49,0);assert(arrange_arm_midi==synth.id&&!sample_record_ui_pads_requested());
 arrange_row=3;press_record(0x49,0);assert(arrange_arm_midi==synth.id&&arrange_arm_audio==audio.id&&sample_record_ui_midi_requested()&&sample_record_ui_audio_requested());
 struct sample_record_arrange_preview preview;sample_record_ui_preview(&preview);assert(preview.count==1&&preview.group[0].track==3);
 /* Physical audio keeps its explicit destination even when the row has audio. */
 uint64_t audio_clip;struct pt_arrangement a;assert(pt_arr_info(&a));struct pt_arr_audio_take take={.track=3,.pad=9,.sources=2,.tap=1,.rate=44100,.frames=44100,.start=0,.length=1920};strcpy(take.asset,"RecordInputs-test/Audio.wav");unsigned resolved[3];assert(pt_arr_add_audio(&take,1,pt_epoch(),a.revision,&audio_clip,resolved));
 arrange_record_retarget(0);sample_record_ui_preview(&preview);assert(preview.count==1&&preview.group[0].track==3);
 /* Workspace Shift opens settings bound to the selected stable row. */
 arrange_track_focus=0;
 arrange_row=2;press_record(0x49,1);assert(arrange_menu==18&&sample_record_ui_minimized()&&arrange_arm_setup==synth.id);press_record(0x49,1);arrange_tick();assert(!arrange_menu&&!arrange_arm_setup&&sample_record_ui_minimized()&&arrange_arm_midi==synth.id);
 assert(!sample_record_ui_pads_requested()&&sample_record_ui_midi_requested());
 arrange_row=3;press_record(0x49,0);assert(!arrange_arm_audio);
 press_record(0x49,0);assert(arrange_arm_audio==audio.id&&arrange_arm_midi==synth.id&&sample_record_ui_audio_requested());
 /* The minimized recorder must not steal a selected block's move gesture. */
 arrange_track_focus=0;arrange_row=3;arrange_selected=audio_clip;arrange_multi_count=0;arrange_tick();assert(!song_ui_arrange_repeat_enabled());
 unsigned char nr[16]={0};nr[8]=0x0b;nr[9]=1;assert(song_ui_owns(PHONE_BUTTON,0x0b,0,1)&&song_ui_button(nr,0)&&arrange_nr_multi&&!arrange_editing);
 before=pt_serial();assert(arrange_control(DATA_ENCODER,1,0)&&pt_serial()==before);nr[9]=0;assert(song_ui_button(nr,0)&&!arrange_nr_multi&&!arrange_editing&&pt_serial()==before+1);assert(pt_arr_clip_by_id(audio_clip,&clip)&&clip.start==arrange_grid);assert(pt_history(-1));
 /* Deletion clears preparation; Undo does not silently rearm. */
 assert(pt_arr_remove_track(synth.id));arrange_tick();assert(!arrange_arm_midi&&arrange_arm_audio==audio.id);assert(pt_history(-1));arrange_tick();assert(!arrange_arm_midi);
 sample_record_arrange_close();arrange_play_stop(0);tr=2;pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();arrange_open();arrange_tick();assert(!arrange_arm_midi&&!arrange_arm_audio&&!arrange_arm_owned);
 /* Empty workspace: only Shift opens settings, B3 retains Arrange Actions. */
 arrange_track_focus=0;press_record(0x49,0);assert(!sample_record_ui_arranging());
 press_record(0x49,1);assert(sample_record_ui_arranging()&&!sample_record_ui_minimized()&&!sample_record_ui_armed());
 press_record(0x49,1);assert(sample_record_ui_minimized());
 press_record(B3,0);assert(arrange_menu==1&&sample_record_ui_minimized());press_record(B1,0);assert(!arrange_menu);
 press_record(0x50,0);assert(sample_record_ui_armed()&&sample_record_ui_minimized());press_record(0x50,0);assert(!sample_record_ui_armed()&&sample_record_ui_minimized());
 sample_record_arrange_close();arrange_tick();
 /* Existing blocks never select the next recording source for an old row. */
 uint64_t universal;assert(pt_arr_add_track("Universal",&universal));
 struct pt_track_instrument preferred={.synth=1};assert(pt_arr_set_instrument(universal,&preferred,pt_epoch(),pt_serial()));
 uint64_t original;assert(pt_arr_new_pattern(universal,0,0,960,&original));
 struct pt_track_instrument original_sound;assert(pt_arr_clip_instrument(original,&original_sound)&&original_sound.synth);
 assert(!arrange_track_record_kind(universal));
 assert(arrange_track_record_set(universal,1)&&arrange_track_record_kind(universal)==1);
 struct pt_arrangement song;assert(pt_arr_info(&song));
 struct pt_arr_audio_take overlay={.track=0,.pad=9,.sources=2,.tap=1,.rate=44100,.frames=88200,.start=0,.length=3840};strcpy(overlay.asset,"RecordInputs-test/Overlay.wav");
 uint64_t overlay_id;unsigned destinations[3];assert(pt_arr_add_audio(&overlay,1,pt_epoch(),song.revision,&overlay_id,destinations));
 assert(arrange_track_record_kind(universal)==1);
 arrange_row=0;arrange_cursor=960;arrange_track_focus=1;tick_record=0;arrange_play_forward_until=0;
 press_record(0x50,0);press_record(0x52,1);arrange_play_ready_at=0;arrange_play_tick();arrange_midi_tick();
 assert(atomic_load(&arrange_midi_phase)==2&&arrange_midi_track==universal);
 tick_record=120;assert(song_ui_arrange_midi_input(0,&note));tick_record=480;press_record(0x50,0);
 struct pt_arr_clip saved;struct pt_track_instrument sound;
 assert(pt_arr_clip_by_id(arrange_selected,&saved)&&saved.track==universal&&saved.start==960);
 assert(pt_arr_clip_instrument(saved.id,&sound)&&!sound.synth&&!sound.program[0]);
 assert(pt_arr_clip_instrument(original,&sound)&&sound.id==original_sound.id);
 assert(pt_arr_clip_by_id(overlay_id,&clip)&&clip.audio&&pt_arr_info(&song)&&song.tracks==1&&song.clips==3);
 assert(pt_history(-1)&&pt_arr_info(&song)&&song.clips==2&&pt_history(1));
 sample_record_arrange_close();arrange_play_stop(0);tr=2;
 puts("PASS universal recording row: no source inferred from Synth/Audio blocks; explicit Pads capture over Audio on the same row preserves the old Synth binding, one Undo/Redo");
 puts("PASS track record preparation: Sample Rec toggles stable IDs, browse/reorder keep the MIDI destination, real note recording and one Undo, Stop keeps preparation, one MIDI plus existing Synth/audio, explicit audio routing, Shift source and Shift return, selected Audio moves on NR release with retained MIDI recorder, deletion/Undo and project change clear arms");
}
