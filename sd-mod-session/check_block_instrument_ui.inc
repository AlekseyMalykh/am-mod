{
 pt_reset();pt_expect_epoch(0);transport_state=2;arrange_play_state=0;arrange_open();
 uint64_t id=0,destination=0;assert(pt_arr_new_pattern(0,0,0,3840,&id)&&pt_arr_add_track("Destination",&destination));
 struct pt_arr_clip clip;assert(pt_arr_clip_by_id(id,&clip));uint64_t origin=clip.track;
 arrange_selected=id;arrange_row=0;arrange_cursor=0;arrange_menu=arrange_track_focus=0;
 action(22);assert(arrange_menu==9&&arrange_instrument_clip==id);arrange_pick=0;press(B3,0);assert(arrange_menu==10);
 arrange_synth_draft.parameters[0]=3;press(B3,0);
 struct pt_track_instrument sound,source;assert(!arrange_menu&&pt_arr_clip_instrument(id,&sound)&&sound.synth&&sound.id&&sound.parameters[0]==3);
 uint64_t instrument=sound.id;assert(pt_arr_instrument(origin,&source)&&!source.synth);
 assert(pt_arr_move(id,destination,0));arrange_row=1;arrange_selected=id;
 action(22);assert(arrange_instrument_clip==id&&arrange_pick==0);press(B3,0);assert(arrange_menu==10&&arrange_synth_draft.id==instrument);
 arrange_synth_draft.parameters[0]=2;press(B3,0);assert(pt_arr_clip_instrument(id,&sound)&&sound.id==instrument&&sound.parameters[0]==2);
 assert(pt_arr_instrument(origin,&source)&&!source.synth&&pt_arr_instrument(destination,&source)&&!source.synth);
 press(MINUS,1);assert(pt_arr_clip_instrument(id,&sound)&&sound.parameters[0]==3);press(PLUS,1);assert(pt_arr_clip_instrument(id,&sound)&&sound.parameters[0]==2);
 assert(pt_arr_clip_by_id(id,&clip));const struct arrange_notes*preview=arrange_notes_for_binding(clip.pattern,1);assert(preview&&preview->melodic);
 pt_reset();pt_expect_epoch(0);
 puts("PASS block instrument UI: create/edit from selected block, shared instance ID survives row move and real Undo/Redo, both row sources retained, melodic thumbnail mode independent of the legacy global Synth");
}
