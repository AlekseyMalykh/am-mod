#define main unused_steps_main
#include "check_steps.c"
#undef main
#include "src/seq_mutes.h"
static unsigned fixture_arrange_service;
int song_ui_arrange_service_active(void){return fixture_arrange_service!=0;}
int main(int argc,char**argv){
    assert(argc==2);load_elf(argv[1],0x1800000000ULL);
    FIELD(clock_object,0,uintptr_t)=base+NOW_VPTR;FIELD(clock_object,0x258,void*)=engine;
    FIELD(engine,0x790,void*)=native_position;FIELD(engine,0x768,void*)=play_facade;
    FIELD(play_facade,0x188,void*)=record_state;FIELD(play_facade,0x148,void*)=playing_interface;
    playing_vtable[3]=base+0x1445640;FIELD(playing_interface,0,void*)=playing_vtable;
    FIELD(playing_interface,0x1f0,unsigned char)=1;FIELD(record_state,0x9e8,int)=0;
    static unsigned char player[0xc8],playing_seq[0x490],chain[8],position_model[0x148];static uintptr_t chain_methods[10];
    FIELD(native_position,0x130,int64_t)=32640;FIELD(engine,0x450,int)=-1;
    FIELD(engine,0x448,void*)=player;FIELD(player,0xc0,void*)=playing_seq;
    FIELD(playing_seq,0,uintptr_t)=base+0x6ecdff0;FIELD(playing_seq,0x480,int)=127;
    FIELD(playing_seq,0x348,int64_t)=96000;
    FIELD(engine,0x418,void*)=chain;FIELD(chain,0,void*)=chain_methods;chain_methods[9]=base+0x1577e70;
    /* Native NowPosition refuses source/BBT access before project binding.
     * Deliberately unreadable source pointers must be ignored in that phase. */
    FIELD(clock_object,0x260,void*)=position_model;
    FIELD(engine,0x448,void*)=(void*)1;FIELD(engine,0x418,void*)=(void*)1;
    struct step_transport_view early;step_native_clock(clock_object);step_native_transport_view(&early);assert(early.sequence==-1&&!early.song);
    FIELD(engine,0x448,void*)=player;FIELD(engine,0x418,void*)=chain;FIELD(position_model,0x140,void*)=playing_seq;
    static unsigned char project[0x1400],ordinary[2][0x490];FIELD(ordinary[0],0x480,int)=3;FIELD(ordinary[1],0x480,int)=6;
    FN(0x236f0d0,void(*)(void*))(project+0x178);FN(0x13cf750,void(*)(void*,void*))(project+0x178,ordinary[0]);
    struct step_transport_view view;step_native_clock(clock_object);step_native_transport_view(&view);
    assert(view.state==3&&view.song&&view.sequence==127&&view.tick==32640&&view.bar==-1&&view.beat==-1);
    int64_t progress,duration;assert(step_native_transport_progress(&progress,&duration)&&progress==32640&&duration==96000);
    FIELD(engine,0x668,int64_t)=123456;step_native_clock(clock_object);
    assert(step_native_transport_progress(&progress,&duration)&&progress==32640&&duration==96000);
    FIELD(engine,0x668,int64_t)=0;
    FIELD(playing_seq,0x348,int64_t)=2880;step_native_clock(clock_object);
    assert(step_native_transport_progress(&progress,&duration)&&progress==960&&duration==2880);
    FIELD(playing_seq,0x348,int64_t)=96000;
    assert(FN(0x2909ce0,int(*)(void*))(project)==3);
    music_reset();for(unsigned i=0;i<128;++i)FIELD(program,0x14a8+i*4,int)=(int)i;
    assert(music_sequence_pad_toggle(3,42)==1&&music_sequence_pad_toggle(127,43)==1);
    seq_mutes_refresh(program,ordinary[0]);struct step_event e={0};e.data[32]=42;
    assert(seq_mutes_current()==3&&!seq_mutes_event_muted(&e));e.data[32]=43;assert(seq_mutes_event_muted(&e));
    FN(0x13cf750,void(*)(void*,void*))(project+0x178,ordinary[1]);
    FIELD(native_position,0x130,int64_t)=33600;step_native_clock(clock_object);step_native_transport_view(&view);
    assert(FN(0x2909ce0,int(*)(void*))(project)==6&&view.sequence==127&&view.tick==33600);
    seq_mutes_refresh(program,ordinary[1]);assert(seq_mutes_current()==6&&seq_mutes_event_muted(&e));
    fixture_arrange_service=1;step_native_clock(clock_object);seq_mutes_refresh(program,ordinary[1]);assert(!seq_mutes_event_muted(&e));
    e.data[32]=42;assert(!seq_mutes_event_muted(&e));e.data[32]=43;
    fixture_arrange_service=0;step_native_clock(clock_object);seq_mutes_refresh(program,ordinary[1]);assert(seq_mutes_event_muted(&e));
    FIELD(engine,0x450,int)=99;FIELD(playing_seq,0x480,int)=2;chain_methods[9]=base+0x1577e80;step_native_clock(clock_object);step_native_transport_view(&view);
    assert(view.sequence==2&&!view.song&&view.state==3);
    FIELD(record_state,0x9e8,int)=1;step_native_clock(clock_object);step_native_transport_view(&view);assert(view.state==7);
    FIELD(playing_interface,0x1f0,unsigned char)=0;step_native_clock(clock_object);step_native_transport_view(&view);assert(view.state==6);
    assert(!step_native_transport_progress(&progress,&duration));
    FIELD(record_state,0x9e8,int)=0;FIELD(playing_seq,0x480,int)=128;step_native_clock(clock_object);step_native_transport_view(&view);assert(view.state==2&&view.sequence==-1);
    FIELD(player,0xc0,void*)=NULL;step_native_clock(clock_object);step_native_transport_view(&view);assert(view.sequence==-1);
    assert(!step_native_transport_progress(&progress,&duration));
    puts("PASS actual ARM transport snapshot: playing-source getter, Song flag, independent native editor property, continuous ticks, real Play/Record/Stop predicates and invalid-source guard");return 0;
}
