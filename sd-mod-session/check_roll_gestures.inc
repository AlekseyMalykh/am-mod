/* The same behavioural contract runs through the native input consumer and
 * through the Arrange host, whose native Events pointers are deliberately bad. */
static void gesture_edge(unsigned code,int down,int shifted,int external){
#ifdef MPC_PATTERN_TOOLS_TRIAL
 if(external){assert(step_pattern_button(code,down,shifted));return;}
#else
 assert(!external);
#endif
 unsigned char e[16]={0};e[8]=(unsigned char)code;e[9]=(unsigned char)down;
 uint64_t t=step_native_ticket();if(shifted)t|=T_SHIFT;
 assert(step_native_button_at(e,t,milliseconds())==1);
}
static void gesture_tap(unsigned code,int shifted,int external){gesture_edge(code,1,shifted,external);gesture_edge(code,0,shifted,external);}
static void gesture_pad(unsigned pad,int shifted,int external){
 (void)external;
#ifdef MPC_PATTERN_TOOLS_TRIAL
 if(external){assert(step_pattern_pad_velocity(pad,shifted,83));return;}
#endif
 uint64_t t=step_native_ticket();if(shifted)t|=T_SHIFT;
 step_native_pad_velocity(pad,t,83);step_native_pad_release(pad,t);
}
static void check_roll_gestures(int external){
 static struct step_event original[PR_MAX_EVENTS];unsigned original_count=roll.count;
 for(unsigned i=0;i<original_count;++i)original[i]=roll.notes[i].event;
 assert(!atomic_load(&clock_recording));
 roll_actions=roll_editing=0;pr_view_layer(&roll,PR_PADS,0);browse_bank=0;roll.grid=2;roll.range=0;
 for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=0;
 pr_cursor(&roll,1234,pr_row_index(&roll,0));int64_t at=roll.cursor_tick,gate=pr_grid_ticks(roll.grid);
 assert(at==1234&&at+gate<roll.length);
 unsigned led=99;assert(!atomic_load(&roll_write_armed));
 gesture_tap(BUTTON_RECORD,0,external);assert(atomic_load(&roll_write_armed)&&step_native_record_light(&led)&&led==2);
 unsigned auditions=audition_starts;gesture_pad(0,0,external);assert(roll.count==original_count+1&&roll.cursor_tick==at);
 unsigned found=0;for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].selected){
  const struct step_event*e=&roll.notes[i].event;assert(e->time==at&&FIELD(e,0x28,int64_t)==gate&&roll.notes[i].sound==0);
  assert(fabsf(FIELD(e,0x10,float)-83.f/127.f)<.0001f);++found;
 }assert(found==1&&audition_starts==auditions&&!atomic_load(&clock_recording));
 gesture_pad(0,0,external);assert(roll.count==original_count+2); /* duplicate onsets are additions */
 unsigned count=roll.count;gesture_pad(0,1,external);assert(roll.count==count); /* Shift selects, never writes */
 for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=roll.notes[i].event.time==at&&roll.notes[i].sound==0;
 assert(pr_selected(&roll)==2);
 gesture_edge(0x0b,1,0,external);assert(roll_editing&&roll_move_held);
 assert(roll_control(0x64,1,0)&&roll.plan.added_count==2);
 assert(roll.count==count);gesture_edge(0x0b,0,0,external);assert(!roll_editing&&!roll_move_held&&roll.count==count);
 for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].selected)assert(roll.notes[i].event.time==at+gate);
 gesture_tap(BUTTON_ERASE,1,external);assert(roll.clip_count==2&&!pr_selected(&roll)&&roll.count==count);
 pr_cursor(&roll,0,pr_row_index(&roll,0));gesture_tap(BUTTON_ERASE,1,external);
 assert(roll.count==count+2&&pr_selected(&roll)==2);gesture_tap(BUTTON_ERASE,0,external);assert(roll.count==count);
 gesture_edge(0x0d,1,0,external);gesture_pad(0,0,external);assert(pr_selected(&roll)>=2);
 gesture_edge(0x0d,0,0,external);assert(!roll_rows_held&&!roll.range);
 gesture_edge(BUTTON_ERASE,1,0,external);gesture_pad(0,0,external);assert(roll_row_pending()&&roll.count==count);
 gesture_edge(BUTTON_ERASE,0,0,external);gesture_tap(0x0c,0,external);assert(!roll_row_pending()&&atomic_load(&piano_active)&&roll.count==count);
 for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=0;
 pr_cursor(&roll,960,pr_row_index(&roll,0));gesture_tap(BUTTON_LEVELS,0,external);assert(roll.layer==PR_TUNE);
 gesture_pad(0,0,external);assert(roll.count==count+1);
 int pitch=roll_pad_rows[0]-120;for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].selected)assert(roll.notes[i].tune==pitch&&roll.notes[i].event.time==960);
 gesture_tap(BUTTON_CHOP,0,external);assert(roll.layer==PR_CHOP);gesture_pad(0,0,external);assert(roll.count==count+2);
 for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].selected)assert(roll.notes[i].slice==roll_pad_rows[0]+1);
 gesture_tap(0x0c,0,external);assert(roll.layer==PR_PADS&&atomic_load(&roll_write_armed));
 gesture_tap(BUTTON_RECORD,0,external);assert(!atomic_load(&roll_write_armed)&&step_native_record_light(&led)&&led==0);
 pr_cursor(&roll,0,pr_row_index(&roll,0));gesture_edge(0x6f,1,0,external);
 assert(roll_control(0x64,8,0)&&roll_control(0x14,127,0));gesture_edge(0x6f,0,0,external);
 assert(!roll_data_held&&!roll.range&&pr_selected(&roll)>=2);
 unsigned before_zoom=roll.count;roll_control(0x10,127,1);assert(roll.row_height==38);
 roll_control(0x12,127,1);assert(roll.span==roll.length&&roll.count==before_zoom);
 roll_control(0x11,127,0);assert(roll.grid==10);
 /* Remove only this test's additions; preserve every original byte and duplicate. */
 unsigned char matched[PR_MAX_EVENTS]={0};
 for(unsigned i=0;i<roll.count;++i){roll.notes[i].selected=1;
  for(unsigned j=0;j<original_count;++j)if(!matched[j]&&!memcmp(&roll.notes[i].event,original+j,sizeof original[j])){matched[j]=1;roll.notes[i].selected=0;break;}
 }
 for(unsigned j=0;j<original_count;++j)assert(matched[j]);
 roll_error(pr_delete(&roll,0),"Gesture fixture cleanup");assert(roll.count==original_count);
 pr_cursor(&roll,0,pr_row_index(&roll,0));roll.range=0;
 puts(external?"PASS shared Piano Roll gestures: Arrange host Write/duplicate onsets/Tune/Chop, NR release, copy/paste/erase, B2 rows, delete Cancel, K zoom and original bytes preserved":"PASS shared Piano Roll gestures: Step Edit native input Write/velocity/duplicate onsets/Tune/Chop, NR release, copy/paste/erase, B2 rows, delete Cancel, K zoom and original bytes preserved");
}
