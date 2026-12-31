#include "src/chords.h"
#include "src/chords_ui.h"
#include "src/music_ui.h"
#include "src/performance_keys.h"
#include <stdio.h>
#include <assert.h>
void note_native_repaint_sample(void){}
int note_native_request_poly(void){return 1;}
void note_native_button_requested(unsigned c,unsigned d){(void)c;(void)d;}
int music_lighting_levels_state(unsigned*a,unsigned*b,unsigned*c){*a=*b=1;*c=0;return 1;}
static int button(unsigned code,int down){
 unsigned char e[16]={0};e[8]=code;e[9]=down;
 if(music_ui_repeat_button(code,down))return 1;
 return chords_ui_button_at(e,1000);
}
static unsigned interval,pattern,ons,offs,active;
static int edge(void*user,unsigned key,const struct am_keys_note*n,int down,int64_t tick){
 (void)user;unsigned mask=1u<<key,width=pattern==7?3:1;
 if(down){
  assert(!(active&mask)&&tick==(ons/width)*interval);
  if(pattern==1)assert(n->pitch==60+(int)(ons%3));
  active|=mask;++ons;
 }else{
  assert((active&mask)&&tick==(offs/width)*interval+interval/2);
  active&=~mask;++offs;
 }
 return 1;
}
static void check_grid(void){
 struct am_performance_keys keys;am_keys_reset(&keys);
 struct am_keys_note notes[]={{60,60,90},{61,61,90},{62,62,90}};
 ons=offs=active=0;
 assert(am_keys_step(&keys,1,pattern,interval,0,edge,NULL));
 assert(am_keys_press(&keys,0,notes,3,0,edge,NULL));
 /* 4 ms UI callbacks, tempo changes at bar two, 960 PPQ. */
 for(unsigned ms=0;ms<3600;ms+=4){
  int64_t tick=ms<2000?ms*1920/1000:3840+(ms-2000)*2400/1000;
  assert(am_keys_step(&keys,1,pattern,interval,tick,edge,NULL));
 }
 assert(ons==(7680/interval)*(pattern==7?3:1)&&offs==ons&&!active);
 assert(am_keys_release(&keys,0,7680,edge,NULL));
}
int main(void){
 static const unsigned expected[2][3]={{480,240,120},{320,160,80}};
 for(unsigned scope=0;scope<2;scope++){
  chords_scope_set(scope);chords_open();chords_set(CHORD_REPEAT,1);
  for(unsigned shift=0;shift<2;shift++){
   if(shift)assert(button(0x31,1));
   for(unsigned b=0;b<3;b++)for(unsigned alt=0;alt<2;alt++){
    unsigned code=(alt?0x6b:0x0c)+b;
    assert(button(code,1)&&button(code,0));
    struct chord_config c;chords_get(&c);
    interval=music_ui_repeat_ticks();
    printf("scope=%u Shift=%u code=%x got=%u expected=%u\n",scope,shift,code,interval,expected[shift][b]);fflush(stdout);
    assert(c.repeat&&interval==expected[shift][b]&&chords_arp_rate_ticks[chords_arp_rate(&c)]==interval);
    for(pattern=1;pattern<=7;pattern++)check_grid();
   }
   if(shift)assert(button(0x31,0));
  }
  chords_close();
 }
 puts("PASS Sample/Synth, six divisions, two button families, seven patterns, two bars 120 -> 150 BPM");
}
