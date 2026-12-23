#define AM_RECORD_UI_MAIN all_recording_regressions_main
#include "check_arrange_record_ui.c"
static uint32_t selection_pixels[240][320];static int border_x,border_y;
static void selection_rect(void*g,int x,int y,int w,int h){
 preview_rect(g,x,y,w,h);for(int py=y;py<y+h;++py)for(int px=x;px<x+w;++px)selection_pixels[py][px]=preview_ink;
 if(preview_ink==0xffffc247u&&x>=72&&y>40&&y<190&&h==2&&w>5){border_x=x+w/2;border_y=y;}
}
static void check_selection_pixels(void){
 memset(selection_pixels,0,sizeof selection_pixels);border_x=border_y=-1;paint(screen_obj,(void*)0x10);
 assert(border_x>=0&&border_y>=0&&selection_pixels[border_y][border_x]==0xffffc247u);
}
int main(int argc,char**argv){
 assert(argc==3);take_directory=argv[2];record_count_in_set(0);record_count_in_arrange_set(0);
 assert(!sequential_main(2,argv));screen=screen_obj;atomic_store(&shown,1);pt_init(elf_image);pt_reset();pt_expect_epoch(0);mixer_defaults(&record_mix);stub(0x19a2d20,record_insert);
 stub(0x102d5e0,preview_colour);stub(0x102e000,selection_rect);stub(0x1082810,preview_make_font);stub(0x10817b0,preview_label);
 uint64_t midi;assert(pt_arr_new_pattern(0,0,0,960,&midi));struct pt_arr_clip source;assert(pt_arr_clip_by_id(midi,&source));
 struct pt_arr_audio_take take={0};take.length=1200;take.frames=27563;take.rate=44100;take.bpm=120;strcpy(take.asset,"Freeze-ui.wav");assert(pt_arr_freeze_commit(&midi,&take,1,pt_epoch(),pt_serial()));
 struct pt_arr_clip audio;assert(pt_arr_clip_at(1,&audio)&&audio.audio&&audio.track!=source.track&&!audio.frozen);
 /* The later WAV overlaps the earlier selected MIDI after an ordinary move. */
 assert(pt_arr_move(audio.id,source.track,0));arrange_epoch=pt_epoch();arrange_open();arrange_track_focus=0;arrange_span=3840;arrange_grid=240;arrange_left=0;arrange_top=arrange_row=0;arrange_cursor=3000;arrange_selected=midi;arrange_multi_count=0;arrange_tempo_visible=0;toast_until=0;check_selection_pixels();
 arrange_selected=audio.id;check_selection_pixels();arrange_multi[0]=midi;arrange_multi[1]=audio.id;arrange_multi_count=2;check_selection_pixels();arrange_multi_count=0;
 arrange_cursor=0;arrange_selected=audio.id;arrange_edit_pattern();assert(arrange_editing&&arrange_draft.audio);assert(arrange_control(DATA_ENCODER,1,0)&&arrange_draft.start==240);arrange_edit_length=1;assert(arrange_control(DATA_ENCODER,127,0)&&arrange_draft.length==960);press_record(B3,0);
 assert(!arrange_editing&&pt_arr_clip_by_id(audio.id,&audio)&&audio.start==240&&audio.length==960);arrange_selected=audio.id;arrange_cursor=720;press_record(0x4b,0);struct pt_arrangement a;assert(pt_arr_info(&a)&&a.clips==3);struct pt_arr_clip right;assert(pt_arr_clip_at(2,&right)&&right.audio&&right.start==720&&right.offset==480&&right.length==480);
 assert(pt_arr_clip_by_id(midi,&source)&&source.muted&&source.start==0&&source.length==960);
 puts("PASS Freeze2 UI: visible selected MIDI/audio/multi outline above overlaps; actual B3 audio editor DATA move/length and Chop; original MIDI remains muted and unchanged");
}
