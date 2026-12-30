#include "arrange_export_private.h"
#pragma weak step_native_prepare_arrangement_export
#pragma weak resample_stock_arrange_cancel
#pragma weak resample_stock_arrange_status
#pragma weak resample_stock_arrange_error
#pragma weak resample_stock_arrange_forget
extern int rear_arrange_export_submit(const char*) __attribute__((weak));
extern int rear_arrange_export_poll(void) __attribute__((weak));
extern int startup_song_export_reserve(int,const char*,char*,size_t) __attribute__((weak));
static void arrange_name_begin(int,uint64_t,const char*);
static unsigned arrange_export_requested,arrange_export_pending,arrange_export_kind,arrange_export_external=1;
static uint64_t arrange_export_epoch,arrange_export_receipt,arrange_export_deadline;
static char arrange_export_name[96],arrange_export_path[1024],arrange_export_message[96];
static _Atomic unsigned arrange_export_busy;
static unsigned arrange_export_percent;
static _Atomic unsigned arrange_export_pairs;
static int arrange_export_active(void){return arrange_export_pending||arrange_export_requested;}
static int arrange_export_preparing(void){return arrange_export_pending==1;}
static void arrange_export_finish(const char*message){
 snprintf(arrange_export_message,sizeof arrange_export_message,"%.95s",message);
 arrange_export_pending=0;atomic_store(&arrange_export_busy,0);
 if(step_native_set_audio_direct)step_native_set_audio_direct(0);
 if(resample_stock_arrange_forget)resample_stock_arrange_forget();
#ifdef MPC_MIXER_LIVE
 if(mixer_stems_disarm)mixer_stems_disarm();
#endif
 say(arrange_export_message);repaint(screen);
}
static void arrange_export_cancel(void){
 arrange_export_requested=0;
 if(resample_stock_arrange_cancel)resample_stock_arrange_cancel();
 if(arrange_export_pending==1)arrange_export_finish("Export cancelled");
 else if(arrange_export_pending)snprintf(arrange_export_message,sizeof arrange_export_message,"Cancelling / closing files...");
}
static int arrange_export_begin(void){
 if(arrange_play_state||arrange_export_pending||(arrange_transport_state()&5u)){say("Stop playback before Export");return 0;}
 arrange_export_requested=1;arrange_export_epoch=pt_epoch();return 1;
}
/* The chooser enters our name editor without touching native Song or Seq. */
static int arrange_export_confirm(void*event){
 (void)event;if(!arrange_export_requested)return 1;
 if(arrange_export_epoch!=pt_epoch()){arrange_export_cancel();say("Project changed: reopen Export");return 0;}
 unsigned kind=export_kind(atomic_load(&export_choice));
 if(kind!=0&&kind!=2&&kind!=3){say("Choose Mixdown or Stems for Arrange");return 0;}
 arrange_export_kind=kind;arrange_export_requested=0;atomic_store(&export_menu_active,0);
 arrange_open();arrange_name_begin(4,0,"Song");return 0;
}
static void arrange_export_name_save(const char*name){
 if(!name||!*name||strnlen(name,64)>=64){say("Export name: 1 to 63 bytes");return;}
 for(const unsigned char*p=(const unsigned char*)name;*p;++p)if(*p<32||*p==127||strchr("/\\:*?\"<>|",*p)){say("Invalid export name");return;}
 if(name[0]=='.'||name[strlen(name)-1]=='.'||name[strlen(name)-1]==' '){say("Invalid export name");return;}
 if(!step_native_prepare_arrangement_export||!rear_arrange_export_submit||!rear_arrange_export_poll||!startup_song_export_reserve){say("Arrange export service unavailable");return;}
 snprintf(arrange_export_name,sizeof arrange_export_name,"%s",name);
 arrange_export_epoch=pt_epoch();arrange_export_receipt=pt_serial();arrange_export_deadline=now_ms()+60000;
 arrange_export_pending=1;arrange_export_percent=0;atomic_store(&arrange_export_busy,1);
 arrange_menu=0;arrange_name_kind=0;atomic_store(&arrange_naming,0);
 snprintf(arrange_export_message,sizeof arrange_export_message,"Preparing export audio...");
}
static int arrange_export_capture(unsigned code,int down){
 unsigned bit=code==B1?1u:code==0x51?2u:code==B3?4u:code==0x52?8u:0u;
 if(!bit)return 0;
 if(!atomic_load(&arrange_export_busy)&&!(arrange_export_pairs&bit))return 0;
 if(down){arrange_export_pairs|=bit;if(code==B1||code==0x51)arrange_export_cancel();}
 else arrange_export_pairs&=~bit;
 return 1;
}
static int arrange_export_owns(unsigned code){
 return (atomic_load(&arrange_export_busy)||atomic_load(&arrange_export_pairs))&&(code==B1||code==B3||code==0x51||code==0x52);
}
static void arrange_export_continue(void){
 if(!arrange_export_pending)return;
 if(arrange_export_pending==1){
  if(pt_epoch()!=arrange_export_epoch||pt_serial()!=arrange_export_receipt||now_ms()>arrange_export_deadline){arrange_export_finish("Export preparation cancelled or timed out");return;}
  char message[96];int ready=step_native_prepare_arrangement_export(message,sizeof message);
  if(ready==-3)return;
  if(ready<0){arrange_export_finish(message);return;}
  if(!startup_song_export_reserve(arrange_export_external,arrange_export_name,arrange_export_path,sizeof arrange_export_path)){arrange_export_finish("Export name or storage unavailable");return;}
#ifdef MPC_MIXER_LIVE
  if(arrange_export_kind>=2&&mixer_stems_arm)mixer_stems_arm(arrange_export_kind==3);
#endif
  if(!rear_arrange_export_submit(arrange_export_path)){arrange_export_cancel();arrange_export_finish("Export queue unavailable");return;}
  arrange_export_pending=2;snprintf(arrange_export_message,sizeof arrange_export_message,"Rendering arrangement...");
 }
 if(pt_epoch()!=arrange_export_epoch&&resample_stock_arrange_cancel)resample_stock_arrange_cancel();
 int state=resample_stock_arrange_status?resample_stock_arrange_status(&arrange_export_percent):-1;
 if(rear_arrange_export_poll&&rear_arrange_export_poll()==1)return;
 if(state==3){char message[96];snprintf(message,sizeof message,"Export complete: %.62s",arrange_export_name);arrange_export_finish(message);}
 else if(state<0)arrange_export_finish(resample_stock_arrange_error?resample_stock_arrange_error():"Export failed");
}
static void arrange_export_paint(void*g){
 if(!atomic_load(&arrange_export_busy))return;
 colour(g,AM_UI_PANEL);rect(g,0,31,320,201);AM_UI_NATIVE_BUTTONS(g);text(g,"Cancel",2,2,102,25,13);
 text(g,"Export arrangement",8,39,304,30,20);text(g,arrange_export_message,8,89,304,42,15);
 char line[80];snprintf(line,sizeof line,"%u%% / B1 or Stop: cancel",arrange_export_percent);text(g,line,8,151,304,25,14);
}
