/* Real Recorder/Arrange state machine; physical producer/monitor is checked separately. */
static unsigned pads_program_valid=1;
int workflow_pads_record_prepare(char *key,unsigned capacity,int notes[128]){
 snprintf(key,capacity,"program");for(unsigned i=0;i<128;++i)notes[i]=-1;
 notes[0]=36;notes[17]=42;notes[127]=75;return (int)pads_program_valid;
}
int workflow_pads_record_valid(void){return (int)pads_program_valid;}
static void select_pads_source(unsigned enabled){
 for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 press_record(0x6f,0); /* First source row: direct Record source selector. */
 for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 if(!enabled)sample_record_ui_control(0x64,1,0);
 press_record(0x6f,0);
 press_record(B2,0);assert(sample_record_ui_pads_requested()==(int)enabled);
 /* The full Settings path remains available, with the same selected value. */
 press_record(B2,0);
 for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 for(unsigned i=0;i<3;++i)sample_record_ui_control(0x64,1,0);
 press_record(0x6f,0);for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);if(!enabled)sample_record_ui_control(0x64,1,0);press_record(0x6f,0);
 press_record(B2,0);assert(sample_record_ui_pads_requested()==(int)enabled);
}
static void select_midi_mode(unsigned mode){
 sample_record_ui_minimize(0);press_record(B2,0);
 for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 for(unsigned i=0;i<10;++i)sample_record_ui_control(0x64,1,0);
 press_record(0x6f,0);for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 for(unsigned i=0;i<mode;++i)sample_record_ui_control(0x64,1,0);
 press_record(0x6f,0);press_record(B2,0);if(sample_record_ui_midi_mode()!=mode)fprintf(stderr,"MODE_FIXTURE wanted=%u actual=%u global=%u requested=%d audio=%d arranging=%d notice=%s\n",mode,sample_record_ui_midi_mode(),synth_mode,sample_record_ui_midi_requested(),sample_record_ui_audio_requested(),sample_record_ui_arranging(),sample_record_ui_notice());assert(sample_record_ui_midi_mode()==mode&&!sample_record_ui_armed());
}
static void select_loop_once(unsigned once){
 sample_record_ui_minimize(0);press_record(B2,0);
 for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 for(unsigned i=0;i<(synth_mode?9u:12u);++i)sample_record_ui_control(0x64,1,0);
 press_record(0x6f,0);sample_record_ui_control(0x64,once?1:127,0);press_record(0x6f,0);press_record(B2,0);
 assert(sample_record_ui_loop_once()==once);
}
#include "check_tempo_ui.inc"
#include "check_own_record.inc"
static void check_empty_loop_current(void){
 for(unsigned pads=0;pads<2;++pads){
  sample_record_arrange_close();arrange_play_stop(0);tr=2;pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();arrange_open();
  arrange_loop=arrange_loop_explicit=arrange_play_looping=0;arrange_selected=arrange_multi_count=0;arrange_track_focus=1;
  uint64_t row;assert(pt_arr_add_track("Empty prepared",&row));arrange_row=0;
  arrange_track_record_tick();assert(arrange_track_record_set(row,pads?1:2)&&arrange_arm_midi==row);select_midi_mode(0);select_loop_once(0);assert(record_count_in_set(0));
  arrange_loop=1;arrange_loop_explicit=0;arrange_selected=0;arrange_play_forward_until=0;
  int64_t from,to;arrange_loop_bounds(&from,&to);assert(to>from);own_record_test=1;
  press_record(0x50,0);press_record(0x52,0);
  assert(atomic_load(&arrange_midi_phase)==1&&arrange_midi_mode==3&&arrange_midi_track==row&&arrange_loop_created&&arrange_own);
  independent_status=2;own_record_tick=from;arrange_play_tick();arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==2);
  struct step_event note={.type=3};note.data[32]=(unsigned char)(pads?36:15);note.data[34]=100;float velocity=.7f;memcpy(note.data,&velocity,4);
  own_record_tick=from+120;
  for(unsigned key=0;key<3;++key){static const unsigned pad_notes[]={36,42,75};note.data[32]=(unsigned char)(pads?pad_notes[key]:15);int tune=pads?0:key==1?4:key==2?7:0;FN(0x27e4400,void(*)(void*,int,int,int))(note.data+4,0,0,tune);assert(song_ui_arrange_midi_input(key,&note));}
  own_record_tick=from+360;for(unsigned key=0;key<3;++key)assert(song_ui_arrange_midi_input(key,NULL));
  own_record_tick=from+480;press_record(0x50,0);assert(!atomic_load(&arrange_midi_phase)&&arrange_arm_midi==row);
  struct pt_arr_clip clip;assert(pt_arr_clip_by_id(arrange_selected,&clip)&&clip.track==row&&clip.start==from&&clip.length==to-from);
  uint64_t saved_clip=clip.id;struct pr_note written[8];int index=pt_pattern_index(clip.pattern);assert(index>=0&&pt_notes((unsigned)index,written,8,NULL)==3);
  assert(song_ui_performance_history(-1)&&!pt_arr_clip_by_id(saved_clip,&clip)&&arrange_arm_midi==row);
  assert(song_ui_performance_history(1)&&pt_arr_clip_by_id(saved_clip,&clip));index=pt_pattern_index(clip.pattern);assert(index>=0&&pt_notes((unsigned)index,written,8,NULL)==3);
  arrange_selected=saved_clip;press_record(0x50,0);assert(atomic_load(&arrange_midi_phase)>=1&&arrange_arm_midi==row);press_record(0x50,0);
  arrange_play_stop(0);tr=2;own_record_test=0;
 }
 sample_record_arrange_close();arrange_loop=arrange_loop_explicit=arrange_play_looping=0;arrange_record_loop_to=0;
 puts("PASS recorded three-tone chord: one Undo removes all notes, Redo restores all, arm retained; empty prepared Loop Pads/Synth repeats without disarm; independent transport, no native Seq128");
}
static void check_live_tempo_ui(void){
 sample_record_arrange_close();arrange_play_stop(0);tr=2;pt_reset();pt_expect_epoch(0);arrange_epoch=pt_epoch();arrange_open();arrange_tempo_visible=0;uint64_t block;assert(pt_arr_new_pattern(0,0,0,3840,&block));
 arrange_tempo_forward_until=0;own_record_test=1;independent_status=2;arrange_own=1;arrange_play_state=2;tempo_hold();arrange_tempo_draft[0].bpm=137;arrange_tempo_dirty=1;unsigned refresh=own_record_refreshes;uint64_t receipt=pt_serial();press_record(B3,0);double bpm=0;assert(pt_serial()==receipt+1&&own_record_refreshes==refresh+1&&pt_arr_tempo_at(0,&bpm)&&bpm==137&&arrange_own&&arrange_play_state==2);
 arrange_tempo_forward_until=0;tempo_hold_raw();assert(!arrange_tempo_open&&!arrange_tempo_visible);
 own_record_test=0;independent_status=0;arrange_own=arrange_play_state=0;
 puts("PASS live Tempo UI: Apply while independent playback retains running state, publishes new Store receipt once, repeat hold hides lane");
}
static void check_shared_store(void){
 sample_record_arrange_close();arrange_play_stop(0);tr=2;pt_reset();pt_expect_epoch(0);
 struct pt_track_instrument legacy={0},current={0},a={0},b={0},pads={0};legacy.synth=1;legacy.parameters[1]=80;current.synth=current.follow_input=1;current.parameters[1]=100;snprintf(pads.program,sizeof pads.program,"program");pads.pad=36;
 uint64_t old,row1,row2,pad;assert(pt_arr_add_instrument_track("Legacy",&legacy,&old));assert(pt_arr_add_instrument_track("Shared 1",&current,&row1));assert(pt_arr_add_instrument_track("Shared 2",&current,&row2));assert(pt_arr_add_instrument_track("Pads",&pads,&pad));
 assert(pt_arr_instrument(row1,&a)&&pt_arr_instrument(row2,&b)&&a.id==b.id&&a.follow_input&&b.follow_input);assert(pt_arr_input_synth(&current)&&current.id==a.id);assert(pt_arr_instrument(old,&legacy)&&legacy.id!=a.id&&!legacy.follow_input&&legacy.parameters[1]==80);assert(pt_arr_instrument(pad,&pads)&&!pads.synth&&!pads.follow_input&&pads.pad==36);
 struct step_event note={.type=3};note.data[32]=15;note.data[34]=100;float velocity=.7f;memcpy(note.data,&velocity,4);int64_t gate=240;memcpy(note.data+24,&gate,8);struct pt_arrangement info;uint64_t clip1,clip2;
 assert(pt_arr_info(&info)&&pt_arr_record_synth_setup(row1,0,3840,&note,1,"program",15,&current,pt_epoch(),info.revision,&clip1));assert(pt_arr_info(&info)&&pt_arr_record_synth_setup(row2,0,3840,&note,1,"program",15,&current,pt_epoch(),info.revision,&clip2));assert(pt_arr_clip_instrument(clip1,&a)&&pt_arr_clip_instrument(clip2,&b)&&a.id==b.id&&a.follow_input&&b.follow_input);
 assert(pt_arr_instrument(pad,&pads)&&!pads.synth&&pads.pad==36);assert(pt_arr_instrument(old,&legacy)&&legacy.parameters[1]==80&&!legacy.follow_input);
 puts("PASS common Synth Store: two recorded rows share one Mixer instrument; Pads mapping and legacy preset preserved");
}
int main(int argc,char**argv){
 assert(argc==3);take_directory=argv[2];assert(!sequential_main(2,argv));screen=screen_obj;atomic_store(&shown,1);pt_init(elf_image);pt_reset();
 stub(0x19a2d20,record_insert);stub(0x102d5e0,preview_colour);stub(0x102e000,preview_rect);stub(0x1082810,preview_make_font);stub(0x10817b0,preview_label);
 mixer_defaults(&record_mix);record_count_in_set(0);record_count_in_arrange_set(0);
 check_tempo_ui();check_empty_loop_current();check_live_tempo_ui();check_shared_store();return 0;
}
