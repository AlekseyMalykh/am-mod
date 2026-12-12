static void choose_track_source(unsigned lane,unsigned source){
 arrange_row=(int)lane;press_record(0x49,1);assert(arrange_menu==18&&arrange_arm_setup);
 /* Use the actual DATA route and one B3, including asynchronous L/R setup. */
 int delta=(int)source-(int)arrange_source_pick;
 if(delta)assert(arrange_control(DATA_ENCODER,delta<0?(unsigned)(128+delta):(unsigned)delta,0));
 assert(arrange_source_pick==source);press_record(B3,0);
 for(unsigned i=0;i<20&&arrange_menu==18;++i)arrange_tick();
 assert(!arrange_menu&&!arrange_arm_setup);
}
static void check_parallel_tracks(void){
 sample_record_arrange_close();arrange_close();pt_reset();arrange_epoch=pt_epoch();tr=2;
 arrange_own=arrange_play_state=arrange_loop=arrange_loop_explicit=0;occupied=complete_record=0;
 arrange_open();arrange_tick();record_mix.source_split=0;
 assert(arrange_create_track(0)&&arrange_create_track(2)&&arrange_create_track(2));
 struct pt_arr_track pads,left,right;assert(pt_arr_track_at(0,&pads)&&pt_arr_track_at(1,&left)&&pt_arr_track_at(2,&right));
 arrange_track_focus=0;choose_track_source(0,1);choose_track_source(1,4);choose_track_source(2,5);
 assert(arrange_arm_midi==pads.id&&arrange_arm_audio_slots[1]==left.id&&arrange_arm_audio_slots[2]==right.id);
 assert(sample_record_ui_pads_requested()&&sample_record_ui_audio_requested());
 /* Cancel is read-only; browsing and reorder preserve all three IDs. */
 uint64_t serial=pt_serial();arrange_row=1;press_record(0x49,1);assert(arrange_menu==18);
 assert(arrange_control(DATA_ENCODER,1,0));press_record(B1,0);assert(!arrange_menu&&pt_serial()==serial&&arrange_track_record_kind(left.id)==4);
 assert(pt_arr_track_move(right.id,1));assert(arrange_track_record_prepare());
 select_midi_mode(0);assert(record_count_in_arrange_set(0));own_record_test=1;own_distinct_sources=1;arrange_play_forward_until=0;
 press_record(0x50,0);press_record(0x52,0);wait_state(SAMPLE_RECORD_WAITING);
 assert(arrange_own&&arrange_midi_audio&&arrange_midi_pads&&captured.row[1].enabled&&captured.row[2].enabled&&!captured.row[0].enabled);
 assert(captured.row[1].source==2&&captured.row[2].source==3&&captured.row[1].pad!=captured.row[2].pad);
 independent_status=2;arrange_play_tick();arrange_midi_tick();own_audio_feed(0,128);
 assert(atomic_load(&arrange_midi_phase)==2);
 struct step_event note={0};note.type=3;note.data[32]=36;note.data[34]=100;float velocity=.75f;memcpy(note.data,&velocity,4);
 assert(song_ui_arrange_midi_input(0,&note));own_audio_feed(128,11025-128);assert(song_ui_arrange_midi_input(0,NULL));
 press_record(0x51,0);wait_state(SAMPLE_RECORD_READY);
 for(unsigned g=0;g<2;++g){
  FILE*f=fopen(sample_record_file(g),"rb");assert(f&&fseek(f,44,SEEK_SET)==0);unsigned char b[3];assert(fread(b,1,3,f)==3&&fclose(f)==0);
  unsigned value=(unsigned)b[0]|(unsigned)b[1]<<8|(unsigned)b[2]<<16;assert(value==(g?4194304u:2097152u));
 }
 complete_record=1;finish_own_audio();
 struct pt_arrangement a;assert(pt_arr_info(&a)&&a.tracks==3&&a.clips==3);
 unsigned seen=0;for(unsigned i=0;i<3;++i){struct pt_arr_clip c;assert(pt_arr_clip_at(i,&c)&&c.start==0&&c.length==480);
  if(c.track==pads.id){assert(!c.audio);int p=pt_pattern_index(c.pattern);struct pr_note n;assert(p>=0&&pt_notes((unsigned)p,&n,1,NULL)==1&&n.sound==0&&n.event.data[32]==36);seen|=1;}
  else if(c.track==left.id){assert(c.audio);seen|=2;}else if(c.track==right.id){assert(c.audio);seen|=4;}else assert(0);
 }
 assert(seen==7&&pt_history(-1)&&pt_arr_info(&a)&&a.clips==0&&a.tracks==3&&pt_history(1)&&pt_arr_info(&a)&&a.clips==3);
 own_distinct_sources=own_record_test=0;sample_record_arrange_close();arrange_close();pt_reset();
 puts("PASS parallel per-track sources: real DATA/B3 source picker from workspace, Pads MIDI + distinct Rear L/R WAV, stable IDs after reorder, one start/Stop, exact aligned span, no cross-input PCM, single Undo/Redo, cancel preserves assignments");
}
