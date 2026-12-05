static void check_recorder_track_delete(void){
 sample_record_arrange_close();tr=2;pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();
 arrange_play_state=arrange_record_take=arrange_midi_audio=arrange_midi_pending=0;atomic_store(&arrange_midi_phase,0);
 arrange_open();uint64_t block;assert(pt_arr_new_pattern(0,0,0,3840,&block));
 sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);
 /* The full recorder owns its screen. Erase there must not remove a hidden row. */
 uint64_t full_before=pt_serial();press_record(0x09,0);struct pt_arrangement full;
 assert(!sample_record_ui_minimized()&&pt_serial()==full_before&&pt_arr_info(&full)&&full.tracks==1&&full.clips==1);
 sample_record_ui_minimize(1);arrange_tick(); /* settle the Recorder lane before selecting a header */
 arrange_track_focus=1;arrange_row=0;arrange_selected=block;uint64_t before=pt_serial();
 press_record(0x09,0);struct pt_arrangement a;
 assert(sample_record_ui_minimized()&&!arrange_menu&&pt_serial()==before+1&&pt_arr_info(&a)&&!a.tracks&&!a.clips);
 /* B3 retains Arrange Actions after deletion; it cannot reopen settings. */
 before=pt_serial();press_record(B3,0);
 assert(sample_record_ui_minimized()&&arrange_menu==1&&pt_serial()==before&&pt_arr_info(&a)&&!a.tracks);
 press_record(B1,0);assert(!arrange_menu&&sample_record_ui_minimized());press_record(MINUS,1);
 assert(pt_arr_info(&a)&&a.tracks==1&&a.clips==1&&pt_arr_clip_by_id(block,&(struct pt_arr_clip){0}));
 /* Arm alone is not capture: the visible track can still be removed and undone. */
 sample_record_ui_arm(1);arrange_track_focus=1;arrange_row=0;before=pt_serial();press_record(0x09,0);
 assert(sample_record_ui_armed()&&pt_serial()==before+1&&pt_arr_info(&a)&&!a.tracks&&!a.clips);
 press_record(MINUS,1);assert(pt_arr_info(&a)&&a.tracks==1&&a.clips==1);sample_record_ui_arm(0);
 /* The change does not enable track removal during an active take. */
 arrange_row=0;arrange_record_take=1;busy_record=1;before=pt_serial();arrange_delete_track(); /* inspect the helper guard without ticking a stopped transport */
 assert(pt_serial()==before&&pt_arr_info(&a)&&a.tracks==1&&a.clips==1&&!arrange_menu);
 arrange_record_take=busy_record=0;sample_record_arrange_close();
 puts("PASS minimized Recorder track deletion: full recorder protects hidden rows, idle and Armed minimized recorder allow Erase, B3 opens Actions without Store writes, Shift-minus restores track and blocks, active recording still blocks deletion");
}
