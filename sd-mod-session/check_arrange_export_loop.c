/* Actual native Sequence render loop and sequence-input entry. The source
 * clock, PCM generator and encoder are controlled, not device DSP. */
#include "check_pad_freeze_loop.c"
#include "src/arrange_export_private.h"
extern void am_arrange_pad_initialized(void*);
extern void am_arrange_pad_registered(void*,void*);
extern int am_arrange_pad_voice_mix(void*,float*,float*);
static unsigned char exported_voices[8][0x1000];static float exported_gain[8][2];
static unsigned arrange_seen;static int64_t arrange_ticks[8];
static double arrange_bpm;
static void arrange_tempo(void*p,double bpm){assert(p==mixer_owner&&bpm==120);arrange_bpm=bpm;}
static void arrange_note(void*t,int64_t tick,void*e){
 if(outside){++outside_calls;return;}
 assert(t==track&&e&&arrange_seen<8&&F(e,48,unsigned char)==60);
 arrange_ticks[arrange_seen]=tick;
 am_arrange_pad_initialized(exported_voices[arrange_seen]);am_arrange_pad_registered(program,exported_voices[arrange_seen]);
 assert(am_arrange_pad_voice_mix(exported_voices[arrange_seen],exported_gain[arrange_seen],exported_gain[arrange_seen]+1));

 /* 211a230 passes its x2 frame offset to the native dispatcher. */
 ++arrange_seen;
}
static void arrange_mix(void*m,void*audio,int frames){
 assert(m==mixer&&frames==128&&arrange_bpm==120);
 float l[128],r[128];for(unsigned n=0;n<128;++n){l[n]=blocks<10?.25f:0;r[n]=-l[n];}
 assert(am_arrange_export_private_mix(l,r,128,0,1));F(target,8,void*)=audio;
}
static void arrange_close(void*p){assert(p==target);am_arrange_export_private_close(p);++closes;}
void check_arrange_export_loop_init(const char*path,uintptr_t*out,void**services){
 check_pad_freeze_loop_init(path,out,services);freeze_mode=0;
 F(things,0xb8,void*)=program;F(track,0xbb8,void*)=program;F(program,0xdc8,const char*)="program";
 patch(0x2142f90,arrange_tempo);patch(0x29cb250,arrange_note);patch(0x2226fb0,arrange_mix);patch(0x18b4500,arrange_close);
}
uint64_t check_arrange_export_loop(void){
 memset(context,0,sizeof context);notes=blocks=writes=foreign_notes=closes=arrange_seen=0;written=0;tap_mode=0;
 F(context,0x398,unsigned)=44100;F(context,0x70,void*)=thread_owner;F(context,0x88,void*)=audio_info;
 F(context,0x9f8,uint64_t)=44100;F(context,0xa38,void*)=target;F(target,8,void*)=target;
 FN(0x18b9ee0,void(*)(void*,void*,void*))(context,settings,target);
 assert(closes==1&&!foreign_notes);return written;
}
unsigned check_arrange_export_notes(void){return arrange_seen;}
int64_t check_arrange_export_tick(unsigned n){assert(n<arrange_seen);return arrange_ticks[n];}

float check_arrange_export_gain(unsigned n,unsigned channel){assert(n<arrange_seen&&channel<2);return exported_gain[n][channel];}
