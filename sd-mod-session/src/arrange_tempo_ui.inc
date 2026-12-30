/* UI owner. Hold Tempo reveals a persistent draft; B3 applies one Undo transaction.
 * Merely viewing the curve never initializes or changes an old project. */
static unsigned arrange_tempo_close_hold;
static unsigned arrange_tempo_held,arrange_tempo_open,arrange_tempo_dirty,arrange_tempo_cancel,arrange_tempo_pick;
static uint64_t arrange_tempo_since,arrange_tempo_epoch,arrange_tempo_receipt;
static unsigned arrange_tempo_visible,arrange_tempo_field; /* 0 points, 1 K1, 2 K2, 3 K3 */
static unsigned arrange_tempo_count,arrange_tempo_actions,arrange_tempo_action;
static struct am_arrange_tempo_point arrange_tempo_draft[128];
static void arrange_tempo_tick(void){
 if(arrange_tempo_close_hold==2||!arrange_tempo_held||now_ms()-arrange_tempo_since<350)return;
 if(arrange_tempo_close_hold==3){arrange_tempo_close_hold=2;arrange_tempo_open=arrange_tempo_visible=0;repaint(screen);return;}
 if(arrange_tempo_open){
  if(arrange_tempo_close_hold){arrange_tempo_close_hold=2;arrange_tempo_open=arrange_tempo_visible=0;arrange_tempo_dirty=arrange_tempo_cancel=arrange_tempo_actions=arrange_tempo_action=0;repaint(screen);}
  return;
 }
 if(arrange_editing){arrange_tempo_held=0;say("Finish block editing before Tempo");return;}
 arrange_tempo_epoch=pt_epoch();arrange_tempo_receipt=pt_serial();arrange_tempo_count=0;
 if(!pt_arr_tempo_points(arrange_tempo_draft,128,&arrange_tempo_count)){arrange_tempo_held=0;return;}
 if(!arrange_tempo_count){float bpm=120;arrange_bpm(&bpm);arrange_tempo_draft[0]=(struct am_arrange_tempo_point){0,bpm,AM_TEMPO_STEP};arrange_tempo_count=1;}
 arrange_tempo_pick=0;for(unsigned i=0;i<arrange_tempo_count;++i)if(arrange_tempo_draft[i].tick<=arrange_cursor)arrange_tempo_pick=i;
 arrange_tempo_field=0;arrange_tempo_visible=arrange_tempo_open=1;arrange_menu=arrange_loop_edit=arrange_track_focus=0;
#ifdef MPC_MULTI_INPUT_STAGE4
 if(sample_record_ui_arranging())sample_record_ui_minimize(1);
#endif
 repaint(screen);
}
static unsigned arrange_tempo_allowed(void){
 unsigned recording=arrange_transport_state()&4u;
#ifdef MPC_MULTI_INPUT_STAGE4
 recording|=arrange_record_take||arrange_midi_audio||atomic_load(&arrange_midi_phase);
#endif
 if(recording){say("Finish recording before changing tempo");return 0;}
 if(arrange_play_state&&(!arrange_own||arrange_play_state!=2)){say("Wait for Arrange playback before changing tempo");return 0;}
 return 1;
}
static unsigned arrange_tempo_editable(void){
 if(!arrange_tempo_allowed())return 0;
 if(pt_epoch()!=arrange_tempo_epoch||pt_serial()!=arrange_tempo_receipt){arrange_tempo_cancel=1;say("Project changed: tempo edit cancelled");return 0;}
 return 1;
}
static void arrange_tempo_refresh_playback(void){
#ifdef MPC_MULTI_INPUT_STAGE4
 if(arrange_own&&arrange_play_state==2){arrange_record_content_epoch=pt_epoch();arrange_record_content_receipt=pt_serial();arrange_live_update();}
#endif
}

