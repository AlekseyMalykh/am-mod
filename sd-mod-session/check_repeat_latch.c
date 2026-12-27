#include <stdatomic.h>
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
static _Atomic unsigned repeat_held;
static uint64_t stamp=1000;
#define AM_REPEAT_NOW_MS stamp
#include "src/repeat_latch.inc"
int main(void){
 assert(!music_ui_repeat_host_owned());music_ui_repeat_host_requested(1);assert(music_ui_repeat_host_owned());music_ui_repeat_host_requested(1);stamp+=100;music_ui_repeat_host_requested(0);assert(music_ui_repeat_host_owned());
 music_ui_repeat_host_requested(1);assert(music_ui_repeat_host_owned());stamp+=100;music_ui_repeat_host_requested(0);assert(!music_ui_repeat_host_owned());
 music_ui_repeat_host_requested(1);stamp+=500;music_ui_repeat_host_requested(0);assert(!music_ui_repeat_host_owned());
 music_ui_repeat_host_requested(1);stamp+=100;music_ui_repeat_host_requested(0);assert(music_ui_repeat_host_owned());music_ui_repeat_host_requested(1);stamp+=500;music_ui_repeat_host_requested(0);assert(!music_ui_repeat_host_owned());
 music_ui_repeat_host_requested(1);music_ui_repeat_host_cancel();stamp+=100;music_ui_repeat_host_requested(0);assert(!music_ui_repeat_host_owned()&&!repeat_held);
 puts("PASS Note Repeat tap/hold: tap latches, second tap closes, hold/release closes from either state, duplicate edges ignored, cancel rejects delayed Up");
}
