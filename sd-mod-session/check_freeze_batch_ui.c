#define _POSIX_C_SOURCE 200809L
#include "src/pattern_tools.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
enum {B1=0x0c,B3=0x0e};
static unsigned active,answer=1,cancelled;static uint64_t clock_ms=10;
static struct pt_freeze_view view={1,1,3,15};static char draws[2048],toast[100];
static uint64_t now_ms(void){return clock_ms;}
static void say(const char*s){snprintf(toast,sizeof toast,"%s",s);}
static void colour(void*g,unsigned c){(void)g;(void)c;}
static void rect(void*g,int x,int y,int w,int h){(void)g;(void)x;(void)y;(void)h;assert(w>=0&&w<=320);}
static void text(void*g,const char*s,int x,int y,int w,int h,float size){(void)g;(void)x;(void)y;(void)w;(void)h;(void)size;assert(strlen(draws)+strlen(s)+2<sizeof draws);strcat(draws,s);strcat(draws,"\n");}
#pragma weak pt_freeze_busy
#pragma weak pt_freeze_poll
#pragma weak pt_freeze_status
#pragma weak pt_freeze_cancel
#pragma weak pt_freeze_error
static _Atomic unsigned arrange_export_busy;
static void arrange_export_paint(void*g){(void)g;}
#include "src/arrange_freeze_ui.inc"
int pt_freeze_busy(void){return active;}
int pt_freeze_status(struct pt_freeze_view*out){*out=view;return active;}
int pt_freeze_poll(unsigned*p){*p=55;if(answer!=1)active=0;return answer;}
void pt_freeze_cancel(void){++cancelled;}
const char*pt_freeze_error(void){return "Freeze cancelled";}
int main(void){
 active=1;arrange_freeze_ui_tick();assert(atomic_load(&freeze_ui_busy));song_ui_freeze_paint((void*)1);
 assert(strstr(draws,"Block 1 of 3 / 15%")&&strstr(draws,"Rendering audio"));
 view=(struct pt_freeze_view){2,3,3,94};arrange_freeze_ui_tick();draws[0]=0;song_ui_freeze_paint((void*)1);assert(strstr(draws,"Adding project samples"));
 assert(freeze_ui_capture(B1,1)&&freeze_ui_button(B1,1)&&cancelled==1);
 answer=-1;arrange_freeze_ui_tick();assert(!atomic_load(&freeze_ui_busy)&&strstr(toast,"cancelled"));
 // A captured down/release from batch 1 must not cancel a newer batch.
 active=1;answer=1;arrange_freeze_ui_tick();assert(freeze_ui_button(B1,1)&&cancelled==1);
 assert(freeze_ui_capture(B1,0)&&freeze_ui_button(B1,0));
 assert(freeze_ui_capture(0x51,1)&&freeze_ui_button(0x51,1)&&cancelled==2&&freeze_ui_button(0x51,0));
 view=(struct pt_freeze_view){3,3,3,98};arrange_freeze_ui_tick();draws[0]=0;song_ui_freeze_paint((void*)1);assert(strstr(draws,"Cancelling / closing files"));
 answer=2;arrange_freeze_ui_tick();assert(!atomic_load(&freeze_ui_busy)&&strstr(toast,"Freeze complete: 3 blocks"));
 draws[0]=0;song_ui_freeze_paint((void*)1);assert(strstr(draws,"Freeze complete"));
 clock_ms+=5000;draws[0]=0;song_ui_freeze_paint((void*)1);assert(!draws[0]);
 puts("PASS Freeze batch UI: part/total, registration and commit stages, one completion, cancel all, stale button pair cannot cancel next batch, overlay expiry; independent of Song visibility");
}
