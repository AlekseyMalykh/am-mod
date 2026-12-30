#define main original_steps_main
#include "check_steps.c"
#undef main
static void toggle_preview(unsigned expected){
 step_native_requested(0x31,1);step_native_requested(0x0c,1);
 assert(step_native_button_owns(0x0c)&&!(step_native_ticket()&T_SOUND_SELECT));
 button(0x0c,1);button(0x0c,1);
 step_native_requested(0x31,0);step_native_requested(0x0c,0);
 assert(step_native_button_owns(0x0c));button(0x0c,0);
 assert(music_step_preview()==expected&&!atomic_load(&owned_buttons[0x0c]));
}
int main(int argc,char**argv){
 assert(argc==2);load_elf(argv[1],0x1800000000ULL);setup();steps=want_steps=1;menu=0;follow=0;grid=2;cursor=0;step_native_tick();
 struct step_event a=FN(0x27e54d0,struct step_event(*)(unsigned,int64_t,int64_t,unsigned,unsigned,float))(36,240,240,100,0,.7f),b=a,c=a;
 b.data[32]=42;b.data[34]=100;c.data[32]=60;c.type|=0x200u;insert_note(&a);insert_note(&b);insert_note(&c);refresh_window(0);step_native_tick();
 const uint64_t before=tree()->size;hold(1);unsigned starts=audition_starts;
 step_native_requested(BUTTON_STOP,1);assert(step_native_step_audition_requested()&&step_native_button_owns(BUTTON_PLAY));
 button(BUTTON_PLAY,1);button(BUTTON_PLAY,0);assert(audition_starts==starts+2&&piano_preview_mask==3&&tree()->size==before);
 assert(piano_preview_notes[0].data[32]==36&&piano_preview_notes[1].data[32]==42);
 step_native_requested(BUTTON_STOP,0);assert(!step_native_step_audition_requested()&&!step_native_button_owns(BUTTON_PLAY));
 step_preview_off[0]=step_preview_off[1]=0;step_preview_service();assert(!piano_preview_mask);
 char dir[]="/tmp/step-preview-XXXXXX";assert(mkdtemp(dir)&&music_lighting_preferences_open(dir));toggle_preview(1);
 hold(0);step_preview_service();assert(!piano_preview_mask);starts=audition_starts;hold(1);step_preview_service();assert(audition_starts==starts+2&&piano_preview_mask==3&&tree()->size==before);
 toggle_preview(0);assert(!piano_preview_mask);hold(2);assert(!step_preview_pending);step_preview_release();
 // Production Events list (steps=0), the view used on the device.
 steps=want_steps=0;menu=0;FIELD(control,0x70,int64_t)=0;step_native_tick();assert(!step_native_button_owns(0x0c));toggle_preview(1);
 int64_t cursor_tick=0,cursor_length=0;uint64_t cursor_serial=0,previous_serial=0;
 assert(step_native_edit_progress(&cursor_tick,&cursor_length,&previous_serial)&&cursor_tick==0&&cursor_length==7680);
 unsigned char jog[16]={0};jog[8]=0x64;jog[9]=1;starts=audition_starts;
 assert(step_native_control(jog,step_native_ticket()));step_native_playback_context(things,0,0);
 assert(edit_tick==240&&audition_starts==starts+2&&piano_preview_mask==3&&tree()->size==before);
 assert(step_native_edit_progress(&cursor_tick,&cursor_length,&cursor_serial)&&cursor_tick==240&&cursor_serial!=previous_serial);
 toggle_preview(0);assert(!piano_preview_mask);step_native_requested(BUTTON_STOP,1);assert(step_native_button_owns(BUTTON_PLAY));starts=audition_starts;
 button(BUTTON_PLAY,1);button(BUTTON_PLAY,0);assert(audition_starts==starts+2&&piano_preview_mask==3);step_native_requested(BUTTON_STOP,0);step_preview_release();
 // Events / Length uses the same DATA wheel as the action list.
 assert(choose_exact(&a));menu=1;menu_index=0;event_control(1);assert(menu_index==1);
 clip_valid=0;operate();assert(menu==1);
 menu_index=3;operate();assert(menu==2);
 int edits=change_calls;event_control(64);assert(change_calls==edits);
 event_control(1);assert(change_calls==edits+1&&FIELD(&new_command,0x28,int64_t)==480);
 assert(choose_exact(&new_command));event_control(127);
 assert(change_calls==edits+2&&FIELD(&new_command,0x28,int64_t)==240&&tree()->size==before);
 menu=0;puts("PASS Events menu: empty paste stays open, Length DATA neutral and both directions");
 // A native Stop/reset without a navigation gesture must not move held strip.
 previous_serial=cursor_serial;assert(step_native_edit_progress(&cursor_tick,&cursor_length,&previous_serial));FIELD(control,0x70,int64_t)=0;step_native_tick();
 assert(step_native_edit_progress(&cursor_tick,&cursor_length,&cursor_serial)&&cursor_tick==0&&cursor_serial==previous_serial);
 steps=want_steps=1;step_native_tick();
 // Both time views wrap; Stop + DATA jumps without editing selected notes.
 int changes_before_navigation=change_calls;
 for(int view=0;view<2;++view){
  steps=want_steps=view;menu=0;follow=0;grid=2;
  FIELD(control,0x78,int64_t)=240;refresh_window(0);cursor=page=0;step_native_tick();
  event_control(127);assert(edit_tick==7440&&(!view||(cursor==31&&page==1)));
  event_control(1);assert(edit_tick==0&&(!view||(cursor==0&&page==0)));
  event_control(63);assert(edit_tick==7440);
  event_control(65);assert(edit_tick==0);
  for(int shifted=0;shifted<2;++shifted){
   step_native_requested(0x31,shifted);step_native_requested(BUTTON_STOP,1);
   event_control(1);assert(edit_tick==7440&&(!view||cursor==31));
   event_control(1);assert(edit_tick==7440);
   event_control(127);assert(edit_tick==0&&(!view||(cursor==0&&page==0)));
   event_control(127);assert(edit_tick==0);
   step_native_requested(BUTTON_STOP,0);step_native_requested(0x31,0);
  }
  assert(tree()->size==before&&change_calls==changes_before_navigation);
 }
 steps=want_steps=1;
 puts("PASS Steps/Events time wraps in both directions with large deltas; Stop+DATA left=start/right=last step, Shift cannot edit notes, page and cursor follow");
 atomic_store(&clock_running,1);assert(music_set_step_preview(1));hold(1);assert(!step_preview_pending);atomic_store(&clock_running,0);
 atomic_store(&clock_recording,1);step_preview_request();assert(!step_preview_pending);atomic_store(&clock_recording,0);
 step_preview_request();step_native_project_changed();step_preview_service();assert(!piano_preview_mask&&!step_preview_pending);
 char file[512];snprintf(file,sizeof file,"%s/.am-mod-step-preview",dir);assert(!unlink(file));assert(!rmdir(dir));
 puts("PASS Step preview: Stop+Play owned pair, same-step polyphony and native payload/velocity, muted excluded, no event/Undo edits, timed release, durable On/Off, stopped navigation, recording/project refusal");
 return 0;
}
