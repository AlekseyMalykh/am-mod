/* UI-owned request; the native NowPosition Timer lends Engine only inside
 * its callback. No retained Engine/Sequence pointer crosses a callback. */
extern void phone_native_play_continue(void) __attribute__((weak));
static _Atomic unsigned cursor_play_generation,cursor_play_stop;
static void cursor_play_stop_requested(void){atomic_fetch_add(&cursor_play_stop,1);}
static unsigned cursor_play_state,cursor_play_owner,cursor_play_stop_at;
static unsigned cursor_play_arrange;
static int cursor_play_sequence;
static int64_t cursor_play_target;
static uint64_t cursor_play_deadline;
static void cursor_play_cancel(void){cursor_play_state=0;}
static int cursor_play_request(int64_t tick){
 if(!on_ui()||!sequence||tick<0||tick>=length||!phone_native_play_continue)return 0;
 unsigned state=step_native_transport_state();if(!(state&2u)||(state&4u))return 0;
 cursor_play_sequence=FIELD(sequence,0x480,int);
 if(cursor_play_sequence<0||cursor_play_sequence>=128)return 0;
 cursor_play_target=tick;cursor_play_owner=atomic_load(&cursor_play_generation);
 cursor_play_stop_at=atomic_load(&cursor_play_stop);cursor_play_deadline=milliseconds()+2500;
 cursor_play_arrange=0;cursor_play_state=1;return 1;
}
/* Arrange's service sequence can be selected while Events is hidden. The
 * render window stays the entire loop; locate changes only its first entry. */
int step_native_arrange_continue(int64_t tick,int64_t span){
 if(!on_ui()||tick<=0||tick>=span||!phone_native_play_continue)return 0;
 unsigned state=step_native_transport_state();if(!(state&2u)||(state&5u))return 0;
 cursor_play_sequence=127;cursor_play_target=tick;
 cursor_play_owner=atomic_load(&cursor_play_generation);
 cursor_play_stop_at=atomic_load(&cursor_play_stop);cursor_play_deadline=milliseconds()+2500;
 cursor_play_arrange=1;cursor_play_state=1;return 1;
}
void step_native_arrange_continue_cancel(void){if(on_ui()&&cursor_play_arrange)cursor_play_cancel();}
static int cursor_play_current(void){return cursor_play_owner==atomic_load(&cursor_play_generation)&&cursor_play_stop_at==atomic_load(&cursor_play_stop);}
static void cursor_play_observe(void*engine,int seq,int64_t tick,unsigned running,unsigned recording){
 if(!on_ui()||!cursor_play_state)return;
 if(!cursor_play_current()||recording){cursor_play_cancel();return;}
 if(seq!=cursor_play_sequence)return;
 if(cursor_play_state==1){
  /* Native Engine locate, the same queued command as its position controls
   * (211febc / 2123b54): exact ticks, no quantization, update play position. */
  FN(0x211f960,void(*)(void*,int64_t,unsigned,unsigned))(engine,cursor_play_target,0,1);
  /* A running transport needs only the locate command; its next UI sample
   * can already be past the exact target. Never wait for an equality hit. */
  if(running)cursor_play_cancel();else cursor_play_state=2;return;
 }
 if(cursor_play_state==2&&(running||tick==cursor_play_target)){
  if(running)cursor_play_cancel();else cursor_play_state=3;
 }
}
static void cursor_play_tick(void){
 if(!cursor_play_state)return;
 if(!cursor_play_current()){cursor_play_cancel();return;}
 if(milliseconds()>cursor_play_deadline){cursor_play_cancel();say("Play from cursor: transport not ready");return;}
 if(cursor_play_state==3){cursor_play_cancel();phone_native_play_continue();}
}
