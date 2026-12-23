#define AM_RECORD_UI_MAIN all_recording_regressions_main
#include "check_arrange_record_ui.c"
static uint32_t selection_pixels[240][320];static int border_x,border_y;
static void selection_rect(void*g,int x,int y,int w,int h){
 preview_rect(g,x,y,w,h);for(int py=y;py<y+h;++py)for(int px=x;px<x+w;++px)selection_pixels[py][px]=preview_ink;
 if(preview_ink==0xffffc247u&&x>=72&&y>40&&y<190&&h==2&&w>5){border_x=x+w/2;border_y=y;}
}
static void __attribute__((unused)) check_selection_pixels(void){
 memset(selection_pixels,0,sizeof selection_pixels);border_x=border_y=-1;paint(screen_obj,(void*)0x10);
 assert(border_x>=0&&border_y>=0&&selection_pixels[border_y][border_x]==0xffffc247u);
}
int main(int argc,char**argv){
 assert(argc==3);take_directory=argv[2];record_count_in_set(0);record_count_in_arrange_set(0);
 assert(!sequential_main(2,argv));screen=screen_obj;atomic_store(&shown,1);pt_init(elf_image);pt_reset();pt_expect_epoch(0);mixer_defaults(&record_mix);stub(0x19a2d20,record_insert);
 stub(0x102d5e0,preview_colour);stub(0x102e000,selection_rect);stub(0x1082810,preview_make_font);stub(0x10817b0,preview_label);
 struct pt_track_instrument synth={.synth=1};uint64_t row;
 for(unsigned n=0;n<7;++n){assert(pt_arr_add_instrument_track("Old",&synth,&row)&&pt_arr_remove_track(row));}
 assert(pt_arr_add_instrument_track("Synth",&synth,&row));uint64_t midi;assert(pt_arr_new_pattern(row,0,0,960,&midi));
 struct pt_arr_audio_take take={0};take.length=1200;take.frames=27563;take.rate=44100;take.bpm=120;strcpy(take.asset,"Freeze-capacity-ui.wav");assert(pt_arr_freeze_commit(&midi,&take,1,pt_epoch(),pt_serial()));
 struct pt_track_synth instruments[8];assert(pt_arr_synths(instruments,8)==1);struct pt_arrangement a;assert(pt_arr_info(&a)&&a.tracks==2&&a.clips==2);
 arrange_epoch=pt_epoch();arrange_open();arrange_row=1;arrange_track_focus=0;arrange_cursor=0;arrange_loop=arrange_play_looping=0;arrange_arm_owned=0;arrange_selected=0;tick_record=0;arrange_play_forward_until=0;
 sample_record_ui_arrange(1,1,2);sample_record_ui_tick(1);unsigned none[3]={32,32,32};assert(sample_record_ui_track_routes(1,1,none,1)==1&&sample_record_ui_midi_requested()&&!sample_record_ui_audio_requested());sample_record_ui_minimize(1);
 uint64_t before=pt_serial();assert(arrange_midi_start(0)&&atomic_load(&arrange_midi_phase)==1&&pt_serial()==before);arrange_play_ready_at=0;arrange_play_tick();arrange_midi_tick();assert(atomic_load(&arrange_midi_phase)==2);
 struct step_event note={.type=3};note.data[32]=15;note.data[34]=100;float velocity=.75f;memcpy(note.data,&velocity,4);tick_record=120;assert(song_ui_arrange_midi_input(0,&note));tick_record=480;assert(song_ui_arrange_midi_input(1,&note));tick_record=960;press_record(0x51,0);
 assert(!atomic_load(&arrange_midi_phase)&&pt_arr_synths(instruments,8)==2&&pt_serial()==before+1&&pt_arr_info(&a)&&a.clips==3);struct pt_arr_clip source;assert(pt_arr_clip_by_id(midi,&source)&&source.muted);
 assert(pt_history(-1)&&pt_arr_synths(instruments,8)==1&&pt_arr_info(&a)&&a.clips==2);assert(pt_history(1)&&pt_arr_synths(instruments,8)==2&&pt_arr_info(&a)&&a.clips==3);
 puts("PASS Synth capacity UI: eight definitions with seven unused and one frozen MIDI; recording starts, first note enters take, Stop commits new instrument once, old MIDI stays muted, Undo/Redo restores capacity");
}
