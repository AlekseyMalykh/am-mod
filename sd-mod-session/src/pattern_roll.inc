/* UI owner only. Uses the existing Piano Roll's copied notes and editor. */
extern int mixer_phone_pad_output(unsigned) __attribute__((weak));
#include "synth_archive.h"
#pragma weak am_synth_archive_snapshot
/* Select an instrument view from persisted routes, never its display name or H16 alone. */
static void roll_pattern_open_view(int64_t phase){
 struct am_synth_binding binding;uint64_t revision;unsigned mode;int pad=-1;
 roll_pattern_melodic=0;
 if(am_synth_archive_snapshot&&am_synth_archive_snapshot(&binding,&revision,&mode)&&mode==AM_SYNTH_ARCHIVE_KNOWN)
  pad=pt_pattern_synth_pad((unsigned)roll_pattern_index,binding.program_key,binding.carrier);
 if(pattern_host_clip){struct pt_arr_clip clip;struct pt_track_instrument instrument;if(pt_arr_clip_by_id(pattern_host_clip,&clip)&&pt_arr_clip_instrument(clip.id,&instrument)&&instrument.synth){int source=roll.count?roll.notes[0].sound:roll.rows[0];int same=1;for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].sound!=source)same=0;if(same)pad=source;}}
 if(pad<0){roll_open_view(phase,roll.rows[0],0);return;}
 roll_pattern_melodic=1;roll_open_view(phase,pad,1);
}
static const char*const roll_pattern_actions[]={"Split by Pads","Split by Mixer","Manual: selected + rest","Empty pattern","Extract range","Create variation","Delete pattern","Copy to sequence"};
static void roll_patterns_open(void){
 if(step_native_transport_state()&4u){say("Stop recording before Patterns");return;}
 atomic_store(&roll_write_armed,0);roll_rows_held=roll_rows_used=roll_move_held=0;
 workflow_piano_input_stop();roll_input_held=0;if(roll_audition>=0){workflow_event_preview_stop(0);roll_audition=-1;}
 roll_erase_held=roll_erase_used=0;roll_row_confirm=-1;
 message[0]=0;roll_pattern_melodic=0;roll_patterns_epoch=pt_epoch();pt_expect_epoch(roll_patterns_epoch);roll_patterns_state=1;roll_actions=roll_editing=0;pr_cancel(&roll);
 roll_patterns_pick=clamp(roll_patterns_pick,0,pt_count()?(int)pt_count()-1:0);repaint();
}
static int roll_pattern_refresh(void){
 struct pt_entry entry;unsigned char loaded[128];
 uint64_t receipt=pt_serial();
 struct pt_arr_clip clip;roll_clip_windowed=0;
 if(pattern_host_clip){if(!pt_arr_clip_by_id(pattern_host_clip,&clip)){roll_close();return 0;}
  if(clip.pattern!=pattern_host_id){if(!roll_host_owns(clip.pattern)){roll_close();return 0;}pattern_host_id=clip.pattern;roll_pattern_index=pt_pattern_index(clip.pattern);}}
 if(!pt_info((unsigned)roll_pattern_index,&entry)){if(pattern_host){roll_close();return 0;}roll_pattern_index=-1;pr_reset_view(&roll);roll_patterns_open();return 1;}
 int64_t length=entry.length;
 if(pattern_host_clip){length=clip.length;roll_clip_windowed=clip.offset||clip.length!=entry.length;roll_song_start=clip.start;roll_song_length=clip.length;roll_song_offset=0;}
 roll.paste_extend=pt_link_seq((unsigned)roll_pattern_index)<0||roll_clip_windowed;
 if(roll.revision==entry.revision&&roll.length==length&&!roll.pending_commit&&roll_pattern_serial==receipt)return 1;
 int count=pattern_host_clip?pt_clip_notes(pattern_host_clip,roll_snapshot,PR_MAX_EVENTS,loaded):pt_notes((unsigned)roll_pattern_index,roll_snapshot,PR_MAX_EVENTS,loaded);
 if(pt_serial()!=receipt){say("Pattern changed: reopen editor");if(pattern_host)roll_close();return 0;}
 if(count<0||!pr_load(&roll,roll_snapshot,(unsigned)count,length,entry.revision,loaded)){say("Block exceeds editor capacity");return 0;}
 roll_pattern_serial=receipt;return 1;
}
static int roll_patterns_capture(unsigned mode){
 if(roll_pattern_index>=0){say("Return to sequence before capture");return 0;}
 if(step_native_transport_state()&4u||roll.pending_commit){say("Finish recording/edit before capture");return 0;}
 int mapping[128],outputs[128];
 void*things=FIELD(controller,0x248,void*),*program=things?FIELD(things,0xb8,void*):NULL;
 const char*key=program?FIELD(program,0xdc8,const char*):NULL;
 if(!key||!key[0]||strnlen(key,128)>=128){say("Program identity unavailable");return 0;}
 char identity[128];snprintf(identity,sizeof identity,"%s",key);
 for(unsigned pad=0;pad<128;++pad){mapping[pad]=FN(0x157f800,int(*)(void*,int))(controller,(int)pad);outputs[pad]=mixer_phone_pad_output?mixer_phone_pad_output(pad):-1;}
 return pt_capture(roll.notes,roll.count,roll.length,roll.revision,identity,mapping,outputs,mode);
}
static uint64_t roll_patterns_receipt;
static int roll_patterns_action_count(void){return pt_count()?8:4;}
static void roll_patterns_execute(void){
 if(roll_patterns_action>=roll_patterns_action_count()){roll_patterns_action=0;say("Choose a part or pattern");repaint();return;}
 roll_patterns_receipt=pt_serial();
 int ok=0;unsigned old=pt_count();
 if(roll_patterns_action<4)ok=roll_patterns_capture((unsigned)roll_patterns_action);
 else if(roll_patterns_action==4){struct pt_entry entry;if(!pt_info((unsigned)roll_patterns_pick,&entry)){say("Choose a part or pattern");return;}
  roll_patterns_begin=0;roll_patterns_end=entry.length;roll_patterns_state=3;message[0]=0;repaint();return;
 }else if(roll_patterns_action==5)ok=pt_variation((unsigned)roll_patterns_pick);
 else if(roll_patterns_action==6){roll_patterns_state=4;message[0]=0;repaint();return;}
 else {
  int count=pt_notes((unsigned)roll_patterns_pick,roll.clipboard,PR_MAX_EVENTS,NULL);
  if(count<0){say("Choose a compatible pattern");return;}
  roll.clip_count=(unsigned)count;roll.clip_tick=0;roll.clip_layer=PR_PADS;
  roll_pattern_index=-1;roll_patterns_state=0;pr_reset_view(&roll);roll_refresh(1);roll.clip_row=roll.rows[roll.cursor_row];
  say("Copied: position cursor, Actions > Paste");repaint();return;
 }
 if(ok){roll_patterns_pick=pt_count()>old?(int)pt_count()-1:clamp(roll_patterns_pick,0,pt_count()?(int)pt_count()-1:0);roll_patterns_state=1;say("Pattern library updated; save project");}
 else if(pt_error()[0])say(pt_error());
 repaint();
}
static int roll_patterns_button(unsigned code,int shifted){
 if((code==BUTTON_MINUS||code==BUTTON_PLUS)&&shifted){if(!pt_history(code==BUTTON_MINUS?-1:1))say(pt_error());
  else if(roll_patterns_state>=3){roll_patterns_state=1;say("Library changed: select again");}
  roll_patterns_action=clamp(roll_patterns_action,0,roll_patterns_action_count()-1);roll_patterns_pick=clamp(roll_patterns_pick,0,pt_count()?(int)pt_count()-1:0);repaint();return 1;}
 if(code==BUTTON_STOP||code==BUTTON_PLAY)return 2;
 if(code==0x0c||code==0x00){if(roll_patterns_state>=3)roll_patterns_state=2;else if(roll_patterns_state==2)roll_patterns_state=1;else{roll_patterns_state=0;if(roll_pattern_index<0)roll_refresh(1);}repaint();return 1;}
 if(code==0x0d){if(roll_patterns_state==3){struct pt_entry e;if(pt_info((unsigned)roll_patterns_pick,&e)){roll_patterns_begin=0;roll_patterns_end=e.length;}}
  else {roll_patterns_state=(roll_patterns_state==2||roll_patterns_state==4)?1:2;roll_patterns_action=clamp(roll_patterns_action,0,roll_patterns_action_count()-1);}
  repaint();return 1;
 }
 if(code==0x0e||code==0x6f){
  if(roll_patterns_state>=3&&roll_patterns_receipt!=pt_serial()){
   roll_patterns_state=1;roll_patterns_pick=clamp(roll_patterns_pick,0,pt_count()?(int)pt_count()-1:0);say("Library changed: select again");
  }else if(roll_patterns_state==2)roll_patterns_execute();
  else if(roll_patterns_state==3){if(pt_extract_checked((unsigned)roll_patterns_pick,roll_patterns_begin,roll_patterns_end,roll_patterns_receipt)){roll_patterns_pick=(int)pt_count()-1;roll_patterns_state=1;say("Extracted; tails retained; save project");}else say(pt_error());}
  else if(roll_patterns_state==4){if(pt_remove_checked((unsigned)roll_patterns_pick,roll_patterns_receipt)){roll_patterns_pick=clamp(roll_patterns_pick,0,pt_count()?(int)pt_count()-1:0);roll_patterns_state=1;}else say(pt_error());}
  else {struct pt_entry entry;if(pt_info((unsigned)roll_patterns_pick,&entry)){roll_pattern_index=roll_patterns_pick;roll_patterns_state=0;pr_reset_view(&roll);if(roll_pattern_refresh())roll_pattern_open_view(0);say("Pattern edit; transport plays native sequence");}}
 }
 repaint();return 1;
}
static int roll_patterns_control(unsigned cc,unsigned value,int shifted){
 int delta=value>64?(int)value-128:value==64?0:(int)value;
 if(roll_patterns_state==3){struct pt_entry entry;if(!pt_info((unsigned)roll_patterns_pick,&entry))return 1;
  int64_t grid=pr_grid_ticks(roll.grid);
  if(cc==0x64){if(shifted)roll_patterns_end+=delta*grid;else roll_patterns_begin+=delta*grid;}
  else if(cc==0x10)roll_patterns_begin=(entry.length*(int64_t)value/127/grid)*grid;
  else if(cc==0x11)roll_patterns_end=(entry.length*(int64_t)value/127/grid)*grid;
  if(roll_patterns_begin<0)roll_patterns_begin=0;
  if(roll_patterns_begin>=entry.length)roll_patterns_begin=entry.length-1;
  if(roll_patterns_end<=roll_patterns_begin)roll_patterns_end=roll_patterns_begin+1;
  if(roll_patterns_end>entry.length)roll_patterns_end=entry.length;
 }else if(roll_patterns_state==1||roll_patterns_state==2){int limit=roll_patterns_state==2?roll_patterns_action_count()-1:pt_count()?(int)pt_count()-1:0;
  int*pick=roll_patterns_state==2?&roll_patterns_action:&roll_patterns_pick;
  if(cc==0x64)*pick=clamp(*pick+delta,0,limit);else if(cc==0x14)*pick=ui_list_fader(value,limit);else if(cc==0x10)*pick=(int)value*limit/127;
 }
 repaint();return 1;
}
static void roll_patterns_paint(void*g){
 colour(g,0xff000000);rect(g,0,0,320,240);AM_UI_NATIVE_BUTTONS(g);
 text(g,roll_patterns_state>=3?"Cancel":"Back",2,2,102,25,13);
 text(g,roll_patterns_state==3?"Full range":(roll_patterns_state==2||roll_patterns_state==4)?"List":"Actions",108,2,102,25,13);
 colour(g,roll_patterns_state==4?RED:AMBER);
 text(g,roll_patterns_state==1?(pt_count()?"Open":""):roll_patterns_state==3?"Extract":roll_patterns_state==4?"Delete":"Choose",214,2,104,25,13);
 colour(g,AMBER);left_text(g,roll_patterns_state==3?"Extract Pattern":roll_patterns_state==4?"Delete Pattern?":roll_patterns_state==2?"Pattern / Actions":"Parts / Patterns",6,35,236,24,17);
 if(roll_patterns_state==3){char text_value[96];snprintf(text_value,sizeof text_value,"Start %lld   End %lld",(long long)roll_patterns_begin,(long long)roll_patterns_end);colour(g,WHITE);left_text(g,text_value,10,90,300,25,14);colour(g,GREY);left_text(g,"DATA: start | Shift DATA: end",10,126,300,20,13);left_text(g,"K1 Start / K2 End; notes keep tails",10,153,300,20,12);}
 else if(roll_patterns_state==4){struct pt_entry entry;if(pt_info((unsigned)roll_patterns_pick,&entry)){colour(g,WHITE);left_text(g,entry.name,10,92,300,25,16);}colour(g,GREY);left_text(g,"Source sequence stays unchanged",10,130,300,20,13);}
 else {int pick=roll_patterns_state==2?roll_patterns_action:roll_patterns_pick;int count=roll_patterns_state==2?roll_patterns_action_count():(int)pt_count(),first=ui_list_first(pick,count,6);
  char position[32];snprintf(position,sizeof position,"%d / %d",count?pick+1:0,count);colour(g,GREY);right_text(g,position,245,37,67,20,12);
  for(int i=first;i<count&&i<first+6;++i){char label[112];if(roll_patterns_state==2)snprintf(label,sizeof label,"%s",roll_pattern_actions[i]);else{struct pt_entry e;if(!pt_info((unsigned)i,&e))continue;snprintf(label,sizeof label,"%s %.26s  %u ev",e.part?"P":" ",e.name,e.count);}
   int y=66+(i-first)*22;AM_UI_NATIVE_ROW(g,6,y,302,21,i==pick,0);colour(g,i==pick?AMBER:WHITE);left_text(g,label,11,y,294,22,14);
  }
  int offset,thumb=ui_list_thumb(first,count,6,132,&offset);colour(g,0xff303030);rect(g,314,66,2,132);colour(g,AMBER);rect(g,314,66+offset,2,thumb);
  if(!count){colour(g,GREY);left_text(g,"B2 Actions > Split or Empty",10,100,300,24,14);}
 }
 if(roll_patterns_state==3){
  char a[32],b[32];snprintf(a,sizeof a,"%lld",(long long)roll_patterns_begin);snprintf(b,sizeof b,"%lld",(long long)roll_patterns_end);
  AM_UI_COMPACT_K(g,0,"Start",a,0);AM_UI_COMPACT_K(g,1,"End",b,0);
 }else if(roll_patterns_state!=4){
  const int actions=roll_patterns_state==2;
  unsigned count=actions?(unsigned)roll_patterns_action_count():pt_count(),pick=actions?(unsigned)roll_patterns_action:(unsigned)roll_patterns_pick;
  char pos[32];snprintf(pos,sizeof pos,"%u / %u",count?pick+1:0,count);
  AM_UI_COMPACT_K(g,0,actions?"Action":"Pattern",pos,1);
  colour(g,GREY);left_text(g,"DATA / Fader: browse",114,216,198,16,11);
 }
 if(message[0]){colour(g,AMBER);left_text(g,message,6,198,308,13,10);}
}

