static void check_loop_continue(void){
 tr=2;arrange_play_stop(0);sample_record_arrange_close();arrange_track_focus=arrange_menu=arrange_editing=0;
 arrange_loop=arrange_loop_explicit=1;arrange_loop_start=1920;arrange_loop_end=6720;
 unsigned before=continue_requests;
 for(unsigned i=0;i<6;++i){
  arrange_cursor=i==0?3840:i==1?960:i==2?6720:i==3?7680:i==4?1920:4800;
  arrange_play_forward_until=0;press_record(0x52,i<5);
  assert(arrange_play_state==1&&requested_render_from==1920&&requested_render_to==6720);
  defer_play_clock=i==0;arrange_play_ready_at=0;arrange_play_tick();assert(arrange_play_state==2);
  if(i==0){assert(tr==2&&!arrange_was_running&&strstr(toast,"starting playback"));
   arrange_play_tick();assert(tr==2&&!arrange_was_running&&strstr(toast,"starting playback"));
   tr=3;arrange_play_tick();assert(arrange_was_running&&strstr(toast,"Arrange playing"));}
  defer_play_clock=0;assert(tr==3);assert(start_anchor==(i==0?1920:0));
  if(i==0){assert(continue_requests==before+1&&continue_offset==1920&&continue_span==4800);
   assert(arrange_song_tick(1920)==3840&&arrange_song_tick(4800)==1920&&arrange_song_tick(5760)==2880);}
  else assert(continue_requests==before+1&&!arrange_play_offset);
  tr=2;arrange_play_stop(0);
 }
 arrange_loop_explicit=arrange_loop=0;
 puts("PASS Loop Continue: cursor entry keeps complete render/repeat window; cursor outside or on right boundary and plain Play start at left; next cycle returns to original left");
}
static void check_song_loop_range(void){
 tr=2;arrange_play_stop(0);sample_record_arrange_close();pt_reset();arrange_epoch=pt_epoch();pt_expect_epoch(pt_epoch());arrange_open();
 uint64_t backing=0;assert(pt_arr_new_pattern(0,0,0,7680,&backing));arrange_selected=backing;arrange_loop=0;
 uint64_t receipt=pt_serial();press_record(0x4a,1);assert(arrange_loop_edit);arrange_control(0x64,4,0);press_record(0x6f,0);arrange_control(0x64,126,0);
 assert(arrange_loop_draft_start==3840&&arrange_loop_draft_end==5760);press_record(B1,0);assert(!arrange_loop_edit&&!arrange_loop_explicit&&pt_serial()==receipt);
 press_record(0x4a,1);arrange_control(0x64,4,0);press_record(0x6f,0);arrange_control(0x64,126,0);press_record(B3,0);
 assert(arrange_loop_explicit&&arrange_loop_start==3840&&arrange_loop_end==5760&&pt_serial()==receipt);
 /* Edge focus follows even with Playhead Follow off and a short viewport. */
 arrange_span=960;arrange_left=0;arrange_follow=0;press_record(0x4a,1);
 assert(arrange_cursor==3840&&arrange_cursor>=arrange_left&&arrange_cursor<=arrange_left+arrange_span);
 press_record(0x6f,0);assert(arrange_cursor==5760&&arrange_cursor>=arrange_left&&arrange_cursor<=arrange_left+arrange_span);
 arrange_control(0x64,1,0);assert(arrange_cursor==6720&&arrange_cursor>=arrange_left&&arrange_cursor<=arrange_left+arrange_span);
 press_record(B1,0);assert(pt_serial()==receipt&&arrange_loop_start==3840&&arrange_loop_end==5760);arrange_span=7680;
 arrange_selected=0;arrange_row=1;sample_record_ui_arrange(1,1,1);sample_record_ui_tick(1);select_pads_source(1);select_midi_mode(3);assert(record_count_in_set(0));arrange_play_forward_until=0;
 press_record(0x50,0);press_record(0x52,0);assert(requested_render_from==3840&&requested_render_to==5760&&!arrange_midi_target.id&&pt_serial()==receipt);
 arrange_play_ready_at=0;arrange_play_tick();tick_record=0;arrange_midi_tick();
 struct step_event note={0};note.type=3;note.data[32]=36;note.data[34]=100;float velocity=.7f;memcpy(note.data,&velocity,4);
 tick_record=240;assert(song_ui_arrange_midi_input(0,&note));tick_record=480;assert(song_ui_arrange_midi_input(0,NULL));tick_record=1800;arrange_midi_tick();tick_record=1920;arrange_midi_tick();
 struct pt_arrangement a;struct pt_arr_clip clip;struct pr_note notes[4];assert(pt_arr_info(&a)&&a.clips==2&&a.tracks==2&&arrange_midi_target.id);
 assert(pt_arr_clip_by_id(arrange_midi_target.id,&clip)&&clip.start==3840&&clip.length==1920&&pt_notes((unsigned)pt_pattern_index(clip.pattern),notes,4,NULL)==1&&notes[0].event.time==240);
 tick_record=2160;assert(song_ui_arrange_midi_input(0,&note));tick_record=2400;assert(song_ui_arrange_midi_input(0,NULL));tick_record=3700;arrange_midi_tick();tick_record=3840;arrange_midi_tick();
 press_record(MINUS,1);press_record(MINUS,1);assert(pt_arr_info(&a)&&a.clips==1&&a.tracks==1&&!arrange_midi_target.id);
 tick_record=4080;assert(song_ui_arrange_midi_input(0,&note));tick_record=4320;press_record(0x51,0);assert(pt_arr_info(&a)&&a.clips==2&&a.tracks==2);
 tr=2;arrange_play_stop(0);sample_record_arrange_close();arrange_loop_explicit=arrange_loop=0;
 puts("PASS explicit Loop bounds: Shift+Loop edit, DATA focus, Cancel/no Store writes, exact saved bounds independent of selection, lazy range MIDI clip, per-pass Undo through creation and fresh recording after Undo");
}
static void loop_audio_feed(unsigned first,unsigned count){
 float l[256],r[256];for(unsigned n=0;n<256;++n){l[n]=.2f;r[n]=.1f;}
 for(unsigned at=first;at<first+count;){unsigned frames=first+count-at;if(frames>256)frames=256;
  assert(sample_record_audio_begin(frames,44100));sample_record_audio_source(2,captured.tap,l,l,1,1);sample_record_audio_source(3,captured.tap,r,r,1,1);sample_record_audio_timing(120,at/22050.);sample_record_audio_commit(1,1,(int64_t)(at*960./22050));at+=frames;tick_record=(int64_t)(at*960./22050);usleep(300);
 }
}
static void loop_wait_clips(unsigned clips){for(unsigned n=0;n<2000;++n){sample_record_ui_tick(1);arrange_tick();struct pt_arrangement a;if(pt_arr_info(&a)&&a.clips==clips)return;usleep(1000);}assert(0);}
static void check_song_audio_loop_stop(unsigned stop_code){
 tr=2;arrange_play_stop(0);sample_record_arrange_close();arrange_close();pt_reset();arrange_epoch=pt_epoch();pt_expect_epoch(pt_epoch());arrange_open();
 for(unsigned n=0;n<29;++n){uint64_t id;assert(pt_arr_add_track("Backing",&id));}
 record_mix.source_split=1;synth_mode=0;sample_record_ui_arrange(1,29,29);sample_record_ui_tick(1);select_pads_source(1);synth_mode=1;sample_record_ui_tick(1);
 for(unsigned n=0;n<3;++n)sample_record_ui_control(0x64,127,0);
 /* Source selection from the previous test was Pads; returning to Audio enables Synth. Turn it off. */
 press_record(0x6f,1);sample_record_ui_control(0x64,1,0);press_record(0x6f,1);sample_record_ui_control(0x64,1,0);press_record(0x6f,1);
 arrange_loop=arrange_loop_explicit=1;arrange_loop_start=3840;arrange_loop_end=4800;arrange_play_forward_until=0;assert(record_count_in_set(0));
 unsigned starts=native_starts,plays=play_injections;press_record(0x50,0);press_record(0x52,0);
 assert(busy_record&&arrange_audio_loop&&captured.loop_count==3&&captured.loop_ticks==960&&captured.row[1].pad==captured.row[2].pad&&!captured.row[0].enabled);
 wait_state(SAMPLE_RECORD_WAITING);arrange_play_ready_at=0;unsigned cancels=native_cancels;defer_play_clock=1;arrange_play_tick();defer_play_clock=0;assert(arrange_play_state==2&&tr==2);
 arrange_tick();assert(busy_record&&arrange_audio_loop&&native_cancels==cancels);
 tr=3;arrange_tick();assert(busy_record&&native_cancels==cancels);
 loop_audio_feed(0,22050);loop_wait_clips(1);struct pt_arrangement a;assert(pt_arr_info(&a)&&a.tracks==30&&busy_record&&arrange_audio_loop);
 struct sample_record_arrange_preview preview;sample_record_ui_preview(&preview);assert(preview.count==1&&preview.group[0].track==30);
 unsigned live=live_render_calls;arrange_live_retry_after=0;arrange_live_update();assert(live_render_calls==live+1&&play_injections==plays+1&&native_starts==starts+1);
 loop_audio_feed(22050,11025);press_record(0x49,0);assert(busy_record&&arrange_audio_loop&&sample_record_state()==SAMPLE_RECORD_RUNNING);press_record(0x49,1);assert(!sample_record_ui_minimized()&&busy_record&&arrange_audio_loop);press_record(0x49,1);assert(sample_record_ui_minimized()&&busy_record&&arrange_audio_loop);press_record(stop_code,0);assert(busy_record&&arrange_play_state==(stop_code==0x51?0:2));assert(!sample_record_audio_begin(256,44100));wait_state(SAMPLE_RECORD_READY);loop_wait_clips(2);
 sample_record_ui_tick(1);arrange_tick();assert(pt_arr_info(&a)&&a.tracks==31&&!busy_record&&!arrange_audio_loop&&arrange_play_state==(stop_code==0x51?0:2));
 struct pt_arr_clip first,second;assert(pt_arr_clip_at(0,&first)&&pt_arr_clip_at(1,&second)&&first.audio&&second.audio&&first.track!=second.track&&first.start==3840&&second.start==3840&&first.length==960&&second.length==480&&first.audio_frames==22050&&second.audio_frames==11025);char asset1[128],asset2[128];assert(pt_arr_clip_asset(first.id,asset1,sizeof asset1)&&pt_arr_clip_asset(second.id,asset2,sizeof asset2)&&strcmp(asset1,asset2));
 assert(pt_history(-1)&&pt_arr_info(&a)&&a.tracks==30&&a.clips==1);assert(pt_history(1));tr=2;arrange_play_stop(0);arrange_loop=arrange_loop_explicit=0;captured.loop_count=0;synth_mode=0;
 sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);select_pads_source(0);select_midi_mode(0);sample_record_arrange_close();
 puts("PASS Arrange audio loop: split L/R summed into one WAV per lap, new free pads/new tracks, exact range/frame lengths, one backend start, live refresh without Play restart, Seq Rec/Stop finish partial take; plain Sample Rec ignored and Shift settings preserve capture, prior tracks retained and one Undo per full pass");
}

