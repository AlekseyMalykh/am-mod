static void check_audio_over_midi(void){
 sample_record_arrange_close();arrange_play_stop(0);tr=2;busy_record=0;pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();arrange_open();
 arrange_track_focus=1;arrange_loop=arrange_play_looping=0;arrange_play_forward_until=0;arrange_selected=arrange_multi_count=0;assert(record_count_in_set(0));
 int map[128];for(unsigned i=0;i<128;++i)map[i]=(int)i;
 struct step_event note={.type=3,.time=1920};note.data[32]=36;note.data[34]=100;float velocity=.7f;int64_t gate=480;memcpy(note.data,&velocity,4);memcpy(note.data+24,&gate,8);
 struct pt_arrangement a;assert(pt_arr_info(&a));uint64_t midi=0;assert(pt_arr_record_pads(0,0,3840,&note,1,"program",map,pt_epoch(),a.revision,&midi));
 struct pt_arr_clip before;assert(pt_arr_clip_by_id(midi,&before));arrange_row=0;arrange_cursor=960;arrange_tick();
 assert(arrange_track_record_set(before.track,3));assert(arrange_arm_audio==before.track&&song_ui_arrange_audio_monitoring());
 press_record(0x49,0);assert(!arrange_arm_audio&&!song_ui_arrange_audio_monitoring());press_record(0x49,0);assert(arrange_arm_audio==before.track&&song_ui_arrange_audio_monitoring());
 press_record(0x50,0);assert(sample_record_ui_armed());tick_record=0;press_record(0x52,1);wait_state(SAMPLE_RECORD_WAITING);
 arrange_play_ready_at=0;arrange_play_tick();assert(arrange_play_state==2&&requested_render_from==960&&arrange_record_take&&song_ui_arrange_audio_monitoring());
 float l[256],r[256];for(unsigned i=0;i<256;++i){l[i]=.25f;r[i]=-.125f;}
 assert(sample_record_audio_begin(256,44100));sample_record_audio_source(1,SAMPLE_RECORD_SOURCE_FX,l,r,256,1);sample_record_audio_timing(120,0);sample_record_audio_commit(1,1,960);
 tick_record=960;press_record(0x51,0);wait_state(SAMPLE_RECORD_READY);complete_record=1;arrange_tick();
 assert(pt_arr_info(&a)&&a.tracks==1&&a.clips==2);struct pt_arr_clip original,audio;assert(pt_arr_clip_by_id(midi,&original)&&original.pattern==before.pattern&&original.track==before.track&&!original.audio);
 assert(pt_arr_clip_by_id(arrange_selected,&audio)&&audio.audio&&audio.track==before.track&&audio.start==960&&audio.length>0&&audio.start<original.start+original.length);
 int index=pt_pattern_index(original.pattern);struct pr_note kept[2];assert(index>=0&&pt_notes((unsigned)index,kept,2,NULL)==1&&!memcmp(&kept[0].event,&note,sizeof note));
 assert(pt_history(-1)&&pt_arr_info(&a)&&a.clips==1&&pt_arr_clip_by_id(midi,&original));assert(pt_history(1)&&pt_arr_info(&a)&&a.clips==2);
 sample_record_arrange_close();arrange_play_stop(0);tr=2;pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();arrange_open();assert(!song_ui_arrange_audio_monitoring());
 puts("PASS Audio over MIDI: real prepared-row SeqRec/Continue/input/Stop writes WAV and overlapping Audio block on the SAME row, original MIDI payload retained, one Undo/Redo, Auto monitor follows prepared audio and clears on disarm/project reset");
}
