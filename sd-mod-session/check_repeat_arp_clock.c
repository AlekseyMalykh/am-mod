/* Exercise the actual Chords timer with a simulated Arrange playhead. */
#include "src/chords_ui.c"
#include <assert.h>
#include <stdlib.h>
static int64_t play_tick;
static unsigned attacks,releases,step_ticks,width;
int64_t song_ui_arrange_repeat_clock(void){return play_tick;}
int64_t step_native_clock_ticks(uint64_t*s,unsigned*r){*s=0;*r=0;return 0;}
int poly_record_arp_notes(int*n,int cap,float*v){
 assert(cap>=3);n[0]=0;n[1]=4;n[2]=7;if(v)*v=1;return 3;
}
int poly_record_arp_emit(int pitch,int on,float velocity){
 (void)velocity;
 if(on){
  assert(play_tick/step_ticks==attacks/width);
  if(width==1)assert(pitch==((int[]){0,4,7})[attacks%3]);
  ++attacks;
 }else ++releases;
 return 1;
}
int workflow_synth_chords_arp_notes(int*n,unsigned cap,float*v){return poly_record_arp_notes(n,(int)cap,v);}
int workflow_synth_chords_arp_emit(int pitch,int on,float velocity){return poly_record_arp_emit(pitch,on,velocity);}
int main(void){
 void *image=calloc(1,0x71e3dc8+sizeof(void*));assert(image);chords_ui_init((uintptr_t)image);
 for(unsigned scope=0;scope<2;scope++){
  chords_scope_set(scope);chords_open();chords_set(CHORD_REPEAT,1);
  for(unsigned b=0;b<3;b++)for(unsigned up=0;up<2;up++){
   step_ticks=320u>>b;width=up?1:3;attacks=releases=0;
   chords_set(CHORD_REPEAT_RATE,am_repeat_toolbar_choice(b,1));
   chords_set(CHORD_ARP,up?ARP_UP:ARP_OFF);chords_roots(1,0);
   for(unsigned ms=0;ms<3600;ms+=4){
    play_tick=ms<2000?ms*1920/1000:3840+(ms-2000)*2400/1000;
    assert(arp_tick());
   }
   chords_roots(0,-1);assert(!arp_tick());
   assert(attacks==7680/step_ticks*width&&attacks==releases);
  }
  chords_close();
 }
 free(image);
 puts("PASS arp_tick Sample/Synth 1/8T 1/16T 1/32T, chord and Up, 120 -> 150 BPM, balanced releases");
}