static void check_audio_loop_bounds_after_stop(void){
 tr=2;arrange_play_stop(0);sample_record_arrange_close();arrange_close();pt_reset();arrange_epoch=pt_epoch();pt_expect_epoch(pt_epoch());arrange_open();
 record_mix.source_split=1;synth_mode=1;sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);
 for(unsigned n=0;n<3;++n)sample_record_ui_control(0x64,127,0);
 /* Audio mode enables Synth Audio. Disable it and change the left input row. */
 press_record(0x6f,1);sample_record_ui_control(0x64,1,0);press_record(0x6f,1);
 arrange_loop=1;arrange_loop_explicit=0;arrange_range=1;arrange_anchor=3840;arrange_cursor=11280;arrange_grid=240;arrange_play_forward_until=0;assert(record_count_in_set(0));
 press_record(0x50,0);press_record(0x52,0);assert(busy_record&&captured.loop_ticks==7680);
 wait_state(SAMPLE_RECORD_WAITING);arrange_play_ready_at=0;arrange_play_tick();arrange_range=0;
 loop_audio_feed(0,22050);press_record(0x50,0);wait_state(SAMPLE_RECORD_READY);loop_wait_clips(1);sample_record_ui_tick(1);arrange_tick();
 struct pt_arr_clip clip;assert(pt_arr_clip_at(0,&clip)&&clip.audio&&clip.start==3840&&clip.length==960);
 int64_t from,to;assert(arrange_visible_loop(&from,&to)&&from==3840&&to==11520);
 tr=2;arrange_play_stop(0);assert(arrange_visible_loop(&from,&to)&&from==3840&&to==11520);
 arrange_play_start(0);assert(requested_render_from==3840&&requested_render_to==11520);arrange_play_stop(0);
 arrange_loop=arrange_loop_explicit=0;captured.loop_count=0;synth_mode=0;
 sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);select_pads_source(0);select_midi_mode(0);sample_record_arrange_close();
 puts("PASS audio Loop bounds persist after partial REC Stop, transport Stop and next Play; selected short WAV does not shrink the original range");
}
static void check_song_audio_loop(void){for(unsigned key=0;key<2;++key)check_song_audio_loop_stop(key==0?0x50:0x51);check_audio_loop_bounds_after_stop();}

