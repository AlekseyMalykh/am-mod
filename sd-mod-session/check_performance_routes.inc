/* Real producer/FIFO/navigation code, with only native screen manager stubbed. */
{
 _Alignas(8) unsigned char app[256]={0},controller_state[64]={0},manager[256]={0};
 FIELD(app,0,uintptr_t)=base+0x6e07288;FIELD(app,240,void*)=controller_state;
 FIELD(controller_state,0,uintptr_t)=base+0x6d8bee8;FIELD(controller_state,48,void*)=manager;
 FIELD((void*)base,0x71e3dc8,void*)=app;
 stub(0x1c0e5c0,receive_screen);
 __builtin___clear_cache((char*)base+0x1c0e5c0,(char*)base+0x1c0e5e0);
 fixture_fx_mode=1;fixture_surface=0;fixture_repeat_host=fixture_repeat_held=0;
 atomic_store(&mixer_project_invalidated,0);atomic_store(&mixer_input_fault,0);
 atomic_store(&native_shift_requested,0);atomic_store(&native_buttons_down[0x31],0);
 mixer_defaults(&project);session.control=mixer_control_create(&ops,44100);
 assert(session.control&&mixer_control_confirm(session.control,&project,1,99));
 for(unsigned from_mixer=0;from_mixer<2;++from_mixer){
  FIELD(manager,128,unsigned)=FIELD(manager,216,unsigned)=0x20ac;
  if(from_mixer){assert(mixer_control_open(session.control,1,0));mixer_origin_seen=2;mixer_origin=2;mixer_publish_route();}
  else{mixer_control_close(session.control);mixer_publish_route();}
  unsigned pad_down=stock_down[1],pad_up=stock_up[1];
  button(0x31,1);drain();button(1,1);button(1,1);drain();button(1,0);drain();button(0x31,0);drain();
  if(from_mixer){
   struct mixer_view_state v={0};mixer_control_view(session.control,0,&v);
   assert(v.page==MIXER_ASSIGN&&v.pad_lock&&!(atomic_load(&performance_route)&1u));
   button(1,1);button(1,0);drain();mixer_control_view(session.control,0,&v);
   assert(v.page==MIXER_OVERVIEW&&mixer_control_active(session.control));
   continue;
  }
  assert(atomic_load(&performance_route)&1u);assert(!mixer_control_active(session.control));
  assert(!performance_choice&&FIELD(manager,128,unsigned)==PERFORMANCE_PAD&&FIELD(manager,216,unsigned)==PERFORMANCE_NO_POPUP&&phone_performance_tab()==0);
  assert(stock_down[1]==pad_down&&stock_up[1]==pad_up);
  assert(!!(atomic_load(&performance_route)&8u)==from_mixer);
  unsigned previous=performance_choice,b2_down=stock_down[0x0d],b2_up=stock_up[0x0d];
  button(0x0d,1);drain();button(0x0d,0);drain();
  assert(performance_choice==(previous^1u));assert(stock_down[0x0d]==b2_down&&stock_up[0x0d]==b2_up);
  /* The shortcut always returns to Pad FX, even after selecting Flex. B2
   * continues to cycle both ways, with paired releases owned by this route. */
  button(0x31,1);drain();button(1,1);button(1,0);drain();button(0x31,0);drain();
  assert(!performance_choice&&FIELD(manager,128,unsigned)==PERFORMANCE_PAD&&FIELD(manager,216,unsigned)==PERFORMANCE_NO_POPUP&&phone_performance_tab()==0);
  button(0x0d,1);button(0x0d,0);drain();assert(performance_choice==1&&phone_performance_tab()==1);
  button(0x0d,1);button(0x0d,0);drain();assert(performance_choice==0);
  int index,count;assert(!strcmp(phone_performance_header(performance_choice?5:12,0,&index,&count),"Back"));
  assert(phone_performance_header(performance_choice?5:12,1,&index,&count)&&count==2&&index==(int)performance_choice);
  /* Nested native editor retains Arrange origin and native B2. */
  FIELD(manager,216,unsigned)=0x7777;assert(phone_performance_tab()==-1);assert(!(atomic_load(&performance_route)&1u));
  assert(!!(atomic_load(&performance_route)&8u)==from_mixer);
  b2_down=stock_down[0x0d];button(0x0d,1);button(0x0d,0);drain();assert(stock_down[0x0d]==b2_down+1);
  FIELD(manager,216,unsigned)=performance_choice?PERFORMANCE_FLEX:PERFORMANCE_PAD;performance_tick();
  /* A queued action from a former performance generation is ignored. */
  struct phone_event stale={.kind=PHONE_PERFORMANCE_BUTTON,.down=1,.generation=atomic_load(&performance_generation)-1};
  stale.native[8]=0x0d;previous=performance_choice;performance_ui(&stale);assert(performance_choice==previous);
  if(from_mixer)mixer_origin_seen=0; /* Other screens must not erase the saved return origin. */
  unsigned b1_up=stock_up[0x0c];button(0x0c,1);drain();button(0x0c,0);drain();
  assert(!atomic_load(&performance_route)&&FIELD(manager,128,unsigned)==0x20ac&&stock_up[0x0c]==b1_up);
  assert(!!mixer_control_active(session.control)==from_mixer);
  if(from_mixer)assert(mixer_origin==2&&phone_native_arrange_mixer());
 }
 mixer_control_close(session.control);mixer_publish_route();
 /* Stock mode leaves the Shift+Pad FX gesture with the native receiver. */
 fixture_fx_mode=0;unsigned changes=performance_screen_changes,pad_down=stock_down[1];
 button(0x31,1);drain();button(1,1);button(1,0);drain();button(0x31,0);drain();mixer_fx_combo_tick();drain();
 assert(!atomic_load(&performance_route)&&performance_screen_changes==changes&&stock_down[1]==pad_down+1);
 fixture_fx_mode=1;
 /* Project replacement invalidates pending entry and paired B releases. */
 button(0x31,1);drain();button(1,1);button(1,0);drain();button(0x31,0);drain();
 button(0x0d,1);drain();unsigned held_up=stock_up[0x0d];
 mixer_project_changing();assert(!atomic_load(&performance_route));
 button(0x0d,0);drain();assert(stock_up[0x0d]==held_up);
 atomic_store(&mixer_project_invalidated,0);mixer_publish_route();
 button(0x31,1);drain();button(1,1);button(1,0);
 mixer_project_changing();atomic_store(&mixer_project_invalidated,0);drain();
 button(0x31,0);drain();assert(!atomic_load(&performance_route));
 /* Direct Pad FX opens Mixer, Shift+Pad FX Assign, third returns overview. */
 mixer_publish_route();button(1,1);button(1,0);drain();assert(mixer_control_active(session.control));
 button(0x31,1);drain();button(1,1);button(1,0);drain();button(0x31,0);drain();mixer_control_view(session.control,0,&view);assert(view.page==MIXER_ASSIGN&&view.pad_lock);
 button(1,1);button(1,0);drain();mixer_control_view(session.control,0,&view);assert(view.page==MIXER_OVERVIEW);
 mixer_control_close(session.control);mixer_publish_route();mixer_control_destroy(session.control);session.control=NULL;
 FIELD((void*)base,0x71e3dc8,void*)=NULL;
 puts("PASS performance FX production FIFO: Shift+Pad FX, B2 Pad/Flex, nested native controls, Back to Sample/Mixer, Arrange origin, paired Up, stale generation, Stock isolation and direct Mixer/Assign toggle");
}