static void arrange_tempo_release(void){
 if(!arrange_tempo_held)return;
 arrange_tempo_tick();arrange_tempo_held=arrange_tempo_close_hold=0;
 repaint(screen);
}
static void arrange_tempo_reset(void){arrange_tempo_close_hold=0;arrange_tempo_held=arrange_tempo_open=arrange_tempo_dirty=arrange_tempo_cancel=arrange_tempo_actions=arrange_tempo_action=0;}
static int arrange_tempo_apply(void){
 if(arrange_tempo_dirty){
  if(!arrange_tempo_editable()||!pt_arr_tempo_set(arrange_tempo_draft,arrange_tempo_count,arrange_tempo_epoch,arrange_tempo_receipt)){say("Tempo not applied: project changed or busy");repaint(screen);return 1;}
  arrange_tempo_refresh_playback();
  say("Arrange tempo saved / one Undo");
 }
 arrange_tempo_reset();repaint(screen);return 1;
}
static int arrange_tempo_button(unsigned code,int shifted){

 if(code==0x35){
  if(arrange_tempo_open){if(!arrange_tempo_held){arrange_tempo_held=arrange_tempo_close_hold=1;arrange_tempo_since=now_ms();}return 1;}
  if(!arrange_tempo_held){arrange_tempo_close_hold=arrange_tempo_visible&&!arrange_play_state?3u:0u;arrange_tempo_held=1;arrange_tempo_open=arrange_tempo_dirty=arrange_tempo_cancel=0;arrange_tempo_since=now_ms();}
  return 1;
 }
 if(!arrange_tempo_open)return -1;
 if(code==0x6f&&arrange_tempo_actions)code=B3;
 if(code==0x51||code==0x52||code==0x50)return -1;
 if(code==PLUS||code==MINUS){struct pt_arrangement a;if(pt_arr_info(&a))arrange_zoom_turn(code==PLUS?1:-1,a.length);repaint(screen);return 1;}
 if(code==0x6f){if(!arrange_tempo_actions)arrange_tempo_field=(arrange_tempo_field+(shifted?3u:1u))%4u;repaint(screen);return 1;}
 if(code==B1){if(arrange_tempo_actions&&!arrange_tempo_cancel)arrange_tempo_actions=0;else{arrange_tempo_reset();say("Tempo edit cancelled");}repaint(screen);return 1;}
 if(arrange_tempo_cancel)return 1;
 if(code==B2){arrange_tempo_actions^=1u;repaint(screen);return 1;}
 if(code!=B3)return 1;
 if(!arrange_tempo_actions)return arrange_tempo_apply();
 if(!arrange_tempo_editable()||arrange_tempo_cancel)return 1;
 unsigned action=arrange_tempo_action;arrange_tempo_actions=arrange_tempo_action=0;
 if(action==1){
  struct pt_arr_clip clip;double bpm=0;
  if(arrange_selected&&pt_arr_clip_by_id(arrange_selected,&clip))bpm=clip.source_bpm;
  if(!bpm&&step_native_selected_tempo)bpm=step_native_selected_tempo();
  if(bpm>=20&&bpm<=999){arrange_tempo_draft[arrange_tempo_pick].bpm=bpm;arrange_tempo_dirty=1;}else say("No sequence tempo for this block");
 }else if(action==2){
  if(!arrange_tempo_pick){say("The first tempo point stays at zero");return 1;}
  memmove(arrange_tempo_draft+arrange_tempo_pick,arrange_tempo_draft+arrange_tempo_pick+1,(arrange_tempo_count-arrange_tempo_pick-1)*sizeof *arrange_tempo_draft);
  --arrange_tempo_count;--arrange_tempo_pick;arrange_tempo_dirty=1;
 }else{
  unsigned i=0;while(i<arrange_tempo_count&&arrange_tempo_draft[i].tick<arrange_cursor)++i;
  if(i<arrange_tempo_count&&arrange_tempo_draft[i].tick==arrange_cursor){arrange_tempo_pick=i;repaint(screen);return 1;}
  if(arrange_tempo_count==128){say("Tempo point limit (128)");return 1;}
  unsigned previous=i?i-1:0,curve=arrange_tempo_draft[previous].curve;
  double bpm=arrange_tempo_draft[previous].bpm;
  /* Splitting an existing ramp must preserve its value and slope on both
   * sides. A previous-endpoint BPM plus Step would flatten the left half. */
  if(i&&i<arrange_tempo_count&&curve==AM_TEMPO_LINEAR){
   const struct am_arrange_tempo_point*left=arrange_tempo_draft+previous,*right=arrange_tempo_draft+i;
   bpm+=(right->bpm-left->bpm)*(double)(arrange_cursor-left->tick)/(right->tick-left->tick);
  }
  memmove(arrange_tempo_draft+i+1,arrange_tempo_draft+i,(arrange_tempo_count-i)*sizeof *arrange_tempo_draft);
  arrange_tempo_draft[i]=(struct am_arrange_tempo_point){arrange_cursor,bpm,curve};++arrange_tempo_count;arrange_tempo_pick=i;arrange_tempo_dirty=1;
 }
 repaint(screen);return 1;
}
static void arrange_tempo_follow_cursor(void){
 struct pt_arrangement a;if(!pt_arr_info(&a))return;
 if(arrange_cursor<arrange_left)arrange_left=arrange_cursor;
 else if(arrange_cursor>arrange_left+arrange_span)arrange_left=arrange_cursor-arrange_span+arrange_grid;
 int64_t last=a.length>arrange_span?a.length-arrange_span:0;if(arrange_left>last)arrange_left=last;if(arrange_left<0)arrange_left=0;
}
static int arrange_tempo_control(unsigned cc,unsigned value,int shifted){
 if(!arrange_tempo_open)return 0;
 int delta=value>64?(int)value-128:value==64?0:(int)value;
 if(arrange_tempo_cancel)return 1;
 if(arrange_tempo_actions){
  if(cc==DATA_ENCODER)arrange_tempo_action=(unsigned)arrange_clamp((int)arrange_tempo_action+delta,0,2);
  else if(cc==0x10)arrange_tempo_action=(value&127)*3/128;
  repaint(screen);return 1;
 }
 if(cc==DATA_ENCODER&&shifted&&!arrange_tempo_field){struct pt_arrangement a;if(pt_arr_info(&a)){arrange_cursor+=delta*arrange_grid;if(arrange_cursor<0)arrange_cursor=0;if(arrange_cursor>a.length)arrange_cursor=a.length;}arrange_tempo_follow_cursor();repaint(screen);return 1;}
 if(cc==DATA_ENCODER&&!arrange_tempo_field){arrange_tempo_pick=(unsigned)arrange_clamp((int)arrange_tempo_pick+delta,0,(int)arrange_tempo_count-1);arrange_cursor=arrange_tempo_draft[arrange_tempo_pick].tick;arrange_tempo_follow_cursor();repaint(screen);return 1;}
 if(!arrange_tempo_editable()||arrange_tempo_cancel)return 1;
 struct am_arrange_tempo_point*p=arrange_tempo_draft+arrange_tempo_pick;
 if(cc>=0x10&&cc<=0x12)arrange_tempo_field=cc-0x10+1;
 if(cc==DATA_ENCODER){
  if(!delta)return 1;
  if(arrange_tempo_field==1&&arrange_tempo_pick){struct pt_arrangement a;if(!pt_arr_info(&a))return 1;
   int64_t lo=arrange_tempo_draft[arrange_tempo_pick-1].tick+1,hi=arrange_tempo_pick+1<arrange_tempo_count?arrange_tempo_draft[arrange_tempo_pick+1].tick-1:a.length;
   int64_t tick=p->tick+(int64_t)delta*(shifted?1:arrange_grid);p->tick=tick<lo?lo:tick>hi?hi:tick;arrange_cursor=p->tick;arrange_tempo_follow_cursor();arrange_tempo_dirty=1;
  }else if(arrange_tempo_field==2){p->bpm=fmax(20.,fmin(999.,round((p->bpm+delta*(shifted?.01:1.))*100.)/100.));arrange_tempo_dirty=1;
  }else if(arrange_tempo_field==3){p->curve=delta>0?AM_TEMPO_LINEAR:AM_TEMPO_STEP;arrange_tempo_dirty=1;}
  repaint(screen);return 1;
 }

 if(cc==0x10&&arrange_tempo_pick){struct pt_arrangement a;if(!pt_arr_info(&a))return 1;
  int64_t tick=(int64_t)value*(a.length/arrange_grid)/127*arrange_grid;
  int64_t lo=arrange_tempo_draft[arrange_tempo_pick-1].tick+1,hi=arrange_tempo_pick+1<arrange_tempo_count?arrange_tempo_draft[arrange_tempo_pick+1].tick-1:a.length;
  p->tick=tick<lo?lo:tick>hi?hi:tick;arrange_cursor=p->tick;arrange_tempo_follow_cursor();arrange_tempo_dirty=1;
 }else if(cc==0x11){
  p->bpm=shifted?fmin(999.,floor(p->bpm)+(double)value/127*.99):20.+round((double)value/127*979.);arrange_tempo_dirty=1;
 }else if(cc==0x12){p->curve=value<64?AM_TEMPO_STEP:AM_TEMPO_LINEAR;arrange_tempo_dirty=1;}
 repaint(screen);return 1;
}
/* A visible automation lane shares the exact Arrange tick -> x projection.
 * Visibility is UI state only; the Store/runtime tempo map is untouched. */
