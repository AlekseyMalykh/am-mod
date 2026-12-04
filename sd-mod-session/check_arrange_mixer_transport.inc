static unsigned mixer_transport_context;
int phone_native_arrange_mixer(void){return mixer_transport_context!=0;}
static void mixer_transport_press(unsigned code,int shift,int forwards){
 unsigned char e[16]={0};e[8]=code;e[9]=1;assert(song_ui_owns(PHONE_BUTTON,code,shift,1));
 int taken=song_ui_button_ticket(e,shift,song_ui_ticket());assert(taken==!forwards);if(!taken)phone_native_inject_button(code,1);
 assert(song_ui_owns(PHONE_BUTTON,code,0,0));e[9]=0;taken=song_ui_button_ticket(e,0,song_ui_ticket());assert(taken==!forwards);if(!taken)phone_native_inject_button(code,0);
 assert(!song_ui_owns(PHONE_BUTTON,code,0,0));
}
static void mixer_transport_ready(void){arrange_play_ready_at=0;arrange_play_tick();assert(arrange_play_state==2&&tr==3);arrange_play_forward_until=0;}
static void check_arrange_mixer_transport(void){
 tr=2;arrange_play_stop(0);sample_record_arrange_close();arrange_close();pt_reset();arrange_epoch=pt_epoch();pt_expect_epoch(pt_epoch());arrange_open();
 uint64_t clip;assert(pt_arr_new_pattern(0,0,0,15360,&clip));arrange_cursor=1920;arrange_play_forward_until=0;arrange_loop=arrange_loop_explicit=0;
 int saved_count=step_count,saved_steps[64][2];memcpy(saved_steps,steps,sizeof steps);
 mixer_transport_context=1;atomic_store(&shown,0);
 mixer_transport_press(0x52,0,0);assert(arrange_play_state==1&&arrange_play_from==0&&step_count==1&&steps[0][0]==ARRANGE_SLOT);mixer_transport_ready();
 mixer_transport_press(0x52,1,0);assert(arrange_play_state==3&&arrange_restart_from==1920&&tr==2);
 arrange_restart_at=now_ms();arrange_tick();assert(arrange_play_state==1&&arrange_play_from==1920);mixer_transport_ready();
 mixer_transport_press(0x51,0,1);arrange_tick();assert(!arrange_play_state&&step_count==saved_count&&!memcmp(saved_steps,steps,(size_t)saved_count*sizeof *steps));
 arrange_loop=arrange_loop_explicit=1;arrange_loop_start=3840;arrange_loop_end=7680;
 mixer_transport_press(0x52,1,0);assert(arrange_play_state==1&&arrange_play_from==3840&&arrange_play_to==7680&&steps[0][1]==64);mixer_transport_ready();
 mixer_transport_press(0x51,0,1);arrange_tick();assert(!arrange_play_state);
 /* Closing the Mixer before delivery must consume the captured Play, including its up. */
 unsigned char late[16]={0};late[8]=0x52;late[9]=1;assert(song_ui_owns(PHONE_BUTTON,0x52,0,1));mixer_transport_context=0;
 assert(song_ui_button_ticket(late,0,song_ui_ticket())&&!arrange_play_state);late[9]=0;assert(song_ui_button_ticket(late,0,song_ui_ticket()));
 assert(!song_ui_owns(PHONE_BUTTON,0x52,0,1)&&!song_ui_owns(PHONE_BUTTON,0x51,0,1));
 mixer_transport_context=1;late[9]=1;assert(song_ui_owns(PHONE_BUTTON,0x52,0,1));uint64_t stale=song_ui_ticket()+1;
 assert(song_ui_button_ticket(late,0,stale)&&!arrange_play_state);late[9]=0;assert(song_ui_button_ticket(late,0,stale)&&!atomic_load(&arrange_mixer_buttons));
 mixer_transport_context=0;atomic_store(&shown,1);arrange_loop=arrange_loop_explicit=0;
 puts("PASS Arrange Mixer transport: hidden Play/Shift+Play restart from cursor, exact Loop, paired native Stop, original Song steps restored, closed/other-origin/stale gestures cannot start Seq128");
}
