/* UI owner. Chords retains its Shift; replay one complete native history gesture
 * without routing it through the mode-switch hooks or dropping its key-up. */
int phone_native_chords_history(void*event){
 if(!on_ui()||!event)return 0;
 unsigned code=FIELD(event,8,unsigned char);if(code!=0x36&&code!=0x37)return 0;
#ifdef MPC_SONG_UI
 if(song_ui_performance_history(code==0x37?-1:1))return 1;
#endif
 unsigned char history[16],shift[16];memcpy(history,event,16);memcpy(shift,event,16);shift[8]=0x31;
 int injected=!atomic_load(&native_buttons_down[0x31]);
 if(injected){shift[9]=1;forward_buttons(shift);}
 history[9]=1;forward_buttons(history);history[9]=0;forward_buttons(history);
 if(injected){shift[9]=0;forward_buttons(shift);}
 return 1;
}
