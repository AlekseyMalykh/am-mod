/* Native performance screens, with numeric state published to input threads.
 * Screen IDs pinned by constructors: PadFx 15b0b34, FlexBeat 15b1704. */
enum { PERFORMANCE_PAD=0x20a5,PERFORMANCE_FLEX=0x30f0,PERFORMANCE_NO_POPUP=0x3080 };
static unsigned performance_choice,performance_return_mixer;
static int performance_return_id,performance_origin_surface;
static _Atomic uint64_t performance_generation=1;
static void*performance_manager(void){
 void*app=FIELD((void*)(base+0x71e3dc8),0,void*);
 if(!app||FIELD(app,0,uintptr_t)!=base+0x6e07288)return NULL;
 void*ctl=FIELD(app,240,void*);
 return ctl&&FIELD(ctl,0,uintptr_t)==base+0x6d8bee8?FIELD(ctl,48,void*):NULL;
}
static void performance_forget(void){atomic_store(&performance_route,0);atomic_fetch_add(&performance_generation,1);}
static void performance_tick(void){
 if(!(atomic_load(&performance_route)&4u))return;
 void*m=performance_manager();if(!m){performance_forget();return;}
 unsigned root=FIELD(m,128,unsigned),current=FIELD(m,216,unsigned);
 if(root!=PERFORMANCE_PAD&&root!=PERFORMANCE_FLEX&&current!=PERFORMANCE_PAD&&current!=PERFORMANCE_FLEX){performance_forget();return;}
 unsigned route=4u|(performance_origin_surface==2?8u:0u);
 /* Native showScreen at 1c0e608 resolves 3080 (no popup) to the base screen. */
 if(!current||current==PERFORMANCE_NO_POPUP)current=root;
 if(current==PERFORMANCE_PAD||current==PERFORMANCE_FLEX){route|=1;performance_choice=current==PERFORMANCE_FLEX;}
 atomic_store(&performance_route,route);
}
int phone_performance_tab(void){
 if(!(atomic_load(&performance_route)&4u))return -1;
 performance_tick();
 return (atomic_load(&performance_route)&1u)?(int)performance_choice:-1;
}
const char*phone_performance_header(unsigned screen_index,unsigned column,int*index,int*count){
 if(!(atomic_load(&performance_route)&1u)||(screen_index!=5&&screen_index!=12)||column>1)return NULL;
 *index=-1;*count=0;
 if(!column)return "Back";
 *index=(int)performance_choice;*count=2;return performance_choice?"Flex Beat":"Pad FX";
}
static void performance_ui(const struct phone_event*e){
 unsigned code=e->native[8];if(!e->down)return;
 if(code==1){
  if(e->generation!=atomic_load(&performance_generation))return;
  if(atomic_load(&naming_active)||atomic_load(&mixer_input_fault)||atomic_load(&mixer_project_invalidated))return;
  void*m=performance_manager();if(!m)return;
  struct mixer_control*c=mixer_session_control(mixer_ui_session);
  unsigned retained=atomic_load(&performance_route)&4u;
  if(!retained){
   performance_return_id=(int)FIELD(m,128,unsigned);
   performance_return_mixer=c&&mixer_control_active(c);
   performance_origin_surface=performance_return_mixer?mixer_origin:mixer_current_surface();
  }
  if(c&&mixer_control_active(c)){mixer_control_close(c);atomic_store(&mixer_quick_route,0);mixer_quick_surface=-1;mixer_publish_route();}
  atomic_fetch_add(&performance_generation,1);
  /* The shortcut always starts on Pad FX. Only B2 selects the other tab;
   * a former Flex visit must not change the meaning of Shift+Pad FX. */
  performance_choice=0;
  if(native_show_screen(PERFORMANCE_PAD)){
   atomic_store(&performance_route,5u|(performance_origin_surface==2?8u:0u));performance_tick();
  }
  return;
 }
 if(e->generation!=atomic_load(&performance_generation)||!(atomic_load(&performance_route)&1u))return;
 if(code==0x0d){
  unsigned choice=performance_choice^1u;
  if(native_show_screen(choice?PERFORMANCE_FLEX:PERFORMANCE_PAD)){performance_choice=choice;performance_tick();}
 }else if(code==0x0c){
  unsigned reopen=performance_return_mixer;int origin=performance_origin_surface,id=performance_return_id;
  performance_forget();
  if(id>0)native_show_screen(id);
  if(reopen){struct mixer_control*c=mixer_session_control(mixer_ui_session);if(c){mixer_control_open(c,1,0);mixer_origin_seen=origin;mixer_origin_at=now_ms();mixer_origin=origin;mixer_publish_route();note_native_repaint_sample();}}
 }
}
static int performance_input(void*event,unsigned code,unsigned down){
 static unsigned pairs,dropped;
 unsigned bit=code==1?1u:code==0x0c?2u:code==0x0d?4u:0u;if(!bit)return 0;
 if((pairs|dropped)&bit){
  if(!down){if(pairs&bit){struct phone_event e={.kind=PHONE_PERFORMANCE_BUTTON};memcpy(e.native,event,16);if(!phone_events_push_pair(&e,0))mixer_fail_input();}pairs&=~bit;dropped&=~bit;}
  return 1;
 }
 if(!down||music_fx_mode_active()!=1||atomic_load(&naming_active))return 0;
 unsigned route=atomic_load(&performance_route);
 int shift=atomic_load(&native_shift_requested)||atomic_load(&native_buttons_down[0x31]);
 if(code==1&&(atomic_load(&mixer_route)&MIXER_OPEN))return 0;
 if(!(code==1&&shift)&&!(code!=1&&(route&1u)))return 0;
 struct phone_event e={.kind=PHONE_PERFORMANCE_BUTTON,.down=1,.generation=atomic_load(&performance_generation)};memcpy(e.native,event,16);
 if(phone_events_push_pair(&e,1))pairs|=bit;else{dropped|=bit;mixer_fail_input();}
 return 1;
}
