static void check_record_levels(void){
 for(unsigned pads=0;pads<2;++pads)for(unsigned mini=0;mini<2;++mini){
  sample_record_arrange_close();arrange_play_stop(0);tr=2;pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();arrange_open();arrange_loop=arrange_play_looping=0;arrange_selected=arrange_multi_count=0;keys_enabled=pad_keys_enabled=0;
  sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);select_pads_source(1);if(!pads)select_pads_source(0);select_midi_mode(0);sample_record_ui_minimize((int)mini);
  assert(record_count_in_set(0));tick_record=0;assert(arrange_midi_start(0));arrange_play_ready_at=0;arrange_play_tick();arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==2);
  sample_record_ui_minimize((int)mini);uint64_t before=pt_serial();arrange_track_focus=1;
  if(pads){unsigned char levels[16]={0};levels[8]=0x28;levels[9]=1;
   assert(song_ui_owns(PHONE_BUTTON,0x28,0,1)&&song_ui_button(levels,0)==0&&(arrange_forwarded&32u));
   pad_keys_enabled=1;levels[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x28,0,0)&&song_ui_button(levels,0)==0&&!(arrange_forwarded&32u));
  }else{keys_enabled=1;song_ui_arrange_layout_requested();}
  arrange_tick();assert(!arrange_track_focus&&sample_record_ui_minimized()==(int)mini&&atomic_load(&arrange_midi_phase)==2&&pt_serial()==before);
  unsigned drawn_layout=pads?pad_layout_paints:synth_layout_paints;paint(screen_obj,(void*)0x10);assert((pads?pad_layout_paints:synth_layout_paints)==drawn_layout+1);
  unsigned controls=synth_layout_controls;assert(arrange_control(0x12,79,0));if(pads)assert(pad_keys_value==79);else assert(synth_layout_controls==controls+1);
  press_record(0x49,0);assert(atomic_load(&arrange_midi_phase)==2&&sample_record_ui_minimized()==(int)mini);
  press_record(0x49,1);assert(atomic_load(&arrange_midi_phase)==2&&sample_record_ui_minimized()!=(int)mini&&pt_serial()==before);
  press_record(0x49,1);assert(atomic_load(&arrange_midi_phase)==2&&sample_record_ui_minimized()==(int)mini&&pt_serial()==before);
  tick_record=480;arrange_midi_finish();assert(pt_serial()==before);arrange_play_stop(0);tr=2;keys_enabled=pad_keys_enabled=0;
 }
 sample_record_arrange_close();
 puts("PASS 16 Levels while Arrange records: Pads native Down/Up forwarded, Synth explicit request, Tracks yields to layout, open/minimized recorder paints and controls correct knobs, MIDI take stays active, no project mutation or silent orphan row");
}
