/* UI owner facade of the existing editor. No native Events pointers enter
 * this host; all notes/routes/commits are values in the Pattern Store. */
#include "arrange_transport.h"
#pragma weak song_ui_arrange_transport_read
static void pattern_host_transport_clock(void){
 was_playing=0;play_tick=0;
 if(song_ui_arrange_playback&&song_ui_arrange_playback()){
  struct am_arrange_transport_view v;
  if(song_ui_arrange_transport_read&&song_ui_arrange_transport_read(&v)&&
     (v.flags&AM_ARRANGE_RUNNING)&&(v.flags&AM_ARRANGE_CLOCK_VALID)&&v.position>=0){was_playing=1;play_tick=v.position;}
  return; /* Never substitute a different native sequence while Arrange waits. */
 }
 was_playing=atomic_load(&clock_valid)&&atomic_load(&clock_running);
 play_tick=(int64_t)atomic_load(&clock_tick);if(play_tick<0){play_tick=0;was_playing=0;}
}
int step_pattern_open(uint64_t id,int64_t phase,void(*redraw)(void)){
 if(!ui_known){ui_thread=pthread_self();ui_known=1;}
 if(!on_ui()||atomic_load(&piano_active)||!redraw||phase<0)return 0;
 unsigned transport=step_native_transport_state();
 if(!(transport&2u)||(transport&5u))return 0;
 int index=pt_pattern_index(id);struct pt_entry entry;
 if(index<0||!pt_info((unsigned)index,&entry)||entry.count>PR_MAX_EVENTS||!roll_allocate())return 0;
 atomic_store(&roll_write_armed,0);roll_rows_held=roll_rows_used=roll_move_held=0;
 pr_reset_view(&roll);roll_actions=roll_editing=roll_action=roll_data_held=roll_data_moved=0;
 roll_erase_held=roll_erase_used=0;roll_row_confirm=-1;pattern_saved_bank=browse_bank;roll_pad_page=browse_bank=0;
 roll_patterns_state=0;roll_patterns_epoch=pt_epoch();roll_pattern_index=index;
 pattern_host_id=id;pattern_host_clip=pattern_split_result=0;roll_song_valid=0;pattern_separated=NULL;roll_rows_held=roll_rows_used=0;roll_pattern_serial=0;pattern_redraw=redraw;pattern_host=1;roll_owner=NULL;
 roll_host_owned_count=0;roll_host_remember(id);roll_clip_windowed=0;
 message[0]=0;pt_expect_epoch(roll_patterns_epoch);atomic_store(&piano_active,1);
 if(!roll_refresh(1)){roll_close();return 0;}
 roll_pattern_open_view(phase%entry.length);
 browse_bank=roll.layer==PR_PADS?roll.rows[roll.cursor_row]/16:roll.sound/16;
 if(!pt_pattern_assigned((unsigned)index))say("Unassigned instrument; editable draft only");
 else if(pt_link_seq((unsigned)index)>=0)say("Linked sequence: edits affect the source");
 else{struct pt_arrangement song;unsigned references=0;if(pt_arr_info(&song))for(unsigned i=0;i<song.clips;++i){struct pt_arr_clip clip;if(pt_arr_clip_at(i,&clip)&&!clip.audio&&clip.pattern==id)++references;}
  say(references>1?"Shared pattern: edits affect all its blocks":"Independent pattern");}
 return 1;
}
int step_pattern_light(unsigned pad,uint64_t *light){
 if(pad>=16||!light||!atomic_load(&pattern_lights_active))return 0;
 *light=atomic_load(&lights[pad]);return 1;
}
int step_pattern_bank(void){return (int)atomic_load(&pattern_lights_active)-1;}
int step_pattern_open_clip(uint64_t id,int64_t phase,void(*redraw)(void),void(*separated)(uint64_t)){
 struct pt_arr_clip clip;uint64_t receipt=pt_serial();
 if(!separated||!pt_arr_clip_by_id(id,&clip)||pt_serial()!=receipt)return 0;
 if(!step_pattern_open(clip.pattern,phase,redraw))return 0;
 if(pt_serial()!=receipt){roll_close();return 0;}
 int64_t period=roll.length,local=(phase-clip.offset)%period;if(local<0)local+=period;if(local>=clip.length)local=0;
 pattern_host_clip=id;pattern_separated=separated;roll_pattern_serial=0;
 if(!roll_refresh(1)){roll_close();return 0;}
 roll_pattern_open_view(local);browse_bank=roll.layer==PR_PADS?roll.rows[roll.cursor_row]/16:roll.sound/16;
 roll_song_valid=1;roll_song_start=clip.start;roll_song_length=clip.length;roll_song_offset=0;
 if(roll_clip_windowed){say("Block window: note edits make an independent pattern");}return 1;
}
static void pattern_separate_selection(int copy){
 if(!pattern_host||!pattern_host_clip||!pattern_separated){say("Open a Song block to separate events");return;}
 if(roll_editing||roll.pending_commit){say("Apply or cancel the note edit first");return;}
 if(!pr_selected(&roll)){say("Select notes, or hold B2 + pads for rows");return;}
 uint64_t result=0;
 if(!pt_arr_separate_clip(pattern_host_clip,pattern_host_id,roll_pattern_serial,roll.notes,roll.count,copy,&result)){say(pt_error());return;}
 /* Defer close until roll_button returns: its final repaint must still use
  * the external host callback, never a stale native Events surface. */
 pattern_split_result=result;
}
static int pattern_finish_separate(void){
 if(!pattern_split_result)return 0;
 uint64_t result=pattern_split_result;void(*done)(uint64_t)=pattern_separated;roll_close();if(done)done(result);return 1;
}
int step_pattern_active(void){return on_ui()&&pattern_host&&roll_refresh(0);}
void step_pattern_recorded(uint64_t clip){if(on_ui()&&pattern_host&&pattern_host_clip==clip&&roll_patterns_epoch==pt_epoch()){roll_host_accept_commit();roll_refresh(1);}}
int step_pattern_play_cursor(int64_t*out){
 if(!out||!step_pattern_active()||!roll_song_valid||roll.length<=0)return 0;
 /* The yellow cursor is pattern-local. A trimmed/repeated clip starts at
  * offset, so choose the first occurrence of that phase inside this clip. */
 int64_t phase=(roll.cursor_tick-roll_song_offset%roll.length+roll.length)%roll.length;
 if(phase>=roll_song_length)return 0;
 *out=roll_song_start+phase;return 1;
}
void step_pattern_close(void){if(on_ui()&&pattern_host)roll_close();}
int step_pattern_button(unsigned code,int down,int shifted){
 if(!step_pattern_active())return 1;
 shift=shifted;
 if(!down){roll_button_release(code,shifted);return 1;}
 if(code==BUTTON_PLAY){say("Use Play from Arrange");return 1;}
 if(roll_rows_held&&code!=0x0d)roll_rows_used=1;
 if(code==0x0e&&!shifted&&roll_rows_held&&pattern_host_clip&&!roll_editing&&!roll_actions&&!roll_row_pending()){pattern_separate_selection(0);if(!pattern_finish_separate())repaint();return 1;}
 if(code==0x00||(code==0x0c&&!shifted&&!roll_actions&&!roll_editing&&!roll_row_pending()&&(roll.layer==PR_PADS||(roll_pattern_melodic&&roll.layer==PR_TUNE)))){
  roll_close();return 1;
 }
 if(code==0x23&&roll.layer==PR_PADS){browse_bank=(browse_bank+(shifted?7:1))%8;repaint();return 1;}
 int handled=roll_button(code,shifted);
 if(handled==2&&code==BUTTON_RECORD)return 0; /* Host owns live recording. */
 if(pattern_finish_separate())return 1;
 if(pattern_host)repaint();
 return 1;
}
extern int phone_native_stop_held(void) __attribute__((weak));
int step_pattern_control(unsigned cc,unsigned value,int shifted){
 if(!step_pattern_active()||value>127)return 1;
 if(cc==0x64&&value!=64&&phone_native_stop_held&&phone_native_stop_held()&&!roll_editing&&!roll_actions){ /* Stop + DATA: start / end */
  int64_t grid=pr_grid_ticks(roll.grid);pr_cursor(&roll,value>64?0:(roll.length>grid?roll.length-grid:0),roll.cursor_row);repaint();return 1;}
 shift=shifted;roll_control(cc,value,shifted);return 1;
}
int step_pattern_pad_release(unsigned pad){
 if(on_ui()&&pattern_host&&atomic_load(&piano_active)&&pad<16)roll_pad_up(pad);
 return 1;
}
int step_pattern_pad(unsigned pad,int shifted){return step_pattern_pad_velocity(pad,shifted,100);}
int step_pattern_pad_velocity(unsigned pad,int shifted,unsigned velocity){
 if(step_pattern_active()&&pad<16){roll_input_velocity=clamp((int)velocity,1,127)/127.f;roll_pad(pad,shifted);repaint();}
 return 1;
}
int step_pattern_paint(void*g,int shifted){
 if(!step_pattern_active())return 0;
 shift=shifted;
 if(message[0]&&milliseconds()>=message_until)message[0]=0;
 {struct pt_entry e;if(!roll_editing&&!roll_actions&&roll_pattern_index>=0&&pt_info((unsigned)roll_pattern_index,&e)&&e.revision!=roll.revision)roll_refresh(1);} /* Seq block changed (native Undo) */
 /* The stock step tick does not run under this host: take the song clock here. */
 pattern_host_transport_clock();
 if(roll_show_transport())pr_follow(&roll,roll_transport_tick(),1); /* Follow while the song plays inside this block */
 roll_paint(g);return 1;
}
