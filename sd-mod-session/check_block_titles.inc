{
 pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();arrange_menu=arrange_editing=arrange_multi_count=arrange_track_focus=0;arrange_selected=0;
 uint64_t title_block;assert(pt_arr_new_pattern(0,0,0,3840,&title_block));struct pt_arr_clip title_clip;assert(pt_arr_clip_by_id(title_block,&title_clip));
 int title_pattern=pt_pattern_index(title_clip.pattern);struct pt_entry title_entry;assert(title_pattern>=0&&pt_info((unsigned)title_pattern,&title_entry));
 struct step_event title_notes[3]={{.type=3},{.type=3},{.type=3}};float title_velocity=.7f;int64_t title_gate=480;
 for(unsigned i=0;i<3;++i){title_notes[i].time=480+i*960;title_notes[i].data[32]=(unsigned char)(36+i*2);title_notes[i].data[34]=100;memcpy(title_notes[i].data,&title_velocity,4);memcpy(title_notes[i].data+24,&title_gate,8);}
 struct pr_plan title_plan={.revision=title_entry.revision,.added=title_notes,.added_count=3};assert(pt_commit((unsigned)title_pattern,&title_plan)&&pt_rename(title_clip.pattern,"Guitar phrase"));
 struct pt_arrangement title_arr;assert(pt_arr_info(&title_arr));struct pt_arr_audio_take title_take={.track=1,.pad=126,.sources=2,.tap=1,.rate=44100,.frames=88200,.start=0,.length=3840};strcpy(title_take.asset,"RecordInputs-preview/Guitar.wav");unsigned title_rows[3];uint64_t title_audio;assert(pt_arr_add_audio(&title_take,1,pt_epoch(),title_arr.revision,&title_audio,title_rows));
 /* Cached waveform fixture: no user files or worker I/O needed for layout. */
 struct arrange_wave*title_wave=&arrange_waves[0];strcpy(title_wave->asset,title_take.asset);title_wave->epoch=pt_epoch();for(unsigned i=0;i<ARRANGE_WAVE_BUCKETS;++i)title_wave->peak[i]=(unsigned char)(30+(i*17)%190);atomic_store(&title_wave->state,2);
 arrange_missing_epoch=pt_epoch();arrange_missing_serial=pt_serial();arrange_missing_count=0;arrange_missing_at=now_ms()+10000;
 arrange_rows=4;arrange_row=arrange_top=arrange_cursor=arrange_left=0;arrange_span=7680;arrange_loop=arrange_loop_explicit=0;atomic_store(&arrangement_active,1);atomic_store(&arrangement_editor,0);
 FILE*title_saved_trace=draw_trace;char title_path[4096];snprintf(title_path,sizeof title_path,"%s-titles.txt",argv[2]);draw_trace=fopen(title_path,"w");assert(draw_trace);title_probe=1;title_count=0;shot();assert(title_count==2);fclose(draw_trace);draw_trace=NULL;
 arrange_rows=5;title_count=0;shot();assert(title_count==2);arrange_rows=8;title_count=0;shot();assert(!title_count);
 title_probe=0;draw_trace=title_saved_trace;arrange_rows=4;
 puts("PASS block titles: MIDI and Audio centered in an 11px top strip at 4/5 rows; thumbnail body below; compact 8-row view omits titles; bounded production layout trace");
}
