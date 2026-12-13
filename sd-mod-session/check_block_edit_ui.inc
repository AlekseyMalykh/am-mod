static void choose_block_action(int id){
 arrange_menu=1;arrange_groups_open=2;arrange_pick=0;
 int rows[ARRANGE_ORDER_COUNT+4],n=arrange_action_rows(rows),target=-1;
 for(int i=0;i<n;++i)if(rows[i]>=0&&arrange_order[rows[i]]==id)target=i;
 assert(target>=0);assert(arrange_control(DATA_ENCODER,(unsigned)target,0));assert(arrange_pick==target);
 press_record(B3,0);
}
static void check_block_edit_ui(void){
 sample_record_arrange_close();arrange_play_stop(0);arrange_close();pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();tr=2;
 arrange_own=arrange_play_state=arrange_loop=arrange_loop_explicit=0;arrange_open();arrange_tick();arrange_track_focus=0;
 assert(arrange_create_track(0));struct pt_arr_track row;assert(pt_arr_track_at(0,&row));
 uint64_t a,b;assert(pt_arr_new_pattern(row.id,0,0,960,&a)&&pt_arr_new_pattern(row.id,0,960,480,&b));
 arrange_selected=a;arrange_cursor=0;arrange_row=0;arrange_grid=240;arrange_multi_count=arrange_range=0;
 uint64_t serial=pt_serial();choose_block_action(26);assert(arrange_editing&&arrange_edit_length);
 assert(arrange_control(DATA_ENCODER,1,0)&&arrange_draft.length==960&&arrange_draft.start==0&&pt_serial()==serial);
 arrange_span=3840;arrange_left=0;FILE*saved_trace=preview_trace;preview_trace=tmpfile();assert(preview_trace);
 arrange_paint((void*)0x10);rewind(preview_trace);unsigned visible_blocks=0;char line[200];
 while(fgets(line,sizeof line,preview_trace)){int x,y,w,h;unsigned ink;if(sscanf(line,"R %d %d %d %d %x",&x,&y,&w,&h,&ink)==5&&x>=72&&y>59&&y<197&&w>3&&h>3)++visible_blocks;}
 assert(visible_blocks>=2);fclose(preview_trace);preview_trace=saved_trace;
 press_record(B3,0);assert(!arrange_editing&&pt_serial()==serial); // At the neighbour: unchanged, no extra Undo.
 choose_block_action(26);assert(arrange_control(DATA_ENCODER,127,0)&&arrange_draft.length==720);
 press_record(B1,0);assert(!arrange_editing&&pt_serial()==serial);
 assert(pt_arr_move(b,row.id,1440));serial=pt_serial();choose_block_action(26);
 assert(arrange_control(DATA_ENCODER,2,0)&&arrange_draft.length==1440);press_record(B3,0);
 struct pt_arr_clip clip;assert(!arrange_editing&&pt_serial()==serial+1&&pt_arr_clip_by_id(a,&clip)&&clip.length==1440);
 assert(pt_history(-1)&&pt_arr_clip_by_id(a,&clip)&&clip.length==960&&pt_history(1));
 arrange_selected=a;arrange_cursor=0;serial=pt_serial();choose_block_action(7);
 struct pt_arrangement song;assert(pt_serial()==serial+1&&pt_arr_info(&song)&&song.clips==1&&pt_arr_clip_by_id(a,&clip)&&clip.length==1920);
 press_record(MINUS,1);assert(pt_arr_info(&song)&&song.clips==2&&pt_arr_clip_by_id(a,&clip)&&clip.length==1440);
 press_record(PLUS,1);assert(pt_arr_info(&song)&&song.clips==1);
 sample_record_arrange_close();arrange_close();pt_reset();pt_expect_epoch(0);
 puts("PASS block edit UI: real Actions DATA/B3 selects Change length and Join next; workspace and neighbours visible during DATA preview, MIDI boundary clamps without mutation, unchanged Apply adds no Undo, B1 cancels, B3 applies, distinct patterns join, Shift-minus/plus undo/redo");
}
