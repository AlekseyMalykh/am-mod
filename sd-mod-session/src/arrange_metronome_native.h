#ifndef AM_ARRANGE_METRONOME_NATIVE_H
#define AM_ARRANGE_METRONOME_NATIVE_H
#include <stdint.h>
#include <string.h>
/* Armed/waiting is not recording. Count-in uses its own explicit emitter. */
static inline unsigned am_arrange_metronome_record_gate(unsigned midi_phase,unsigned capture_running){
 return midi_phase==2||capture_running!=0;
}
/* Pinned 1.3.0.12 native gate. Value-only temporary transport/bar; no native
 * transport mutation. Preserves native sound, enable, volume and mode.
 * Native 0x2133870 returns recorder state == 0: the fifth emitter argument
 * is NOT recording. Native mode labels at 0x21018d0 are 0 Off,1 Play,
 * 2 Record,3 Record + Play. Keep our public helper recording-positive. */
static inline void am_arrange_metronome_click(uintptr_t image,void*metro,unsigned offset,
 int64_t tick,unsigned beats,unsigned ticks,unsigned recording){
 unsigned char transport[0x118]={0},bar[0xe8]={0};
 transport[0x88]=1;memcpy(transport+0xb8,&tick,8);
 memcpy(bar+0xe0,&beats,4);memcpy(bar+0xe4,&ticks,4);
 ((void(*)(void*,unsigned,void*,void*,unsigned))(image+0x21012f0))(metro,offset,transport,bar,!recording);
}
static inline void am_arrange_metronome_count_click(uintptr_t image,void*metro,unsigned offset,
 unsigned accent,unsigned per_bar){
 int64_t interval=0;memcpy(&interval,(char*)metro+0x330,8);
 if(interval<80||interval>3840)return;
 /* The native emitter accepts only multiples of its selected division.
  * PCM already schedules count-in beats: use that division only to encode
  * one accepted accented/unaccented hit, including 7/8 with a 1/4 setting. */
 am_arrange_metronome_click(image,metro,offset,accent?0:interval,per_bar,(unsigned)interval,1);
}
#endif
