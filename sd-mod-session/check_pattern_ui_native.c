/* QEMU user-mode has no process_vm_readv. Emulate only fixture-owned reads;
 * invalid/native Events pointers remain unreadable. Production uses the syscall. */
#define _GNU_SOURCE
#include <sys/uio.h>
#include <unistd.h>
#include <errno.h>
static ssize_t pattern_fixture_readv(pid_t,const struct iovec*,unsigned long,const struct iovec*,unsigned long,unsigned long);
#define process_vm_readv pattern_fixture_readv
#define PIANO_ROLL_PROOF_MAIN pattern_legacy_roll_main
#include "check_piano_roll_native.c"
#undef PIANO_ROLL_PROOF_MAIN
#undef process_vm_readv
static ssize_t pattern_fixture_readv(pid_t pid,const struct iovec*local,unsigned long lc,const struct iovec*remote,unsigned long rc,unsigned long flags){
 if(pid!=getpid()||lc!=1||rc!=1||flags||local[0].iov_len!=8||remote[0].iov_len!=8){errno=EFAULT;return -1;}
 uintptr_t address=(uintptr_t)remote[0].iov_base;
 const struct {const void*p;size_t n;} areas[]={{control,sizeof control},{things,sizeof things},{program,sizeof program},{seq,sizeof seq},{(void*)(base+0x71e3dc8),8},{FIELD(program,0xdc8,const char*),128}};
 for(unsigned i=0;i<sizeof areas/sizeof areas[0];++i)if(address>=(uintptr_t)areas[i].p&&address-(uintptr_t)areas[i].p<=areas[i].n-8){memcpy(local[0].iov_base,(const void*)address,8);return 8;}
 errno=EFAULT;return -1;
}

static int synth_view_bound,sample_context_available;
static unsigned test_arrange_playing,test_arrange_clock_valid;static int64_t test_arrange_tick;
int song_ui_arrange_playback(void){return (int)test_arrange_playing;}
int song_ui_arrange_transport_read(struct am_arrange_transport_view*v){
 if(!test_arrange_clock_valid)return 0;
 memset(v,0,sizeof *v);v->flags=AM_ARRANGE_RUNNING|AM_ARRANGE_CLOCK_VALID;v->position=test_arrange_tick;return 1;
}
static unsigned capture_phase,capture_ons,capture_offs;static struct step_event capture_note;
unsigned song_ui_arrange_midi_status(unsigned*count){if(count)*count=0;return capture_phase;}
int song_ui_arrange_midi_input(unsigned key,const struct step_event*note){assert(key<16);if(note){assert(capture_phase==2);capture_note=*note;++capture_ons;}else ++capture_offs;return 1;}
void *note_native_context(void){return sample_context_available?things:NULL;}
int am_synth_archive_snapshot(struct am_synth_binding*out,uint64_t*revision,unsigned*mode){
 if(native_roll_synth_fixture){memset(out,0,sizeof *out);snprintf(out->program_key,sizeof out->program_key,"%s",FIELD(program,0xdc8,const char*));out->carrier=127;*revision=1;*mode=AM_SYNTH_ARCHIVE_KNOWN;return 1;}
 if(!synth_view_bound)return 0;
 memset(out,0,sizeof *out);strcpy(out->program_key,"synth-ui");out->carrier=127;*revision=1;*mode=AM_SYNTH_ARCHIVE_KNOWN;return 1;
}
int mixer_phone_pad_output(unsigned pad){return pad<16?1:2;}
static char*saved_patterns;static size_t saved_size;
static _Alignas(8) char saved_wrapper[4][16],saved_archive[0x158],saved_frame[0x38],saved_members[48];
static void patterns_write(void*p,const char*key,const void*text){(void)p;assert(!strcmp(key,"amPatternsV1"));
 const char*bytes=FIELD(text,0,const char*);saved_size=FIELD(text,8,size_t);free(saved_patterns);saved_patterns=malloc(saved_size+1);assert(saved_patterns);memcpy(saved_patterns,bytes,saved_size);saved_patterns[saved_size]=0;
}
static void patterns_original(void*p,void*a){(void)p;(void)a;}
static int patterns_read(void*p,void*a){(void)a;pt_archive_load(p,saved_wrapper,patterns_original);return 1;}
static unsigned host_redraws;
static uint64_t separated_clip;
static void host_separated(uint64_t id){assert(!pattern_host&&!atomic_load(&piano_active));separated_clip=id;++host_redraws;}
extern int check_arrangement_native_choices(uintptr_t);
static void host_redraw(void){++host_redraws;}
static void host_press(unsigned code,int shifted){assert(step_pattern_button(code,1,shifted));assert(step_pattern_button(code,0,shifted));}
static void host_action(int action){host_press(0x0e,1);int rows[ROLL_MENU_CAPACITY],n;unsigned group=0;for(unsigned g=0;g<5;++g)for(unsigned i=roll_action_group_from[g];i<roll_action_group_from[g+1];++i)if(roll_action_order[i]==action)group=g;
 if(!(roll_action_groups_open&(1u<<group))){n=roll_action_rows(rows);int pos=-1;for(int i=0;i<n;++i)if(rows[i]==-1-(int)group)pos=i;assert(pos>=0);int delta=pos-roll_action_pick;assert(step_pattern_control(0x64,(unsigned)delta&127,0));host_press(0x0e,0);}
 n=roll_action_rows(rows);int pos=-1;for(int i=0;i<n;++i)if(rows[i]==action)pos=i;assert(pos>=0);int delta=pos-roll_action_pick;assert(step_pattern_control(0x64,(unsigned)delta&127,0));host_press(0x0e,0);}
