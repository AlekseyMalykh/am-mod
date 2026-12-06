static void check_record_capacity(void){
 for(unsigned scenario=0;scenario<3;++scenario){
  tr=2;arrange_play_stop(0);sample_record_arrange_close();pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();
  int map[128];for(unsigned i=0;i<128;++i)map[i]=-1;map[0]=36;struct step_event note={.type=3};note.data[32]=36;note.data[34]=100;float velocity=.6f;int64_t gate=120;memcpy(note.data,&velocity,4);memcpy(note.data+24,&gate,8);
  for(unsigned i=0;i<32;++i){uint64_t id;struct pt_arrangement a;struct pt_arr_clip c;assert(pt_arr_info(&a));if(i==31&&scenario<2)assert(pt_arr_new_pattern(0,0,0,960,&id));else assert(pt_arr_record_pads(0,0,960,&note,1,"program",map,pt_epoch(),a.revision,&id));assert(pt_arr_clip_by_id(id,&c));if(!(i==31&&scenario<2))assert(pt_library_keep(c.pattern,1,pt_serial()));assert(pt_arr_remove_track(c.track));}
  uint64_t row;assert(pt_arr_add_track("Pads MIDI",&row));arrange_open();arrange_row=0;arrange_selected=arrange_range=0;arrange_loop=arrange_loop_explicit=scenario==1;arrange_loop_start=0;arrange_loop_end=960;arrange_cursor=0;arrange_play_forward_until=0;
  sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);select_pads_source(1);select_midi_mode(0);assert(record_count_in_set(0));uint64_t before=pt_serial();
  if(scenario==2){assert(!arrange_midi_start(0)&&pt_serial()==before&&!arrange_play_state&&strstr(toast,"Pattern library full (32)"));}
  else{assert(arrange_midi_start(0)&&pt_serial()==before);arrange_play_ready_at=0;arrange_play_tick();tick_record=0;arrange_midi_tick();assert(song_ui_arrange_midi_status(NULL)==2);tick_record=120;assert(song_ui_arrange_midi_input(0,&note));tick_record=240;assert(song_ui_arrange_midi_input(0,NULL));tick_record=scenario?960:480;if(scenario)arrange_midi_tick();arrange_midi_finish();struct pt_arrangement a;assert(pt_serial()==before+1&&pt_count()==32&&pt_arr_info(&a)&&a.clips==1);assert(pt_history(-1)&&pt_count()==32&&pt_arr_pattern_room(1)==1);}
  tr=2;arrange_play_stop(0);arrange_loop=arrange_loop_explicit=0;sample_record_arrange_close();
 }
 puts("PASS Recorder capacity: ordinary Pads and Loop start with 32 including one unused empty pattern, no preflight writes, one commit/Undo; 32 nonempty patterns refuse with exact reason");
}
