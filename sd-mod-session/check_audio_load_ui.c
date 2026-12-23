#define main header_fixture_main
#include "check_headers.c"
#undef main
static unsigned rows,fullmax,unavailable,reads_failed;
int am_audio_load_read(unsigned point,uint64_t out[AM_LOAD_VALUES]){
 if(reads_failed)return 0;
 memset(out,0,AM_LOAD_VALUES*sizeof *out);
 out[AM_LOAD_CALLS]=10;out[AM_LOAD_WALL]=30000000;out[AM_LOAD_CPU]=1000000;
 out[AM_LOAD_MAX_WALL]=4000000;out[AM_LOAD_MAX_CPU]=200000;
 out[AM_LOAD_IDLE_CALLS]=9;out[AM_LOAD_BUDGET]=2902494;
 out[AM_LOAD_MAX_PERMILLE]=1378;out[AM_LOAD_LATE]=2;
 return point<AM_LOAD_POINTS;
}
static void load_caption(void*g,const uint64_t*s,int x,int y,int w,int h,int flags,int lines,float scale){
 (void)g;(void)flags;(void)lines;(void)scale;
 assert(x>=0&&y>=0&&x+w<=320&&y+h<=240);
 const char*t=(const char*)(uintptr_t)*s;
 if(strstr(t,"idle 9"))++rows;
 if(strstr(t,"Full max wall 4.00 / CPU 0.20 ms"))++fullmax;
 if(strstr(t,"timing unavailable"))++unavailable;
}
int main(void){
 void*memory=mmap(NULL,0x1200000,7,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(memory!=MAP_FAILED);base=(uintptr_t)memory;
 stub(0x102d5e0,ink);stub(0x102e000,fill);stub(0xf535c0,string_make);
 stub(0xf0a290,discard);stub(0x1082810,font_make);stub(0x102dca0,font_use);
 stub(0x1070d60,discard);stub(0x10817b0,load_caption);
 __builtin___clear_cache(memory,(char*)memory+0x1200000);
 uint64_t values[8];assert(developer_audio_budget(values)&&values[0]==10&&values[3]==2&&values[5]==1378);
 developer_tab=3;developer_paint((void*)1);assert(rows==9);
 developer_tab=1;developer_paint((void*)1);assert(fullmax==1);
 reads_failed=1;assert(!developer_audio_budget(values));developer_paint((void*)1);assert(unavailable==1);
 munmap(memory,0x1200000);
 puts("PASS production load UI: nine synth rows, full wall/CPU, coherent failure handling,320x240 text bounds");
}
