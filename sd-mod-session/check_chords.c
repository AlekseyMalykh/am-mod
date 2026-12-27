#include "src/chords.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void expected(struct chord_config*c,unsigned root,const int*notes,int n){
 int out[CHORD_NOTES];assert(chords_make(c,root,out)==n);assert(!memcmp(out,notes,(size_t)n*sizeof(int)));
}
int main(void){
 struct chord_config diatonic={.valid=1,.root=0,.tonic=0,.types=16,.scale=0};
 {static const char*const names[]={"C","Dm","Em","F","G","Am","Bdim","C"};char label[16];
  for(unsigned i=0;i<8;++i){assert(chords_degree_name(&diatonic,i,label,sizeof label)&&!strcmp(label,names[i]));}
  diatonic.tonic=9;diatonic.scale=1;assert(chords_degree_name(&diatonic,0,label,sizeof label)&&!strcmp(label,"Am"));assert(chords_degree_name(&diatonic,1,label,sizeof label)&&!strcmp(label,"Bdim"));
  diatonic.tonic=0;diatonic.scale=0;
 }
 expected(&diatonic,1,(int[]){2,5,9},3);
 expected(&diatonic,6,(int[]){11,14,17},3);
 diatonic.scale=1;expected(&diatonic,0,(int[]){0,3,7},3);
 diatonic.scale=7;expected(&diatonic,1,(int[]){1,5,8},3);
 struct chord_config c={.valid=1,.root=0,.tonic=0,.types=1};
 int maj[]={0,4,7},minor[]={0,3,7},dim[]={0,3,6},aug[]={0,4,8},sus[]={0,5,7};
 expected(&c,0,maj,3);c.types=2;expected(&c,0,minor,3);c.types=4;expected(&c,0,dim,3);
 c.types=8;expected(&c,0,aug,3);c.types=3;expected(&c,0,sus,3);
 c.types=1;c.extensions=15;int extended[]={0,4,7,9,10,11,14};expected(&c,0,extended,7);
 c.extensions=0;c.inversion=1;int first[]={4,7,12};expected(&c,0,first,3);
 c.inversion=-1;int below[]={-5,0,4};expected(&c,0,below,3);c.inversion=0;
 for(int scale=0;scale<8;++scale){int previous=-1;for(unsigned i=0;i<8;++i){int d=chords_degree(scale,i);assert(d>previous);previous=d;}}
 c.root=6;c.semi=2;c.tonic=0;int aligned[]={4,8,11};expected(&c,0,aligned,3);
 c.root=c.semi=c.tonic=0;
 struct chord_voices voices={0};int out[CHORD_NOTES];
 assert(chords_transition(&voices,&c,0,1,out)==3);
 assert(!chords_transition(&voices,&c,0,1,out)); /* Pressure cannot retrigger. */
 assert(chords_transition(&voices,&c,4,1,out)==2); /* G shared between C and G. */
 c.types=2;c.octave=2; /* Press-time pitches survive UI changes. */
 assert(chords_transition(&voices,&c,0,0,out)==2&&out[0]==0&&out[1]==4);
 assert(chords_transition(&voices,&c,4,0,out)==3&&out[0]==7&&out[1]==11&&out[2]==14);
 assert(!voices.held);for(unsigned i=0;i<241;++i)assert(!voices.references[i]);
 assert(!chords_transition(&voices,&c,4,0,out));
 chords_open();chords_get(&c);assert(!c.latch);chords_set(CHORD_LATCH,1);chords_context(0,0,0,0,1);
 chords_parameter(13,1);chords_parameter(12,1);chords_get(&c);assert(c.types==3);
 chords_parameter(13,0);chords_parameter(12,0);chords_get(&c);assert(c.types==3);
 chords_parameter(8,1);chords_parameter(8,1);chords_get(&c);assert(c.extensions==1);
 chords_parameter(8,0);chords_parameter(8,1);chords_get(&c);assert(!c.extensions);
 chords_set(CHORD_LATCH,0);chords_parameter(8,0);chords_parameter(14,1);chords_get(&c);assert(c.types==4);
 chords_parameter(14,0);chords_get(&c);assert(c.types==16);
 chords_set(CHORD_LATCH,1);chords_set(CHORD_LATCH,0);chords_get(&c);assert(c.types==16&&chords_make(&c,1,out)==3);
 uint64_t light;assert(chords_light(0,&light)&&(uint32_t)light==0x00e060);
 assert(chords_light(9,&light)&&(uint32_t)light==0xffb830);
 assert(chords_light(15,&light)&&(uint32_t)light==0xffffff);
 chords_close();assert(!chords_light(0,&light));chords_parameter(8,0);
 chords_open();assert(chords_parameter(12,1));chords_close();chords_open();chords_close();
 assert(chords_parameter(12,0)); /* Key-up remains owned across reopen. */
 assert(!chords_parameter(12,0)&&!chords_parameter(13,1));
 /* Retune every held root together, preserving shared tones and key-ups. */
 c=(struct chord_config){.valid=1,.root=0,.tonic=0,.scale=0,.types=1};memset(&voices,0,sizeof voices);
 assert(chords_transition(&voices,&c,0,1,out)==3&&chords_transition(&voices,&c,4,1,out)==2);
 int off[CHORD_POOL_NOTES],on[CHORD_POOL_NOTES],a=0,b=0;c.types=2;
 assert(chords_revoice(&voices,&c,off,on,&a,&b,16)&&a==2&&b==2&&off[0]==4&&off[1]==11&&on[0]==3&&on[1]==10);
 assert(voices.references[127]==2);struct chord_voices saved=voices;a=b=99;
 assert(!chords_revoice(&voices,&c,off,on,&a,&b,2)&&!memcmp(&voices,&saved,sizeof voices)&&a==99&&b==99);
 assert(chords_transition(&voices,&c,0,0,out)==2&&out[0]==0&&out[1]==3);
 assert(chords_transition(&voices,&c,4,0,out)==3&&out[0]==7&&out[1]==10&&out[2]==14);
 chords_get(&c);assert(chords_gate_percent(&c)==50);chords_set(CHORD_ARP_GATE,0);chords_get(&c);assert(c.arp_gate==5);chords_set(CHORD_ARP_GATE,127);chords_get(&c);assert(c.arp_gate==95);chords_set(CHORD_ARP_GATE,50);
 puts("PASS atomic live revoice: shared tones retained, updated releases, capacity rejection leaves ledger unchanged, Gate bounds");
 puts("PASS chords, extensions, inversions, scale roots, tuning alignment, shared ownership, release snapshots and palette");return 0;
}
