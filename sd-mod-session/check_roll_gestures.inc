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
static void check_roll_length_controls(int external){
 /* Two real selected notes, including duplicate onsets, stay a group. Preview
  * must preserve every packed field except duration and never touch history. */
 assert(pr_selected(&roll)==2);int64_t unit=pr_grid_ticks(roll.grid);
 void *old_app=FIELD((void*)base,0x71e3dc8,void*);
 static unsigned char app[0xe0],audio[0x150],core[0x5a8],props[0x60];
 FIELD(app,0,uintptr_t)=base+0x6e07288;FIELD(app,0xd8,void*)=audio;
 FIELD(audio,0,uintptr_t)=base+0x6e0c430;FIELD(audio,0x148,void*)=core;
 FIELD(core,0,uintptr_t)=base+0x6e0cf38;FIELD(core,0x5a0,void*)=props;
 FIELD((void*)base,0x71e3dc8,void*)=app;
 for(int layer=PR_PADS;layer<=PR_TUNE;++layer){
  pr_view_layer(&roll,layer,0);
  for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=roll.notes[i].sound==0&&roll.notes[i].event.time==1234;
  assert(pr_selected(&roll)==2);
  for(int mode=0;mode<3;++mode){
   FIELD(props,0x1c,unsigned)=(unsigned)mode;FIELD(props,0x5c,unsigned)=(unsigned)mode;
   roll_edit_start();assert(roll_editing&&!roll_delta_length);
   gesture_tap(0x6f,0,external);gesture_tap(0x6f,0,external);assert(roll_parameter_focus==2);
   if(mode==0){assert(roll_control(0x12,0,0)&&!roll.plan.added_count);assert(roll_control(0x12,30,0)&&!roll.plan.added_count);}
   if(mode==1){assert(roll_control(0x12,100,0)&&!roll.plan.added_count);assert(roll_control(0x12,101,0)&&roll_delta_length>0);}
   else {assert(roll_control(0x12,65,0)&&roll_delta_length==unit);}
   assert(roll.plan.added_count==2);
   for(unsigned j=0;j<2;++j)assert(FIELD(roll.plan.added+j,0x28,int64_t)==unit+roll_delta_length);
   /* Relative edits rearm takeover. Fine length must not zoom or move notes. */
   int zoom=roll.zoom;assert(roll_control(0x64,1,1)&&roll_delta_length>unit&&roll.zoom==zoom);
   assert(roll_delta_time==0&&roll_delta_row==0);int64_t previous=roll_delta_length;
   assert(roll_control(0x64,64,1)&&roll_delta_length==previous);
   /* Saturating at the shortest note must not accumulate hidden debt. */
   for(int j=0;j<4;++j)assert(roll_control(0x64,65,0));
   assert(roll_delta_length==1-unit);
   assert(roll_control(0x64,1,0)&&roll_delta_length==1);
   gesture_tap(0x0c,0,external);assert(!roll_editing);
  }
 }
 /* Velocity uses the absolute MIDI scale, including zero, in both hosts. */
 pr_view_layer(&roll,PR_PADS,0);FIELD(props,0x1c,unsigned)=2;FIELD(props,0x5c,unsigned)=2;
 for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=roll.notes[i].sound==0&&roll.notes[i].event.time==1234;
 roll_edit_start();char velocity_label[40];roll_velocity_label(velocity_label,sizeof velocity_label);assert(!strcmp(velocity_label,"83"));
 assert(roll_control(0x11,0,1)&&roll.plan.added_count==2);
 roll_velocity_label(velocity_label,sizeof velocity_label);assert(!strcmp(velocity_label,"0"));
 for(unsigned i=0;i<roll.plan.added_count;++i)assert(FIELD(roll.plan.added+i,0x10,float)==0.f);
 assert(roll_control(0x64,1,1));roll_velocity_label(velocity_label,sizeof velocity_label);assert(!strcmp(velocity_label,"1"));
 assert(roll_control(0x11,127,1));roll_velocity_label(velocity_label,sizeof velocity_label);assert(!strcmp(velocity_label,"127"));
 gesture_tap(0x0c,0,external);assert(!roll_editing);
 unsigned second=0;for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].selected)second=i;
 float saved_velocity=FIELD(&roll.notes[second].event,0x10,float);FIELD(&roll.notes[second].event,0x10,float)=93.f/127.f;
 roll_edit_start();roll_velocity_label(velocity_label,sizeof velocity_label);assert(!strcmp(velocity_label,"83-93"));
 roll_delta_velocity=-83;roll_velocity_label(velocity_label,sizeof velocity_label);assert(!strcmp(velocity_label,"0-10"));
 gesture_tap(0x0c,0,external);FIELD(&roll.notes[second].event,0x10,float)=saved_velocity;
 FIELD((void*)base,0x71e3dc8,void*)=old_app;roll_knobs_reset();pr_view_layer(&roll,PR_PADS,0);
 for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=roll.notes[i].sound==0&&roll.notes[i].event.time==1234;
 puts("PASS Piano Roll K controls: grouped Pad/Tune duration, DATA focus/fine/neutral, Pickup crossing, Scaled anchoring, Jump and immediate reversal after saturation");
}
/* Commit vertical pad moves through both real UI hosts, not just preview/cancel. */
static void check_roll_vertical_controls(int external){
 struct step_event before[2];unsigned selected=0,total=roll.count;
 for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].selected){assert(selected<2&&roll.notes[i].sound==0);before[selected++]=roll.notes[i].event;}
 assert(selected==2&&roll.layer==PR_PADS);
 unsigned char pinned=roll.pinned[1];roll.pinned[1]=1;pr_rows(&roll);
 for(unsigned pass=0;pass<2;++pass){
  gesture_edge(0x0b,1,0,external);assert(roll_move_held&&roll_editing);
  if(!pass){ /* K2: one numeric pad step, then release commits both duplicates. */
   assert(roll_control(0x11,65,0)&&roll_delta_row==1);
  }else{ /* Fader: frozen visible A01 row is the lower endpoint. */
   assert(roll_fader_rows[0]==0&&roll_control(0x14,0,0)&&roll_delta_row==-1);
  }
  assert(roll.plan.added_count==2&&roll.plan.removed_count==2&&roll.count==total);
  for(unsigned i=0;i<2;++i){struct step_event e=roll.plan.added[i];e.data[32]=before[i].data[32];assert(e.time==before[i].time&&((e.type^before[i].type)&~0x100u)==0&&!memcmp(e.data,before[i].data,37));}
  gesture_edge(0x0b,0,0,external);assert(!roll_move_held&&!roll_editing&&roll.count==total&&pr_selected(&roll)==2);
  unsigned found=0;for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].selected){assert(roll.notes[i].sound==(!pass?1:0));struct step_event e=roll.notes[i].event;e.data[32]=before[found].data[32];assert(e.time==before[found].time&&!memcmp(e.data,before[found].data,37));++found;}assert(found==2);
 }
 /* Fader can also apply the upward move, then return using the same group. */
 gesture_edge(0x0b,1,0,external);int row=0;while(row<roll_fader_count&&roll_fader_rows[row]!=1)++row;assert(row<roll_fader_count&&roll_fader_count>1);
 unsigned raw=(unsigned)(row*127+roll_fader_count-2)/(unsigned)(roll_fader_count-1);
 assert(roll_control(0x14,raw,0)&&roll_delta_row==1&&roll.plan.added_count==2);
 gesture_edge(0x0b,0,0,external);assert(pr_selected(&roll)==2);
 for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].selected)assert(roll.notes[i].sound==1);
 gesture_edge(0x0b,1,0,external);assert(roll_control(0x14,0,0)&&roll_delta_row==-1);gesture_edge(0x0b,0,0,external);
 assert(roll.count==total&&pr_selected(&roll)==2);for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].selected)assert(roll.notes[i].sound==0);
 roll.pinned[1]=pinned;pr_rows(&roll);
 puts(external?"PASS Arrange vertical pad move: two selected duplicate onsets A01 -> A02 -> A01, K2 and fader, NR release commits, group/count/time/length/velocity/packed payload preserved":"PASS native vertical pad move: two selected duplicate onsets A01 -> A02 -> A01, K2 and fader, NR release commits, group/count/time/length/velocity/packed payload preserved");
}
static void check_roll_fader_modes(int external){
 void*old_app=FIELD((void*)base,0x71e3dc8,void*);
 static unsigned char app[0xe0],audio[0x150],core[0x5a8],props[0x60];
 FIELD(app,0,uintptr_t)=base+0x6e07288;FIELD(app,0xd8,void*)=audio;FIELD(audio,0,uintptr_t)=base+0x6e0c430;FIELD(audio,0x148,void*)=core;FIELD(core,0,uintptr_t)=base+0x6e0cf38;FIELD(core,0x5a0,void*)=props;FIELD((void*)base,0x71e3dc8,void*)=app;
 for(unsigned mode=0;mode<3;++mode){
  FIELD(props,0x5c,unsigned)=mode;gesture_edge(0x0b,1,0,external);assert(roll_editing&&roll_move_held&&roll_fader_count>1);
  if(mode==0){assert(roll_control(0x14,127,0)&&!roll.plan.added_count);assert(roll_control(0x14,0,0)&&!roll_delta_row);}
  else assert(roll_control(0x14,0,0)&&!roll_delta_row);
  for(unsigned value=1;value<=64;++value)assert(roll_control(0x14,value,0));
  fprintf(stderr,"VERTICAL_FADER mode=%u rows=%d delta=%d position=%.3f\n",mode,roll_fader_count,roll_delta_row,(double)roll_knobs[3].position);
  assert(roll_delta_row>0&&roll.plan.added_count==2); /* A slow continuous drag must not lose sub-row motion. */
  for(int value=63;value>=0;--value)assert(roll_control(0x14,(unsigned)value,0));
  assert(!roll_delta_row&&!roll.plan.added_count);
  gesture_tap(0x0c,0,external);gesture_edge(0x0b,0,0,external);assert(!roll_editing&&!roll_move_held&&pr_selected(&roll)==2);
 }
 FIELD((void*)base,0x71e3dc8,void*)=old_app;roll_knobs_reset();
 puts(external?"PASS Arrange slow vertical fader: Pickup/Scaled/Jump, intermediate positions and reversal, paired cancel":"PASS native slow vertical fader: Pickup/Scaled/Jump, intermediate positions and reversal, paired cancel");
}
static void check_roll_group_fader_limit(int external){
 void*old_app=FIELD((void*)base,0x71e3dc8,void*);static unsigned char app[0xe0],audio[0x150],core[0x5a8],props[0x60];
 FIELD(app,0,uintptr_t)=base+0x6e07288;FIELD(app,0xd8,void*)=audio;FIELD(audio,0,uintptr_t)=base+0x6e0c430;FIELD(audio,0x148,void*)=core;FIELD(core,0,uintptr_t)=base+0x6e0cf38;FIELD(core,0x5a0,void*)=props;FIELD(props,0x1c,unsigned)=2;FIELD(props,0x5c,unsigned)=1;FIELD((void*)base,0x71e3dc8,void*)=app;
 unsigned second=0,selected=0;int64_t at=0;for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].selected){second=i;at=roll.notes[i].event.time;++selected;}assert(selected==2);
 for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=i==second;
 gesture_edge(0x0b,1,0,external);assert(roll_control(0x11,127,0)&&roll_delta_row==63);gesture_edge(0x0b,0,0,external);
 for(unsigned i=0;i<roll.count;++i){roll.notes[i].selected=roll.notes[i].event.time==at&&(roll.notes[i].sound==0||roll.notes[i].sound==63);}assert(pr_selected(&roll)==2);
 gesture_edge(0x0b,1,0,external);assert(roll_fader_count==128&&roll_control(0x14,0,0));for(unsigned raw=1;raw<=127;++raw)assert(roll_control(0x14,raw,0));assert(roll_delta_row==64&&roll.plan.added_count==2);
 assert(roll_control(0x14,126,0)&&roll_delta_row<64); /* No dead travel when reversing from a grouped limit. */
 gesture_tap(0x0c,0,external);gesture_edge(0x0b,0,0,external);
 for(unsigned i=0;i<roll.count;++i){roll.notes[i].selected=roll.notes[i].event.time==at&&roll.notes[i].sound==63;}assert(pr_selected(&roll)==1);
 gesture_edge(0x0b,1,0,external);assert(roll_control(0x11,1,0)&&roll_delta_row==-63);gesture_edge(0x0b,0,0,external);
 for(unsigned i=0;i<roll.count;++i){roll.notes[i].selected=roll.notes[i].event.time==at&&roll.notes[i].sound==0;}assert(pr_selected(&roll)==2);
 FIELD((void*)base,0x71e3dc8,void*)=old_app;roll_knobs_reset();
 puts(external?"PASS Arrange grouped Scaled fader: row spacing, actual upper limit and immediate reversal, cancelled preview unchanged":"PASS native grouped Scaled fader: row spacing, actual upper limit and immediate reversal, cancelled preview unchanged");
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
 gesture_tap(BUTTON_SAMPLE_RECORD,0,external);assert(atomic_load(&roll_write_armed)&&step_native_button_light(BUTTON_SAMPLE_RECORD,&led)&&led==2);
 unsigned auditions=audition_starts;gesture_pad(0,0,external);assert(roll.count==original_count+1&&roll.cursor_tick==at);
 unsigned found=0;for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].selected){
  const struct step_event*e=&roll.notes[i].event;assert(e->time==at&&FIELD(e,0x28,int64_t)==gate&&roll.notes[i].sound==0);
  assert(fabsf(FIELD(e,0x10,float)-83.f/127.f)<.0001f);++found;
 }assert(found==1&&audition_starts==auditions&&!atomic_load(&clock_recording));
 gesture_pad(0,0,external);assert(roll.count==original_count+2); /* duplicate onsets are additions */
 unsigned count=roll.count;gesture_pad(0,1,external);assert(roll.count==count); /* Shift selects, never writes */
 for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=roll.notes[i].event.time==at&&roll.notes[i].sound==0;
 assert(pr_selected(&roll)==2);
 check_roll_length_controls(external);
 check_roll_vertical_controls(external);
 check_roll_fader_modes(external);
 check_roll_group_fader_limit(external);
 unsigned char pinned=roll.pinned[1];roll.pinned[1]=1;pr_rows(&roll); /* A02 is an explicit destination row. */
 gesture_edge(0x0b,1,0,external);assert(roll_editing&&roll_move_held&&roll_fader_count>1);
 int destination=roll_fader_rows[roll_fader_count-1];assert(destination>0);
 assert(roll_control(0x14,127,0)&&roll.plan.added_count==2&&roll_delta_row==destination);
 assert(roll.count==count); /* live preview only; source events stay immutable */
 for(unsigned i=0;i<roll.plan.added_count;++i)assert(roll.plan.added[i].time==at);
 assert(roll_control(0x14,0,0)&&roll_delta_row==0);
 gesture_tap(0x0c,0,external);gesture_edge(0x0b,0,0,external);assert(!roll_editing&&!roll_move_held&&roll.count==count);
 roll.pinned[1]=pinned;pr_rows(&roll);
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
 roll_edit_start();assert(roll_editing&&pr_selected(&roll)==1);
 gesture_tap(0x6f,0,external);gesture_tap(0x6f,0,external);
 assert(roll_parameter_focus==2&&roll_control(0x64,1,1)&&roll.plan.added_count==1);
 assert(FIELD(roll.plan.added,0x28,int64_t)==gate+1&&roll_delta_time==0&&roll_delta_row==0);
 gesture_tap(0x0c,0,external);assert(!roll_editing&&roll.layer==PR_CHOP);
 gesture_tap(0x0c,0,external);assert(roll.layer==PR_PADS&&atomic_load(&roll_write_armed));
 gesture_tap(BUTTON_SAMPLE_RECORD,0,external);assert(!atomic_load(&roll_write_armed)&&step_native_button_light(BUTTON_SAMPLE_RECORD,&led)&&led==0);
 pr_cursor(&roll,0,pr_row_index(&roll,0));gesture_edge(0x6f,1,0,external);
 assert(roll_control(0x64,8,0)&&roll_control(0x14,127,0));gesture_edge(0x6f,0,0,external);
 assert(!roll_data_held&&!roll.range&&pr_selected(&roll)>=2);
 gesture_tap(0x6f,0,external);assert(pr_selected(&roll)<=1);
 /* Tap B2 opens a rectangle; plain DATA confirms it without selecting one note. */
 pr_cursor(&roll,0,pr_row_index(&roll,0));gesture_tap(0x0d,0,external);assert(roll.range);
 assert(roll_control(0x64,8,0));gesture_tap(0x6f,0,external);
 assert(!roll.range&&pr_selected(&roll)>=2);
 gesture_tap(0x6f,0,external);assert(pr_selected(&roll)<=1);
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
