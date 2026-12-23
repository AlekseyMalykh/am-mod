static unsigned arrange_browser_feedback_serial;static char arrange_browser_feedback_text[128];
int song_ui_arrange_browser_feedback(char*out,unsigned size){if(out&&size)snprintf(out,size,"%s",arrange_browser_feedback_text);return (int)arrange_browser_feedback_serial;}
static uint64_t arrange_browser_epoch,arrange_browser_revision;
static unsigned arrange_browser_row;
static int64_t arrange_browser_at;
static double arrange_browser_bpm;
int song_ui_arrange_browser_begin(void){
 if(!atomic_load(&arrangement_active)||atomic_load(&arrangement_editor))return 0;
 struct pt_arrangement a;if(!pt_arr_info(&a)||a.read_only){arrange_browser_epoch=0;return 1;}
 arrange_browser_epoch=pt_epoch();arrange_browser_revision=a.revision;arrange_browser_at=arrange_cursor;
 arrange_browser_row=(unsigned)arrange_row;if(arrange_browser_row>=32){arrange_browser_epoch=0;return 1;}
 if(!pt_arr_tempo_at(arrange_cursor,&arrange_browser_bpm)){float bpm=0;if(!arrange_bpm(&bpm)){arrange_browser_epoch=0;return 1;}arrange_browser_bpm=bpm;}
 return 1;
}
int song_ui_arrange_browser_import(const char*path){
 if(!am_arrange_audio_import_begin||arrange_browser_epoch!=pt_epoch()||arrange_play_state)return 0;
 return am_arrange_audio_import_begin(path,arrange_browser_row,arrange_browser_at,arrange_browser_epoch,arrange_browser_revision,arrange_browser_bpm);
}
static void arrange_browser_import_tick(void){
 if(!am_arrange_audio_import_poll)return;
 uint64_t id=0;int result=am_arrange_audio_import_poll(&id);
 if(result==2){arrange_selected=id;arrange_multi_count=0;struct pt_arrangement a;if(pt_arr_info(&a))arrange_browser_revision=a.revision;pt_arr_mix_sync();say("AUDIO ADDED at cursor / Shift-minus: Undo");repaint(screen);}
 else if(result<0){say(am_arrange_audio_error?am_arrange_audio_error():"Audio import failed");repaint(screen);}
 if(result==2||result<0){snprintf(arrange_browser_feedback_text,sizeof arrange_browser_feedback_text,"%s",result==2?"Audio added at Arrange cursor":am_arrange_audio_error?am_arrange_audio_error():"Audio import failed");++arrange_browser_feedback_serial;}
}
