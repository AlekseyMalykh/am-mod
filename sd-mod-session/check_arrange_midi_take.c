#include "src/arrange_midi_take.h"
#include <assert.h>
#include <stdio.h>
static struct am_arrange_midi_take take;
static int64_t duration(unsigned n){int64_t value;memcpy(&value,take.events[n].data+24,8);return value;}
int main(void){
 struct step_event note={0};note.type=3;note.data[32]=35;float velocity=.75f;memcpy(note.data,&velocity,4);
 am_arrange_midi_begin(&take,3840,7);
 assert(am_arrange_midi_input(&take,0,&note,4080));
 assert(am_arrange_midi_input(&take,1,&note,4320));
 assert(am_arrange_midi_input(&take,0,NULL,4800));
 am_arrange_midi_finish(&take,5040);
 assert(!take.active&&!take.fault&&take.count==2&&take.events[0].time==240&&take.events[1].time==480);
 assert(duration(0)==720&&duration(1)==720&&!memcmp(take.events[0].data,&velocity,4));
 am_arrange_midi_begin(&take,0,8);am_arrange_midi_finish(&take,0);assert(!take.count&&!take.fault);
 am_arrange_midi_begin(&take,0,9);assert(am_arrange_midi_input(&take,0,&note,0));assert(am_arrange_midi_input(&take,0,&note,120));
 am_arrange_midi_finish(&take,120);assert(duration(0)==120&&duration(1)==1);
 am_arrange_midi_begin(&take,0,10);assert(am_arrange_midi_input(&take,0,&note,240));assert(!am_arrange_midi_input(&take,0,NULL,120)&&take.fault);
 am_arrange_midi_begin(&take,0,11);
 for(unsigned i=0;i<AM_ARRANGE_MIDI_CAPACITY;++i)assert(am_arrange_midi_input(&take,i%16,&note,i));
 assert(!am_arrange_midi_input(&take,0,&note,AM_ARRANGE_MIDI_CAPACITY)&&take.fault&&take.count==AM_ARRANGE_MIDI_CAPACITY);
 /* Quantize only starts against song time; retain measured gate and payload. */
 am_arrange_midi_begin(&take,100,12);take.grid=240;
 assert(am_arrange_midi_input(&take,0,&note,227));assert(am_arrange_midi_input(&take,0,NULL,304));
 assert(am_arrange_midi_input(&take,1,&note,361));am_arrange_midi_finish(&take,430);
 unsigned char payload[37];memcpy(payload,take.events[0].data,37);
 assert(am_arrange_midi_onset(&take,0,1000)==240&&am_arrange_midi_onset(&take,1,1000)==480);
 am_arrange_midi_quantize(&take,1000);
 assert(take.events[0].time==140&&take.events[1].time==380&&take.last==481);
 assert(duration(0)==77&&duration(1)==69&&!memcmp(payload,take.events[0].data,37));
 /* Partial last grid cell, off-grid punch-in and triplets stay in bounds. */
 am_arrange_midi_begin(&take,350,13);take.grid=240;assert(am_arrange_midi_input(&take,0,&note,351));
 am_arrange_midi_finish(&take,370);am_arrange_midi_quantize(&take,400);assert(take.events[0].time==0&&duration(0)==19);
 am_arrange_midi_begin(&take,0,14);take.grid=160;assert(am_arrange_midi_input(&take,0,&note,241));
 am_arrange_midi_finish(&take,300);am_arrange_midi_quantize(&take,1000);assert(take.events[0].time==320&&duration(0)==59);
 puts("PASS Arrange MIDI take: overlapping notes, exact timing/velocity, held Stop, retrigger, empty take, clock rollback, bounded overflow, quantized starts with unchanged gates/velocity, triplets and end bounds");
}
