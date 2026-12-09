#define main unused_steps_main
#include "check_steps.c"
#undef main
#include "src/seq_mutes.h"
#include "src/arrange_transport.h"
static int64_t adapter_start;
static int adapter_stop;
static void arrange_play_start(int64_t from){adapter_start=from;}
static void arrange_play_stop(int signal){adapter_stop=signal;}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Waddress" /* Fixture includes the real definitions in this TU. */
#include "src/arrange_transport_native.inc"
#pragma GCC diagnostic pop

static unsigned fixture_arrange_service;
#include "check_arrange_native_boundaries.inc"
int song_ui_arrange_service_active(void){return fixture_arrange_service!=0;}
int main(int argc,char**argv){
    assert(argc==2);setbuf(stdout,NULL);struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};sigaction(SIGSEGV,&sa,NULL);sigaction(SIGABRT,&sa,NULL);load_elf(argv[1],0x1800000000ULL);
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
    uint64_t serial=0;unsigned running=0;
    int64_t raw=arrange_transport_clock(&serial,&running);
    fprintf(stderr,"Arrange adapter: native Song offset=123456, sequence tick=32640, adapter tick=%lld\n",(long long)raw);
    assert(raw==32640&&running&&serial&&arrange_transport_state()==3);
    struct am_arrange_transport_view arranged={0};
    assert(am_arrange_transport_position(raw,3840,0,96000,&arranged)&&arranged.position==36480);
    arrange_transport_play(3840);arrange_transport_stop(1);assert(adapter_start==3840&&adapter_stop==1);

    assert(step_native_transport_progress(&progress,&duration)&&progress==32640&&duration==96000);
    for(unsigned lap=1;lap<4;++lap){FIELD(engine,0x668,int64_t)=(int64_t)lap*15360;FIELD(native_position,0x130,int64_t)=240;step_native_clock(clock_object);assert(arrange_transport_clock(NULL,&running)==240&&running);assert(am_arrange_transport_position(240,3840,19200,96000,&arranged)&&arranged.position==4080);}
    FIELD(native_position,0x130,int64_t)=32640;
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
    assert(view.sequence==2&&!view.song&&view.state==3);running=99;assert(arrange_transport_clock(NULL,&running)==-1&&!running);
    FIELD(record_state,0x9e8,int)=1;step_native_clock(clock_object);step_native_transport_view(&view);assert(view.state==7);
    FIELD(playing_interface,0x1f0,unsigned char)=0;step_native_clock(clock_object);step_native_transport_view(&view);assert(view.state==6);
    assert(!step_native_transport_progress(&progress,&duration));
    FIELD(record_state,0x9e8,int)=0;FIELD(playing_seq,0x480,int)=128;step_native_clock(clock_object);step_native_transport_view(&view);assert(view.state==2&&view.sequence==-1);
    FIELD(player,0xc0,void*)=NULL;step_native_clock(clock_object);step_native_transport_view(&view);assert(view.sequence==-1);
    assert(!step_native_transport_progress(&progress,&duration));
    /* Real signature getters and observable tick setter; Seq 128 only. */
    FIELD(seq,0xe8,void*)=time_list;FIELD(seq,0x480,int)=127;
    FIELD(time_list,0x30,void*)=sig_node;FIELD(sig_node,0,void*)=time_list+0x30;
    FIELD(sig_node,0x10,int)=4;FIELD(sig_node,0x14,int)=960;
    void*property=seq+0x2f8;FIELD(property,8,void*)=(char*)property+8;FIELD(property,16,void*)=(char*)property+8;
    clip_property(seq,0x350);clip_property(seq,0x3a8);
    FIELD(seq,0x348,int64_t)=19200;
    assert(arrangement_native_required_bars(base,seq,16320)==5);
    assert(arrangement_native_playback_length(base,seq,5,16320)); /* 1.1 -> 5.2 */
    assert(FN(0x29571f0,int64_t(*)(void*))(seq)==16320);
    assert(arrangement_native_playback_length(base,seq,4,15360)); /* 1.1 -> 5.1 */
    assert(FN(0x29571f0,int64_t(*)(void*))(seq)==15360);
    assert(arrangement_native_playback_length(base,seq,1,1)&&FN(0x29571f0,int64_t(*)(void*))(seq)==1);
    assert(arrangement_native_playback_length(base,seq,5,0)&&FN(0x29571f0,int64_t(*)(void*))(seq)==19200); /* ordinary Play restores capacity */
    FIELD(sig_node,0x10,int)=6;FIELD(sig_node,0x14,int)=480;
    assert(arrangement_native_playback_length(base,seq,2,4001)&&FN(0x29571f0,int64_t(*)(void*))(seq)==4001);
    assert(!arrangement_native_playback_length(base,seq,1,4001)&&FN(0x29571f0,int64_t(*)(void*))(seq)==4001);
    FIELD(seq,0x480,int)=2;assert(arrangement_native_playback_length(base,seq,2,2000)&&FN(0x29571f0,int64_t(*)(void*))(seq)==4001);
    puts("PASS Arrange exact native length: 5.2 / 5.1, one-tick and 6/8 windows use real observable setter and getter; regular playback restores rounded capacity; other sequences untouched");
    phase="native Clip boundaries";check_native_clip_boundaries();
    phase="native Sequence loop consumer";check_native_sequence_boundaries();
    phase="native EventList loop period";check_native_event_period();
    phase="native stopped seek";check_stopped_native_seek();
    puts("PASS actual ARM transport snapshot: playing-source getter, Song flag, independent native editor property, continuous ticks, real Play/Record/Stop predicates and invalid-source guard");return 0;
}
