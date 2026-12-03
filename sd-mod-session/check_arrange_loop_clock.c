#include "src/arrange_loop_clock.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 struct am_arrange_loop_clock c={.length=960};
 assert(am_arrange_loop_poll(&c,0)==0&&am_arrange_loop_poll(&c,959)==0);
 assert(am_arrange_loop_poll(&c,960)==1&&c.pass==1&&c.phase==0);
 assert(am_arrange_loop_poll(&c,1440)==0&&am_arrange_loop_poll(&c,1920)==1&&c.pass==2);
 assert(am_arrange_loop_poll(&c,1919)==-1);
 c=(struct am_arrange_loop_clock){.length=960};assert(am_arrange_loop_poll(&c,900)==0&&am_arrange_loop_poll(&c,10)==1&&c.pass==1);
 assert(am_arrange_loop_poll(&c,20)==0&&am_arrange_loop_poll(&c,15)==-1);
 c=(struct am_arrange_loop_clock){.length=960};assert(am_arrange_loop_poll(&c,960)==-1);
 assert(am_arrange_loop_poll(&c,0)==0&&am_arrange_loop_poll(&c,1920)==-1);
 c=(struct am_arrange_loop_clock){0};assert(am_arrange_loop_poll(&c,0)==-1);
 puts("PASS Loop clock: cumulative and sequence-local wraps, exact boundary, repeated sample, rollback, invalid clock and skipped-lap refusal");
}
