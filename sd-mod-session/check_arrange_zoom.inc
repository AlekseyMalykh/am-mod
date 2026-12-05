{
 pt_reset();pt_expect_epoch(0);transport_state=2;arrange_play_state=0;arrange_open();assert(pt_arr_length(122880));
 arrange_menu=arrange_editing=arrange_track_focus=0;arrange_left=15360;arrange_span=30720;arrange_cursor=23040;
 int x=arrange_x(arrange_cursor);uint64_t receipt=pt_serial();
 turn(DATA_ENCODER,1,1);assert(arrange_span==15360&&arrange_left==19200&&arrange_x(arrange_cursor)==x&&pt_serial()==receipt);
 turn(DATA_ENCODER,127,1);assert(arrange_span==30720&&arrange_left==15360&&arrange_x(arrange_cursor)==x);
 arrange_track_focus=1;turn(DATA_ENCODER,1,1);assert(arrange_span==15360&&arrange_x(arrange_cursor)==x);arrange_track_focus=0;
 turn(0x12,32,1);assert(arrange_x(arrange_cursor)==x&&pt_serial()==receipt);
 arrange_editing=1;arrange_draft.start=1920;int64_t start=arrange_draft.start;turn(DATA_ENCODER,1,1);
 assert(arrange_draft.start==start&&arrange_x(arrange_cursor)==x&&pt_serial()==receipt);arrange_editing=0;
 arrange_left=0;arrange_cursor=0;turn(DATA_ENCODER,1,1);assert(!arrange_left&&!arrange_cursor);
 arrange_cursor=122880;arrange_span=30720;arrange_left=92160;turn(DATA_ENCODER,1,1);assert(arrange_left==107520&&arrange_x(arrange_cursor)==312);
 arrange_left=0;arrange_span=30720;arrange_cursor=70000;turn(DATA_ENCODER,1,1);assert(arrange_cursor>=arrange_left&&arrange_cursor<=arrange_left+arrange_span);
 pt_reset();pt_expect_epoch(0);
 puts("PASS cursor-anchored Arrange zoom: relative DATA and absolute K3, Tracks and block edit, start/end clamping, offscreen cursor revealed, no timeline edit or history write");
}
