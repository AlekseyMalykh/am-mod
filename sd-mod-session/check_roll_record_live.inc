static void check_roll_record_live(void){
 sample_record_arrange_close();arrange_play_stop(0);tr=2;arrange_close();pt_reset();pt_expect_epoch(0);arrange_open();arrange_tick();
 int map[128];char key[128];assert(workflow_pads_record_prepare(key,sizeof key,map));
 struct step_event note={0};note.type=3;note.data[32]=36;note.data[34]=100;float velocity=.75f;memcpy(note.data,&velocity,4);int64_t length=120;memcpy(note.data+24,&length,8);
 struct pt_arrangement a;assert(pt_arr_info(&a));uint64_t id=0;assert(pt_arr_record_pads(0,0,1920,&note,1,"program",map,pt_epoch(),a.revision,&id));
 struct pt_arr_clip clip;assert(pt_arr_clip_by_id(id,&clip));arrange_editor_clip=arrange_selected=id;arrange_row=0;arrange_track_focus=0;
 cursor_editor_active=1;atomic_store(&arrangement_editor,1);arrange_play_state=2;arrange_play_from=0;arrange_play_to=1920;tr=3;tick_record=240;
 uint64_t before=pt_serial();unsigned wav=native_starts;press_record(0x50,0);arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==2&&arrange_midi_mode==1&&atomic_load(&arrangement_editor));
 tick_record=480;assert(song_ui_arrange_midi_input(1,&note));tick_record=720;assert(song_ui_arrange_midi_input(1,NULL));tick_record=960;press_record(0x50,0);
 struct pr_note out[4];assert(!atomic_load(&arrange_midi_phase)&&arrange_play_state==2&&native_starts==wav&&pt_serial()==before+1&&atomic_load(&arrangement_editor));
 assert(pt_arr_clip_by_id(id,&clip)&&pt_notes((unsigned)pt_pattern_index(clip.pattern),out,4,NULL)==2);
 assert(out[1].event.time==480);memcpy(&length,out[1].event.data+24,8);assert(length==240);
 cursor_editor_active=0;atomic_store(&arrangement_editor,0);arrange_play_stop(0);tr=2;sample_record_arrange_close();arrange_close();
 puts("PASS Piano Roll Seq Record during Play: editor remains open, Seq Rec starts Overdub into its own MIDI block and punches out without stopping playback; exact playhead/gate, one Undo, zero WAV starts");
}
