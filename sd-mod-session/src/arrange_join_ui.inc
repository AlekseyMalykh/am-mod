#include "arrange_audio_render_job.h"
#pragma weak pt_arr_join_many
#pragma weak am_arrange_audio_render_begin
#pragma weak am_arrange_audio_render_poll
#pragma weak am_arrange_audio_render_cancel
extern int rear_rendered_sample_can_assign(unsigned,uint64_t) __attribute__((weak));
extern int rear_rendered_sample_assign(const char*,unsigned,uint64_t) __attribute__((weak));
extern int rear_rendered_sample_poll(void) __attribute__((weak));
extern void rear_rendered_sample_cancel(void) __attribute__((weak));
static uint64_t arrange_join_ids[512],arrange_join_epoch,arrange_join_receipt;
static unsigned arrange_join_count,arrange_join_audio,arrange_render_mode,arrange_render_busy,arrange_render_percent,arrange_render_pad;
static int64_t arrange_render_from,arrange_render_to;
static void arrange_name_begin(int,uint64_t,const char*);
static void arrange_render_name_save(const char*);
static void arrange_render_finish(uint64_t id,const char*message){
 arrange_render_busy=0;arrange_menu=0;atomic_store(&arrange_audio_modal,0);
 if(id){
  struct pt_arr_clip clip;
  if(arrange_clip(id,&clip)){arrange_cursor=clip.start;arrange_row=arrange_track_index(clip.track);}
  arrange_selected=id;arrange_multi_count=arrange_range=0;pt_arr_mix_sync();
 }
 say(message);repaint(screen);
}
static void arrange_render_bounds(void){arrange_render_from=INT64_MAX;arrange_render_to=0;
 for(unsigned n=0;n<arrange_join_count;++n){struct pt_arr_clip c;if(arrange_clip(arrange_join_ids[n],&c)){if(c.start<arrange_render_from)arrange_render_from=c.start;if(c.start+c.length>arrange_render_to)arrange_render_to=c.start+c.length;}}
}
static int arrange_audio_group(void){
 if(arrange_multi_count<2||arrange_auto_item_count)return 0;
 uint64_t track=0;
 for(unsigned i=0;i<arrange_multi_count;++i){
  struct pt_arr_clip clip;
  if(!arrange_clip(arrange_multi[i],&clip)||!clip.audio||(track&&clip.track!=track))return 0;
  track=clip.track;
 }
 return 1;
}
static int arrange_join_member(uint64_t id){
 for(unsigned i=0;i<arrange_join_count;++i)if(arrange_join_ids[i]==id)return 1;
 return 0;
}
static int arrange_join_inline(void){
 return arrange_menu==20&&arrange_join_audio&&!arrange_render_mode;
}
static void arrange_join_open(void){
 arrange_join_count=0;arrange_render_mode=0;struct pt_arr_clip clip;
 if(arrange_multi_count>1){arrange_join_count=arrange_multi_count;memcpy(arrange_join_ids,arrange_multi,arrange_join_count*sizeof(uint64_t));}
 else {if(!arrange_target(&clip)){say("Select a block, then Combine");return;}arrange_join_ids[arrange_join_count++]=clip.id;
  struct pt_arrangement a;pt_arr_info(&a);uint64_t best=0;int64_t start=INT64_MAX;
  for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip next;if(pt_arr_clip_at(i,&next)&&next.id!=clip.id&&next.track==clip.track&&next.audio==clip.audio&&(clip.audio?next.start>=clip.start:next.start==clip.start+clip.length)&&(next.start<start||(next.start==start&&next.id<best))){best=next.id;start=next.start;}}
  if(best)arrange_join_ids[arrange_join_count++]=best;
 }
 if(arrange_join_count<2){say("No next block / select several blocks");return;}
 if(!arrange_clip(arrange_join_ids[0],&clip))return;
 arrange_join_audio=clip.audio;
 if(arrange_join_audio&&arrange_multi_count>1&&!arrange_audio_group()){
  say("Combine audio blocks on the same track");return;
 }
 arrange_join_epoch=pt_epoch();arrange_join_receipt=pt_serial();arrange_render_bounds();arrange_menu=20;
 say(arrange_join_audio?"Render selection at original timeline positions":"Join MIDI blocks / B3 confirms / one Undo");atomic_store(&arrange_audio_modal,20);
}
static void arrange_sample_open(unsigned mode){
 struct pt_arr_clip clip;if(!arrange_target(&clip)||!clip.audio){say("Select an audio block first");return;}
 if(arrange_play_state||(arrange_transport_state()&5u)){say("Stop playback before rendering audio");return;}
 arrange_join_ids[0]=clip.id;arrange_join_count=1;arrange_join_audio=1;arrange_render_mode=mode;arrange_join_epoch=pt_epoch();arrange_join_receipt=pt_serial();arrange_render_bounds();
 if(mode==1){arrange_name_begin(5,clip.id,"Audio block");}
 else {int bank=step_native_browser_bank(-1);arrange_render_pad=(bank>=0&&bank<8?(unsigned)bank:0)*16;arrange_menu=20;atomic_store(&arrange_audio_modal,20);say("K1 bank / K2 pad / DATA target / B3 render");}
}
static int arrange_render_start(const char*path){
 if(arrange_play_state||(arrange_transport_state()&5u)){say("Stop playback before rendering audio");return 0;}
 if(!am_arrange_audio_render_begin||!am_arrange_audio_render_begin(arrange_join_ids,arrange_join_count,arrange_join_epoch,arrange_join_receipt,arrange_render_mode,path)){say(am_arrange_audio_error?am_arrange_audio_error():"Audio render unavailable");return 0;}
 arrange_render_busy=1;arrange_render_percent=0;arrange_menu=20;atomic_store(&arrange_audio_modal,20);say("Rendering audio / B1 cancels");return 1;
}
static void arrange_render_name_save(const char*name){
 char path[1600];if(!startup_song_export_reserve||!startup_song_export_reserve(arrange_export_external,name,path,sizeof path)){say("Sample name or storage unavailable");return;}
 // The reservation is ours. Release its empty placeholder; the worker uses
 // O_EXCL and cannot overwrite any file which wins the name in between.
 if(unlink(path)){say("Cannot prepare sample destination");return;}
 if(arrange_render_start(path)){arrange_name_kind=0;atomic_store(&arrange_naming,0);}
}
static void arrange_render_tick(void){
 if(!arrange_render_busy||!am_arrange_audio_render_poll)return;
 if(arrange_render_busy==2){int result=rear_rendered_sample_poll?rear_rendered_sample_poll():-1;if(result==1)return;arrange_render_finish(0,result==2?"SAMPLE ON PAD / native Undo available":"WAV retained in ArrangeAudio cache / pad assignment failed");return;}
 uint64_t id=0;char path[1600];int result=am_arrange_audio_render_poll(&id,path,sizeof path,&arrange_render_percent);
 if(result==1){repaint(screen);return;}
 if(result<0){arrange_render_finish(0,am_arrange_audio_error?am_arrange_audio_error():"Audio render failed");return;}
 if(result==2){
  if(arrange_render_mode==0)arrange_render_finish(id,"COMBINED AUDIO / Shift-minus: Undo");
  else if(arrange_render_mode==1)arrange_render_finish(0,"SAMPLE SAVED / original block retained");
  else {int ok=rear_rendered_sample_assign&&rear_rendered_sample_assign(path,arrange_render_pad,arrange_join_epoch);if(ok){arrange_render_busy=2;say("Assigning sample to pad...");repaint(screen);}else arrange_render_finish(0,"WAV retained in ArrangeAudio cache / pad assignment failed");}
 }
}
static int arrange_render_control(unsigned cc,unsigned value){
 if(arrange_menu!=20)return 0;
 if(arrange_render_busy||arrange_render_mode!=2)return 1;
 if(cc==K1)arrange_render_pad=(value*8/128)*16+arrange_render_pad%16;
 else if(cc==0x11)arrange_render_pad=arrange_render_pad/16*16+value*16/128;
 else if(cc==DATA_ENCODER){int n=(int)arrange_render_pad+(value>64?(int)value-128:value==64?0:(int)value);arrange_render_pad=(unsigned)(n<0?0:n>127?127:n);}
 repaint(screen);return 1;
}
static int arrange_join_button(unsigned code){
 if(arrange_menu!=20)return 0;
 if(arrange_render_busy){if(code==B1||code==0x51){if(arrange_render_busy==2&&rear_rendered_sample_cancel)rear_rendered_sample_cancel();else if(am_arrange_audio_render_cancel)am_arrange_audio_render_cancel();}repaint(screen);return 1;}
 if(code==B1){arrange_menu=0;atomic_store(&arrange_audio_modal,0);say("Audio operation cancelled");}
 else if(code==B3){
  if(arrange_render_mode==2&&(!rear_rendered_sample_can_assign||!rear_rendered_sample_can_assign(arrange_render_pad,arrange_join_epoch))){say("Choose an empty pad / recorder must be idle");return 1;}
  if(arrange_join_audio&&am_arrange_audio_render_begin){arrange_render_start(NULL);return 1;}
  uint64_t id=0;if(!pt_arr_join_many||!pt_arr_join_many(arrange_join_ids,arrange_join_count,arrange_join_epoch,arrange_join_receipt,&id)){say(pt_error()[0]?pt_error():"Join unavailable");return 1;}
  arrange_render_finish(id,"JOINED / Shift-minus: Undo");
 }
 repaint(screen);return 1;
}
static void arrange_join_paint(void*g){
 colour(g,0xff111820u);rect(g,0,0,320,240);colour(g,0xffffffffu);AM_UI_NATIVE_BUTTONS(g);text(g,"Cancel",0,4,106,25,13);text(g,"",107,4,106,25,13);text(g,arrange_render_busy?"Rendering":arrange_render_mode==2?"To pad":"Combine",214,4,106,25,13);
 char line[96];snprintf(line,sizeof line,arrange_render_mode==2?"Audio to pad %c%02u":"%u selected audio/MIDI blocks",arrange_render_mode==2?'A'+arrange_render_pad/16:arrange_join_count,arrange_render_pad%16+1);text(g,line,8,52,304,28,18);
 if(arrange_render_busy){if(arrange_render_busy==2)snprintf(line,sizeof line,"Assigning sample to native pad...");else snprintf(line,sizeof line,"Rendering %u%% / B1 Cancel",arrange_render_percent);text(g,line,8,94,304,22,14);colour(g,0xff344657u);rect(g,10,128,300,12);colour(g,0xffffc247u);rect(g,10,128,(int)arrange_render_percent*3,12);colour(g,0xffffffffu);}
 else {char first[24],last[24];arrange_bbt(arrange_render_from,first,sizeof first);arrange_bbt(arrange_render_to,last,sizeof last);snprintf(line,sizeof line,"Timeline %s to %s",first,last);text(g,line,8,94,304,22,13);
 text(g,arrange_render_mode==2?"K1 bank / K2 pad / DATA chooses target":arrange_join_audio?"New WAV / positions, gaps and overlaps":"Adjacent MIDI blocks on one track",8,120,304,22,12);}
 text(g,arrange_join_audio?"Fades, crossfades and source edits retained":"One Undo / source patterns unchanged",8,153,304,22,12);text(g,arrange_render_mode?"Original timeline block stays unchanged":"One Undo restores original blocks",8,185,304,22,12);
 colour(g,0xffffc247u);text(g,toast_until>now_ms()?toast:"B3 Confirm / B1 Cancel",8,218,304,18,11);
}
