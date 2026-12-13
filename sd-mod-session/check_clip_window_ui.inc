{
 pt_reset();pt_expect_epoch(pt_epoch());
 struct pr_note window_note=row_notes[0];window_note.event.time=0;FIELD(&window_note.event,0x28,int64_t)=120;window_note.selected=0;
 assert(pt_capture(&window_note,1,960,1,"row-ui",identity,direct,0));struct pt_entry window_source;assert(pt_info(0,&window_source));
 uint64_t window_row,window_other_row,window_id,window_other;
 assert(pt_arr_add_track("Window",&window_row)&&pt_arr_add_track("Other window",&window_other_row));
 assert(pt_arr_add_clip(window_row,0,240,2400,&window_id)&&pt_arr_add_clip(window_other_row,0,0,960,&window_other));
 uint64_t window_serial=pt_serial();assert(step_pattern_open_clip(window_id,0,host_redraw,host_separated));
 struct pt_arr_clip window_clip,window_foreign;assert(pt_arr_clip_by_id(window_id,&window_clip));
 assert(roll.length==window_clip.length&&roll.length==2400&&roll.count==3&&roll.notes[1].event.time==960&&pt_serial()==window_serial&&roll_song_offset==0);
 pr_select_all(&roll);assert(pr_edit(&roll,240,0,0,0)&&pr_apply(&roll)&&roll_refresh(1));
 assert(pt_arr_clip_by_id(window_id,&window_clip)&&window_clip.pattern!=window_source.id&&roll.length==window_clip.length&&roll.notes[0].event.time==240);
 assert(pt_arr_clip_by_id(window_other,&window_foreign)&&window_foreign.pattern==window_source.id&&window_foreign.length==960);
 host_press(BUTTON_MINUS,1);assert(step_pattern_active()&&pt_arr_clip_by_id(window_id,&window_clip)&&window_clip.pattern==window_source.id&&roll.length==window_clip.length&&roll.count==3&&roll.notes[0].event.time==0);
 host_press(BUTTON_PLUS,1);assert(step_pattern_active()&&roll.length==2400&&roll.notes[0].event.time==240);
 assert(pt_arr_resize(window_id,480)&&step_pattern_active()&&roll.length==480&&roll.count==1&&roll.notes[0].event.time==240);
 step_pattern_close();uint64_t window_right;assert(pt_arr_cut(window_id,360,&window_right));
 window_serial=pt_serial();assert(step_pattern_open_clip(window_right,120,host_redraw,host_separated)&&pt_serial()==window_serial);
 assert(pt_arr_clip_by_id(window_right,&window_clip)&&roll.length==window_clip.length&&roll.length==360&&roll.count==1&&roll.notes[0].event.time==120&&roll_song_offset==0);
 pr_cursor(&roll,120,roll.cursor_row);int64_t window_cursor=-1;assert(step_pattern_play_cursor(&window_cursor)&&window_cursor==480);
 host_press(BUTTON_MUTE,0);assert(step_pattern_active()&&roll.length==360);host_press(BUTTON_MINUS,1);assert(step_pattern_active()&&roll.length==360);
 step_pattern_close();pt_reset();
 puts("PASS clip-window Piano Roll: exact Arrange length on repeat/trim/offset blocks, read-only open, all repeated notes, local edit/Undo/Redo/mute, other placements unchanged, absolute play cursor");
}
