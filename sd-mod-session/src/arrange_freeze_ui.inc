#pragma weak pt_freeze_status
static _Atomic unsigned freeze_ui_busy,freeze_ui_pairs;
static _Atomic uint64_t freeze_ui_serial,freeze_ui_pair_serial[3];
static struct pt_freeze_view freeze_ui_view;
static uint64_t freeze_ui_until;
static int freeze_ui_result;
static unsigned freeze_ui_cancelling,freeze_ui_dismissed;
static char freeze_ui_message[96];
static unsigned freeze_ui_bit(unsigned code){return code==B1?1u:code==0x51?2u:code==B3?4u:0u;}
static unsigned freeze_ui_index(unsigned bit){return bit==1?0u:bit==2?1u:2u;}
static int freeze_ui_capture(unsigned code,int down){
 unsigned bit=freeze_ui_bit(code);if(!bit)return 0;
 if(atomic_load(&freeze_ui_pairs)&bit)return 1;
 if(!down||!atomic_load(&freeze_ui_busy)||freeze_ui_dismissed)return 0;
 atomic_store(&freeze_ui_pair_serial[freeze_ui_index(bit)],atomic_load(&freeze_ui_serial));
 atomic_fetch_or(&freeze_ui_pairs,bit);return 1;
}
static int freeze_ui_button(unsigned code,int down){
 unsigned bit=freeze_ui_bit(code);if(!bit||!(atomic_load(&freeze_ui_pairs)&bit))return 0;
 if(!down){atomic_fetch_and(&freeze_ui_pairs,~bit);return 1;}
 if(code!=B3&&atomic_load(&freeze_ui_busy)&&atomic_load(&freeze_ui_pair_serial[freeze_ui_index(bit)])==atomic_load(&freeze_ui_serial)&&pt_freeze_cancel){
  freeze_ui_cancelling=freeze_ui_dismissed=1;freeze_ui_until=0;pt_freeze_cancel();repaint(screen);snprintf(freeze_ui_message,sizeof freeze_ui_message,"Cancelling all blocks / closing files...");
 }
 return 1;
}
static void arrange_freeze_ui_tick(void){
 int busy=pt_freeze_busy&&pt_freeze_busy();
 if(!busy){
  /* The backend can retire independently after cancellation or project change. */
  if(atomic_exchange(&freeze_ui_busy,0)){freeze_ui_until=0;freeze_ui_cancelling=freeze_ui_dismissed=0;repaint(screen);}
  return;
 }
 if(!atomic_exchange(&freeze_ui_busy,1)){atomic_fetch_add(&freeze_ui_serial,1);freeze_ui_result=0;freeze_ui_cancelling=freeze_ui_dismissed=0;}
 if(pt_freeze_status)pt_freeze_status(&freeze_ui_view);
 unsigned percent=0;int status=pt_freeze_poll?pt_freeze_poll(&percent):-1;
 if(status==1){
  const char*phase=freeze_ui_view.stage==1?"rendering":freeze_ui_view.stage==2?"adding samples":"finishing";
  snprintf(freeze_ui_message,sizeof freeze_ui_message,"Freeze %u/%u / %u%% / %s",freeze_ui_view.part,freeze_ui_view.total,freeze_ui_view.percent,phase);
 }else{
  atomic_store(&freeze_ui_busy,0);freeze_ui_result=status;freeze_ui_until=freeze_ui_dismissed?0:now_ms()+4500;
  if(status==2)snprintf(freeze_ui_message,sizeof freeze_ui_message,"Freeze complete: %u blocks / save project",freeze_ui_view.total);
  else snprintf(freeze_ui_message,sizeof freeze_ui_message,"%.95s",pt_freeze_error?pt_freeze_error():"Freeze failed");
  say(freeze_ui_message);
 }
}
void song_ui_freeze_paint(void*g){
 if(g&&atomic_load(&arrange_export_busy)){arrange_export_paint(g);return;}
 if(!g||(atomic_load(&freeze_ui_busy)&&freeze_ui_dismissed)||(!atomic_load(&freeze_ui_busy)&&now_ms()>=freeze_ui_until))return;
 if(!atomic_load(&freeze_ui_busy)){
  colour(g,freeze_ui_result==2?0xff14362bu:0xff502b24u);rect(g,0,155,320,47);
  colour(g,0xffffffffu);text(g,freeze_ui_message,5,162,310,32,13);return;
 }
 colour(g,AM_UI_PANEL);rect(g,0,31,320,201);
 AM_UI_NATIVE_BUTTONS(g);text(g,freeze_ui_cancelling?"Cancelling":"Cancel",2,2,102,25,13);
 colour(g,0xffffffffu);text(g,"Freeze selected blocks",8,39,304,30,20);
 char line[80];snprintf(line,sizeof line,"Block %u of %u / %u%%",freeze_ui_view.part,freeze_ui_view.total,freeze_ui_view.percent);
 text(g,line,8,88,304,25,17);
 text(g,freeze_ui_cancelling?"Cancelling / closing files...":freeze_ui_view.stage==1?"Rendering audio":freeze_ui_view.stage==2?"Adding project samples":"Finishing the batch",8,119,304,25,14);
 colour(g,AM_UI_RULE);rect(g,18,156,284,8);colour(g,AM_UI_ACCENT);
 if(freeze_ui_view.percent)rect(g,18,156,freeze_ui_view.percent>=100?284:(int)(284*freeze_ui_view.percent/100),8);
 colour(g,0xffb9c1cbu);text(g,"B1 / Stop: cancel all blocks",8,189,304,25,14);
}
