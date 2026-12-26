static _Atomic unsigned repeat_host,repeat_host_pressed;
void music_ui_repeat_host_cancel(void){atomic_store(&repeat_host,0);atomic_store(&repeat_host_pressed,0);atomic_store(&repeat_held,0);}
void music_ui_repeat_host_requested(unsigned down){
 unsigned was=atomic_exchange(&repeat_host_pressed,down!=0);
 if(down&&!was)atomic_fetch_xor(&repeat_host,1u);
 atomic_store(&repeat_held,atomic_load(&repeat_host)!=0);
}
int music_ui_repeat_host_owned(void){return atomic_load(&repeat_host)!=0;}
