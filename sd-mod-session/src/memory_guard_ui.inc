/* Power-off has its own save/error screen and button handling. The
 * playback interlock stays active. On return, show any outstanding notice. */
static int memory_power_screen(void){
#ifdef MPC_POWER_BUTTON
 return power_control_busy();
#else
 return 0;
#endif
}
static struct am_memory_guard memory_guard;
static _Atomic unsigned memory_blocked,memory_notice,memory_ack,memory_reshow,memory_pairs[112];
int music_ui_memory_gate(unsigned code,unsigned down){
 if(code>=112)return 0;
 if(!down)return atomic_exchange(memory_pairs+code,0)!=0;
 if(memory_power_screen())return 0;
 unsigned blocked=atomic_load(&memory_blocked),notice=atomic_load(&memory_notice);
 if((blocked&&(code==0x52||code==0x50||code==0x49))||(notice&&(code==0x0c||code==0x0d||code==0x0e))){
  atomic_store(memory_pairs+code,1);
  if(notice&&code==0x0e)atomic_store(&memory_ack,1);
  else if(blocked)atomic_store(&memory_reshow,1);
  return 1;
 }return 0;
}
void music_ui_memory_tick(void){
 static uint64_t sampled,painted;struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
 uint64_t now=(uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;
 unsigned repaint_all=0;
 if(!sampled||now-sampled>=100){
  sampled=now;uint64_t used,limit,available;am_memory_guard_sample(&used,&limit,&available);
  unsigned was_blocked=memory_guard.blocked;
  if(am_memory_guard_update(&memory_guard,used,limit,available)){
   am_memory_snapshot("guard-stop");
   /* The UI owner executes the same transport Stop as the physical button.
    * Keep the process/project alive; never signal or restart the application. */
   atomic_store(&memory_blocked,1);atomic_store(&memory_notice,1);
   if(song_ui_memory_stop)song_ui_memory_stop();
   if(phone_native_transport_stop)phone_native_transport_stop();
   fprintf(stderr,"MEMORY_GUARD playback_stopped pressure=%llu limit=%llu available=%llu\n",
    (unsigned long long)used,(unsigned long long)limit,(unsigned long long)available);
   repaint_all=1;
  }
  if(was_blocked&&!memory_guard.blocked){
   atomic_store(&memory_notice,0);atomic_store(&memory_reshow,0);repaint_all=1;
   am_memory_snapshot("guard-recovered");
  }
  atomic_store(&memory_blocked,memory_guard.blocked);
 }
 if(atomic_exchange(&memory_ack,0)){atomic_store(&memory_notice,0);repaint_all=1;}
 if(atomic_exchange(&memory_reshow,0)){atomic_store(&memory_notice,1);repaint_all=1;}
 if(!memory_power_screen()&&atomic_load(&memory_notice)&&now-painted>=250){painted=now;repaint_all=1;}
 if(repaint_all&&transport_display)FN(0x1149880,void(*)(void*,uint64_t,uint64_t))(transport_display,0,((uint64_t)240<<32)|320u);
}
static void memory_guard_paint(void*g){
 if(memory_power_screen()||!atomic_load(&memory_notice))return;
 AM_UI_NATIVE_BUTTONS(g);text(g,"Close",214,2,104,25,13);
 colour(g,AM_UI_PANEL);rect(g,10,53,300,142);colour(g,0xffff5d50u);rect(g,10,53,300,3);
 text(g,"LOW MEMORY",22,65,276,24,19);
 colour(g,0xffffffffu);text(g,"Playback stopped. Project stays open.",22,94,276,20,12);
 text(g,"Save project; unload samples or FX.",22,117,276,20,12);
 char line[80];snprintf(line,sizeof line,"Memory: %llu / %llu MiB",(unsigned long long)(memory_guard.used/AM_MEMORY_MIB),(unsigned long long)(memory_guard.limit/AM_MEMORY_MIB));
 colour(g,0xffffc247u);text(g,line,22,141,276,19,12);
 colour(g,0xffaaaaaau);text(g,"B3: close / continue editing",22,168,276,18,12);
}