static void arrange_tempo_lane_paint(void*g,int y,int h){
 struct am_arrange_tempo_point stored[128],*points=stored;unsigned count=0;
 if(arrange_tempo_open){points=arrange_tempo_draft;count=arrange_tempo_count;}
 else if(!pt_arr_tempo_points(stored,128,&count))return;
 if(!count){float bpm=120;arrange_bpm(&bpm);stored[0]=(struct am_arrange_tempo_point){0,bpm,AM_TEMPO_STEP};count=1;}
 colour(g,0xff14212bu);rect(g,0,y,312,h-1);arrange_grid_lines(g,y,h-1);
 colour(g,arrange_tempo_open?0xff3d3422u:0xff202020u);rect(g,0,y,69,h-1);
 colour(g,arrange_tempo_open?0xffffc247u:0xff7fd8ffu);text(g,"Tempo",3,y+1,64,14,11);
 char value[24];double bpm=points[arrange_tempo_open?arrange_tempo_pick:0].bpm;snprintf(value,sizeof value,"%.2f",bpm);text(g,value,3,y+16,64,14,11);
 double low=999,high=20;for(unsigned i=0;i<count;++i){if(points[i].bpm<low)low=points[i].bpm;if(points[i].bpm>high)high=points[i].bpm;}
 low=fmax(20,low-10);high=fmin(999,high+10);if(high<=low)high=low+1;
 for(int x=72;x<312;++x){int64_t tick=arrange_left+(int64_t)(x-72)*arrange_span/240;unsigned i=0;while(i+1<count&&points[i+1].tick<=tick)++i;
  double b=points[i].bpm;if(i+1<count&&points[i].curve==AM_TEMPO_LINEAR)b+=(points[i+1].bpm-b)*(double)(tick-points[i].tick)/(points[i+1].tick-points[i].tick);
  int py=y+h-5-(int)lround((b-low)/(high-low)*(h-10));colour(g,0xff7fd8ffu);rect(g,x,py,1,2);
 }
 for(unsigned i=0;i<count;++i){int x=arrange_x(points[i].tick),py=y+h-5-(int)lround((points[i].bpm-low)/(high-low)*(h-10));
  if(x>=72&&x<310){colour(g,arrange_tempo_open&&i==arrange_tempo_pick?0xffffc247u:0xffffffffu);rect(g,x-2,py-2,5,5);}}
 colour(g,0xff405060u);rect(g,0,y+h-1,312,1);
}
static void arrange_tempo_focus_paint(void*g){
 colour(g,0xff000000u);rect(g,0,4,320,25);colour(g,0xffffffffu);
 AM_UI_NATIVE_BUTTONS(g);text(g,arrange_tempo_actions&&!arrange_tempo_cancel?"Back":"Cancel",0,4,106,25,13);text(g,arrange_tempo_cancel?"":arrange_tempo_actions?"Tempo":"Actions",107,4,106,25,13);text(g,arrange_tempo_cancel?"":arrange_tempo_actions?"Choose":"Apply",214,4,106,25,13);
 if(arrange_tempo_actions){const char*names[]={"Add point at cursor","Use sequence BPM","Delete selected point"};
  colour(g,0xff101010u);rect(g,72,110,240,80);
  for(unsigned i=0;i<3;++i){int y=113+(int)i*24;AM_UI_NATIVE_ROW(g,74,y,236,23,i==arrange_tempo_action,0);colour(g,i==arrange_tempo_action?0xffffc247u:0xffffffffu);text(g,names[i],78,y+2,228,20,11);}
 }
 colour(g,0xff000000u);rect(g,0,198,320,42);colour(g,0xffaaaaaau);
 text(g,arrange_tempo_cancel?"Project changed / B1 cancels":arrange_tempo_actions?"DATA / B3: choose / B1: back":arrange_tempo_field?"Press DATA: field / Shift: fine / B3: apply":"DATA: point / Shift: cursor / Press: field",4,198,312,12,10);
 if(arrange_tempo_cancel)return;
 if(arrange_tempo_actions){
  const char*choices[]={"Add","Seq BPM","Delete"};
  AM_UI_COMPACT_K(g,0,"Action",choices[arrange_tempo_action],1);
  return;
 }
 const char*names[]={"Point position","BPM / Shift: fine","Curve"};char value[3][32];
 arrange_bbt(arrange_tempo_draft[arrange_tempo_pick].tick,value[0],sizeof value[0]);snprintf(value[1],sizeof value[1],"%.2f",arrange_tempo_draft[arrange_tempo_pick].bpm);snprintf(value[2],sizeof value[2],"%s",arrange_tempo_draft[arrange_tempo_pick].curve==AM_TEMPO_LINEAR?"Linear":"Step");
 for(unsigned i=0;i<3;++i)AM_UI_COMPACT_K(g,i,names[i],value[i],arrange_tempo_field==i+1);
}
