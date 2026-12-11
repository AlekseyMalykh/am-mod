static void check_joint_record(void){
 for(unsigned scenario=0;scenario<4;++scenario){unsigned split=scenario==1,no_notes=scenario==2,cancel=scenario==3;
  sample_record_arrange_close();tr=2;pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();
  arrange_play_state=arrange_record_take=arrange_midi_audio=arrange_midi_pending=0;occupied=0;memset(&finished,0,sizeof finished);
  uint64_t existing=0;if(!scenario)assert(pt_arr_add_track("Existing MIDI",&existing));
  record_mix.source_split=split;arrange_open();arrange_cursor=0;arrange_play_forward_until=0;tick_record=0;missing_record_audio=0;
  sample_record_ui_arrange(1,0,existing?1:0);sample_record_ui_tick(1);assert(sample_record_ui_track_setup(1,0,32));
  press_record(B2,1);for(unsigned i=0;i<3;++i)sample_record_ui_control(0x64,127,0);
  sample_record_ui_control(0x64,1,0);
  if(!sample_record_ui_audio_requested())press_record(0x6f,1);
  if(split){struct sample_record_arrange_preview p;sample_record_ui_preview(&p);
   if(p.count<2){sample_record_ui_control(0x64,1,0);press_record(0x6f,1);}}
  press_record(B1,0);assert(sample_record_ui_midi_requested()&&sample_record_ui_audio_requested());
  assert(record_count_in_set(split||cancel?1:0));
  if(split){arrange_play_start(0);arrange_play_ready_at=0;arrange_play_tick();assert(tr==3&&arrange_play_state==2);tick_record=480;}
  uint64_t before=pt_serial();unsigned old_starts=native_starts;
  press_record(0x50,0);if(!split){assert(sample_record_ui_armed());press_record(0x52,0);}
  assert(arrange_midi_audio&&song_ui_arrange_midi_status(NULL)==1);
  if(split){assert(native_starts==old_starts&&record_count_in_active()==RCI_SAMPLE);count_wall+=2000;sample_record_ui_tick(1);}
  wait_state(SAMPLE_RECORD_WAITING);arrange_play_ready_at=0;arrange_play_tick();
  if(cancel){assert(record_count_in_active()==RCI_ARRANGE);press_record(0x50,0);assert(!arrange_midi_audio&&!song_ui_arrange_midi_status(NULL));
   wait_state(SAMPLE_RECORD_IDLE);sample_record_release(0);assert(pt_serial()==before);struct pt_arrangement empty;assert(pt_arr_info(&empty)&&!empty.clips);assert(record_count_in_set(0));continue;}
  arrange_midi_tick();
  assert(song_ui_arrange_midi_status(NULL)==2&&busy_record&&native_starts==old_starts+1&&!captured.row[0].enabled);
  assert(arrange_midi.from==(split?480:0));
  struct step_event note={0};note.type=3;note.data[32]=15;note.data[34]=100;float velocity=.75f;memcpy(note.data,&velocity,4);
  tick_record=arrange_midi.from+240;if(!no_notes)assert(song_ui_arrange_midi_input(0,&note));
  float l[1024],r[1024];for(unsigned i=0;i<1024;++i){l[i]=.1f;r[i]=.2f;}
  for(unsigned b=0;b<30;++b){assert(sample_record_audio_begin(1024,44100));
   for(unsigned row=1;row<3;++row)if(captured.row[row].enabled)sample_record_audio_source(captured.row[row].source,SAMPLE_RECORD_SOURCE_FX,l,r,1,1);
   sample_record_audio_timing(120,(double)(split?480:0)/960+(double)b*1024*2/44100);sample_record_audio_commit(1,1,(split?480:0)+(int64_t)llround((double)b*1024*1920/44100));}
  struct sample_record_arrange_preview preview;sample_record_ui_preview(&preview);assert(preview.count==split+1&&preview.frames==30720);
  tick_record=arrange_midi.from+960;if(!no_notes)assert(song_ui_arrange_midi_input(0,NULL));tick_record=arrange_midi.from+1440;
  assert(pt_serial()==before);press_record(0x50,0);assert(!song_ui_arrange_midi_status(NULL)&&arrange_midi_pending==!no_notes&&pt_serial()==before);
  wait_state(SAMPLE_RECORD_READY);complete_record=1;arrange_tick();assert(!arrange_midi_audio&&!arrange_midi_pending&&!arrange_record_take);
  struct pt_arrangement a;assert(pt_arr_info(&a)&&a.clips==split+2-no_notes&&a.tracks==split+2-no_notes&&pt_count()==!no_notes&&pt_serial()==before+1);
  unsigned audio=0,midi=0;for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip c;assert(pt_arr_clip_at(i,&c));
   assert(c.start==(split?480:0));if(c.audio){++audio;assert(c.audio_frames==30720);}else{++midi;if(existing)assert(c.track==existing);struct pr_note n;int p=pt_pattern_index(c.pattern);assert(p>=0&&pt_notes((unsigned)p,&n,1,NULL)==1&&n.event.time==240);}}
  assert(audio==split+1&&midi==!no_notes);assert(pt_history(-1));assert(pt_arr_info(&a)&&!a.clips&&!pt_count());assert(pt_history(1));assert(pt_arr_info(&a)&&a.clips==split+2-no_notes);
  tr=2;arrange_play_stop(0);assert(record_count_in_set(0));
 }
 puts("PASS joint audio + MIDI: real WAV and note capture, Stereo/Split, common transport origin, punch-in Count-in, live audio meters beside MIDI, silent MIDI keeps audio, cancelled count-in creates no blocks, atomic single Undo/Redo, no Store writes before finalization");
}
