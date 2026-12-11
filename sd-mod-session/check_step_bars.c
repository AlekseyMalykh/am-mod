#define main original_steps_main
#include "check_steps.c"
#undef main

static unsigned bars_commands;
static int bars_dispatch(void*p,uintptr_t result[2]){
    assert(FIELD((void*)result[0],0,uintptr_t)==base+0x6e41e40);
    ++bars_commands;return dispatch_command(p,result);
}
static int saw_bars,saw_fine,saw_value;
static void bars_rect(void*g,int x,int y,int w,int h){
    (void)g;assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=240);
}
static void bars_text(void*g,const uint64_t*s,int x,int y,int w,int h,int flags,int lines,float scale){
    const char*label=(const char*)(uintptr_t)*s;
    if(x==4&&y==200){saw_bars|=!strcmp(label,"Bars");saw_fine|=!strcmp(label,"Bars Fine");}
    if(x==4&&y==214&&!strcmp(label,"5"))saw_value=1;
    draw_text(g,s,x,y,w,h,flags,lines,scale);
}
int main(int argc,char**argv){
    struct sigaction action={0};action.sa_sigaction=fault;action.sa_flags=SA_SIGINFO;
    sigaction(SIGSEGV,&action,NULL);sigaction(SIGBUS,&action,NULL);sigaction(SIGILL,&action,NULL);
    phase="Steps Bars setup";
    assert(argc==2);load_elf(argv[1],0x1800000000ULL);setup();
    /* Native shortening snapshots the sequence's time-signature list. */
    FIELD(seq,0xe8,void*)=time_list;
    steps=want_steps=1;menu=0;follow=0;grid=2;sound=9;velocity=87;hold(19);step_native_tick();
    stub(0x19d0a00,bars_dispatch);__builtin___clear_cache((char*)base,(char*)base+0x7500000);
    unsigned char k1[16]={[8]=0x10};
    FIELD(seq,0x200,int)=1;
    for(unsigned shifted=0;shifted<2;++shifted){
        phase=shifted?"Steps fine Bars":"Steps coarse Bars";
        step_native_requested(0x31,shifted);
        for(unsigned v=0;v<128;++v){
            int previous=FIELD(seq,0x200,int),expected=shifted?(int)v+1:1<<(v/16);
            unsigned commands=bars_commands;k1[9]=(unsigned char)v;
            assert(step_native_owns(0x10)&&step_native_control(k1,step_native_ticket()));
            assert(FIELD(seq,0x200,int)==expected&&bars_commands==commands+(expected!=previous));
            assert(sound==9&&grid==2&&velocity==87&&cursor==19&&page==1&&!tree()->size);
        }
    }
    /* A queued Shift+K1 retains its fine meaning after Shift-up. */
    phase="queued fine Bars";
    step_native_requested(0x31,1);uint64_t fine_ticket=step_native_ticket();step_native_requested(0x31,0);
    k1[9]=4;assert(step_native_control(k1,fine_ticket)&&FIELD(seq,0x200,int)==5);
    /* Releasing Shift alone must not round an exact odd length. */
    step_native_tick();assert(FIELD(seq,0x200,int)==5);
    unsigned commands=bars_commands;assert(step_native_reset_knob(0,0)&&step_native_reset_knob(0,1));
    assert(FIELD(seq,0x200,int)==5&&bars_commands==commands);
    /* Exercise the production LCD cells rather than a label-only helper. */
    phase="Bars LCD painter";
    stub(0x102d5e0,draw_colour);stub(0x102e000,bars_rect);
    stub(0x1082810,draw_font_make);stub(0x102dca0,draw_font_use);stub(0x1070d60,draw_font_end);stub(0x10817b0,bars_text);
    __builtin___clear_cache((char*)base,(char*)base+0x7500000);
    draw_file=tmpfile();assert(draw_file);
    step_native_paint(surface,(void*)1);assert(saw_bars&&!saw_fine&&saw_value);
    saw_value=0;step_native_requested(0x31,1);step_native_paint(surface,(void*)1);assert(saw_fine&&saw_value);
    fclose(draw_file);draw_file=NULL;step_native_requested(0x31,0);
    puts("PASS Steps Bars: all128 K1 values -> 1/2/4/8/16/32/64/128, all128 Shift+K1 values -> exact1..128, native length command with correct Undo manager, unchanged sound/grid/velocity/cursor/events, no redundant command, queued Shift and odd-length preservation, structural reset inert; real LCD Bars/Fine value5 visible");
    return 0;
}
