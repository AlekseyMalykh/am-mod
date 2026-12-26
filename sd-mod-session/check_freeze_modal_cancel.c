#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define B1 0x0c
#define B3 0x0e
struct pt_freeze_view {unsigned stage,part,total,percent;};
static unsigned backend_busy=1,backend_status=1,cancelled,draws,repaints;
static uint64_t stamp=1000;static void*screen=(void*)1;static _Atomic unsigned arrange_export_busy;
static uint64_t now_ms(void){return stamp;}
static int pt_freeze_busy(void){return backend_busy;}
int pt_freeze_status(struct pt_freeze_view*v){*v=(struct pt_freeze_view){1,1,1,0};return 1;}
static int pt_freeze_poll(unsigned*p){*p=0;return backend_status;}
static void pt_freeze_cancel(void){++cancelled;}
static const char*pt_freeze_error(void){return "cancelled";}
static void repaint(void*p){assert(p==screen);++repaints;}
static void say(const char*s){assert(s);}
static void colour(void*g,uint32_t c){(void)g;(void)c;}
static void rect(void*g,int x,int y,int w,int h){(void)g;(void)x;(void)y;(void)w;(void)h;++draws;}
static void text(void*g,const char*s,int x,int y,int w,int h,int f){(void)g;(void)s;(void)x;(void)y;(void)w;(void)h;(void)f;}
static void arrange_export_paint(void*g){(void)g;}
#include "src/arrange_freeze_ui.inc"
int main(void){
 arrange_freeze_ui_tick();assert(atomic_load(&freeze_ui_busy));song_ui_freeze_paint((void*)1);assert(draws);draws=0;
 assert(freeze_ui_capture(B1,1)&&freeze_ui_button(B1,1)&&cancelled==1);song_ui_freeze_paint((void*)1);assert(!draws&&backend_busy);assert(freeze_ui_button(B1,0));
 arrange_freeze_ui_tick();song_ui_freeze_paint((void*)1);assert(!draws&&atomic_load(&freeze_ui_busy));assert(!freeze_ui_capture(B3,1));
 backend_busy=0;arrange_freeze_ui_tick();assert(!atomic_load(&freeze_ui_busy)&&!freeze_ui_until&&repaints);song_ui_freeze_paint((void*)1);assert(!draws);
 backend_busy=1;arrange_freeze_ui_tick();song_ui_freeze_paint((void*)1);assert(draws&&!freeze_ui_dismissed);draws=0;
 backend_busy=0;arrange_freeze_ui_tick();song_ui_freeze_paint((void*)1);assert(!draws&&!atomic_load(&freeze_ui_busy));
 puts("PASS Cancel immediately dismisses Freeze modal; native cleanup ownership retained; backend retirement clears stale busy; next request draws normally");
}
