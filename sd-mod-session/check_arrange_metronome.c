#define main unused_engine_main
#include "check_fx_native.c"
#undef main
#include "src/voice_guard.c"
static unsigned custom_recording,hits;
int song_ui_arrange_recording(void){return custom_recording;}
static void click(void*engine,unsigned offset,unsigned tag,unsigned track,void*event){
 (void)engine;(void)offset;(void)tag;(void)track;assert(event);++hits;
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
 F(metro,0x4b,unsigned char)=0;custom_recording=1;hits=0;metronome_render(metro,0,transport,bar,0);assert(!hits);
 assert(voice_guard_install(base)); /* Includes frozen callsite/prologue validation and real relay patch. */
 puts("PASS native Arrange metronome: actual pinned native click gate, Off/Record/Play/Both, native record retained, disabled metronome silent and hook installation verified");
}
