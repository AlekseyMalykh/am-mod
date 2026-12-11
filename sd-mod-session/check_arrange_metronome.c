#define main unused_engine_main
#include "check_fx_native.c"
#undef main
#include "src/voice_guard.c"
#include "src/arrange_metronome_native.h"
static unsigned custom_recording,hits;
static unsigned last_offset;static float last_accent;
int song_ui_arrange_recording(void){return custom_recording;}
static void click(void*engine,unsigned offset,unsigned tag,unsigned track,void*event){
 (void)engine;(void)tag;(void)track;assert(event);last_offset=offset;last_accent=F(event,8,float);++hits;
}
int main(int argc,char**argv){
 assert(argc==2);load(argv[1]);image=base;
 unsigned char metro[0x340]={0},transport[0x120]={0},bar[0xf0]={0},engine[8]={0};uintptr_t vtable[80]={0};
 F(engine,0,void*)=vtable;vtable[72]=(uintptr_t)click;
 F(metro,0x4b,unsigned char)=1;F(metro,808,void*)=engine;F(metro,816,int64_t)=960;F(metro,520,unsigned)=128;
 F(transport,136,unsigned char)=1;F(bar,224,int)=4;F(bar,228,int)=960;
 for(unsigned mode=0;mode<4;++mode)for(unsigned recording=0;recording<2;++recording){
  F(metro,280,unsigned)=mode;custom_recording=recording;hits=0;
  metronome_render(metro,0,transport,bar,0);
  assert(hits==(mode==3||(mode==1&&recording)||(mode==2&&!recording)));
 }
 F(metro,280,unsigned)=1;custom_recording=0;hits=0;metronome_render(metro,0,transport,bar,1);assert(hits==1);
 for(unsigned mode=0;mode<4;++mode){
  F(metro,280,unsigned)=mode;
  for(unsigned division=480;division<=1920;division*=2){F(metro,816,int64_t)=division;
   for(unsigned beat=0;beat<7;++beat){hits=0;am_arrange_metronome_count_click(base,metro,beat*11,beat==0,7);
    assert(hits==(mode==1||mode==3));if(hits){assert(last_offset==beat*11);assert(last_accent==(beat==0?1.f:.3f));}
   }
  }
 }
 F(metro,816,int64_t)=960;
 F(metro,0x4b,unsigned char)=0;custom_recording=1;hits=0;metronome_render(metro,0,transport,bar,0);assert(!hits);
 assert(voice_guard_install(base)); /* Includes frozen callsite/prologue validation and real relay patch. */
 puts("PASS native Arrange metronome: actual pinned native click gate, Off/Record/Play/Both, native record retained, disabled metronome silent and hook installation verified");
}
