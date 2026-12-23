static void audio_editor_zoom(unsigned value,int end){
 uint64_t full=audio_edit_clip.audio_frames,minimum=full<32?full:32;
 uint64_t count=(uint64_t)(full/exp2(value*11./127));if(count<minimum)count=minimum;if(count>full)count=full;
 uint64_t anchor=end?audio_edit_draft.end:audio_edit_draft.first,margin=end?count*3/4:count/4;
 audio_view_count=count;audio_view_first=anchor>margin?anchor-margin:0;if(audio_view_first>full-count)audio_view_first=full-count;
}
static int audio_editor_begin_preview(void){
 if(!am_arrange_playback_audio_preview){audio_editor_feedback("Block audition unavailable",2);return 0;}
 int ready=am_arrange_playback_audio_preview(audio_edit_clip.id,&audio_edit_draft,audio_edit_offset,audio_edit_length,audio_preview_loop,audio_edit_bpm);
 if(ready<=0){audio_preview_active=0;audio_editor_feedback("Cannot play block: check audio / stop playback",2);return 0;}
 audio_preview_active=1;arrange_own=1;arrange_own_receipt=pt_serial();arrange_play_state=am_arrange_playback_state&&am_arrange_playback_state()==4?4:1;
 arrange_play_from=audio_edit_clip.start;arrange_play_to=arrange_play_from+audio_edit_length;arrange_play_end=arrange_play_to;arrange_play_offset=0;arrange_play_looping=audio_preview_loop;
 arrange_play_deadline=now_ms()+60000;atomic_store(&arrange_audio_preparing,arrange_play_state==4);
 if(audio_feedback_kind!=1||audio_feedback_until<=now_ms())audio_editor_feedback(audio_preview_loop?"PLAY BLOCK / Loop":"PLAY BLOCK",0);
 else repaint(screen);
 return 1;
}
static int audio_editor_apply(void){
 audio_auto_at=0;
 if(audio_edit_epoch!=pt_epoch()){arrange_menu=0;atomic_store(&arrange_audio_modal,0);audio_editor_feedback("Project changed: reopen block",2);return 0;}
 if(!audio_edit_changed)return 1;
 if(!pt_arr_set_audio_parameters(audio_edit_clip.id,&audio_edit_draft,audio_edit_offset,audio_edit_length,audio_edit_bpm,audio_edit_revision)){audio_editor_feedback(pt_error()[0]?pt_error():"Auto save failed",2);return 0;}
 struct pt_arrangement a;pt_arr_info(&a);audio_edit_revision=a.revision;pt_arr_clip_by_id(audio_edit_clip.id,&audio_edit_clip);audio_editor_save_baseline();audio_editor_feedback("SAVED automatically / Undo: Shift-minus",1);return 1;
}
static void audio_editor_history(int direction){
 if(!pt_history(direction)){audio_editor_feedback(pt_error()[0]?pt_error():"No history",2);return;}
 struct pt_arr_clip clip;if(!pt_arr_clip_by_id(audio_edit_clip.id,&clip)||!clip.audio){arrange_menu=0;atomic_store(&arrange_audio_modal,0);audio_editor_feedback("Block removed by Undo",1);return;}
 unsigned tab=audio_edit_tab,loop=audio_preview_loop;audio_editor_open(&clip);audio_edit_tab=tab;audio_preview_loop=loop;audio_editor_feedback(direction<0?"UNDO / saved block restored":"REDO / saved block restored",1);
}
static void audio_editor_close(void){
 arrange_menu=0;atomic_store(&arrange_audio_modal,0);say("Audio changes saved");
}
static void audio_editor_tick(void){
 if(!audio_preview_active&&!audio_pending_action&&!audio_preview_restart&&!(audio_edit_changed&&audio_auto_at))return;
 if(am_arrange_playback_collect)am_arrange_playback_collect();
 unsigned state=am_arrange_playback_state?am_arrange_playback_state():0;
 if(state){if(arrange_menu!=19||pt_epoch()!=audio_edit_epoch)audio_editor_stop();repaint(screen);return;}
 if(audio_preview_active&&!audio_pending_action&&!audio_preview_restart){
  if(am_arrange_playback_fault&&am_arrange_playback_fault())audio_editor_feedback("Block audition failed / check audio",2);
  else if(arrange_menu==19)audio_editor_feedback("BLOCK STOPPED",0);
 }
 if(arrange_own)arrange_play_tick();
 audio_preview_active=0;
 if(arrange_menu!=19||pt_epoch()!=audio_edit_epoch){audio_auto_at=audio_pending_action=audio_preview_restart=0;return;}
 if(audio_pending_action){unsigned action=audio_pending_action;audio_pending_action=0;
  if(!audio_editor_apply()){audio_preview_restart=audio_preview_resume=0;return;}
  if(action==4){audio_preview_resume=0;audio_editor_close();return;}
  if(action==2||action==3)audio_editor_history(action==2?-1:1);
  if(audio_preview_resume&&arrange_menu==19){audio_preview_restart=1;audio_restart_at=now_ms();}audio_preview_resume=0;
 }
 if(audio_edit_changed&&audio_auto_at&&now_ms()>=audio_auto_at&&!audio_editor_apply()){audio_preview_restart=0;return;}
 if(audio_preview_restart&&now_ms()>=audio_restart_at){audio_preview_restart=0;if(audio_editor_apply())audio_editor_begin_preview();}
}
static void audio_editor_reset_tab(void){
 struct pt_audio_edit before=audio_edit_draft;int64_t old_offset=audio_edit_offset,old_length=audio_edit_length;
 for(unsigned layer=0;layer<2;++layer)for(unsigned k=0;k<3;++k){int pick=layer?audio_shift_knobs[audio_edit_tab][k]:audio_knobs[audio_edit_tab][k];if(pick<0)continue;
  audio_edit_set((unsigned)pick,pick==1?(int64_t)audio_edit_clip.audio_frames:pick==11?audio_edit_draft.span-audio_edit_offset:0);
 }
 if(audio_edit_tab==0||audio_edit_tab==3){audio_view_first=0;audio_view_count=audio_edit_clip.audio_frames;}
 audio_editor_dirty();int changed=!am_audio_edit_equal(&before,&audio_edit_draft)||old_offset!=audio_edit_offset||old_length!=audio_edit_length;
 audio_editor_feedback(changed?"TAB RESET / saving automatically":"Tab already at defaults",changed?0:1);
}
static int audio_editor_control(unsigned cc,unsigned value,int shifted){
 if(arrange_menu!=19)return 0;
 if(audio_pending_action)return 1;
 if(cc>=K1&&cc<=0x12){unsigned column=cc-K1;int pick=shifted?audio_shift_knobs[audio_edit_tab][column]:audio_knobs[audio_edit_tab][column];
  int delta=audio_knob_seen[column]&&audio_knob_layer[column]==(unsigned)(shifted!=0)?(int)value-(int)audio_knob_last[column]:0;
  audio_knob_seen[column]=1;audio_knob_layer[column]=shifted!=0;audio_knob_last[column]=value;
  uint64_t key=audio_edit_clip.id*64u+(uint64_t)audio_edit_tab*8u+(shifted?4u:0u)+column;
  if(pick<0){int current=0,next=0;
   if(pick==-3){uint64_t room=audio_edit_clip.audio_frames-audio_view_count;current=room?(int)((__uint128_t)audio_view_first*127/room):0;}
   else current=(int)llround(log2(audio_edit_clip.audio_frames/(double)audio_view_count)*127/11.);
   if(current<0)current=0;
   if(current>127)current=127;
   if(!am_control_takeover_input(audio_takeover+column,am_control_takeover_mode(base,cc),key,value,current,0,127,&next))return 1;
   value=(unsigned)next;
  }
  audio_edit_column=column;
  if(pick==-1||pick==-2)audio_editor_zoom(value,pick==-2);
  else if(pick==-3)audio_view_first=(uint64_t)((__uint128_t)value*(audio_edit_clip.audio_frames-audio_view_count)/127);
  else {audio_edit_column=column;audio_edit_pick=(unsigned)pick;int64_t lo,hi;audio_edit_bounds(audio_edit_pick,&lo,&hi);
   if(pick<2){lo=(int64_t)audio_view_first;hi=(int64_t)(audio_view_first+audio_view_count);if(pick==0&&hi>=(int64_t)audio_edit_draft.end)hi=(int64_t)audio_edit_draft.end-1;if(pick==1&&lo<=(int64_t)audio_edit_draft.first)lo=(int64_t)audio_edit_draft.first+1;if(hi<lo)hi=lo;}
   if(shifted&&(pick==2||pick==3||pick==5)){int64_t step=pick==5?1:44;audio_edit_set(audio_edit_pick,audio_edit_get(audio_edit_pick)+delta*step);}
   else {int64_t current=audio_edit_get(audio_edit_pick);int next=0;if(current<lo)lo=current;if(current>hi)hi=current;
    if(hi-lo<=127){if(am_control_takeover_input(audio_takeover+column,am_control_takeover_mode(base,cc),key,value,(int)current,(int)lo,(int)hi,&next))audio_edit_set(audio_edit_pick,next);}
    else{int position=(int)llround((current-lo)*127./(hi-lo));if(am_control_takeover_input(audio_takeover+column,am_control_takeover_mode(base,cc),key,value,position,0,127,&next))audio_edit_set(audio_edit_pick,lo+(int64_t)((__int128)next*(hi-lo)/127));}
   }
  }
 }else if(cc==DATA_ENCODER){int delta=value>64?(int)value-128:(int)value;
  int pick=shifted?audio_shift_knobs[audio_edit_tab][audio_edit_column]:audio_knobs[audio_edit_tab][audio_edit_column];
  if(pick==-3){int64_t next=(int64_t)audio_view_first+delta*(int64_t)(audio_view_count/16+1);if(next<0)next=0;if(next>(int64_t)(audio_edit_clip.audio_frames-audio_view_count))next=(int64_t)(audio_edit_clip.audio_frames-audio_view_count);audio_view_first=(uint64_t)next;}
  else if(pick==-1||pick==-2){int next=(int)llround(log2(audio_edit_clip.audio_frames/(double)audio_view_count)*127/11.)+delta;if(next<0)next=0;if(next>127)next=127;audio_editor_zoom((unsigned)next,pick==-2);}
  else {audio_edit_pick=(unsigned)pick;int64_t step=1;if(!shifted)step=pick<2?(int64_t)(audio_view_count/300+1):pick<4?441:pick==5?100:pick==6?10:pick==10||pick==11?120:1;audio_edit_set(audio_edit_pick,audio_edit_get(audio_edit_pick)+delta*step);}
 }

 repaint(screen);return 1;
}
static int audio_editor_button(unsigned code,int shifted){
 if(arrange_menu!=19)return 0;
 if(audio_pending_action&&code!=0x51)return 1;
 if(code==B1||code==B2){
  audio_edit_tab=(audio_edit_tab+(code==B1?4:1))%5;
  audio_edit_column=0;audio_edit_pick=(unsigned)audio_knobs[audio_edit_tab][0];
  memset(audio_knob_seen,0,sizeof audio_knob_seen);memset(audio_takeover,0,sizeof audio_takeover);
  audio_editor_feedback(audio_tabs[audio_edit_tab],0);
 }
 else if(code==0x51){audio_preview_resume=audio_preview_restart=0;audio_editor_stop();audio_editor_feedback("STOPPED",0);}
 else if(code==0x52){if(audio_preview_active){audio_preview_restart=0;audio_editor_stop();}else if(audio_editor_apply()){audio_preview_loop=shifted!=0;audio_editor_begin_preview();}}
 else if(code==B3&&shifted)audio_editor_reset_tab();
 else if(code==B3||(shifted&&(code==MINUS||code==PLUS))){unsigned action=code==B3?4:code==MINUS?2:3;
  if(audio_preview_active){audio_pending_action=action;audio_preview_resume=action!=4;audio_preview_restart=0;audio_editor_stop();audio_editor_feedback(action==4?"Saving / closing...":"Saving / history...",0);}
  else if(audio_editor_apply()){if(action==4)audio_editor_close();else audio_editor_history(action==2?-1:1);}
 }
 else if(code==0x6f){audio_edit_column=(audio_edit_column+(shifted?2:1))%3;audio_edit_pick=(unsigned)audio_knobs[audio_edit_tab][audio_edit_column];}
 else if(code==0x4b)audio_editor_feedback("B3: timeline / Chop splits there",0);
 repaint(screen);return 1;
}
static float audio_editor_envelope(double position,double duration){
 double gain=1;
 for(unsigned out=0;out<2;++out){uint32_t frames=out?audio_edit_draft.fade_out:audio_edit_draft.fade_in;if(!frames)continue;double x=(out?duration-position:position)*44100/frames;if(x<0)x=0;if(x>1)x=1;
  gain*=audio_edit_draft.curve==1?sin(x*1.5707963267948966):audio_edit_draft.curve==2?x*x*(3-2*x):x;
 }return (float)gain;
}
static void audio_editor_paint(void*g){
 unsigned shifted=atomic_load(&export_shift)!=0;colour(g,0xff111820u);rect(g,0,0,320,240);colour(g,0xffffffffu);
 text(g,"< Tab",0,4,106,25,13);text(g,"Tab >",107,4,106,25,13);
 text(g,shifted?"Reset tab":"Back",214,4,106,25,13);
 int feedback=audio_feedback_until>now_ms();colour(g,feedback?(audio_feedback_kind==1?0xff14583bu:audio_feedback_kind==2?0xff70352du:0xff293a4cu):0xff1d2834u);rect(g,4,33,312,21);colour(g,0xffffffffu);
 text(g,feedback?audio_feedback:audio_preview_active?(arrange_play_state==4?"PREPARING BLOCK...":audio_preview_loop?"PLAY BLOCK / LOOP":"PLAY BLOCK / Stop to end"):audio_edit_changed?"Saving automatically...":"SAVED / Play auditions this block",8,34,304,19,12);
 const unsigned char*peak=arrange_wave_for(audio_edit_clip.id);uint64_t full=audio_edit_clip.audio_frames,count=audio_view_count?audio_view_count:full;
 double duration=audio_edit_draft.warp?audio_edit_draft.span/(audio_edit_bpm*16.):(audio_edit_draft.end-audio_edit_draft.first)/(audio_edit_clip.audio_rate*exp2(audio_edit_draft.pitch/1200.));
 for(unsigned x=0;x<300;++x){uint64_t frame=audio_view_first+(uint64_t)((__uint128_t)x*count/300);int selected=frame>=audio_edit_draft.first&&frame<audio_edit_draft.end;
  colour(g,selected?0xff263b49u:0xff161f29u);rect(g,10+(int)x,66,1,104);
  if(peak){unsigned bucket=(unsigned)((__uint128_t)frame*256/full);if(bucket>255)bucket=255;int amp=peak[bucket]*48/255;colour(g,selected?0xffb8d1dfu:0xff46515eu);rect(g,10+(int)x,118-amp,1,2*amp+1);}
  if(selected&&(audio_edit_draft.fade_in||audio_edit_draft.fade_out)){double phase=(frame-audio_edit_draft.first)/(double)(audio_edit_draft.end-audio_edit_draft.first);if(audio_edit_draft.reverse)phase=1-phase;int height=(int)(48*audio_editor_envelope(phase*duration,duration));colour(g,0xffffc247u);rect(g,10+(int)x,118-height,1,1);rect(g,10+(int)x,118+height,1,1);}
 }
 for(unsigned end=0;end<2;++end){uint64_t frame=end?audio_edit_draft.end:audio_edit_draft.first;if(frame<audio_view_first||frame>audio_view_first+count)continue;int x=10+(int)((__uint128_t)(frame-audio_view_first)*299/count);colour(g,end?0xffffc247u:0xff42ce88u);rect(g,x,61,1,113);text(g,end?"E":"S",x>292?292:x,55,18,11,9);}
 if(audio_preview_active&&am_arrange_playback_clock){unsigned run=0;int64_t at=am_arrange_playback_clock(NULL,&run);if(run&&at>=audio_edit_clip.start){double phase=(audio_edit_offset+at-audio_edit_clip.start)/(double)audio_edit_draft.span;if(audio_edit_draft.reverse)phase=1-phase;double frame=audio_edit_draft.first+phase*(audio_edit_draft.end-audio_edit_draft.first);if(frame>=audio_view_first&&frame<audio_view_first+count){colour(g,0xffffffffu);rect(g,10+(int)((frame-audio_view_first)*300/count),64,1,109);}}}
 char line[96];snprintf(line,sizeof line,"%.1fx / In %.3fs / Out %.3fs",full/(double)count,audio_edit_draft.fade_in/44100.,audio_edit_draft.fade_out/44100.);colour(g,0xffb9c1cbu);text(g,line,6,177,308,14,10);
 char navigation[96];snprintf(navigation,sizeof navigation,"%s / DATA click %s / Shift fine",audio_tabs[audio_edit_tab],shifted?"previous":"next");text(g,navigation,6,193,308,13,10);
 for(unsigned k=0;k<3;++k){int pick=shifted?audio_shift_knobs[audio_edit_tab][k]:audio_knobs[audio_edit_tab][k];char value[64];const char*label;
  if(pick==-1||pick==-2){label=pick==-1?"Zoom Start":"Zoom End";snprintf(value,sizeof value,"%.1fx",full/(double)count);}
  else if(pick==-3){label="Scroll";snprintf(value,sizeof value,"%.3f s",audio_view_first/(double)audio_edit_clip.audio_rate);}
  else {label=audio_edit_labels[pick];audio_edit_text((unsigned)pick,value,sizeof value);if(pick<2)snprintf(value,sizeof value,"%.5f s",audio_edit_get((unsigned)pick)/(double)audio_edit_clip.audio_rate);}
  int x=(int)k*106;colour(g,k==audio_edit_column?0xff344657u:0xff232f3du);rect(g,x,209,105,31);colour(g,0xffffffffu);char name[40];snprintf(name,sizeof name,"K%u %s",k+1,label);text(g,name,x+4,209,98,14,11);colour(g,0xffffc247u);text(g,value,x+4,224,98,14,11);
 }
}
