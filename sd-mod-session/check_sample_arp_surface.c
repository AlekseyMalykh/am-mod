#define _GNU_SOURCE
/* Production Sample/NR visibility decision with actual native call sites. */
#include "src/repeat_toolbar.h"
static uint64_t fixture_now=1000;
#define AM_REPEAT_NOW_MS fixture_now
#include "src/music_ui.c"
#include <assert.h>
#include <sys/mman.h>
static int selected_chord_rate=-1;
static unsigned paint_ink,paint_lines;static int paint_x;
static void paint_colour(void*g,unsigned c){(void)g;paint_ink=c;}
static void paint_rect(void*g,int x,int y,int w,int h){(void)g;(void)w;if(y==35&&h==3&&paint_ink==0xff000000){++paint_lines;paint_x=x;}}
static void paint_string(uint64_t*s,const char*t){*s=(uintptr_t)t;}
static void paint_font(uint64_t*f,int face,float size){(void)face;(void)size;*f=0;}
static void paint_set(void*g,const uint64_t*f){(void)g;(void)f;}
static void paint_text(void*g,const uint64_t*s,int x,int y,int w,int h,int a,int l,float scale){(void)g;(void)s;(void)x;(void)y;(void)w;(void)h;(void)a;(void)l;(void)scale;}
static void paint_drop(uint64_t*p){(void)p;}

void chords_get(struct chord_config*c){memset(c,0,sizeof *c);}
void chords_set(int field,int value){assert(field==CHORD_REPEAT_RATE);selected_chord_rate=value;}
static int sample_token,repeat_token,project_token;
static int sample_show=1,repeat_show,project_show,sample_block,repeat_block;
static int showing(void*p){return p==&sample_token?sample_show:p==&repeat_token?repeat_show:p==&project_token?project_show:0;}
static int blocked(void*p){return p==&sample_token?sample_block:p==&repeat_token?repeat_block:0;}
static void stub(unsigned off,void*fn){uint32_t ops[]={0x58000050,0xd61f0200};memcpy((void*)(base+off),ops,8);memcpy((void*)(base+off+8),&fn,8);}
int main(void){
 void*mem=mmap(NULL,0x1200000,7,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(mem!=MAP_FAILED);base=(uintptr_t)mem;
 stub(0x112fd50,showing);stub(0x112f6b0,blocked);__builtin___clear_cache(mem,(char*)mem+0x1200000);
 stub(0x102d5e0,paint_colour);stub(0x102e000,paint_rect);stub(0xf535c0,paint_string);stub(0x1082810,paint_font);
 stub(0x102dca0,paint_set);stub(0x10817b0,paint_text);stub(0x1070d60,paint_drop);stub(0xf0a290,paint_drop);
 __builtin___clear_cache(mem,(char*)mem+0x1200000);
 sample=&sample_token;repeat_root=&repeat_token;project=&project_token;
 assert(music_ui_sample_performance_available());
 music_ui_requested(0x0b,1);sample_block=1;repeat_show=0;
 assert(music_ui_sample_performance_available()); /* NR Down precedes its first paint. */
 repeat_show=1;
 assert(!visible(sample)&&music_ui_repeat_held()&&music_ui_sample_performance_available());
 /* Another dialog on top, Project, hidden Sample and Sequence never capture. */
 repeat_block=1;assert(!music_ui_sample_performance_available());repeat_block=0;
 project_show=1;assert(!music_ui_sample_performance_available());project_show=0;
 sample_show=0;assert(!music_ui_sample_performance_available());sample_show=1;
 atomic_store(&seq_active,1);assert(!music_ui_sample_performance_available());atomic_store(&seq_active,0);
 key_page=1;assert(!music_ui_sample_performance_available());key_page=0;
 music_ui_requested(0x0b,0);repeat_show=sample_block=0;
 assert(!music_ui_repeat_held()&&music_ui_sample_performance_available());
 for(unsigned shifted=0;shifted<2;++shifted)for(unsigned b=0;b<3;++b){
  static const unsigned expected[2][3]={{480,240,120},{320,160,80}};
  music_ui_requested(0x31,(int)shifted);music_ui_requested(0x0b,1);
  assert(music_ui_repeat_button(0x0c+b,1)&&music_ui_repeat_ticks()==expected[shifted][b]);
  paint_lines=0;music_ui_repeat_toolbar_paint(NULL);assert(paint_lines==1&&paint_x==am_ui_x(b)+10);
  music_ui_requested(0x0b,0); /* Releasing NR first still consumes B Up. */
  assert(music_ui_repeat_button(0x0c+b,0)&&!music_ui_repeat_button(0x0c+b,0));
 }
 music_ui_requested(0x31,0);
 assert(music_ui_repeat_button_at(0x0d,1,1,1)&&music_ui_repeat_ticks()==160);
 assert(music_ui_repeat_button_at(0x0d,0,1,0));
 atomic_store(&repeat_explicit,0);repeat_native_hint("1/16");assert(music_ui_repeat_ticks()==240);
 assert(music_ui_repeat_pick(1)&&music_ui_repeat_ticks()==480);repeat_native_hint("1/16");assert(music_ui_repeat_ticks()==480);
 assert(music_ui_repeat_pick(3)&&music_ui_repeat_ticks()==240);repeat_native_hint("1/8");assert(music_ui_repeat_ticks()==240);
 for(unsigned b=0;b<3;++b){assert(music_ui_repeat_button_at(0x6b+b,1,1,0));assert(music_ui_repeat_button_at(0x6b+b,0,1,0));}
 music_ui_repeat_host_requested(1);assert(music_ui_repeat_host_owned()&&music_ui_repeat_held()&&music_ui_sample_performance_available());
 fixture_now+=400;music_ui_repeat_host_requested(0);assert(!music_ui_repeat_host_owned()&&!music_ui_repeat_held());
 lights=1;music_ui_repeat_host_requested(1);sample_lights_tick(0,0);assert(lights==1);
 fixture_now+=400;music_ui_repeat_host_requested(0);sample_lights_tick(1,0);assert(lights==1);
 music_ui_requested(0x0b,1);sample_block=1;repeat_show=1;sample_lights_tick(0,0);assert(lights==1);
 project_show=1;sample_lights_tick(0,1);assert(lights==0);project_show=0;
 lights=1;repeat_block=1;sample_lights_tick(0,0);assert(lights==0);repeat_block=0;
 repeat_show=sample_block=0;music_ui_requested(0x0b,0);lights=1;sample_show=0;sample_lights_tick(0,0);assert(lights==0);sample_show=1;
 puts("PASS Sample Scales tab survives host/native NR hold and release; real page/modal departure clears it");

 puts("PASS explicit NR choices survive stale native popup repaint hints; both B button code families and host Sample NR state");
 static const unsigned choices[2][3]={{1,3,5},{2,4,6}},ticks[]={960,480,320,240,160,120,80};
 for(unsigned shifted=0;shifted<2;++shifted)for(unsigned b=0;b<3;++b){am_repeat_toolbar_pick(b,shifted);unsigned picked=choices[shifted][b];assert(music_ui_repeat_ticks()==ticks[picked]&&selected_chord_rate==(int)picked&&!music_ui_repeat_held());}
 puts("PASS real B1-B3/Shift repeat choices: 1/8,1/8T,1/16,1/16T,1/32,1/32T; choosing a division never presses NR");
 munmap(mem,0x1200000);puts("PASS Sample performance survives native NR modal; unrelated modal, Project, hidden Sample and Sequence rejected");
}
