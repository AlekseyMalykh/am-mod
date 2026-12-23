static void focus_button(void){
 unsigned char e[16]={0};e[8]=B1;e[9]=1;
 assert(song_ui_owns(PHONE_BUTTON,B1,0,1)&&song_ui_button(e,0));
 unsigned focus=arrange_track_focus;assert(arrange_focus_button&&!arrange_ss_held&&!arrange_nr_multi);
 assert(song_ui_button(e,0)&&arrange_track_focus==focus); /* duplicate down */
 e[9]=0;assert(song_ui_owns(PHONE_BUTTON,B1,0,0)&&song_ui_button(e,0)); /* Shift released first */
 assert(!arrange_focus_button&&!arrange_editing&&!song_ui_owns(PHONE_BUTTON,B1,0,0));
}
static void check_track_focus(void){
 phase="Shift+Mute in block area";
 pt_reset();pt_expect_epoch(0);uint64_t one,two,three,empty_row;
 assert(pt_arr_new_pattern(0,0,0,960,&one));struct pt_arr_clip ca,cb,cc;assert(pt_arr_clip_by_id(one,&ca));
 assert(pt_arr_new_pattern(ca.track,0,1920,960,&two)&&pt_arr_clip_by_id(two,&cb));
 assert(pt_arr_new_pattern(0,1,0,960,&three)&&pt_arr_clip_by_id(three,&cc));
 assert(pt_arr_add_track("Empty",&empty_row));
 screen=screen_obj;atomic_store(&shown,1);atomic_store(&arrangement_active,0);arrange_open();arrange_epoch=pt_epoch();
 arrange_selected=one;uint64_t receipt=pt_serial();press(0x2b,1);struct pt_arr_track row;
 assert(pt_serial()==receipt+1&&pt_arr_track_at(0,&row)&&row.muted&&pt_arr_clip_by_id(one,&ca)&&!ca.muted);
 press(0x2b,1);assert(pt_arr_track_at(0,&row)&&!row.muted&&pt_history(-1));assert(pt_arr_track_at(0,&row)&&row.muted&&pt_history(1));
 arrange_multi[0]=one;arrange_multi[1]=two;arrange_multi[2]=three;arrange_multi_count=3;
 receipt=pt_serial();press(0x2b,1);assert(pt_serial()==receipt+1&&pt_arr_track_at(0,&row)&&row.muted&&pt_arr_track_at(1,&row)&&row.muted);
 assert(pt_history(-1)&&pt_arr_track_at(0,&row)&&!row.muted&&pt_arr_track_at(1,&row)&&!row.muted&&pt_history(1));
 press(0x2b,1);assert(pt_arr_track_at(0,&row)&&!row.muted&&pt_arr_track_at(1,&row)&&!row.muted);
 assert(pt_arr_track_at(0,&row)&&pt_arr_track_state(row.id,1,1));receipt=pt_serial();press(0x2b,1);
 assert(pt_serial()==receipt+1&&pt_arr_track_at(0,&row)&&row.muted&&row.solo&&pt_arr_track_at(1,&row)&&row.muted);
 arrange_multi_count=0;arrange_selected=0;arrange_row=2;arrange_cursor=960;press(0x2b,1);assert(pt_arr_track_at(2,&row)&&row.muted);
 arrange_row=0;arrange_cursor=0;arrange_selected=one;press(0x2b,0);assert(pt_arr_clip_by_id(one,&ca)&&ca.muted&&pt_arr_clip_by_id(two,&cb)&&!cb.muted);
 uint64_t bad[2]={row.id,UINT64_MAX};int muted=99;receipt=pt_serial();assert(!pt_arr_tracks_toggle_mute(bad,2,&muted)&&pt_serial()==receipt&&muted==99);
 puts("PASS block-area Shift+Mute: selected block/empty row, multiple rows deduplicated, mixed Mute, Solo and block Mute preserved, atomic Undo/Redo, stale input refused");
 phase="B1 focus and scoped track deletion";
 pt_reset();pt_expect_epoch(0);uint64_t block,empty;
 assert(pt_arr_new_pattern(0,0,0,3840,&block)&&pt_arr_add_track("Empty",&empty));
 arrange_epoch=pt_epoch();
 screen=screen_obj;atomic_store(&shown,1);atomic_store(&arrangement_editor,0);arrange_detached=0;atomic_store(&arrangement_active,0);arrange_open();assert(!arrange_track_focus);
 arrange_row=0;arrange_cursor=0;arrange_selected=block;assert(!song_ui_owns(PHONE_BUTTON,0x23,0,1)&&!song_ui_owns(PHONE_BUTTON,0x23,1,1));focus_button();
 assert(arrange_track_focus&&!arrange_selected&&!arrange_multi_count);
 struct pt_arr_clip c;assert(!arrange_target(&c));int64_t cursor=arrange_cursor;
 turn(DATA_ENCODER,1,0);assert(arrange_row==1&&arrange_cursor==cursor);
 press(0x09,0);struct pt_arrangement a;assert(!arrange_menu&&pt_arr_info(&a)&&a.tracks==1&&a.clips==1);press(MINUS,1);assert(pt_arr_info(&a)&&a.tracks==2&&a.clips==1);
 turn(DATA_ENCODER,127,0);assert(!arrange_row);press(0x09,0);assert(!arrange_menu);
 assert(pt_arr_info(&a)&&a.tracks==1&&!a.clips);press(MINUS,1);assert(pt_arr_info(&a)&&a.tracks==2&&a.clips==1);
 action(18);assert(!arrange_menu&&pt_arr_info(&a)&&a.tracks==1);press(MINUS,1);assert(pt_arr_info(&a)&&a.tracks==2);
 /* The trailing action creates an empty track with one click and Undo removes it. */
 turn(DATA_ENCODER,127,0);assert(arrange_row==0);turn(DATA_ENCODER,2,0);assert(arrange_row==2);
 paint(screen_obj,(void*)0x10);press(0x6f,0);assert(pt_arr_info(&a)&&a.tracks==3&&a.clips==1&&arrange_row==2&&arrange_track_focus);
 press(MINUS,1);assert(pt_arr_info(&a)&&a.tracks==2&&a.clips==1);arrange_row=0;
 turn(DATA_ENCODER,3,0);assert(arrange_row==3);press(0x6f,0);struct pt_arr_track added;struct pt_track_instrument instrument;assert(pt_arr_info(&a)&&a.tracks==3&&pt_arr_track_at(2,&added)&&pt_arr_instrument(added.id,&instrument)&&instrument.synth);press(MINUS,1);assert(pt_arr_info(&a)&&a.tracks==2);
 arrange_row=0;turn(DATA_ENCODER,4,0);assert(arrange_row==4);press(0x6f,0);assert(pt_arr_info(&a)&&a.tracks==3&&pt_arr_track_at(2,&added)&&!strncmp(added.name,"Audio",5)&&pt_arr_instrument(added.id,&instrument)&&!instrument.synth);press(MINUS,1);assert(pt_arr_info(&a)&&a.tracks==2);
 action(23);assert(pt_arr_info(&a)&&a.tracks==3&&pt_arr_track_at(2,&added)&&!strncmp(added.name,"Audio",5));press(MINUS,1);assert(pt_arr_info(&a)&&a.tracks==2);arrange_row=0;
 puts("PASS Tracks creation rows: Pads MIDI, Synth with independent instrument, Audio; Actions Audio; each one Undo with original rows intact");
 focus_button();assert(!arrange_track_focus);
 turn(DATA_ENCODER,1,0);assert(arrange_cursor==cursor+arrange_grid);
 /* The unmodified Note Repeat gesture still moves a block only on release. */
 arrange_row=0;arrange_cursor=0;arrange_selected=block;unsigned char nr[16]={0};nr[8]=0x0b;nr[9]=1;
 assert(song_ui_owns(PHONE_BUTTON,0x0b,0,1)&&song_ui_button(nr,0)&&arrange_nr_multi&&!arrange_editing);
 uint64_t before=pt_serial();turn(DATA_ENCODER,1,0);assert(pt_serial()==before);nr[9]=0;assert(song_ui_button(nr,0));
 assert(pt_arr_clip_by_id(block,&c)&&c.start==arrange_grid&&!arrange_editing);assert(pt_history(-1));
 /* Audio and MIDI use the same release gesture; no-op has no Undo entry. */
 arrange_multi_count=0;arrange_selected=block;before=pt_serial();nr[9]=1;assert(song_ui_button(nr,0));nr[9]=0;assert(song_ui_button(nr,0)&&pt_serial()==before&&!arrange_nr_multi&&!arrange_editing);
 /* A conflicting placement rolls back immediately, without an Apply modal. */
 uint64_t obstacle;assert(pt_arr_new_pattern(c.track,0,3840,3840,&obstacle));
 arrange_multi_count=0;arrange_selected=block;before=pt_serial();nr[9]=1;assert(song_ui_button(nr,0));turn(DATA_ENCODER,4,0);nr[9]=0;assert(song_ui_button(nr,0));
 assert(pt_serial()==before&&!arrange_editing&&!arrange_nr_multi&&pt_arr_clip_by_id(block,&c)&&!c.start);
 /* A Store change during a gesture cannot move a newer selection. */
 arrange_multi_count=0;arrange_selected=block;nr[9]=1;assert(song_ui_button(nr,0));turn(DATA_ENCODER,1,0);assert(pt_arr_rename_track(c.track,"Renamed"));before=pt_serial();nr[9]=0;assert(song_ui_button(nr,0));assert(pt_serial()==before&&!arrange_nr_multi&&!arrange_editing&&pt_arr_clip_by_id(block,&c)&&!c.start);
 assert(pt_history(-1)&&pt_history(-1));arrange_multi_count=0;
 arrange_cursor=0;arrange_selected=block;press(0x0b,1);assert(!arrange_track_focus&&!arrange_focus_button&&!arrange_editing);
 arrange_cursor=0;arrange_selected=block;arrange_multi_count=0;press(0x6f,0);assert(atomic_load(&arrangement_editor)&&bridge_active&&!arrange_track_focus);
 unsigned old=bridge_down;press(0x0b,1);assert(bridge_down==old+1&&!arrange_track_focus);press(B1,0);assert(!atomic_load(&arrangement_editor));
 /* A focus chord owns its up even if an editor appeared while it was held. */
 nr[8]=B1;nr[9]=1;assert(song_ui_owns(PHONE_BUTTON,B1,0,1)&&song_ui_button(nr,0)&&arrange_focus_button);
 atomic_store(&arrangement_editor,1);bridge_active=1;old=bridge_up;nr[9]=0;
 assert(song_ui_button(nr,0)&&!arrange_focus_button&&bridge_up==old);atomic_store(&arrangement_editor,0);bridge_active=0;
 assert(arrange_track_focus);
 {struct pt_arr_track first,second;assert(pt_arr_track_at(0,&first)&&pt_arr_track_at(1,&second));arrange_row=0;
  assert(pt_arr_track_state(first.id,1,1)&&pt_arr_track_state(second.id,1,1));track_mute_red=track_solo_green=0;paint(screen_obj,(void*)0x10);assert(track_mute_red==2&&track_solo_green==2&&!strcmp(b_labels[1],"Solo On"));
  press(B2,0);assert(pt_arr_track_at(0,&first)&&!first.solo&&first.muted);press(B2,0);assert(pt_arr_track_at(0,&first)&&first.solo);
  uint64_t receipt=pt_serial();press(B2,1);assert(pt_serial()==receipt+1&&pt_arr_track_at(0,&first)&&pt_arr_track_at(1,&second)&&!first.solo&&!second.solo&&first.muted&&second.muted);
  assert(pt_history(-1)&&pt_arr_track_at(0,&first)&&pt_arr_track_at(1,&second)&&first.solo&&second.solo);assert(pt_history(1));
  receipt=pt_serial();press(0x2b,1);assert(pt_serial()==receipt+1&&pt_arr_track_at(0,&first)&&pt_arr_track_at(1,&second)&&!first.muted&&!second.muted&&!first.solo&&!second.solo);
  assert(pt_history(-1)&&pt_arr_track_at(0,&first)&&pt_arr_track_at(1,&second)&&first.muted&&second.muted);assert(pt_history(1));receipt=pt_serial();press(0x2b,1);press(B2,1);assert(pt_serial()==receipt);
  paint(screen_obj,(void*)0x10);assert(!strcmp(b_labels[1],"Solo"));atomic_store(&export_shift,1);paint(screen_obj,(void*)0x10);assert(!strcmp(b_labels[1],"Unsolo all"));atomic_store(&export_shift,0);
  puts("PASS Tracks Solo/Unsolo all and Mute/Unmute all: B2/Shift+B2, Shift+Mute, flags preserved independently, one Undo per bulk change, no-op has no history, red M and green S, context labels");
 }
 arrange_open();assert(!arrange_track_focus);
 pt_reset();pt_expect_epoch(0);
 puts("PASS Arrange track focus: B1 toggles once with paired release after Shift-up, Pad Bank stays native, ordinary Note Repeat still moves, Shift+DATA still opens, editor Note Repeat unaffected, DATA selects track without moving time, Erase immediately deletes a whole track without a modal, Undo restores it, Blocks focus on entry");
}
