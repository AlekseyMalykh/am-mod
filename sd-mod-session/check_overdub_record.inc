static void select_midi_mode(unsigned mode){
 sample_record_ui_minimize(0);press_record(B2,0);
 for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 for(unsigned i=0;i<10;++i)sample_record_ui_control(0x64,1,0);
 press_record(0x6f,0);for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 for(unsigned i=0;i<mode;++i)sample_record_ui_control(0x64,1,0);
 press_record(0x6f,0);press_record(B2,0);if(sample_record_ui_midi_mode()!=mode)fprintf(stderr,"MODE_FIXTURE wanted=%u actual=%u global=%u requested=%d audio=%d arranging=%d notice=%s\n",mode,sample_record_ui_midi_mode(),synth_mode,sample_record_ui_midi_requested(),sample_record_ui_audio_requested(),sample_record_ui_arranging(),sample_record_ui_notice());assert(sample_record_ui_midi_mode()==mode&&!sample_record_ui_armed());
}
static void check_overdub_record(void){
 tr=2;arrange_play_stop(0);sample_record_arrange_close();pt_reset();arrange_epoch=pt_epoch();pt_expect_epoch(pt_epoch());arrange_open();
 int map[128];char program_key[128];assert(workflow_pads_record_prepare(program_key,sizeof program_key,map));
 struct step_event notes[3]={{0}};for(unsigned i=0;i<3;++i){notes[i].type=3;notes[i].time=i*480;notes[i].data[32]=(unsigned char)(i?42:36);notes[i].data[34]=100;float velocity=.7f;memcpy(notes[i].data,&velocity,4);int64_t gate=120;memcpy(notes[i].data+24,&gate,8);}
 struct pt_arrangement a;assert(pt_arr_info(&a));uint64_t id=0,other=0;assert(pt_arr_record_pads(0,0,1920,notes,3,"program",map,pt_epoch(),a.revision,&id));
 struct pt_arr_clip c,unchanged;assert(pt_arr_clip_by_id(id,&c)&&pt_arr_copy(id,c.track,1920,&other)&&pt_arr_clip_by_id(other,&unchanged));
 arrange_selected=id;arrange_row=0;sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);select_pads_source(1);select_midi_mode(1);
 assert(song_ui_arrange_midi_focus()==0&&sample_record_ui_midi_lane()==0);char range[96];assert(song_ui_arrange_midi_range(range,sizeof range)&&strstr(range,"T01")&&strstr(range,"Seq Rec: Arm"));
 arrange_play_forward_until=0;press_record(0x52,0);assert(!song_ui_arrange_midi_status(NULL));arrange_play_stop(0); /* Play without Arm is playback only. */
 unsigned starts=native_starts;uint64_t before=pt_serial();arrange_play_forward_until=0;press_record(0x50,0);assert(sample_record_ui_armed());press_record(0x52,0);
 arrange_play_ready_at=0;arrange_play_tick();tick_record=0;arrange_midi_tick();assert(arrange_midi_mode==1&&song_ui_arrange_midi_status(NULL)==2);
 struct step_event input=notes[1];input.time=0;tick_record=240;assert(song_ui_arrange_midi_input(1,&input));tick_record=480;assert(song_ui_arrange_midi_input(1,NULL));
 arrange_selected=other;tick_record=720;press_record(0x51,0);assert(pt_serial()==before+1&&native_starts==starts&&arrange_play_state==2&&arrange_selected==id);
 struct pr_note out[8];assert(pt_arr_clip_by_id(id,&c)&&c.pattern!=unchanged.pattern&&pt_notes((unsigned)pt_pattern_index(c.pattern),out,8,NULL)==4);
 assert(pt_arr_clip_by_id(other,&c)&&c.pattern==unchanged.pattern&&pt_notes((unsigned)pt_pattern_index(c.pattern),out,8,NULL)==3);
 assert(pt_history(-1)&&pt_arr_clip_by_id(id,&c)&&c.pattern==unchanged.pattern);assert(pt_history(1));
 /* Silent Replace clears only the actually recorded range, even without any Down. */
 arrange_selected=id;select_midi_mode(2);tick_record=720;before=pt_serial();press_record(0x50,0);arrange_midi_tick();assert(song_ui_arrange_midi_status(NULL)==2);
 tick_record=1200;press_record(0x51,0);assert(pt_serial()==before+1&&pt_arr_clip_by_id(id,&c)&&pt_notes((unsigned)pt_pattern_index(c.pattern),out,8,NULL)==3);
 for(unsigned i=0;i<3;++i)assert(out[i].event.time!=960);
 /* The clip end closes held gates and ignores a new onset on the boundary. */
 tick_record=1440;press_record(0x50,0);arrange_midi_tick();tick_record=1680;assert(song_ui_arrange_midi_input(1,&input));tick_record=1920;
 assert(!song_ui_arrange_midi_input(2,&input)&&!song_ui_arrange_midi_status(NULL)&&arrange_play_state==2);
 assert(pt_arr_clip_by_id(id,&c)&&pt_notes((unsigned)pt_pattern_index(c.pattern),out,8,NULL)==4);int64_t gate;memcpy(&gate,out[3].event.data+24,8);assert(out[3].event.time==1680&&gate==240);
 /* A cancelled count-in cannot erase an existing block. */
 assert(record_count_in_set(1));tick_record=0;arrange_play_last_tick=0;before=pt_serial();assert(arrange_midi_start(0));arrange_midi_tick();assert(song_ui_arrange_midi_status(NULL)==1);press_record(0x51,0);assert(pt_serial()==before&&!song_ui_arrange_midi_status(NULL)&&arrange_play_state==2);assert(record_count_in_set(0));
 /* Edits made after the target receipt never get overwritten by a completed take. */
 tick_record=1200;assert(arrange_midi_start(1200));arrange_midi_tick();assert(song_ui_arrange_midi_status(NULL)==2);tick_record=1320;assert(song_ui_arrange_midi_input(1,&input));uint64_t new_track=0;assert(pt_arr_add_track("Keep external edit",&new_track));before=pt_serial();tick_record=1440;arrange_midi_finish();assert(pt_serial()==before);
 tr=2;arrange_play_stop(0);sample_record_ui_minimize(0);select_midi_mode(0);select_pads_source(0);arrange_midi_mode=0;
 /* Project Synth uses the same transaction, with its native Tune payload. */
 sample_record_arrange_close();pt_reset();arrange_epoch=pt_epoch();pt_expect_epoch(pt_epoch());arrange_open();assert(pt_arr_info(&a));input.data[32]=15;input.time=0;
 assert(pt_arr_record_synth(0,0,1920,&input,1,"program",15,pt_epoch(),a.revision,&id));arrange_selected=id;sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);assert(sample_record_ui_track_setup(1,0,32));select_midi_mode(1);
 arrange_play_from=0;arrange_play_state=2;tr=3;tick_record=240;assert(arrange_midi_start(240));arrange_midi_tick();assert(song_ui_arrange_midi_input(0,&input));tick_record=480;arrange_midi_finish();
 assert(pt_arr_clip_by_id(id,&c)&&pt_notes((unsigned)pt_pattern_index(c.pattern),out,8,NULL)==2);
 tr=2;arrange_play_stop(0);synth_mode=1;assert(sample_record_ui_midi_mode()==0);synth_mode=0;assert(sample_record_ui_midi_mode()==1);select_midi_mode(0);arrange_midi_mode=0;
 puts("PASS Overdub/Replace Recorder: explicit Arm, frozen selected clip/lane, shared-reference isolation, one Undo, silent Replace, automatic clip-end/held-Off, Count-in cancel, changed-receipt refusal, Pads and Synth, no WAV starts, playback continues");
}
