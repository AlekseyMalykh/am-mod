#include <stdatomic.h>
#include <assert.h>
#include <stdio.h>
static _Atomic unsigned repeat_held;
#include "src/repeat_latch.inc"
int main(void){assert(!music_ui_repeat_host_owned());music_ui_repeat_host_requested(1);assert(music_ui_repeat_host_owned()&&repeat_held);music_ui_repeat_host_requested(1);assert(music_ui_repeat_host_owned());music_ui_repeat_host_requested(0);assert(music_ui_repeat_host_owned()&&repeat_held);music_ui_repeat_host_requested(1);assert(!music_ui_repeat_host_owned()&&!repeat_held);music_ui_repeat_host_requested(0);assert(!repeat_held);music_ui_repeat_host_requested(1);music_ui_repeat_host_requested(0);music_ui_repeat_host_cancel();assert(!repeat_held&&!music_ui_repeat_host_owned());puts("PASS Note Repeat latch: first press/release retains toolbar gate; duplicate down ignored; second press closes; context cancel clears ownership");}
