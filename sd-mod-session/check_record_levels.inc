static unsigned sample_toggles,chop_toggles,chop_keys_enabled;
unsigned phone_native_arrange_pad_lights(unsigned bank,uint64_t lights[16]){(void)bank;unsigned mode=chop_keys_enabled?8:pad_keys_enabled?1:0;for(unsigned i=0;i<16;++i)lights[i]=(uint64_t)(mode==8?(i<5?0x543210:0):0x110000+i);return mode;}
int music_lighting_chop_toggle(void){++chop_toggles;chop_keys_enabled^=1;pad_keys_enabled=0;return 1;}
int music_lighting_levels_tune_toggle(void){++sample_toggles;pad_keys_enabled^=1;chop_keys_enabled=0;return 1;}
static void check_record_levels(void){
 unsigned initial_sample_toggles=sample_toggles;
 for(unsigned pads=0;pads<2;++pads)for(unsigned mini=0;mini<2;++mini){
  sample_record_arrange_close();arrange_play_stop(0);tr=2;pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();arrange_open();arrange_loop=arrange_play_looping=0;arrange_selected=arrange_multi_count=0;keys_enabled=pad_keys_enabled=chop_keys_enabled=0;
  sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);select_pads_source(1);if(!pads)select_pads_source(0);select_midi_mode(0);sample_record_ui_minimize((int)mini);
  assert(record_count_in_set(0));tick_record=0;assert(arrange_midi_start(0));arrange_play_ready_at=0;arrange_play_tick();arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==2);
  sample_record_ui_minimize((int)mini);uint64_t before=pt_serial();arrange_track_focus=1;arrange_loop_edit=pads;
  if(pads){unsigned char levels[16]={0};levels[8]=0x28;levels[9]=1;
   unsigned toggles=sample_toggles,synth_before=keys_enabled;assert(song_ui_owns(PHONE_BUTTON,0x28,0,1)&&song_ui_button(levels,0)==1&&arrange_levels_owned&&sample_toggles==toggles+1&&!keys_enabled&&!synth_before);
   unsigned led=99;assert(song_ui_button_light(0x28,&led)&&led==2&&song_ui_button_light(0x4b,&led)&&led==0);
   for(unsigned i=0;i<16;++i){uint64_t light=0;assert(sample_record_ui_light(i,&light)&&light==0x110000+i);}
   assert(song_ui_button(levels,0)==1&&sample_toggles==toggles+1); /* repeated Down */
   synth_mode=1;assert(song_ui_owns(PHONE_BUTTON,0x28,0,1)&&song_ui_button(levels,0)==1&&sample_toggles==toggles+1&&!keys_enabled);levels[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x28,0,0)&&song_ui_button(levels,0)==1&&!arrange_levels_owned&&sample_toggles==toggles+1&&!keys_enabled);synth_mode=0;
   unsigned chops=chop_toggles;levels[8]=0x4b;levels[9]=1;
   assert(song_ui_owns(PHONE_BUTTON,0x4b,0,1)&&song_ui_button(levels,0)==1&&arrange_levels_owned==2&&chop_toggles==chops+1&&!keys_enabled);
   assert(song_ui_button(levels,0)==1&&chop_toggles==chops+1);
   assert(song_ui_button_light(0x4b,&led)&&led==2&&song_ui_button_light(0x28,&led)&&led==0);
   for(unsigned i=0;i<16;++i){uint64_t light=1;assert(sample_record_ui_light(i,&light)&&light==(i<5?0x543210u:0));}
   synth_mode=1;assert(song_ui_owns(PHONE_BUTTON,0x4b,0,1)&&song_ui_button(levels,0)==1&&chop_toggles==chops+1&&!keys_enabled);levels[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x4b,0,0)&&song_ui_button(levels,0)==1&&!arrange_levels_owned&&chop_toggles==chops+1&&!keys_enabled);synth_mode=0;
   /* Leave Tune active for the existing K-panel/control checks. */
   levels[9]=1;assert(song_ui_owns(PHONE_BUTTON,0x4b,0,1)&&song_ui_button(levels,0));levels[9]=0;assert(song_ui_button(levels,0));
   levels[8]=0x28;levels[9]=1;assert(song_ui_owns(PHONE_BUTTON,0x28,0,1)&&song_ui_button(levels,0));levels[9]=0;assert(song_ui_button(levels,0));
  }else{assert(sample_toggles==initial_sample_toggles);keys_enabled=1;song_ui_arrange_layout_requested();}
  arrange_tick();assert(!arrange_track_focus&&!arrange_loop_edit&&sample_record_ui_minimized()==(int)mini&&atomic_load(&arrange_midi_phase)==2&&pt_serial()==before);
  unsigned drawn_layout=pads?pad_layout_paints:synth_layout_paints;paint(screen_obj,(void*)0x10);assert((pads?pad_layout_paints:synth_layout_paints)==drawn_layout+1);
  unsigned controls=synth_layout_controls;assert(arrange_control(0x12,79,0));if(pads)assert(pad_keys_value==79);else assert(synth_layout_controls==controls+1);
  if(!pads){
   repeat_surface_test=1;arrange_tick();assert(arrange_repeat_visible());
   for(unsigned shift=0;shift<2;++shift)for(unsigned cc=0x10;cc<=0x12;++cc){
    unsigned n=synth_layout_controls;unsigned char event[16]={0};event[8]=(unsigned char)cc;event[9]=91;
    assert(song_ui_owns(PHONE_CONTROLLER,cc,(int)shift,1));
    assert(song_ui_control_ticket(event,(int)shift,song_ui_ticket())&&synth_layout_controls==n+1);
   }
   unsigned n=synth_layout_controls;assert(arrange_control(0x14,44,0)&&synth_layout_controls==n);
   repeat_surface_test=0;arrange_tick();assert(!arrange_repeat_visible()&&pt_serial()==before);
  }
  press_record(0x49,0);assert(atomic_load(&arrange_midi_phase)==2&&sample_record_ui_minimized()==(int)mini);
  press_record(0x49,1);assert(atomic_load(&arrange_midi_phase)==2&&sample_record_ui_minimized()!=(int)mini&&pt_serial()==before);
  press_record(0x49,1);assert(atomic_load(&arrange_midi_phase)==2&&sample_record_ui_minimized()==(int)mini&&pt_serial()==before);
  tick_record=480;arrange_midi_finish();assert(pt_serial()==before);arrange_play_stop(0);tr=2;keys_enabled=pad_keys_enabled=chop_keys_enabled=0;
 }
 sample_record_arrange_close();
 puts("PASS 16 Levels while Arrange records: Pads native Down/Up forwarded, Synth explicit request, Tracks yields to layout, open/minimized recorder paints and controls correct knobs, MIDI take stays active, no project mutation or silent orphan row");
}
