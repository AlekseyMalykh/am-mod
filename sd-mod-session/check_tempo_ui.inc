static void tempo_edge(unsigned down){unsigned char event[16]={0};event[8]=0x35;event[9]=(unsigned char)down;assert(song_ui_owns(PHONE_BUTTON,0x35,0,(int)down));assert(song_ui_button(event,0));}
static void tempo_hold_raw(void){tempo_edge(1);arrange_tempo_since=now_ms()-500;arrange_tick();tempo_edge(0);}
static void tempo_hold(void){if(arrange_tempo_visible){tempo_hold_raw();assert(!arrange_tempo_open&&!arrange_tempo_visible);}tempo_hold_raw();assert(arrange_tempo_open&&arrange_tempo_visible);}
static void tempo_toggle_lane(void){for(int i=0;i<ARRANGE_ORDER_COUNT;++i)if(arrange_order[i]==25){arrange_pick=i;arrange_menu=1;arrange_execute();assert(!arrange_menu);return;}assert(0);}
static void check_tempo_ui(void){
 sample_record_arrange_close();arrange_play_stop(0);tr=2;pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();arrange_open();arrange_cursor=960;arrange_tempo_visible=0;
 struct am_arrange_tempo_point curve[]={{0,120,AM_TEMPO_LINEAR},{960,160,AM_TEMPO_STEP}};
 uint64_t block;assert(pt_arr_new_pattern(0,0,0,3840,&block));
 assert(pt_arr_tempo_set(curve,2,pt_epoch(),pt_serial()));uint64_t before=pt_serial();
 tempo_hold();assert(arrange_tempo_pick==1&&pt_serial()==before);
 tempo_edge(1);tempo_edge(0);assert(arrange_tempo_open&&arrange_tempo_visible&&pt_serial()==before);
 tempo_hold_raw();assert(!arrange_tempo_open&&!arrange_tempo_visible&&pt_serial()==before);
 tempo_hold();assert(arrange_tempo_pick==1&&pt_serial()==before);
 char path[4096];snprintf(path,sizeof path,"%s/tempo-lane.trace",take_directory);preview_trace=fopen(path,"w");assert(preview_trace);paint(screen_obj,(void*)0x10);fclose(preview_trace);preview_trace=NULL;
 press_record(B3,0);assert(!arrange_tempo_open&&arrange_tempo_visible&&pt_serial()==before);
 tempo_hold();assert(arrange_tempo_field==0);press_record(0x6f,0);assert(arrange_tempo_field==1);
 int64_t tick=arrange_tempo_draft[1].tick;assert(arrange_control(DATA_ENCODER,1,1)&&arrange_tempo_draft[1].tick==tick+1);
 press_record(0x6f,0);assert(arrange_tempo_field==2);assert(arrange_control(DATA_ENCODER,1,0)&&arrange_tempo_draft[1].bpm==161);
 assert(arrange_control(DATA_ENCODER,127,1)&&fabs(arrange_tempo_draft[1].bpm-160.99)<.00001);
 press_record(0x6f,0);assert(arrange_tempo_field==3);assert(arrange_control(DATA_ENCODER,1,0)&&arrange_tempo_draft[1].curve==AM_TEMPO_LINEAR);
 press_record(0x6f,0);assert(arrange_tempo_field==0);press_record(B1,0);assert(pt_serial()==before);
 arrange_cursor=960;
 tempo_hold();assert(arrange_control(0x11,127,0)&&arrange_control(0x12,127,0));assert(pt_serial()==before);press_record(B3,0);
 double bpm;assert(pt_serial()==before+1&&pt_arr_tempo_at(960,&bpm)&&bpm==999);assert(pt_history(-1)&&pt_arr_tempo_at(960,&bpm)&&bpm==160);
 before=pt_serial();assert(arrange_tempo_visible);tempo_toggle_lane();assert(!arrange_tempo_visible&&pt_serial()==before&&pt_arr_tempo_at(960,&bpm)&&bpm==160);paint(screen_obj,(void*)0x10);
 tempo_toggle_lane();assert(arrange_tempo_visible&&pt_serial()==before);
 tempo_hold();assert(arrange_control(0x11,0,0));press_record(B1,0);assert(!arrange_tempo_open&&pt_serial()==before&&pt_arr_tempo_at(960,&bpm)&&bpm==160);
 tempo_hold();press_record(B2,0);assert(arrange_tempo_actions);arrange_cursor=1920;press_record(B3,0);assert(arrange_tempo_count==3&&!arrange_tempo_actions);press_record(B1,0);assert(pt_serial()==before);
 /* Adding a point inside120->160 Linear must split, never redraw, the ramp. */
 tempo_hold();arrange_cursor=480;press_record(B2,0);press_record(0x6f,0);
 assert(arrange_tempo_count==3&&arrange_tempo_pick==1&&arrange_tempo_draft[1].tick==480);
 assert(fabs(arrange_tempo_draft[1].bpm-140)<.000001&&arrange_tempo_draft[1].curve==AM_TEMPO_LINEAR);
 press_record(B2,0);press_record(0x6f,1);assert(arrange_tempo_count==3); /* Shift+DATA chooses too; duplicate cursor point selects only */
 press_record(B3,0);assert(pt_serial()==before+1);
 assert(pt_arr_tempo_at(240,&bpm)&&fabs(bpm-130)<.000001);
 assert(pt_arr_tempo_at(720,&bpm)&&fabs(bpm-150)<.000001);
 assert(pt_history(-1));before=pt_serial();
 /* DATA selects points; Shift+DATA moves the cursor without adding points. */
 arrange_cursor=960;tempo_hold();assert(arrange_tempo_pick==1);
 assert(arrange_control(DATA_ENCODER,127,0)&&arrange_tempo_pick==0&&arrange_cursor==0);
 assert(arrange_control(DATA_ENCODER,1,1)&&arrange_cursor==arrange_grid&&arrange_tempo_count==2&&!arrange_tempo_dirty);
 press_record(B1,0);assert(pt_serial()==before);
 puts("PASS Tempo Actions DATA/Shift+DATA confirm selected action; point insertion preserves Linear BPM/slope on both sides, duplicate position never adds a point, Apply is one Undo; DATA point selection and Shift cursor movement create no points");
 tempo_hold();assert(arrange_control(0x11,0,0));uint64_t row;assert(pt_arr_add_track("Changed",&row));before=pt_serial();press_record(B3,0);assert(arrange_tempo_open&&pt_serial()==before&&pt_arr_tempo_at(960,&bpm)&&bpm==160);press_record(B1,0);
 tempo_toggle_lane();assert(!arrange_tempo_visible);unsigned taps=tempo_tap_injections;tempo_edge(1);tempo_edge(0);assert(tempo_tap_injections==taps+1&&!arrange_tempo_open);
 arrange_tempo_forward_until=0;arrange_tempo_visible=1;tempo_edge(1);tempo_edge(0);assert(tempo_tap_injections==taps+2&&!arrange_tempo_open&&arrange_tempo_visible);
 puts("PASS Tempo automation lane: physical hold/release keeps editor and shared timeline visible; released knobs edit draft; B3 Apply one Undo, B1 Cancel/stale protection; Actions hide/show changes visibility only and leaves tempo active; Actions adds points; short tap forwards once");
}