/* Resolve the current instrument independently of the editor's old Events owner.
 * Only copied tag-3 events enter the normal paired pad input service. */
static void roll_pattern_audition(unsigned pad){
 if(roll_pattern_index<0||pad>=16||(roll_editing&&roll.layer==PR_PADS))return;
 void*c=core_step_controller();uintptr_t vt=0;
 if(!c&&fallback_controller&&safe_word((uintptr_t)fallback_controller,&vt)&&vt==base+CONTROLLER_VPTR)c=fallback_controller;
 if(!c&&controller&&safe_word((uintptr_t)controller,&vt)&&vt==base+CONTROLLER_VPTR)c=controller;
 if(!c){say("Instrument input unavailable");return;}
 void*things=FIELD(c,0x248,void*),*program=things?FIELD(things,0xb8,void*):NULL;
 const char*key=program?FIELD(program,0xdc8,const char*):NULL;
 unsigned sound=roll.layer==PR_PADS?(unsigned)(browse_bank*16+(int)pad):(unsigned)roll.sound;
 unsigned resolved=sound;int assignment=pattern_host_clip?pt_arr_audition_target(pattern_host_clip,sound,key,&resolved):2;
 if(!key||!assignment||(assignment==2&&!pt_pattern_pad_matches((unsigned)roll_pattern_index,sound,key))){say("Pattern instrument unavailable");return;}
 if(assignment==3){
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
  int pitch=roll.layer==PR_TUNE?roll_pad_rows[pad]-60:60;roll_synth_release(pad);
  if(pitch>=0&&pitch<128&&am_synth_instance_preview_on&&am_synth_instance_preview_on(resolved,(unsigned)pitch,(unsigned)clamp((int)(roll_input_velocity*127.f+.5f),1,127),roll_synth_handle+pad)){roll_synth_slot[pad]=resolved;roll_synth_held|=1u<<pad;
   int number=pt_note_number((unsigned)roll_pattern_index,(int)sound);
   if(number>=0&&number<128){struct step_event e=FN(0x27e54d0,struct step_event(*)(unsigned,int64_t,int64_t,unsigned,unsigned,float))((unsigned)number,0,0,100,0,roll_input_velocity);event_choice_set(&e,0,pitch-60);roll_arrange_note(pad,&e);}
  }else say("Synth audition unavailable");
#else
  say("Synth audition unavailable in this build");
#endif
  return;
 }
 sound=resolved;
 int note=FN(0x157f800,int(*)(void*,int))(c,(int)sound);if(note<0||note>127)return;
 struct step_event e=FN(0x27e54d0,struct step_event(*)(unsigned,int64_t,int64_t,unsigned,unsigned,float))((unsigned)note,0,roll_editing?pr_grid_ticks(roll.grid):0,100,0,roll_input_velocity);
 if(roll.layer!=PR_PADS)event_choice_set(&e,roll.layer==PR_TUNE?0:15,roll.layer==PR_TUNE?roll_pad_rows[pad]-120:roll_pad_rows[pad]+1);
 if(roll_editing){if(roll_audition>=0)workflow_event_preview_stop(0);if(workflow_event_preview(program,&e,pad,roll.layer==PR_TUNE?1:8)==1)roll_audition=(int)pad;}
 else if(workflow_piano_input(program,&e,pad)){roll_input_held|=1u<<pad;roll_arrange_note(pad,&e);}
 else say("Pad input unavailable");
}
