#define main legacy_steps_main
#include "check_steps.c"
#undef main
#include "src/usb_drive_lights.h"
#include "src/seq_mutes.h"
static int native_roll_synth_fixture;
#ifndef PIANO_ROLL_PROOF_MAIN
int am_synth_archive_snapshot(struct am_synth_binding*out,uint64_t*revision,unsigned*mode){if(!native_roll_synth_fixture)return 0;memset(out,0,sizeof *out);snprintf(out->program_key,sizeof out->program_key,"%s",FIELD(program,0xdc8,const char*));out->carrier=127;out->seq_count=1;out->seq[0].instrument=33;out->seq[0].carrier=126;*revision=1;*mode=AM_SYNTH_ARCHIVE_KNOWN;return 1;}
#endif
static unsigned cursor_play_calls,cursor_seek_calls;static int64_t cursor_seek_time;
static void cursor_stopped_seek(void*p,int64_t tick){assert(p==engine);++cursor_seek_calls;cursor_seek_time=tick;}
void phone_native_play_continue(void){++cursor_play_calls;}
static void cursor_seek(void*engine,int64_t tick,unsigned quantize,unsigned publish){assert(engine==(void*)0x1234&&!quantize&&publish==1);++cursor_seek_calls;cursor_seek_time=tick;}
static void*roll_instrument(void *p,int pad){assert(p==program);return instruments[pad];}
static unsigned rendered_events;static int a01_y=-1,a02_y=-1,h16_y=-1;
static int names_separator,playback_end,shift_actions,shift_follow,bar_x;
static unsigned row_mute_marks,roll_sm_marks,grid_footer;
static unsigned current_row_highlights;static int current_row_y;
static int capture_edit_pixels;static uint32_t edit_pixels[240][320];
static void roll_draw_rect(void*g,int x,int y,int w,int h){
 (void)g;assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=240);
 if(draw_ink==0xff24221bu){assert(x==70&&w==240&&y>=70&&y+h<=190);++current_row_highlights;current_row_y=y;}
 if(capture_edit_pixels)for(int py=y;py<y+h;++py)for(int px=x;px<x+w;++px)edit_pixels[py][px]=draw_ink;
 if(x>=70&&x<310&&y>=57&&y<190&&h>2)++rendered_events;
 if(x==68&&y==70&&w==1&&h==120&&draw_ink==WHITE)names_separator=1;
 if(x==309&&y==189&&w==1&&h==5&&draw_ink==AMBER)playback_end=1;
 if(y==70&&w==1&&h==120&&(draw_ink==0xffa0a0a0u||draw_ink==0xff505050u)&&x>70&&bar_x<0)bar_x=x;
 fprintf(draw_file,"R %d %d %d %d %08x\n",x,y,w,h,draw_ink);
}
static void roll_draw_text(void*g,const uint64_t*s,int x,int y,int w,int h,int flags,int lines,float scale){
 const char*t=(const char*)(uintptr_t)*s;
 if(!strcmp(t,"M")){assert(x==56&&draw_ink==0xffff4747u);++row_mute_marks;}
 if(!strcmp(t,"SM")){assert(x==284&&draw_ink==0xffff4747u);++roll_sm_marks;}
 if(x==110&&y==225&&w==98&&!roll_editing&&!roll_actions
#ifdef MPC_PATTERN_TOOLS_TRIAL
    &&!roll_patterns_state
#endif
 ){assert(!strcmp(t,roll_grid_name())&&draw_ink==AMBER);++grid_footer;}
 if(!strncmp(t,"A01",3))a01_y=y;
 if(!strncmp(t,"A02",3))a02_y=y;
 if(!strncmp(t,"H16",3))h16_y=y;
 if(!strcmp(t,"Actions"))shift_actions=1;
 if(!strcmp(t,"Follow On"))shift_follow=1;
 draw_text(g,s,x,y,w,h,flags,lines,scale);
}
#ifndef PIANO_ROLL_PROOF_MAIN
#define PIANO_ROLL_PROOF_MAIN main
#endif
#include "check_roll_gestures.inc"
#include "check_roll_actions.inc"
int PIANO_ROLL_PROOF_MAIN(int argc,char**argv){
 assert(argc==3);struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};sigaction(SIGSEGV,&sa,NULL);sigaction(SIGILL,&sa,NULL);sigaction(SIGABRT,&sa,NULL);
 load_elf(argv[1],0x1800000000ULL);setup();phase="piano roll real native event tree and modifiers";
 unsigned char amber[192],native_rgb[12];usb_drive_amber_frame(amber);
 for(unsigned pad=0;pad<16;++pad){FN(0x23b0070,void(*)(void*,unsigned,unsigned,unsigned))(native_rgb,0x5c,0xffc247,pad);assert(!memcmp(native_rgb,amber+pad*12,12));}
 stub(0x286bbe0,roll_instrument);instruments[0]=instruments[1]=instruments[127]=instrument;
 struct step_event a=make_note(0,119,.7f),b=make_note(1,480,.8f);event_choice_set(&b,0,7);event_choice_set(&b,15,3);
 b.data[34]=37;b.data[36]=2;insert_note(&a);insert_note(&b);insert_note(&b);step_native_tick();
 for(unsigned i=0;i<16;++i)atomic_store(lights+i,UINT64_MAX);
 step_preview_pending=1;
 int native_grid=grid;grid=6;button(0x00,1);button(0x00,0);assert(roll.grid==2);grid=native_grid;assert(atomic_load(&piano_active)&&roll.count==3&&roll.row_count==3);
 assert(!step_preview_pending&&!step_preview_keys&&roll_entry_idle);
 for(unsigned i=0;i<16;++i){uint64_t led;assert(step_native_light(i,&led)&&led!=UINT64_MAX);}
 assert(atomic_load(lights)==pad_light(music_pad_rgb(0),ROLL_DIM));
 assert(roll.rows[0]==0&&roll.rows[1]==1&&roll.rows[2]==127);check_roll_actions();
 pr_select_all(&roll);int before=group_mute_calls;
 assert(pr_edit(&roll,120,0,120,0)&&pr_apply(&roll));assert(group_mute_calls==before+1);
 assert(roll_refresh(1)&&roll.count==3&&pr_selected(&roll)==3);
 for(unsigned i=0;i<roll.count;++i){assert(FIELD(&roll.notes[i].event,0x28,int64_t)==360);if(roll.notes[i].sound==1){assert(roll.notes[i].tune==7&&roll.notes[i].slice==3);assert(roll.notes[i].event.data[34]==37&&roll.notes[i].event.data[36]==2);}}
 /* Both history shortcuts reach stock; the roll does not implement a second history. */
 assert(roll_button(BUTTON_MINUS,1)==2&&roll_button(BUTTON_PLUS,1)==2);
 uint64_t record_ticket=atomic_load(&ticket);atomic_store(&ticket,record_ticket|T_STEPS|T_PIANO);unsigned record_light=99;
 assert(step_native_record_light(&record_light)&&!record_light);atomic_store(&ticket,record_ticket);
 /* Exercise the complete ownership path: repeated native downs require ups. */
 for(unsigned repeat=0;repeat<3;++repeat)for(unsigned c=0;c<4;++c){unsigned code=(unsigned[]){BUTTON_PLUS,BUTTON_MINUS,BUTTON_STOP,BUTTON_PLAY}[c];
  unsigned char event[16]={0};event[8]=(unsigned char)code;event[9]=1;
  uint64_t t=step_native_ticket()|T_SHIFT;
  int observed=code==BUTTON_PLAY?1:2;
  assert(step_native_button_at(event,t,milliseconds())==observed);
  assert(step_native_button_owns(code)&&!!atomic_load(&piano_forwarded_buttons[code])==(observed==2));
  event[9]=0;assert(step_native_button_at(event,0,milliseconds())==observed);
  assert(!atomic_load(&piano_forwarded_buttons[code]));
 }
 stub(0x211f960,cursor_seek);FIELD(sequence,0x480,int)=0;atomic_store(&clock_valid,1);atomic_store(&clock_running,0);atomic_store(&clock_recording,0);
 /* During Play Seq Record belongs to the native live recorder, not Write at
  * the stationary yellow cursor; punch-out keeps the same ownership. */
 assert(roll_button(BUTTON_RECORD,0)==2&&!atomic_load(&roll_write_armed)); /* Arm stopped too. */
 assert(roll_button(BUTTON_SAMPLE_RECORD,0)==1&&atomic_load(&roll_write_armed));
 assert(step_native_button_light(BUTTON_SAMPLE_RECORD,&record_light)&&record_light==2);
 assert(step_native_record_light(&record_light)&&!record_light);
 atomic_store(&clock_running,1);assert(roll_button(BUTTON_RECORD,0)==2&&!atomic_load(&roll_write_armed));
 assert(step_native_button_light(BUTTON_SAMPLE_RECORD,&record_light)&&!record_light);
 atomic_store(&clock_recording,1);assert(roll_button(BUTTON_RECORD,0)==2);
 assert(step_native_record_light(&record_light)&&record_light==2);
 atomic_store(&clock_running,0);atomic_store(&clock_recording,0);
 pr_cursor(&roll,480,roll.cursor_row);assert(roll_button(BUTTON_PLAY,1)==1&&cursor_play_state==1);
 static _Alignas(16) unsigned char piano_position[0x800];
 void *saved_position=FIELD(engine,0x790,void*);
 FIELD(engine,0x790,void*)=piano_position;
 stub(0x211d3a0,cursor_stopped_seek);

 cursor_play_observe(engine,1,0,0,0);assert(!cursor_seek_calls); /* wrong sequence cannot receive locate */
 cursor_play_observe(engine,0,0,0,0);assert(cursor_seek_calls==1&&cursor_seek_time==480&&cursor_play_state==2);
 cursor_play_tick();assert(!cursor_play_calls);

 /* Timer tick alone must not acknowledge a stopped seek. */
 cursor_play_observe(engine,0,480,0,0);
 cursor_play_tick();assert(!cursor_play_calls);

 FIELD(piano_position,0x130,int64_t)=480;
 cursor_play_observe(engine,0,480,0,0);
 cursor_play_tick();assert(cursor_play_calls==1&&!cursor_play_state);

 FIELD(engine,0x790,void*)=saved_position;
 pr_cursor(&roll,960,roll.cursor_row);assert(roll_button(BUTTON_PLAY,1)==1);cursor_play_observe((void*)0x1234,0,480,1,0);assert(cursor_seek_time==960);cursor_play_observe((void*)0x1234,0,960,1,0);cursor_play_tick();assert(cursor_play_calls==1&&!cursor_play_state);
 assert(roll_button(BUTTON_PLAY,1)==1);step_native_requested(BUTTON_STOP,1);cursor_play_observe((void*)0x1234,0,0,0,0);assert(!cursor_play_state);
 assert(roll_button(BUTTON_PLAY,0)==2); /* plain Play keeps the native start-from-zero path */
 puts("PASS Piano Roll yellow cursor: exact native locate, stopped start waits for clock acknowledgement, running seek, wrong sequence refused, Stop cancels, plain Play unchanged");
 roll_action=15;roll_action_run();assert(roll_editing&&roll.layer==PR_PADS);
 assert(roll_button(0x0c,0)==1&&!roll_editing); /* Pad-level length needs neither Orig Note nor chops. */
 assert(roll_button(0x0e,0)==1&&roll_editing); /* Selection exposes Edit directly on B3. */
 roll_button(0x0c,0);roll_button(0x0c,1);assert(roll.note_focus);
 roll_control(0x64,1,0);assert(roll.focused>=0);roll_button(0x0c,1);assert(!roll.note_focus);
 assert(!roll_layer_open(PR_TUNE,1)&&roll.layer==PR_PADS);
 assert(!roll_layer_open(PR_CHOP,1)&&roll.layer==PR_PADS); /* C flag alone is insufficient. */
 FIELD(instrument,0x22e8,void*)=layer;FIELD(instrument,0x22f0,void*)=layer+sizeof(layer);
 FIELD(layer,0x4a8,void*)=sample_data;FIELD(layer,0x4b0,void*)=sample_refs;FIELD(sample_refs,8,int)=1;
 FN(0xf535c0,void(*)(uint64_t*,const char*))((uint64_t*)(sample_data+0xa8),"Roll keys");
 assert(music_set_sample("Roll keys",MUSIC_ROOT,0)&&roll_layer_open(PR_TUNE,1));
 assert(music_set_sample("Roll keys",MUSIC_MODE,MUSIC_PIANO));
 assert(music_set_sample("Roll keys",MUSIC_TRANSPOSE,2));
 step_native_levels_state(1,1,3);roll_layout_update();
 assert(roll_pad_rows[0]==119&&roll_pad_rows[15]==134&&roll.row_count==22);
 pr_select_all(&roll);roll_edit_start();assert(roll_editing);
 assert(roll_control(0x14,127,0)&&roll.plan.added_count);int delta=roll_delta_row;
 struct step_event fader_plan=roll.plan.added[0];
 assert(roll_control(0x14,127,0)&&roll_delta_row==delta&&!memcmp(&fader_plan,roll.plan.added,sizeof(fader_plan)));
 int moved=event_choice_value(roll.plan.added,0)+120,visible_row=pr_row_index(&roll,moved);
 assert(visible_row>=roll.top&&visible_row<roll.top+roll.rows_visible);
 int64_t edit_span=roll.span;assert(roll_control(0x64,1,1)&&roll_editing&&roll.span<=edit_span);
 assert(roll_control(0x14,127,1)&&roll.row_height==38&&roll.plan.added_count);
 roll_button(0x0c,0);assert(!roll_editing);for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=0;
 unsigned auditions_before=audition_starts;roll_pad(0,0);
 assert(audition_starts==auditions_before+1&&event_choice_value(&audition_event,0)==-1&&event_pad(&audition_event)==1);
 step_native_pad_release(0,step_native_ticket());assert(roll_audition==-1);
 roll_palette();uint64_t actual;assert(step_native_light(8,&actual));
 int replace=0;uint64_t expected=music_pitch_light(roll_tune_lights,roll_pad_rows[8]-120,&replace);
 uint32_t bright_bits=(uint32_t)(expected>>32);float bright;memcpy(&bright,&bright_bits,4);
 assert(replace&&actual==pad_light((uint32_t)expected,bright));
 assert(music_set_sample("Roll keys",MUSIC_MODE,MUSIC_DEGREES));roll_layout_update();
 for(unsigned p=0;p<16;++p){int pitch=0;assert(music_layout_pad_pitch(roll_tune_lights,p,3,&pitch)&&roll_pad_rows[p]==pitch+120);}
 assert(music_set_sample("Roll keys",MUSIC_MODE,MUSIC_MONO)&&music_set_sample("Roll keys",MUSIC_TRANSPOSE,0));
 step_native_levels_state(0,0,0);roll_layout_update();
 assert(!roll_layer_open(PR_CHOP,1)&&roll.layer==PR_TUNE);
 FIELD(sample_data,0x130,void*)=slice_data;FIELD(slice_data,0x70,void*)=slice_objects;FIELD(slice_data,0x78,void*)=slice_objects+8;
 assert(music_set_sample("Roll keys",MUSIC_ROOT,-1));pr_view_layer(&roll,PR_PADS,1);
 assert(roll_layer_open(PR_TUNE,1)&&roll_reference_note==-1&&roll_refresh(1)&&roll.layer==PR_TUNE);
 assert(roll_pad_rows[3]==120);
 assert(roll_layer_open(PR_CHOP,1)&&roll.row_count==8);
 assert(music_set_sample("Roll keys",MUSIC_ROOT,0)&&roll_layer_open(PR_TUNE,1));
 pr_select_all(&roll);assert(pr_edit(&roll,0,2,0,0)&&pr_apply(&roll));assert(roll_refresh(1));
 for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].sound==1)assert(roll.notes[i].tune==9&&roll.notes[i].slice==3);
 assert(roll_layer_open(PR_CHOP,1));pr_select_all(&roll);assert(pr_edit(&roll,0,1,0,0)&&pr_apply(&roll));assert(roll_refresh(1));
 roll_palette();assert(step_native_light(8,&actual)&&!actual);
 roll_pad(3,0);assert(event_choice_value(&audition_event,15)==4&&event_pad(&audition_event)==1);roll_pad_up(3);
 for(unsigned i=0;i<roll.count;++i)if(roll.notes[i].sound==1)assert(roll.notes[i].tune==9&&roll.notes[i].slice==4);
 pr_view_layer(&roll,PR_PADS,0);pr_select_all(&roll);assert(pr_quantize(&roll,PR_SNAP_START));assert(roll_refresh(1));
 assert(pr_copy(&roll));pr_cursor(&roll,1920,0);assert(pr_paste(&roll));assert(roll_refresh(1)&&roll.count==6);
 assert(pr_delete(&roll,1));assert(roll_refresh(1)&&roll.count==3);
 draw_file=fopen(argv[2],"w");assert(draw_file);stub(0x102d5e0,draw_colour);stub(0x102e000,roll_draw_rect);
 stub(0x1082810,draw_font_make);stub(0x102dca0,draw_font_use);stub(0x1070d60,draw_font_end);stub(0x10817b0,roll_draw_text);
 assert(!music_piano_roll_colour());pr_cursor(&roll,480,0);roll_paint((void*)1);fclose(draw_file);draw_file=NULL;
 assert(current_row_highlights&&current_row_y==roll_y(roll.cursor_row));
 assert(rendered_events&&a01_y>a02_y&&a02_y>h16_y&&h16_y>=57);
 draw_file=fopen("/dev/null","w");assert(draw_file);
 /* Verify final pixels from the production painter, with an overlapping white
  * note drawn after the selection. Shrinking must expose the new right edge. */
 {struct piano_roll saved=roll;assert(pr_init(&roll,saved.ops));
  struct pr_note fixture[2]={0};fixture[0].event=make_note(0,480,.7f);fixture[0].sound=0;
  FIELD(&fixture[0].event,0x28,int64_t)=1920;
  fixture[1]=fixture[0];fixture[1].event.time=960;FIELD(&fixture[1].event,0x28,int64_t)=480;
  assert(pr_load(&roll,fixture,2,3840,1,NULL));roll.notes[0].selected=1;roll.notes[1].selected=0;
  roll.span=3840;roll.left=0;roll.row_height=24;roll.rows_visible=5;roll.cursor_tick=0;roll_editing=1;capture_edit_pixels=1;
  assert(pr_edit(&roll,0,0,-960,0));roll_paint((void*)1);
  int y=roll_y(pr_row_index(&roll,0))+2,mid=y+(roll.row_height-3)/2;
  assert(edit_pixels[mid][159]==0xff55efcdu); /* New shortened end, inside old fill. */
  assert(edit_pixels[mid][120]==0xff176c68u&&edit_pixels[mid][190]==0xff222d32u);
  assert(pr_edit(&roll,480,0,0,0));roll_paint((void*)1);
  assert(edit_pixels[mid][110]==0xff222d32u&&edit_pixels[mid][249]==0xff55efcdu);
  assert(edit_pixels[mid][145]==0xff176c68u); /* Above the unselected overlapping note. */
  assert(pr_edit(&roll,0,1,0,0));roll_paint((void*)1);
  int moved_y=roll_y(pr_row_index(&roll,1))+2+(roll.row_height-3)/2;
  assert(edit_pixels[moved_y][120]==0xff176c68u&&edit_pixels[mid][120]==0xff222d32u);
  assert(pr_edit(&roll,0,0,-1919,0));roll_paint((void*)1);
  y=roll_y(pr_row_index(&roll,0))+2;mid=y+(roll.row_height-3)/2;
  assert(edit_pixels[mid][101]==0xff55efcdu); /* One-tick note retains a visible end cap. */
  pr_cancel(&roll);roll_editing=0;roll_paint((void*)1);assert(edit_pixels[mid][190]==AMBER);
  fixture[0].event.time=480;FIELD(&fixture[0].event,0x28,int64_t)=480;
  fixture[1].event.time=240;FIELD(&fixture[1].event,0x28,int64_t)=1920;
  assert(pr_load(&roll,fixture,2,3840,2,NULL));pr_select_all(&roll);roll_editing=1;
  assert(pr_edit(&roll,480,0,0,0));roll_paint((void*)1);
  mid=roll_y(pr_row_index(&roll,0))+2+(roll.row_height-3)/2;
  assert(edit_pixels[mid][159]==0xff55efcdu); /* Later preview fill must not cover an earlier end cap. */
  roll_editing=0;
  capture_edit_pixels=0;pr_destroy(&roll);roll=saved;
  puts("PASS edit preview pixels: shortening, horizontal/pitch moves, overlapping notes, one-tick end caps and Cancel restore; destination above fills, dim source ghost");
 }
 /* Existing sequence state is visible; Mute changes only the cursor's pad. */
 FIELD(seq,0x480,int)=3;assert(music_sequence_pad_toggle(3,1)==1&&music_sequence_pad_toggle(9,0)==1);
 row_mute_marks=roll_sm_marks=0;roll_paint((void*)1);assert(row_mute_marks==1&&!roll_sm_marks);
 unsigned preserved_events=(unsigned)tree()->size;int native_edits=group_mute_calls;
 button(BUTTON_MUTE,1);button(BUTTON_MUTE,0);
 assert(music_sequence_pad_muted(3,0)&&music_sequence_pad_muted(3,1)&&music_sequence_pad_muted(9,0));
 assert(seq_mutes_current()==3&&seq_mutes_event_muted(&roll.notes[0].event));
 seq_mutes_playback_source(-2);seq_mutes_refresh(program,seq);assert(!seq_mutes_event_muted(&roll.notes[0].event));
 seq_mutes_playback_source(-1);seq_mutes_refresh(program,seq);assert(seq_mutes_event_muted(&roll.notes[0].event));
 row_mute_marks=roll_sm_marks=0;roll_paint((void*)1);assert(row_mute_marks==2&&!roll_sm_marks);
 fclose(draw_file);char muted_trace[1024];snprintf(muted_trace,sizeof(muted_trace),"%s.muted.txt",argv[2]);
 draw_file=fopen(muted_trace,"w");assert(draw_file);roll_paint((void*)1);fclose(draw_file);
 draw_file=fopen("/dev/null","w");assert(draw_file);
 button(BUTTON_MUTE,1);button(BUTTON_MUTE,0);assert(!music_sequence_pad_muted(3,0));
 FIELD(seq,0x480,int)=9;row_mute_marks=roll_sm_marks=0;roll_paint((void*)1);assert(row_mute_marks==1&&!roll_sm_marks);
 FIELD(seq,0x480,int)=3;assert(music_sequence_mutes_clear(3));
 row_mute_marks=roll_sm_marks=0;roll_paint((void*)1);assert(!row_mute_marks&&!roll_sm_marks);
 assert(tree()->size==preserved_events&&group_mute_calls==native_edits);
 /* Tune and Chop rows share the source pad's sequence mute, not note mutes. */
 for(int mode=PR_TUNE;mode<=PR_CHOP;++mode){
  assert(roll_layer_open(mode,1));button(BUTTON_MUTE,1);button(BUTTON_MUTE,0);
  assert(music_sequence_pad_muted(3,1)&&!music_sequence_pad_muted(3,0));
  row_mute_marks=roll_sm_marks=0;roll_paint((void*)1);assert(row_mute_marks>0&&!roll_sm_marks);
  button(BUTTON_MUTE,1);button(BUTTON_MUTE,0);assert(!music_sequence_pad_muted(3,1));
 }
 pr_view_layer(&roll,PR_PADS,0);pr_cursor(&roll,480,0);
 /* Every K2 grid value is drawn at the knob and leaves zoom/history alone. */
 for(unsigned value=0;value<11;++value){
  int64_t span=roll.span;assert(roll_control(0x11,(value*128+10)/11,0)&&roll.grid==(int)value);
  grid_footer=0;roll_paint((void*)1);assert(grid_footer==1&&roll.span==span&&group_mute_calls==native_edits);
 }
 FIELD(seq,0x480,int)=128;button(BUTTON_MUTE,1);button(BUTTON_MUTE,0);assert(!music_sequence_pad_muted(3,0));
 FIELD(seq,0x480,int)=3;
 shift=1;roll.follow=1;pr_zoom(&roll,1,9);roll_paint((void*)1);
 assert(names_separator&&playback_end&&shift_actions&&shift_follow);
 shift=0;roll.follow=0;pr_zoom(&roll,1,2);roll.left=0;bar_x=-1;roll_paint((void*)1);int before_bar=bar_x;
 roll.left=240;bar_x=-1;roll_paint((void*)1);assert(before_bar>=0&&bar_x<before_bar);
 pr_select_all(&roll);roll_edit_start();roll_delta_time=10;roll_edit_preview();struct step_event planned=roll.plan.added[0];
 int64_t preview_delta=roll_delta_length;assert(roll_control(0x64,1,1)&&roll_control(0x14,127,1));
 ++planned.time;assert(roll_editing&&roll.plan.added_count&&!memcmp(&planned,roll.plan.added,sizeof(planned))&&roll_delta_time==11&&roll_delta_length==preview_delta);
 roll_button(0x0c,0);assert(!roll_editing);roll_button(0x0d,1);assert(roll.follow&&!roll.range);roll_button(0x0d,1);assert(!roll.follow);
 fclose(draw_file);draw_file=NULL;
 /* Sample-style Shift zoom stays on the same axis; fader and DATA span a range. */
 pr_zoom(&roll,0,19);
 pr_zoom(&roll,1,3);int calls_before=group_mute_calls;int64_t old_span=roll.span;int old_height=roll.row_height;
 assert(roll_control(0x64,1,1)&&roll.span!=old_span&&roll.row_height==old_height);
 old_span=roll.span;assert(roll_control(0x14,127,1)&&roll.row_height!=old_height&&roll.span==old_span);
 assert(roll_control(0x11,127,0)&&roll.grid==10);
 pr_cursor(&roll,0,0);pr_range(&roll);assert(roll.range);
 assert(roll_control(0x14,127,0)&&roll.cursor_row==roll.row_count-1&&roll.anchor_row==0);
 assert(roll_control(0x64,1,0)&&roll.cursor_tick==1&&roll.anchor_tick==0);
 pr_range(&roll);assert(!roll.range&&group_mute_calls==calls_before);
 /* Exercise Stop + DATA through button ownership. */
 {
  unsigned char event[16]={0};
  event[8]=BUTTON_STOP;
  event[9]=1;

  assert(step_native_button_at(
      event,step_native_ticket(),milliseconds())==2);

  assert(atomic_load(
      &piano_forwarded_buttons[BUTTON_STOP]));

  pr_cursor(&roll,480,roll.cursor_row);

  assert(roll_control(0x64,127,0));
  assert(roll.cursor_tick==0);

  assert(roll_control(0x64,1,0));
  assert(roll.cursor_tick==roll.length-1);

  event[9]=0;

  assert(step_native_button_at(
      event,0,milliseconds())==2);

  assert(!atomic_load(
      &piano_forwarded_buttons[BUTTON_STOP]));

  pr_cursor(&roll,480,roll.cursor_row);

  puts("PASS Piano Roll Stop + DATA boundaries and paired release");
 }

 button(0x0c,1);button(0x0c,0);assert(!atomic_load(&piano_active)&&!steps);
 steps=want_steps=1;step_native_tick();
 for(unsigned i=0;i<16;++i)atomic_store(lights+i,UINT64_MAX);
 button(0x00,1);button(0x00,0);assert(atomic_load(&piano_active));
 for(unsigned i=0;i<16;++i){uint64_t led;assert(step_native_light(i,&led)&&led!=UINT64_MAX);}
 puts("PASS Events and Steps release preview and transfer all pad lights on Piano Roll entry");
 assert(roll.clip_count>0); /* Same-project sequence/view transitions retain copied notes. */
 check_roll_gestures(0);button(BUTTON_SAMPLE_RECORD,1);button(BUTTON_SAMPLE_RECORD,0);assert(atomic_load(&roll_write_armed));
 button(0x0c,1);button(0x0c,0);assert(!atomic_load(&piano_active)&&steps&&!atomic_load(&roll_write_armed));
 FN(0xf535c0,void(*)(void*,const char*))(program+0xdc8,"piano-synth-program");native_roll_synth_fixture=1;
 assert(roll_native_synth_pad(126)&&!roll_native_synth_pad(125));
 sound=126;roll_open();assert(roll.layer==PR_TUNE&&roll.sound==126);button(0x0c,1);button(0x0c,0);
 sound=127;roll_open();assert(atomic_load(&piano_active)&&roll.layer==PR_TUNE&&roll.sound==127&&roll_reference_note==60&&roll_melodic_entry&&roll_refresh(1)&&roll.layer==PR_TUNE);button(0x0c,1);button(0x0c,0);assert(!atomic_load(&piano_active)&&steps);native_roll_synth_fixture=0;
 puts("PASS common Step/Arrange Piano Roll view: shared default grid, Synth carrier opens chromatic note rows without a WAV/Orig Note, stable refresh and one Back to the owning screen");
 step_native_project_changed();step_native_tick();assert(!atomic_load(&piano_active)&&!roll.clip_count);
 char preferences[]="/tmp/am-roll-preferences-XXXXXX";assert(mkdtemp(preferences)&&music_lighting_preferences_open(preferences));
 assert(!music_piano_roll_colour()&&!music_set_piano_roll_colour(2));
 assert(music_set_piano_roll_colour(1)&&music_lighting_preferences_open(preferences)&&music_piano_roll_colour());
 assert(music_set_piano_roll_colour(0)&&music_lighting_preferences_open(preferences)&&!music_piano_roll_colour());
 puts("PASS Piano Roll ARM native adapter: actual event containers/factory and packed Tune/Chop, one command per group, duplicate preservation, cut/paste, stock Undo+Redo forwarding, Events+Steps entry/return, bottom-up monochrome rendering and project lifecycle (executor/GUI fixtures)");
 atomic_store(&clock_valid,1);atomic_store(&clock_running,0);atomic_store(&clock_recording,0);
 static _Alignas(16) unsigned char arrange_position[0x800];
 stub(0x211d3a0,cursor_stopped_seek);FIELD(engine,0x790,void*)=arrange_position;FIELD(arrange_position,0x248,int64_t)=0;
 assert(!step_native_arrange_continue(0,3840)&&!step_native_arrange_continue(3840,3840));
 assert(step_native_arrange_continue(960,3840));roll_close();assert(cursor_play_state==1);
 unsigned old_seek=cursor_seek_calls,old_play=cursor_play_calls;
 cursor_play_observe(engine,0,0,0,0);assert(cursor_seek_calls==old_seek);
 cursor_play_observe(engine,127,0,0,0);assert(cursor_seek_calls==old_seek+1&&cursor_seek_time==960);
 cursor_play_tick();assert(cursor_play_calls==old_play);
 FIELD(arrange_position,0x248,int64_t)=960;cursor_play_observe(engine,127,0,0,0);cursor_play_tick();assert(cursor_play_calls==old_play); /* Loop End is NOT a position acknowledgement */
 FIELD(arrange_position,0x130,int64_t)=960;cursor_play_observe(engine,127,960,0,0); /* actual stopped-position publication */
 step_native_tick();assert(cursor_play_calls==old_play+1&&!cursor_play_state);
 assert(step_native_arrange_continue(960,3840));step_native_requested(BUTTON_STOP,1);cursor_play_tick();assert(!cursor_play_state);
 assert(step_native_arrange_continue(960,3840));FIELD(arrange_position,0x130,int64_t)=0;
 cursor_play_observe(engine,127,0,0,0);assert(cursor_play_state==2);
 step_native_requested(BUTTON_STOP,1);FIELD(arrange_position,0x130,int64_t)=960;
 cursor_play_observe(engine,127,0,0,0);cursor_play_tick();assert(!cursor_play_state&&cursor_play_calls==old_play+1);
 assert(step_native_arrange_continue(960,3840));atomic_fetch_add(&cursor_play_generation,1);cursor_play_tick();assert(!cursor_play_state);
 assert(step_native_arrange_continue(960,3840));step_native_arrange_continue_cancel();assert(!cursor_play_state);
 puts("PASS Arrange Continue: native position-control entry instead of Loop End editing, actual stopped-position acknowledgement and false-end acknowledgement rejected, service-sequence-only offset, hidden Events, Stop/project/cancel invalidate request");
 return 0;
}
