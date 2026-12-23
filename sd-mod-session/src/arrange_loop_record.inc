/* UI owner. Each nonempty lap is one Store/history transaction. The native
 * live renderer observes that receipt without stopping or seeking transport. */
static void arrange_loop_new_pass(int64_t at){
 int64_t grid=arrange_midi.grid;am_arrange_midi_begin(&arrange_midi,arrange_loop_from,pt_epoch());
 arrange_midi.grid=grid;arrange_midi.last=at;arrange_midi_low=127;arrange_midi_high=0;
 arrange_midi_early_keys=arrange_midi_early_gates=arrange_midi_buffer_count=0;
}
static int arrange_loop_sync(void){
 if(arrange_midi.fault)return -1;
 if(arrange_loop_limit)return 2;
 if(arrange_midi.epoch!=pt_epoch()||arrange_midi_receipt!=pt_serial()){arrange_midi.fault=1;return -1;}
 arrange_midi_check_input();if(arrange_midi.fault)return -1;
 unsigned running=0;int64_t raw=arrange_transport_clock(NULL,&running);
 if(!running)return 0; /* an ordinary Stop may clear its native clock */
 uint64_t now=now_ms();
 if(raw<0||(!arrange_own&&arrange_loop_ms&&now-arrange_loop_ms>arrange_loop_half_ms)){arrange_midi.fault=1;return -1;}
 arrange_loop_ms=now;int edge=am_arrange_loop_poll(&arrange_loop_clock,raw);
 if(edge<0){arrange_midi.fault=1;return -1;}
 if(edge){
  int64_t end=arrange_loop_to;
  am_arrange_midi_finish(&arrange_midi,end);am_arrange_midi_quantize(&arrange_midi,end);
  if(arrange_midi.count){
   if(!arrange_midi_commit_target(end)){arrange_midi.fault=1;return -1;}
   arrange_midi_receipt=pt_serial();if(arrange_loop_commits<4)++arrange_loop_commits;
   arrange_live_retry_after=arrange_live_failed_serial=0;
  }
  arrange_loop_new_pass(arrange_loop_from+arrange_loop_clock.phase);
  if(arrange_midi_once||arrange_loop_clock.pass>=64){arrange_loop_limit=1;return 2;}
  char text[80];snprintf(text,sizeof text,"Loop pass %u / Shift-minus: Undo pass",arrange_loop_clock.pass+1);say(text);
 }
 arrange_midi.last=arrange_loop_from+arrange_loop_clock.phase;return edge;
}
static void arrange_loop_undo(void){
 if(atomic_load(&arrange_midi_phase)!=2){say("Loop has not started yet");return;}
 int r=arrange_loop_sync();if(r<0||r==2){arrange_midi_finish();return;}
 if(arrange_midi.count){arrange_loop_new_pass(arrange_midi.last);say("Current loop pass cleared");return;}
 if(!arrange_loop_commits){say("No recorded loop pass to undo");return;}
 pt_expect_epoch(arrange_midi.epoch);
 if(!pt_history(-1)){arrange_midi.fault=1;arrange_midi_finish();return;}
 --arrange_loop_commits;arrange_midi_receipt=pt_serial();arrange_live_retry_after=arrange_live_failed_serial=0;
 if(arrange_loop_created){struct pt_arr_clip c;if(!pt_arr_clip_by_id(arrange_midi_target.id,&c)){memset(&arrange_midi_target,0,sizeof arrange_midi_target);arrange_midi_target.start=arrange_loop_from;arrange_midi_target.length=arrange_loop_to-arrange_loop_from;arrange_midi_target.track=arrange_midi_track=arrange_loop_initial_track;arrange_selected=0;}}
 say("Last recorded loop pass undone; earlier passes kept");
}
