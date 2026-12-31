/* Real producer/FIFO/controller: the drawer must not impersonate Mixer mode. */
fixture_fx_mode=1;fixture_workflow_blocks=fixture_step_active=fixture_knob_fx=0;
arrange_test_running=arrange_test_record_route=arrange_test_layout_owned=0;
atomic_store(&native_buttons_down[0x31],0);atomic_store(&native_shift_requested,0);
for(unsigned surface=0;surface<2;++surface){
 fixture_surface=surface;
 session.control=mixer_control_create(&ops,44100);
 assert(session.control&&mixer_control_confirm(session.control,&project,1,99));
 atomic_store(&mixer_project_invalidated,0);atomic_store(&mixer_input_fault,0);mixer_publish_route();
 unsigned sample_mode=stock_down[6],seq_mode=stock_down[7],b1_before=stock_down[0x0c];
 button(0x31,1);drain();button(0,1);button(0,0);drain();
 struct mixer_view_state drawer;mixer_control_view(session.control,0,&drawer);
 assert(drawer.quick.open&&mixer_quick_surface==(int)surface);
 assert(mixer_control_active(session.control)&&mixer_capture_route()==mixer_binding);
 assert(!(atomic_load(&mixer_route)&MIXER_OPEN)&&!atomic_load(&mixer_select_enabled));
 assert(stock_down[6]==sample_mode&&stock_down[7]==seq_mode);
 button(0x31,0);drain();mixer_control_view(session.control,0,&drawer);assert(!drawer.shifted);
 unsigned pads=stock_pad[0]+stock_pad[1],play=stock_down[0x52],stop=stock_down[0x51],rec=stock_down[0x50];
 pad(7,1);pad(7,0);drain();assert(stock_pad[0]+stock_pad[1]==pads+2&&!mixer_pad_pairs[7]);
 button(0x52,1);button(0x52,0);button(0x51,1);button(0x51,0);button(0x50,1);button(0x50,0);drain();
 assert(stock_down[0x52]==play+1&&stock_down[0x51]==stop+1&&stock_down[0x50]==rec+1);
 assert(!mixer_button_pairs[0x52]&&!mixer_button_pairs[0x51]&&!mixer_button_pairs[0x50]);
 assert(!mixer_capture_cc(0x14)&&mixer_capture_cc(0x10)&&mixer_capture_cc(0x64));
 unsigned cc_before=stock_cc;unsigned char cc_event[16]={0};cc_event[8]=0x10;cc_event[9]=64;
 controller(cc_event);drain();assert(stock_cc==cc_before);
 button(0x0d,1);button(0x0d,0);drain();mixer_control_view(session.control,0,&drawer);assert(drawer.quick.step==4&&drawer.quick.list_count==6);
 /* 16 Levels remains with the keyboard owner; host Repeat takes only B1-B3.
  * Exercise both gesture orders and B-Up after Repeat-Up while Assign is open. */
 unsigned levels_down=stock_down[0x28],levels_up=stock_up[0x28];
 button(0x28,1);button(0x28,0);drain();
 assert(stock_down[0x28]==levels_down+1&&stock_up[0x28]==levels_up+1&&!mixer_button_pairs[0x28]);
 for(unsigned levels=0;levels<2;++levels){
  fixture_levels=levels;fixture_levels_mode=1;
  for(unsigned repeat=0;repeat<2;++repeat){
   atomic_store(&sample_performance_keys,repeat);
   if(repeat){
    button(0x0b,1);drain();assert(fixture_repeat_host&&fixture_repeat_held);
    unsigned native_b2=stock_down[0x0d];button(0x0d,1);drain();
    mixer_control_view(session.control,0,&drawer);assert(drawer.quick.step==4&&fixture_repeat_rate==240&&stock_down[0x0d]==native_b2);
    button(0x0b,0);button(0x0d,0);drain();assert(!fixture_repeat_host&&!fixture_repeat_held&&!mixer_button_pairs[0x0d]);
   }
   unsigned played=stock_pad[0]+stock_pad[1];pad(7,1);pad(7,0);drain();
   mixer_control_view(session.control,0,&drawer);
   assert(stock_pad[0]+stock_pad[1]==played+2&&drawer.quick.open&&drawer.quick.step==4&&fixture_levels==levels);
  }
 }
 fixture_levels=0;atomic_store(&sample_performance_keys,0);
 puts("PASS Quick Assign + 16 Levels/host Repeat matrix: native Levels edges and pad On/Off, keyboard state retained, Repeat B2 matches painted 1/16, B-Up after Repeat-Up never opens assignment");
 /* Use the real production tap/hold state machine, including the latched
  * interval after physical Up, rather than only a held-button fixture. */
 fixture_repeat_real=1;fixture_repeat_now=1000;fixture_repeat_state=0;atomic_store(&sample_performance_keys,1);
 button(0x0b,1);fixture_repeat_now+=50;button(0x0b,0);drain();assert(fixture_repeat_host&&fixture_repeat_held);
 button(0x0c,1);button(0x0c,0);drain();mixer_control_view(session.control,0,&drawer);
 assert(drawer.quick.open&&drawer.quick.step==4&&fixture_repeat_rate==480);
 fixture_repeat_now+=100;button(0x0b,1);fixture_repeat_now+=50;button(0x0b,0);drain();assert(!fixture_repeat_host&&!fixture_repeat_held);
 fixture_repeat_now+=100;button(0x0b,1);fixture_repeat_now+=AM_REPEAT_HOLD_MS+1;button(0x0b,0);drain();assert(!fixture_repeat_host&&!fixture_repeat_held);
 fixture_repeat_real=0;atomic_store(&sample_performance_keys,0);
 puts("PASS Quick Assign + latched Note Repeat: tap retains division buttons after Up, second tap disables, held gesture ends on release; drawer never navigates");
 button(0x0c,1);button(0x0c,0);drain();mixer_control_view(session.control,0,&drawer);assert(drawer.quick.open&&!drawer.quick.step);
 button(0x0c,1);button(0x0c,0);drain();
 assert(!mixer_control_active(session.control)&&mixer_quick_surface==-1&&!atomic_load(&mixer_quick_route));
 assert(stock_down[0x0c]==b1_before&&stock_down[6]==sample_mode&&stock_down[7]==seq_mode);
 if(surface)assert(sequence_repaints);
 /* Queue an edit behind B1 Down before the UI processes either action. */
 mixer_publish_route();button(0x31,1);drain();button(0,1);button(0,0);drain();button(0x31,0);drain();
 uint64_t old_quick_ticket=atomic_load(&mixer_quick_route);assert(old_quick_ticket);
 unsigned stale_cc=stock_cc,stale_b2=stock_down[0x0d];
 button(0x0c,1);cc_event[9]=91;controller(cc_event);button(0x0d,1);button(0x0d,0);button(0x0c,0);drain();
 assert(!mixer_control_active(session.control)&&stock_cc==stale_cc&&stock_down[0x0d]==stale_b2);
 mixer_publish_route();button(0x31,1);drain();button(0,1);button(0,0);drain();button(0x31,0);drain();
 assert(mixer_control_active(session.control)&&atomic_load(&mixer_quick_route)!=old_quick_ticket);
 struct phone_event stale_edit={.kind=PHONE_MIXER_CC,.generation=mixer_binding,.step_ticket=old_quick_ticket};
 stale_edit.native[8]=0x10;stale_edit.native[9]=110;
 assert(mixer_dispatch(&stale_edit)&&stock_cc==stale_cc);
 button(0x0c,1);button(0x0c,0);drain();assert(!mixer_control_active(session.control));
 mixer_publish_route();button(0x31,1);drain();button(0,1);button(0,0);drain();button(0x31,0);drain();
 assert(mixer_control_active(session.control));button(0,1);button(0,0);drain();
 assert(!mixer_control_active(session.control)&&mixer_quick_surface==-1&&stock_down[6]==sample_mode&&stock_down[7]==seq_mode);
 /* Navigation invalidates the drawer, but a held drawer B2 still owns its up. */
 mixer_publish_route();button(0x31,1);drain();button(0,1);button(0,0);drain();button(0x31,0);drain();
 button(0x0d,1);drain();unsigned b2_up=stock_up[0x0d];
 fixture_surface=3;mixer_tick_ui();assert(!mixer_control_active(session.control));
 button(0x0d,0);drain();assert(stock_up[0x0d]==b2_up&&!mixer_button_pairs[0x0d]);
 /* A queued entry from an old screen cannot open the next screen's drawer. */
 fixture_surface=surface;mixer_publish_route();button(0x31,1);drain();button(0,1);button(0,0);
 fixture_surface=surface^1u;drain();assert(!mixer_control_active(session.control));button(0x31,0);drain();
 fixture_surface=surface;mixer_publish_route();button(0x31,1);drain();button(0,1);button(0,0);drain();button(0x31,0);drain();
 assert(mixer_control_active(session.control));button(0x0d,1);drain();b2_up=stock_up[0x0d];
 mixer_project_changing();assert(!mixer_capture_route());mixer_tick_ui();button(0x0d,0);drain();
 assert(!mixer_control_active(session.control)&&!atomic_load(&mixer_quick_route)&&stock_up[0x0d]==b2_up);
 mixer_control_destroy(session.control);session.control=NULL;atomic_store(&mixer_project_invalidated,0);
}
fixture_surface=0;
puts("PASS Quick drawer production FIFO: Sample/Seq preserved, pads and transport remain native, no background navigation, B1/back and held B2 paired across mode/project change, stale entry rejected");
