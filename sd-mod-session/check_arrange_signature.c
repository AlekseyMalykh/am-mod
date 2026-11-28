#define main previous_fx_main
#include "check_fx_native.c"
#include "src/arrangement_timing.h"
#define FIELD(p,o,t) (*(t*)((char*)(p)+(o)))
static unsigned char seq[0x500],time_list[0x60],sig_node[0x20];
#undef main
int main(int argc,char**argv){
 assert(argc==2);load(argv[1]);FIELD(time_list,0x30,void*)=sig_node;FIELD(sig_node,0,void*)=time_list+0x30;FIELD(sig_node,0x10,int)=4;FIELD(sig_node,0x14,int)=960;FIELD(seq,0xe8,void*)=time_list;
 assert(arrangement_native_required_bars(base,seq,30720)==8);assert(arrangement_native_required_bars(base,seq,3841)==2);
 FIELD(sig_node,0x10,int)=6;FIELD(sig_node,0x14,int)=480;
 assert(arrangement_native_required_bars(base,seq,30720)==11);assert(arrangement_native_required_bars(base,seq,23040)==8);assert(arrangement_native_required_bars(base,seq,23041)==9);
 FIELD(sig_node,0x10,int)=3;FIELD(sig_node,0x14,int)=960;assert(arrangement_native_required_bars(base,seq,30720)==11);
 FIELD(sig_node,0x10,int)=7;FIELD(sig_node,0x14,int)=480;assert(arrangement_native_required_bars(base,seq,30720)==10);
 assert(!arrangement_native_required_bars(base,seq,0));assert(arrangement_native_required_bars(base,seq,128*3360)==128);assert(!arrangement_native_required_bars(base,seq,130*3360));
 puts("PASS real native signature conversion: Arrange 30720 ticks -> 8 bars in 4/4, 11 in 6/8 and 3/4, 10 in 7/8; exact boundary and 128-bar limits");return 0;
}
