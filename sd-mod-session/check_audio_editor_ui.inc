    phase="Audio editor4: auto save, tabs and DATA/K selection";
    struct am_arrange_tempo_point audio_tempo={0,120,AM_TEMPO_STEP};assert(pt_arr_tempo_set(&audio_tempo,1,pt_epoch(),pt_serial()));
    arrange_play_state=arrange_own=0;transport_state=2;arrange_selected=missing_id;arrange_track_focus=arrange_menu=0;
    uint64_t audio_serial=pt_serial();arrange_edit_pattern();assert(arrange_menu==19&&!audio_edit_changed&&audio_edit_tab==0);
    audio_paint_probe=1;audio_footer_count=0;shot();assert(audio_footer_count==3&&!strcmp(b_labels[0],"< Tab")&&!strcmp(b_labels[1],"Tab >")&&!strcmp(b_labels[2],"Back"));
    // Click traverses the displayed K sections; Shift-click goes backwards.
    press(0x6f,0);assert(audio_edit_column==1);press(0x6f,0);assert(audio_edit_column==2);press(0x6f,0);assert(audio_edit_column==0);press(0x6f,1);assert(audio_edit_column==2);
    turn(DATA_ENCODER,1,0);assert(audio_edit_draft.gain==10&&pt_serial()==audio_serial);
    audio_auto_at=1;audio_editor_tick();assert(pt_serial()==audio_serial+1&&!audio_edit_changed);
    struct pt_audio_edit audio_parameters;assert(pt_arr_audio_parameters(missing_id,&audio_parameters)&&audio_parameters.gain==10);
    press(MINUS,1);assert(audio_edit_draft.gain==0);press(PLUS,1);assert(audio_edit_draft.gain==10);
    phase="Audio knob takeover follows native Pickup/Scaled/Jump";
    unsigned char ct_app[0x100]={0},ct_audio[0x160]={0},ct_core[0x5b0]={0},ct_props[0x70]={0};
    void*ct_old=FIELD((void*)base,0x71e3dc8,void*);FIELD((void*)base,0x71e3dc8,void*)=ct_app;
    FIELD(ct_app,0,uintptr_t)=base+0x6e07288;FIELD(ct_app,0xd8,void*)=ct_audio;
    FIELD(ct_audio,0,uintptr_t)=base+0x6e0c430;FIELD(ct_audio,0x148,void*)=ct_core;
    FIELD(ct_core,0,uintptr_t)=base+0x6e0cf38;FIELD(ct_core,0x5a0,void*)=ct_props;
    turn(0x12,0,0);turn(0x12,50,0);assert(audio_edit_draft.gain==10);turn(0x12,127,0);assert(audio_edit_draft.gain>10);
    audio_edit_draft.gain=0;memset(audio_takeover,0,sizeof audio_takeover);FIELD(ct_props,0x1c,unsigned)=1;
    turn(0x12,127,0);assert(audio_edit_draft.gain==0);turn(0x12,126,0);assert(audio_edit_draft.gain<0&&audio_edit_draft.gain>-20);
    FIELD((void*)base,0x71e3dc8,void*)=ct_old;audio_edit_draft=audio_edit_saved;audio_editor_dirty();memset(audio_takeover,0,sizeof audio_takeover);
    turn(K1,32,0);turn(0x11,96,0);assert(audio_edit_draft.first>0&&audio_edit_draft.end<44100&&audio_edit_changed);
    uint64_t source_first=audio_edit_draft.first;turn(K1,90,1);assert(audio_view_count<44100&&audio_edit_draft.first==source_first);uint64_t zoom_count=audio_view_count;
    turn(0x12,127,1);assert(audio_view_first+audio_view_count==44100&&audio_view_count==zoom_count);
    turn(K1,0,1);assert(audio_view_count==44100&&!audio_view_first);
    press(B2,0);assert(audio_edit_tab==1);turn(K1,1,0);turn(0x11,2,0);assert(audio_edit_draft.fade_in&&audio_edit_draft.fade_out);
    audio_envelope_count=0;shot();assert(audio_envelope_count>100&&audio_footer_count>=6);
    uint32_t fine_fade=audio_edit_draft.fade_in;turn(K1,80,1);assert(audio_edit_draft.fade_in==fine_fade);turn(K1,81,1);assert(audio_edit_draft.fade_in==fine_fade+44);
    press(B3,1);assert(!audio_edit_draft.fade_in&&!audio_edit_draft.fade_out&&strstr(audio_feedback,"RESET"));turn(K1,1,0);
    press(B2,0);assert(audio_edit_tab==2&&audio_edit_column==0);turn(0x11,127,0);assert(audio_edit_draft.warp==1&&audio_edit_column==1);
    press(0x6f,1);assert(audio_edit_column==0);turn(DATA_ENCODER,7,0);assert(audio_edit_draft.pitch==700);
    turn(K1,80,1);assert(audio_edit_draft.pitch==700);turn(K1,82,1);assert(audio_edit_draft.pitch==702);
    press(B2,0);press(B2,0);assert(audio_edit_tab==4);turn(K1,127,0);turn(0x11,127,0);assert(audio_edit_draft.normalize&&audio_edit_draft.reverse);
    // Normalize is boolean even on DATA: +1 must turn it On (not +120).
    turn(K1,0,0);turn(DATA_ENCODER,1,0);assert(audio_edit_draft.normalize);turn(DATA_ENCODER,127,0);assert(!audio_edit_draft.normalize);turn(DATA_ENCODER,1,0);
    press(B1,0);assert(audio_edit_tab==3&&arrange_menu==19);press(B2,0);assert(audio_edit_tab==4);
    uint64_t before_save=pt_serial();audio_auto_at=1;audio_editor_tick();assert(pt_serial()==before_save+1&&!audio_edit_changed);
    assert(pt_arr_audio_parameters(missing_id,&audio_parameters)&&audio_parameters.normalize&&audio_parameters.reverse&&audio_parameters.pitch==702);
    // Auto save happens before audition; edits during audition stop, commit,
    // then restart, without ever changing Store while the old session runs.
    unsigned previews_before=preview_calls;press(0x52,1);assert(preview_calls==previews_before+1&&preview_loop&&audio_preview_active&&arrange_own&&preview_edit.normalize);
    own_status=2;arrange_play_tick();turn(0x12,100,0);uint64_t playing_serial=pt_serial();assert(audio_preview_restart&&audio_edit_changed);
    audio_auto_at=audio_restart_at=1;audio_editor_tick();assert(pt_serial()==playing_serial);own_status=0;audio_editor_tick();assert(pt_serial()==playing_serial+1&&preview_calls==previews_before+2&&audio_preview_active&&!audio_edit_changed);
    press(B3,0);assert(audio_pending_action==4);own_status=0;audio_editor_tick();assert(!arrange_menu&&!audio_preview_active);
    arrange_selected=missing_id;arrange_edit_pattern();press(MINUS,1);press(PLUS,1);assert(arrange_menu==19);
    press(B3,0);audio_paint_probe=0;
    arrange_selected=missing_id;arrange_edit_pattern();audio_edit_set(6,-60);uint64_t conflict_track;assert(pt_arr_add_track("Concurrent edit",&conflict_track));uint64_t conflict_serial=pt_serial();audio_auto_at=1;audio_editor_tick();assert(pt_serial()==conflict_serial&&audio_edit_changed&&audio_feedback_kind==2);
    // A conflicting edit cannot be silently discarded on Back.
    press(B3,0);assert(arrange_menu==19&&audio_edit_changed);arrange_menu=0;atomic_store(&arrange_audio_modal,0);
    arrange_selected=missing_id;arrange_menu=arrange_track_focus=0;arrange_cursor=480;press(0x4b,0);
    struct pt_arr_clip audio_right,audio_left;assert(pt_arr_clip_by_id(missing_id,&audio_left)&&audio_left.length==480&&pt_arr_clip_by_id(arrange_selected,&audio_right)&&audio_right.offset==480);
    uint64_t audio_middle=audio_right.id,audio_last;assert(pt_arr_cut(audio_middle,960,&audio_last));
    arrange_multi_count=3;arrange_multi[0]=audio_last;arrange_multi[1]=missing_id;arrange_multi[2]=audio_middle;
    uint64_t join_receipt=pt_serial();action(7);assert(arrange_menu==20&&arrange_join_count==3);shot();press(B1,0);assert(pt_serial()==join_receipt);action(7);press(B3,0);
    assert(!arrange_menu&&!arrange_multi_count&&pt_serial()==join_receipt+1&&pt_arr_clip_by_id(missing_id,&audio_left)&&audio_left.length>960);
    assert(pt_history(-1)&&pt_arr_clip_by_id(audio_last,&audio_right));assert(pt_arr_move(audio_last,audio_right.track,audio_right.start+1));
    uint64_t bad_ids[3]={missing_id,audio_middle,audio_last},bad_result=99;uint64_t bad_receipt=pt_serial();assert(!pt_arr_join_many(bad_ids,3,pt_epoch(),bad_receipt,&bad_result)&&bad_result==99&&pt_serial()==bad_receipt);
    assert(pt_arr_clip_by_id(missing_id,&audio_left)&&audio_left.length==480);
    puts("PASS audio editor UI: three K sections, five tabs B1/B2, DATA click next/Shift-click previous, DATA and K edit same field, automatic save without Apply, Normalize/Reverse, native takeover, Shift fine/reset/zoom/scroll, visible fades, audition stop-save-restart, Undo/Redo, stale conflict retained, Chop and atomic multi-block Join");