int main(int argc,char**argv){
 assert(pattern_legacy_roll_main(argc,argv)==0);pt_init(base);assert(check_arrangement_native_choices(base));
 FN(0xf535c0,void(*)(void*,const char*))(program+0xdc8,"pattern-ui-program");
 step_native_tick();roll_open();assert(atomic_load(&piano_active));
 unsigned count=roll.count;assert(count);struct step_event source[PR_MAX_EVENTS];for(unsigned i=0;i<count;++i)source[i]=roll.notes[i].event;
 draw_file=fopen(argv[2],"w");assert(draw_file);
 roll_action=18;roll_action_run();assert(roll_patterns_state==1);
 roll_patterns_button(0x0d,0);assert(roll_patterns_state==2);roll_patterns_action=0;roll_patterns_button(0x0e,0);
 assert(pt_count()>0&&roll_patterns_state==1&&roll.count==count);
 /* Sequence -> Pattern derives identical C/L labels and button lights from
  * the packed native payload; source bytes and row identity stay intact. */
 for(unsigned index=0;index<pt_count();++index){struct pr_note copied[PR_MAX_EVENTS];int n=pt_notes(index,copied,PR_MAX_EVENTS,NULL);assert(n>=0);
  for(int j=0;j<n;++j)assert(copied[j].flags==event_categories(&copied[j].event));}
roll_patterns_paint((void*)1);
 roll_patterns_button(0x0d,0);assert(roll_patterns_state==2);
 roll_patterns_control(0x14,127,0);assert(roll_patterns_action==0);roll_patterns_control(0x14,0,0);assert(roll_patterns_action==7);
 roll_patterns_control(0x10,0,0);assert(roll_patterns_action==0);roll_patterns_button(0x0d,0);
 roll_patterns_control(0x14,127,0);assert(roll_patterns_pick==0);roll_patterns_control(0x14,0,0);assert(roll_patterns_pick==(int)pt_count()-1);
 unsigned original_count=pt_count();roll_patterns_button(0x0d,0);roll_patterns_action=5;roll_patterns_button(0x0e,0);
 assert(pt_count()==original_count+1);unsigned variation=(unsigned)roll_patterns_pick;
 roll_patterns_button(0x0e,0);assert(roll_pattern_index==(int)variation&&!roll_patterns_state);pr_select_all(&roll);
 assert(pr_edit(&roll,0,0,120,-5)&&pr_apply(&roll));assert(roll_refresh(1));
 assert(roll_layer_open(PR_TUNE,roll.notes[0].sound));pr_select_all(&roll);int previous_tune=roll.notes[0].tune;
 assert(roll_control(0x14,0,0));int bottom_row=roll.cursor_row;assert(roll_control(0x14,127,0)&&roll.cursor_row>=bottom_row); // Pitch increases upward on screen.
 assert(pr_edit(&roll,0,1,0,0)&&pr_apply(&roll)&&roll_refresh(1));assert(roll.notes[0].tune==previous_tune+1);
 assert(roll_layer_open(PR_PADS,roll.notes[0].sound));
 assert(tree()->size==count);unsigned ordinal=0;for(void*n=tree()->left;n!=&tree()->colour;n=FN(0xb51738,void*(*)(void*))(n))assert(!memcmp((char*)n+0x20,source+ordinal++,sizeof(struct step_event)));
 roll_paint((void*)1);
 assert(roll_button(BUTTON_MINUS,1)==1&&roll_refresh(1));assert(roll_button(BUTTON_PLUS,1)==1&&roll_refresh(1));
 roll_button(BUTTON_SAMPLE_RECORD,0);assert(atomic_load(&roll_write_armed));
 roll_button(0x0c,0);assert(roll_pattern_index<0&&roll_patterns_state==1&&!atomic_load(&roll_write_armed));
 roll_patterns_button(0x0d,0);roll_patterns_action=4;roll_patterns_button(0x0e,0);assert(roll_patterns_state==3);
 roll_patterns_control(0x11,64,0);assert(roll_patterns_end>roll_patterns_begin);roll_patterns_paint((void*)1);roll_patterns_button(0x0e,0);assert(pt_count()==original_count+2);
 roll_patterns_button(0x0d,0);roll_patterns_action=7;roll_patterns_button(0x0e,0);assert(!roll_patterns_state&&roll_pattern_index<0&&roll.clip_count);
 assert(tree()->size==count&&roll.count==count);
 roll_patterns_open();roll_patterns_button(0x0d,0);roll_patterns_action=3;roll_patterns_button(0x0e,0);assert(pt_count()==original_count+3);
 roll_patterns_button(0x0e,0);assert(roll_pattern_index>=0&&!roll.count);roll_action=12;roll_action_run();assert(roll_refresh(1)&&roll.count==1&&tree()->size==count);roll_paint((void*)1);
 step_native_project_changed();step_native_tick();assert(!atomic_load(&piano_active)&&!roll_patterns_state&&roll_pattern_index<0);
 unsigned entries=pt_count();struct pr_note packed_before[PR_MAX_EVENTS],packed_after[PR_MAX_EVENTS];int packed_count=pt_notes(variation,packed_before,PR_MAX_EVENTS,NULL);assert(packed_count>0);
 stub(0x1d27d90,patterns_write);pt_archive_save(NULL,NULL,patterns_original);assert(saved_size);
 for(unsigned i=0;i<4;++i)FIELD(saved_wrapper[i],8,void*)=i==3?saved_archive:saved_wrapper[i+1];
 FIELD(saved_archive,0x150,uintptr_t)=(uintptr_t)(saved_frame+0x38);FIELD(saved_frame,0x30,unsigned)=1;FIELD(saved_frame,0,void*)=saved_members;FIELD(saved_frame,8,void*)=saved_members+48;
 FIELD(saved_members,0,uint32_t)=12;FIELD(saved_members,8,const char*)="amPatternsV1";FIELD(saved_members,22,unsigned short)=1u<<10;
 FIELD(saved_members+24,0,uint32_t)=(uint32_t)saved_size;FIELD(saved_members+24,8,const char*)=saved_patterns;FIELD(saved_members+24,22,unsigned short)=1u<<10;
 pt_reset();assert(!pt_count());assert(pt_archive_read(NULL,NULL,patterns_read));assert(pt_count()==entries&&pt_notes(variation,packed_after,PR_MAX_EVENTS,NULL)==packed_count);
 for(int i=0;i<packed_count;++i)assert(packed_before[i].tune==packed_after[i].tune&&packed_before[i].slice==packed_after[i].slice&&!memcmp(&packed_before[i].event,&packed_after[i].event,sizeof(struct step_event)));
 fclose(draw_file);char host_path[1024];snprintf(host_path,sizeof host_path,"%s-host",argv[2]);draw_file=fopen(host_path,"w");assert(draw_file);
 phase="same Piano Roll with poisoned native Events pointers";
 void*old_root=root,*old_controller=controller,*old_sequence=sequence,*old_list=event_list;
 root=controller=sequence=event_list=(void*)1;showing=0;
 int old_bank=browse_bank;browse_bank=5;
 atomic_store(&clock_valid,1);atomic_store(&clock_running,0);atomic_store(&clock_recording,0);
 struct pt_entry host_entry;assert(pt_info(variation,&host_entry));
 assert(step_pattern_open(host_entry.id,240,host_redraw)&&step_pattern_active()&&roll.cursor_tick==240);
 int host_sound=roll.notes[0].sound;assert(browse_bank==roll.rows[roll.cursor_row]/16);
 while(browse_bank!=host_sound/16)host_press(0x23,0);
 assert(step_pattern_pad((unsigned)host_sound%16,0)&&roll.rows[roll.cursor_row]==host_sound&&!roll_input_held&&roll_audition<0);
 /* The host resolves only a validated instrument controller, never its poisoned Events owner. */
 void*previous_fallback=fallback_controller;fallback_controller=control;
 unsigned heard=audition_starts,stopped=audition_stops;unsigned before_audition_count=roll.count;
 assert(step_pattern_pad_velocity((unsigned)host_sound%16,0,83)&&audition_starts==heard+1&&roll_input_held);
 assert(fabsf(FIELD(&audition_event,0x10,float)-83.f/127.f)<.0001f&&roll.count==before_audition_count);
 assert(step_pattern_pad_release((unsigned)host_sound%16)&&audition_stops==stopped+1&&!roll_input_held);
 capture_phase=2;atomic_store(&roll_write_armed,1);unsigned record_count=roll.count;
 assert(step_pattern_pad_velocity((unsigned)host_sound%16,0,83)&&capture_ons==1&&roll_arrange_held&&roll.count==record_count);
 assert(!memcmp(&capture_note,&audition_event,sizeof capture_note));capture_phase=0;
 assert(step_pattern_pad_release((unsigned)host_sound%16)&&capture_offs==1&&!roll_arrange_held);atomic_store(&roll_write_armed,0);
 puts("PASS Arrange Piano Roll physical audition routes accepted events to live recorder while Write is armed, no cursor insertion, exact velocity/native payload, paired release after punch-out");
 uint64_t muted_rows[2];uint64_t before_row_mute=pt_serial();host_press(BUTTON_MUTE,0);
 assert(pt_serial()>before_row_mute&&roll_sequence_mutes(muted_rows)&&((muted_rows[host_sound/64]>>(host_sound%64))&1));
 assert(roll.count==before_audition_count);host_press(BUTTON_MUTE,0);assert(!roll_sequence_mutes(muted_rows));
 assert(step_pattern_pad((unsigned)host_sound%16,0)&&roll_input_held);step_pattern_close();assert(!roll_input_held);
 assert(step_pattern_open(host_entry.id,240,host_redraw));fallback_controller=previous_fallback;
 host_press(0x6f,0);assert(!roll_data_held); /* both physical DATA edges reach the host */
 for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=0;
 unsigned highlights_before=current_row_highlights;assert(!step_native_tick()&&step_pattern_active());assert(step_pattern_paint((void*)1,0)&&current_row_highlights==highlights_before+1&&current_row_y==roll_y(roll.cursor_row));
 uint64_t host_light=0;assert(!step_native_ticket()&&step_pattern_light((unsigned)host_sound%16,&host_light)&&host_light==atomic_load(&lights[host_sound%16]));
 assert(!step_pattern_light(16,&host_light)&&!step_pattern_light(0,NULL));
 host_press(BUTTON_LEVELS,0);assert(roll.layer==PR_TUNE);assert(step_pattern_paint((void*)1,0));
 struct pr_note host_before[PR_MAX_EVENTS],host_after[PR_MAX_EVENTS];int host_count=pt_notes(variation,host_before,PR_MAX_EVENTS,NULL);assert(host_count>0);
 check_roll_actions();
 host_action(4);assert(pr_selected(&roll)==(unsigned)host_count);host_press(0x0e,0);assert(roll_editing);
 assert(step_pattern_control(0x64,1,0)&&step_pattern_control(0x11,65,0)&&step_pattern_control(0x12,65,0));
 assert(step_pattern_paint((void*)1,0));host_press(0x0e,0);
 assert(pt_notes(variation,host_after,PR_MAX_EVENTS,NULL)==host_count);
 for(int i=0;i<host_count;++i){assert(host_after[i].event.time==host_before[i].event.time+pr_grid_ticks(roll.grid));assert(host_after[i].tune==host_before[i].tune+1);}
 host_press(BUTTON_MINUS,1);assert(pt_notes(variation,host_after,PR_MAX_EVENTS,NULL)==host_count);assert(!memcmp(&host_after[0].event,&host_before[0].event,sizeof(struct step_event)));host_press(BUTTON_PLUS,1);
 host_action(12);assert(roll.count==(unsigned)host_count+1);assert(step_pattern_paint((void*)1,0));
 assert(!roll_action_available(18));roll_action=18;roll_action_run();assert(!roll_patterns_state&&step_pattern_active());
 host_press(BUTTON_PLAY,0);host_press(BUTTON_SAMPLE_RECORD,0);assert(atomic_load(&roll_write_armed));assert(!step_pattern_button(BUTTON_RECORD,1,0)&&!atomic_load(&roll_write_armed));assert(step_pattern_button(BUTTON_RECORD,0,0)&&step_pattern_active());
 host_press(0x0c,0);assert(roll.layer==PR_PADS);host_press(0x0c,0);assert(!step_pattern_active()&&host_redraws&&browse_bank==5&&!step_pattern_light(0,&host_light)&&!atomic_load(&roll_write_armed));
 assert(step_pattern_open(host_entry.id,0,host_redraw));assert(variation>0&&pt_remove(0));assert(step_pattern_active()&&roll_pattern_index==(int)variation-1);
 host_press(BUTTON_MINUS,1);assert(step_pattern_active()&&roll_pattern_index==(int)variation);
 pt_reset();assert(!step_pattern_active()&&!pattern_host);
 FILE*previous_trace=draw_file;char fresh_path[1024];snprintf(fresh_path,sizeof fresh_path,"%s-new-pattern",argv[2]);draw_file=fopen(fresh_path,"w");assert(draw_file);
 pt_expect_epoch(pt_epoch());uint64_t fresh_clip=0;assert(pt_arr_new_pattern(0,0,0,3840,&fresh_clip));
 struct pt_arr_clip fresh_block;assert(pt_arr_clip_at(0,&fresh_block)&&step_pattern_open(fresh_block.pattern,0,host_redraw));
 assert(!roll.count&&!pt_pattern_assigned(0)&&!strcmp(message,"Unassigned instrument; editable draft only"));
 check_roll_gestures(1);
 assert(step_pattern_paint((void*)1,0));host_press(0x0e,0);assert(roll.count==1);
 assert(step_pattern_paint((void*)1,0));host_press(BUTTON_LEVELS,0);assert(roll.layer==PR_TUNE);
 assert(step_pattern_control(0x64,1,0));for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=0;
 host_press(0x0e,0);assert(roll.count==2);host_press(BUTTON_MINUS,1);assert(roll.count==1);host_press(BUTTON_PLUS,1);assert(roll.count==2);
 assert(step_pattern_paint((void*)1,0));
 host_press(0x0c,0);host_press(0x0c,0);assert(!step_pattern_active());pt_reset();
 puts("PASS direct unassigned pattern: actual reused Piano Roll with poisoned Events pointers, B3 New manual Pad/Tune insertion and Undo/Redo; no native source/instrument pointer needed");
 fclose(draw_file);draw_file=previous_trace;
 FILE*saved_trace=draw_file;char separate_path[1024];snprintf(separate_path,sizeof separate_path,"%s-separate",argv[2]);draw_file=fopen(separate_path,"w");assert(draw_file);
 pt_expect_epoch(pt_epoch());int identity[128],direct[128];for(int i=0;i<128;++i){identity[i]=i;direct[i]=0;}
 struct pr_note row_notes[4]={0};
 for(unsigned i=0;i<4;++i){row_notes[i].sound=i<2?0:(int)i-1;row_notes[i].selected=1;row_notes[i].event=FN(0x27e54d0,struct step_event(*)(unsigned,int64_t,int64_t,unsigned,unsigned,float))((unsigned)row_notes[i].sound,(int64_t)i*960,10000,100,0,.8f);}
 FN(0x27e4400,void(*)(void*,int,int,int))(row_notes[1].event.data+4,0,0,4);
 assert(pt_capture(row_notes,4,7680,1,"row-ui",identity,direct,2)&&pt_count()==1);
 uint64_t row_id=0,block_id=0,other_row=0,other_block=0;assert(pt_arr_add_track("Song",&row_id)&&pt_arr_add_clip(row_id,0,0,15360,&block_id));
 assert(pt_arr_add_track("Other",&other_row)&&pt_arr_copy(block_id,other_row,0,&other_block));struct pt_entry row_source;assert(pt_info(0,&row_source));
 assert(step_pattern_open_clip(block_id,0,host_redraw,host_separated));
 host_press(0x0d,0);assert(roll.range);host_press(0x0d,0);assert(!roll.range);
 assert(step_pattern_button(0x0d,1,0)&&roll_rows_held);assert(step_pattern_pad(0,0)&&pr_selected(&roll)==4);
 assert(step_pattern_pad(1,0)&&pr_selected(&roll)==6);assert(step_pattern_pad(0,0)&&pr_selected(&roll)==2);assert(step_pattern_pad(0,0)&&pr_selected(&roll)==6);
 assert(step_pattern_paint((void*)1,0));assert(step_pattern_button(0x0d,0,0)&&!roll.range&&!roll_rows_held&&!roll_input_held&&roll_audition<0);
 host_action(19);assert(separated_clip&&!step_pattern_active());struct pt_arr_clip moved,remainder,other;
 assert(pt_arr_clip_by_id(separated_clip,&moved)&&pt_arr_clip_by_id(block_id,&remainder)&&pt_arr_clip_by_id(other_block,&other));
 assert(moved.pattern!=row_source.id&&remainder.pattern!=row_source.id&&other.pattern==row_source.id&&moved.length==15360);
 struct pt_entry entry;assert(pt_info((unsigned)pt_pattern_index(moved.pattern),&entry)&&entry.count==6&&entry.length==15360);
 assert(pt_history(-1)&&step_pattern_open_clip(block_id,0,host_redraw,host_separated));host_press(BUTTON_LEVELS,0);assert(roll.layer==PR_TUNE);
 host_press(0x23,0); /* Pattern Tune page 0 is -12..+3; +4 is on page 1. */
 int pitch_pad=-1;for(int i=0;i<16;++i)if(roll_pad_rows[i]==124)pitch_pad=i;assert(pitch_pad>=0);
 assert(step_pattern_button(0x0d,1,0));int saved_pitch=roll_pad_rows[15];roll_pad_rows[15]=-1;
 assert(step_pattern_pad(15,0)&&!pr_selected(&roll));roll_pad_rows[15]=saved_pitch;
 assert(step_pattern_pad((unsigned)pitch_pad,0)&&pr_selected(&roll)==2);assert(step_pattern_paint((void*)1,0));assert(step_pattern_button(0x0d,0,0)&&!roll.range);
 separated_clip=0;host_action(20);assert(separated_clip&&!step_pattern_active()&&pt_arr_clip_by_id(block_id,&other)&&other.pattern==row_source.id);
 assert(pt_arr_clip_by_id(separated_clip,&moved)&&pt_info((unsigned)pt_pattern_index(moved.pattern),&entry)&&entry.count==2&&entry.length==15360);
 assert(pt_history(-1)&&step_pattern_open_clip(block_id,0,host_redraw,host_separated));separated_clip=0;
 assert(step_pattern_button(0x0d,1,0)&&step_pattern_pad(0,0)&&pr_selected(&roll)==4);host_press(0x0e,0);
 assert(separated_clip&&!step_pattern_active()&&step_pattern_button(0x0d,0,0)&&!roll_rows_held);
 assert(pt_history(-1)&&step_pattern_open_clip(block_id,0,host_redraw,host_separated));assert(pt_arr_variation(block_id)&&!step_pattern_active());
 assert(step_pattern_pad(0,0));assert(step_pattern_open_clip(block_id,0,host_redraw,host_separated));assert(step_pattern_button(0x0d,1,0));pt_reset();assert(!step_pattern_active());assert(step_pattern_button(0x0d,0,0)&&!roll_rows_held);
 fclose(draw_file);draw_file=saved_trace;
 /* Select rows across all eight banks while native Events pointers remain
  * poisoned. Bank gestures must not change the native bank model, and the
  * detached part must contain the same physical pads, not local pad numbers. */
 pt_reset();pt_expect_epoch(pt_epoch());
 struct pr_note bank_notes[3]={0};const int bank_sounds[]={0,17,127};
 for(unsigned i=0;i<3;++i){bank_notes[i].selected=1;bank_notes[i].sound=bank_sounds[i];bank_notes[i].event=FN(0x27e54d0,struct step_event(*)(unsigned,int64_t,int64_t,unsigned,unsigned,float))((unsigned)bank_sounds[i],960,10000,100,0,.8f);}
 assert(pt_capture(bank_notes,3,7680,1,"bank-ui",identity,direct,2)&&pt_arr_add_track("Banks",&row_id)&&pt_arr_add_clip(row_id,0,0,7680,&block_id));
 separated_clip=0;assert(step_pattern_open_clip(block_id,0,host_redraw,host_separated)&&browse_bank==0);
 assert(step_pattern_button(0x0d,1,0)&&step_pattern_pad(0,0)&&pr_selected(&roll)==1);
 assert(step_pattern_light(0,&host_light)&&host_light==pad_light(0xffffffu,1.f)); /* selected away from cursor */
 host_press(0x23,0);assert(browse_bank==1&&step_pattern_bank()==1&&pr_selected(&roll)==1);assert(step_pattern_pad(1,0)&&pr_selected(&roll)==2);
 host_press(0x23,1);assert(browse_bank==0&&step_pattern_light(0,&host_light)&&host_light==pad_light(0xffffffu,1.f));
 host_press(0x23,1);assert(browse_bank==7&&step_pattern_bank()==7);assert(step_pattern_pad(15,0)&&pr_selected(&roll)==3);
 host_press(0x23,0);assert(browse_bank==0);assert(step_pattern_pad(0,0)&&pr_selected(&roll)==2);
 assert(step_pattern_button(0x0d,0,0)&&!roll.range);host_action(19);
 assert(separated_clip&&!step_pattern_light(0,&host_light)&&step_pattern_bank()==-1&&browse_bank==5);
 assert(pt_arr_clip_by_id(separated_clip,&moved));int bank_index=pt_pattern_index(moved.pattern);struct pr_note bank_part[3];
 assert(bank_index>=0&&pt_notes((unsigned)bank_index,bank_part,3,NULL)==2&&bank_part[0].sound==17&&bank_part[1].sound==127);
 assert(step_pattern_open_clip(separated_clip,0,host_redraw,host_separated)&&browse_bank==1);
 host_press(BUTTON_LEVELS,0);assert(roll.layer==PR_TUNE);host_press(0x23,0);assert(roll_pad_page==1&&step_pattern_bank()==1);
 assert(step_pattern_light(0,&host_light)&&host_light==atomic_load(&lights[0]));host_press(0x23,1);assert(roll_pad_page==0);
 pt_reset();assert(!step_pattern_active()&&!step_pattern_light(0,&host_light)&&browse_bank==5);
 puts("PASS pattern pad layout: published numeric RGB without native Events ticket, Pad banks A-H and reverse wrap, selection across banks and away from cursor, physical pad identities preserved on Separate, Tune pages and reset/close restore previous bank");
 puts("PASS row extraction host: hold B2 + Pads toggles full Pad/Tune rows, no audition, existing range tap, invalid row ignored, Separate/Copy actions close only after safe external repaint and return numeric clip ID, other references unchanged, stale rebind/reset rejected with invalid native Events pointers");
 assert(browse_bank==5);browse_bank=old_bank;
 /* Recorded Synth routes open their pitch layer directly, even with no native
  * Events/program surface. H16 alone and display names must not classify a drum. */
 pt_reset();pt_expect_epoch(pt_epoch());struct step_event melody[2];
 for(unsigned i=0;i<2;++i){melody[i]=make_note(35,(int64_t)i*960,.8f);FIELD(&melody[i],0x28,int64_t)=480;event_choice_set(melody+i,0,i?19:-12);}
 struct pt_arrangement synth_song;assert(pt_arr_info(&synth_song));uint64_t synth_clip=0;
 assert(pt_arr_record_synth(0,0,3840,melody,2,"synth-ui",127,pt_epoch(),synth_song.revision,&synth_clip));
 struct pt_entry synth_entry;assert(pt_info(0,&synth_entry));
 assert(pt_pattern_synth_pad(0,"synth-ui",127)==127&&pt_pattern_synth_pad(0,"other-ui",127)<0&&pt_pattern_synth_pad(0,"synth-ui",9)<0);
 synth_view_bound=1;assert(step_pattern_open_clip(synth_clip,960,host_redraw,host_separated));
 assert(roll_pattern_melodic&&roll.layer==PR_TUNE&&roll.sound==127&&roll.cursor_tick==960&&roll.rows[roll.cursor_row]==139);
 int64_t yellow_song=-1;assert(step_pattern_play_cursor(&yellow_song)&&yellow_song==960);
 pr_cursor(&roll,1920,roll.cursor_row);assert(step_pattern_play_cursor(&yellow_song)&&yellow_song==1920);pr_cursor(&roll,960,roll.cursor_row);
 assert(roll.cursor_row>=roll.top&&roll.cursor_row<roll.top+roll.rows_visible&&roll_pad_page==1);
 assert(step_pattern_paint((void*)1,0));
 for(unsigned i=0;i<roll.count;++i)roll.notes[i].selected=i==0;
 roll_edit_start();roll_delta_row=2;roll_delta_time=240;roll_delta_length=-120;roll_edit_preview();host_press(0x0e,0);
 struct pr_note edited_synth[2];assert(pt_notes(0,edited_synth,2,NULL)==2);
 assert(edited_synth[0].sound==127&&edited_synth[0].tune==-10&&edited_synth[0].event.time==240&&FIELD(&edited_synth[0].event,0x28,int64_t)==360);
 assert(edited_synth[0].event.data[32]==35);host_press(BUTTON_MINUS,1);assert(roll.layer==PR_TUNE&&roll.notes[0].event.time==0);
 host_press(0x0c,0);assert(!step_pattern_active()&&!pattern_host); /* Back goes straight to Arrange. */
 synth_view_bound=0;assert(step_pattern_open_clip(synth_clip,0,host_redraw,host_separated)&&roll.layer==PR_PADS&&!roll_pattern_melodic);step_pattern_close();
 synth_view_bound=1;uint64_t empty_synth=0;assert(pt_arr_new_pattern(0,synth_entry.id,3840,960,&empty_synth));
 assert(step_pattern_open_clip(empty_synth,0,host_redraw,host_separated)&&roll.layer==PR_TUNE&&!roll.count);step_pattern_close();
 pt_reset();pt_expect_epoch(pt_epoch());assert(pt_arr_info(&synth_song));
 assert(pt_arr_record_synth(0,0,3840,melody,2,"other-ui",127,pt_epoch(),synth_song.revision,&synth_clip));
 assert(step_pattern_open_clip(synth_clip,0,host_redraw,host_separated)&&roll.layer==PR_PADS&&!roll_pattern_melodic);step_pattern_close();
 synth_view_bound=0;pt_reset();
 puts("PASS Synth MIDI entry: exact persisted binding selects pitch view, closest note/page visible, time/pitch/length edits and Undo preserve carrier/source, one Back to Arrange, empty Synth route supported, unknown binding and unrelated H16 stay Pads");
 pt_reset();pt_expect_epoch(pt_epoch());int seq_map[128];for(unsigned i=0;i<128;++i)seq_map[i]=(int)i;
 uint64_t seq_clip=0;assert(pt_arr_add_link(0,0,5,source,count,7680,"pattern-ui-program",seq_map,&seq_clip));
 assert(step_pattern_open_clip(seq_clip,0,host_redraw,host_separated));int seq_pad=roll.rows[roll.cursor_row];
 unsigned seq_note_count=roll.count;host_press(BUTTON_MUTE,0);assert(music_sequence_pad_muted(5,(unsigned)seq_pad)&&roll.count==seq_note_count);
 assert(roll_sequence_mutes(muted_rows)&&((muted_rows[seq_pad/64]>>(seq_pad%64))&1));
 host_press(BUTTON_MUTE,0);assert(!music_sequence_pad_muted(5,(unsigned)seq_pad));step_pattern_close();pt_reset();
 puts("PASS Arrange rows: paired velocity audition via validated instrument, release/close cleanup, standalone Pattern row mute and linked Seq source mute preserve notes");
 /* Separate Tune-only and Chop-only source rows: labels, physical lights,
  * default entry and explicit editor buttons must agree after Seq import. */
 struct step_event kinds[2]={make_note(0,0,.8f),make_note(1,960,.8f)};
 event_choice_set(kinds,0,7);event_choice_set(kinds+1,15,3);
 pt_expect_epoch(pt_epoch());uint64_t kind_clip=0;assert(pt_arr_add_link(0,0,6,kinds,2,3840,"kind-ui",seq_map,&kind_clip));
 assert(step_pattern_open_clip(kind_clip,0,host_redraw,host_separated)&&roll.layer==PR_PADS&&roll.row_count==2);
 for(unsigned k=0;k<2;++k){
  assert(roll.notes[k].sound==(int)k&&roll.notes[k].flags==(k?1u:2u));
  pr_view_layer(&roll,PR_PADS,(int)k);roll_palette();unsigned light=99;
  assert(step_native_button_light(BUTTON_LEVELS,&light)&&light==(k?0u:2u));
  assert(step_native_button_light(BUTTON_CHOP,&light)&&light==(k?2u:0u));
  roll_enter();assert(roll.layer==(k?PR_CHOP:PR_TUNE));
  pr_view_layer(&roll,PR_PADS,(int)k);host_press(k?BUTTON_CHOP:BUTTON_LEVELS,0);assert(roll.layer==(k?PR_CHOP:PR_TUNE));
 }
 step_pattern_close();pt_reset();
 puts("PASS imported C/L: same source rows, Tune-only L/Levels light/note editor, Chop-only C/Chop light/slice editor; native event payload unchanged");
 /* Same saved Sample layout in the Arrange Pattern note editor. */
 sample_context_available=1;controller=(void*)1;pt_expect_epoch(pt_epoch());
 struct step_event saved_layout=make_note(1,0,.8f);event_choice_set(&saved_layout,0,5);
 uint64_t layout_clip=0;assert(pt_arr_add_link(0,0,7,&saved_layout,1,3840,"pattern-ui-program",seq_map,&layout_clip));
 assert(music_set_sample("Roll keys",MUSIC_MODE,MUSIC_DEGREES)&&music_set_sample("Roll keys",MUSIC_TRANSPOSE,2));
 step_native_levels_state(1,1,3);assert(step_pattern_open_clip(layout_clip,0,host_redraw,host_separated));host_press(BUTTON_LEVELS,0);
 assert(roll.layer==PR_TUNE&&roll_reference_note==0);
 struct music_sample saved_cfg;assert(music_get_sample("Roll keys",&saved_cfg));uint64_t saved_light=music_light_snapshot(&saved_cfg,0);
 for(unsigned k=0;k<16;++k){int pitch=(int)k-3;assert(music_layout_pad_pitch(saved_light,k,3,&pitch));assert(roll_pad_rows[k]==pitch+120);}
 step_pattern_close();pt_reset();sample_context_available=0;assert(music_set_sample("Roll keys",MUSIC_MODE,MUSIC_MONO)&&music_set_sample("Roll keys",MUSIC_TRANSPOSE,0));
 puts("PASS Arrange Sample layout: matched source Program/sample restores saved Degrees/Transpose; unknown or poisoned host retains safe fallback; Synth keeps its keyboard");
 /* Cross-pattern clipboard through the actual reused editor and Store. */
 pt_expect_epoch(pt_epoch());assert(pt_capture(row_notes,4,7680,1,"row-ui",identity,direct,2));
 struct pt_entry paste_source;assert(pt_info(0,&paste_source)&&step_pattern_open(paste_source.id,0,host_redraw));
 assert(roll.paste_extend&&roll.layer==PR_PADS);pr_select_all(&roll);assert(pr_copy(&roll));step_pattern_close();
 uint64_t paste_destination;assert(pt_arr_new_pattern(0,paste_source.id,0,240,&paste_destination));
 struct pt_arr_clip paste_clip;assert(pt_arr_clip_by_id(paste_destination,&paste_clip)&&step_pattern_open(paste_clip.pattern,0,host_redraw));
 assert(roll.paste_extend&&!roll.count&&roll.length==240&&roll.clip_count==4);
 host_action(2);assert(roll_refresh(1)&&roll.count==4&&roll.length==12880);
 host_press(BUTTON_MINUS,1);assert(!roll.count&&roll.length==240);
 host_press(BUTTON_PLUS,1);assert(roll.count==4&&roll.length==12880);
 struct pt_entry paste_unchanged;assert(pt_info(0,&paste_unchanged)&&paste_unchanged.length==paste_source.length&&paste_unchanged.revision==paste_source.revision);
 step_pattern_close();pt_reset();
 puts("PASS short-pattern paste UI: copy selection, create 240-tick empty pattern, paste all onsets and gates, one Undo/Redo restores length and notes, original unchanged");
#include "check_clip_window_ui.inc"
 root=old_root;controller=old_controller;sequence=old_sequence;event_list=old_list;
 unsigned native_ordinal=0;for(void*n=tree()->left;n!=&tree()->colour;n=FN(0xb51738,void*(*)(void*))(n))assert(!memcmp((char*)n+0x20,source+native_ordinal++,sizeof(struct step_event)));assert(native_ordinal==count);
 free(saved_patterns);saved_patterns=NULL;fclose(draw_file);draw_file=NULL;
 puts("PASS pattern host: same Piano Roll with invalid native Events/Project context, pad/tune paint, selected-note move/transpose/length preview and commit, Undo/Redo, inline insertion, blocked native transport/library escape, return and project reset; native source unchanged.");
 puts("PASS pattern UI: actual existing Piano Roll adapter/encoder/fader actions, Pads split, variation edit and local Undo/Redo, range extraction, clipboard return, empty-pattern insert, packed native Tune/Chop archive roundtrip; native source tree unchanged and project reset closes editor. GUI/executor/routing/archive writer are fixtures; no full application built.");return 0;
}