static void check_one_pass_audio(void){
 tr=2;arrange_play_stop(0);sample_record_arrange_close();arrange_close();pt_reset();arrange_epoch=pt_epoch();pt_expect_epoch(pt_epoch());arrange_open();
 record_mix.source_split=1;synth_mode=1;sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);
 for(unsigned n=0;n<3;++n)sample_record_ui_control(0x64,127,0);
 press_record(0x6f,1);sample_record_ui_control(0x64,1,0);press_record(0x6f,1);
 select_loop_once(1);arrange_loop=arrange_loop_explicit=1;arrange_loop_start=3840;arrange_loop_end=4800;arrange_play_forward_until=0;assert(record_count_in_set(0));
 press_record(0x50,0);press_record(0x52,0);assert(busy_record&&arrange_audio_once&&captured.loop_count==1&&captured.loop_ticks==960);
 wait_state(SAMPLE_RECORD_WAITING);arrange_play_ready_at=0;arrange_play_tick();loop_audio_feed(0,22050);wait_state(SAMPLE_RECORD_READY);loop_wait_clips(1);sample_record_ui_tick(1);arrange_tick();
 struct pt_arr_clip clip;assert(pt_arr_clip_at(0,&clip)&&clip.audio&&clip.start==3840&&clip.length==960&&clip.audio_frames==22050);
 assert(!busy_record&&!arrange_play_state&&!sample_record_ui_armed()&&!sample_record_audio_begin(256,44100));
 select_loop_once(0);tr=2;arrange_play_stop(0);arrange_loop=arrange_loop_explicit=0;captured.loop_count=0;synth_mode=0;
 sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);select_pads_source(0);select_midi_mode(0);sample_record_arrange_close();
 puts("PASS One pass audio: nonzero Loop start, exact 22050-frame / 960-tick WAV, one clip, no second capture, transport auto Stop/disarm");
}
