static void check_arrange_workspace(void){
 sample_record_arrange_close();arrange_play_stop(0);tr=2;arrange_close();
 pt_reset();pt_expect_epoch(0);uint64_t block=0;
 assert(pt_arr_new_pattern(0,0,0,1920,&block));arrange_open();
 arrange_track_focus=0;arrange_row=0;arrange_menu=arrange_editing=0;
 arrange_selected=block;arrange_multi_count=0;arrange_cursor=960;
 struct pt_arr_track row;assert(pt_arr_track_at(0,&row));
 arrange_track_record_hint(row.id,1);
 sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);select_pads_source(1);
 sample_record_ui_minimize(1);arrange_tick();
 unsigned led=99;assert(song_ui_button_light(0x49,&led)&&!led);
 assert(!song_ui_arrange_pads_monitoring()&&song_ui_arrange_lane()&&!song_ui_pattern_pads());
 assert(!strcmp(arrange_track_record_label(row.id),"In: Pads MIDI"));
 unsigned chops=chop_toggles;uint64_t serial=pt_serial();
 press_record(0x4b,0);struct pt_arrangement a;assert(pt_arr_info(&a)&&a.clips==2&&pt_serial()==serial+1);
 assert(chop_toggles==chops);assert(pt_history(-1));
 /* Preparation alone cannot turn Chop of a selected block into sample Chop. */
 assert(arrange_track_record_set(row.id,1));arrange_track_focus=0;arrange_selected=block;arrange_cursor=960;arrange_tick();
 serial=pt_serial();press_record(0x4b,0);assert(pt_serial()==serial+1&&chop_toggles==chops);assert(pt_history(-1));
 /* Recording overrides a selected block: Repeat still owns B1-B3. */
 arrange_selected=block;sample_record_ui_arm(1);arrange_tick();
 assert(song_ui_arrange_repeat_enabled());repeat_surface_test=1;
 unsigned labels=preview_repeat_labels;paint(screen_obj,(void*)0x10);assert(preview_repeat_labels==labels+3);
 press_record(B1,0);assert(test_repeat_ticks==480);
 press_record(B2,0);assert(test_repeat_ticks==240);
 press_record(B3,0);assert(test_repeat_ticks==120);
 repeat_surface_test=0;sample_record_ui_arm(0);assert(arrange_track_record_set(row.id,0));
 arrange_track_record_hint(row.id,1);arrange_tick();
 assert(song_ui_arrange_lane()&&!song_ui_arrange_pads_monitoring()&&song_ui_button_light(0x49,&led)&&!led);
 /* Source selection must not insert/chop a block or sound a pad. */
 sample_record_arrange_close();sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);select_pads_source(1);sample_record_ui_minimize(1);
 keys_enabled=pad_keys_enabled=chop_keys_enabled=0;assert(arrange_track_record_set(row.id,1));arrange_tick();serial=pt_serial();
 press_record(0x28,1);assert(atomic_load(&arrange_source_picking)&&song_ui_pattern_pads()&&!song_ui_arrange_pads_monitoring());
 song_ui_pattern_pad_velocity(5,0,91,song_ui_ticket());assert(atomic_load(&arrange_source_picking)&&chosen_source<0&&pt_serial()==serial);
 song_ui_pattern_pad_velocity(3,0,91,song_ui_ticket());assert(!atomic_load(&arrange_source_picking)&&chosen_source==3&&pad_keys_enabled&&pt_serial()==serial);
 press_record(0x4b,1);assert(atomic_load(&arrange_source_picking));song_ui_pattern_pad_velocity(7,0,91,song_ui_ticket());
 assert(chosen_source==7&&chop_keys_enabled&&!pad_keys_enabled&&pt_serial()==serial);
 press_record(0x28,1);press_record(B1,0);assert(!atomic_load(&arrange_source_picking)&&chosen_source==7&&pt_serial()==serial);
 sample_record_arrange_close();arrange_close();assert(chosen_source==-1);
 puts("PASS Arrange source picker: Shift+16 Levels/Chop, empty pad refused, physical source pad applied, Tune/Chop layout retained, cancel/close, no pattern mutation");
 puts("PASS idle retained recorder releases sequence insertion and Sample Rec light; source label survives disarm; selected block Chop never toggles sample Chop; armed MIDI Repeat paints and selects divisions over a selected block");
}
