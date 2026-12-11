#include "src/arrange_music_owner.h"
static unsigned music_before,music_after,music_pulses,music_inside;
static void*music_expected_engine;
static double music_expected_bpm;
static unsigned music_throw;
extern void check_music_throw_pulse(void);
extern void check_music_catch_clock(void(*)(void*,void*,unsigned),void*,void*,unsigned);
extern void __register_frame(const void*);
void am_arrange_music_owner_before(const struct am_arrange_music_block*b){
 assert(!music_inside&&b->engine==music_expected_engine&&b->rate==44100&&b->frames==128&&b->frame==1234000);
 music_inside=1;++music_before;assert(!music_pulses);
 if(music_expected_bpm){double bps;memcpy(&bps,(char*)b->clock+0x158,8);assert(fabs(bps*60-music_expected_bpm)<.0001);}
}
void am_arrange_music_owner_after(const struct am_arrange_music_block*b){
 assert(music_inside&&b->engine==music_expected_engine&&music_pulses==2);music_inside=0;++music_after;
}
static void music_pulse(void*p,uint64_t frame,unsigned frames){(void)p;assert(frame==1234000&&frames==128);if(music_throw){music_inside=0;check_music_throw_pulse();}++music_pulses;}
extern void check_arrange_music_callsite(void*,void*,void*,unsigned);
static unsigned independent_clicks,independent_click_offset,independent_click_note;
static float independent_click_velocity;
static void independent_click(void*program,unsigned offset,unsigned kind,void*ctx,const void*event){
 assert(program&&kind==0x7ffffff5u&&!ctx);++independent_clicks;independent_click_offset=offset;
 independent_click_note=*(const unsigned char*)event;memcpy(&independent_click_velocity,(const char*)event+8,4);
}
static void check_independent_metronome(void){
 phase="independent Arrange native metronome";
 unsigned char metro[0x338]={0},transport[0x118]={0},bar[0xe8]={0},program[8]={0};
 uintptr_t methods[73]={0};methods[72]=(uintptr_t)independent_click;void*p=methods;memcpy(program,&p,8);p=program;memcpy(metro+0x328,&p,8);
 metro[0x4b]=1;transport[0x88]=1;int mode=2,sound=128,beats=4,ticks=960;int64_t interval=960,at=0;
 memcpy(metro+0x118,&mode,4);memcpy(metro+0x208,&sound,4);memcpy(metro+0x330,&interval,8);memcpy(bar+0xe0,&beats,4);memcpy(bar+0xe4,&ticks,4);
 FN(0x21012f0,void(*)(void*,unsigned,void*,void*,unsigned))(metro,96,transport,bar,0);
 assert(independent_clicks==1&&independent_click_offset==96&&independent_click_note==128&&independent_click_velocity==1.f);
 at=960;memcpy(transport+0xb8,&at,8);FN(0x21012f0,void(*)(void*,unsigned,void*,void*,unsigned))(metro,37,transport,bar,0);
 assert(independent_clicks==2&&independent_click_offset==37&&fabsf(independent_click_velocity-.3f)<1e-6f);
 mode=1;memcpy(metro+0x118,&mode,4);FN(0x21012f0,void(*)(void*,unsigned,void*,void*,unsigned))(metro,0,transport,bar,0);assert(independent_clicks==2);
 mode=3;memcpy(metro+0x118,&mode,4);metro[0x4b]=0;FN(0x21012f0,void(*)(void*,unsigned,void*,void*,unsigned))(metro,0,transport,bar,0);assert(independent_clicks==2);
 puts("PASS independent metronome adapter: real stock21012f0, private value transport/bar snapshots, exact offsets96/37, selected native sound, bar accent and beat velocity, record-only and disabled gating; no Seq128");
}
static void check_music_owner(void){
 check_independent_metronome();
 phase="live music owner before voice render";
 /* The isolated loader maps bytes, rather than dlopen(), so libgcc needs
  * the pinned ELF's unwind table explicitly before throwing through stock. */
 __register_frame((void*)(base+0x6275af0));
 unsigned char owner[0x5c8]={0},engine[0x800]={0},clock[0x8a0]={0},rate[0x58]={0},pulse[0x80]={0};
 const unsigned offsets[]={0x108,0x160,0x1b8,0x210};
 for(unsigned i=0;i<4;++i){void*property=clock+offsets[i];FN(0x236f0d0,void(*)(void*))(property);assert(!pthread_mutex_init((pthread_mutex_t*)((char*)property+32),NULL));}
 uintptr_t methods[3]={0,0,(uintptr_t)music_pulse};void*p=methods;memcpy(pulse,&p,8);
 p=pulse;memcpy(clock+0xf8,&p,8);memcpy(clock+0x100,&p,8);
 p=rate;memcpy(clock+0xc0,&p,8);float hz=44100;memcpy(rate+80,&hz,4);
 memcpy(pulse+48,&hz,4);FN(0x2142f90,void(*)(void*,double))(clock,87.5);
 unsigned frames=128;uint64_t frame=1234000;memcpy(clock+72,&frames,4);memcpy(clock+64,&frame,8);
 p=engine;memcpy(owner+0x5c0,&p,8);p=clock;memcpy(owner+0x588,&p,8);memcpy(engine+0x788,&p,8);music_expected_engine=engine;
 /* Execute the real production BL and relay. Only the continuation after
  * the call is replaced, so this fixture need not construct the full host. */
 unsigned char saved[8];memcpy(saved,(void*)(base+0x18dbf0c),8);
 assert(!mprotect((void*)((base+0x18dbf0c)&~(uintptr_t)4095),4096,PROT_READ|PROT_WRITE|PROT_EXEC));
 const uint32_t end[]={0xaa1403fe,0xd65f03c0};memcpy((void*)(base+0x18dbf0c),end,8);
 __builtin___clear_cache((char*)base+0x18dbf0c,(char*)base+0x18dbf14);
 check_arrange_music_callsite(clock,(void*)(base+0x18dbf08),owner,128);
 assert(music_before==1&&music_after==1&&music_pulses==2&&!music_inside);
 am_arrange_music_owner_render();unsigned threads[3];am_arrange_music_owner_threads(threads);assert(threads[0]==1&&!threads[1]&&!threads[2]);
 am_arrange_music_owner_render();am_arrange_music_owner_threads(threads);assert(threads[2]==1);
 /* Bad native binding must preserve the stock clock and suppress consumers. */
 p=NULL;memcpy(engine+0x788,&p,8);music_pulses=0;
 check_arrange_music_callsite(clock,(void*)(base+0x18dbf08),owner,128);
 assert(music_before==1&&music_after==1&&music_pulses==2);
 // Actual production tempo adapter must select Continue's BPM before either
 // stock pulse processor runs, after any native pending BPM publication.
 unsigned char player[0xc8]={0},sequence[0x488]={0},position[0x138]={0},transport[0x150]={0};
 uintptr_t running_methods[4]={0,0,0,(uintptr_t)fixture_is_running};void*playing=running_methods;p=&playing;memcpy(transport+0x148,&p,8);
 p=transport;memcpy(engine+0x768,&p,8);p=player;memcpy(engine+0x448,&p,8);p=sequence;memcpy(player+0xc0,&p,8);int slot=127;memcpy(sequence+0x480,&slot,4);
 p=position;memcpy(engine+0x790,&p,8);p=clock;memcpy(engine+0x788,&p,8);
 struct am_arrange_tempo_point curve[]={{0,120,AM_TEMPO_LINEAR},{960,180,AM_TEMPO_STEP},{1920,90,AM_TEMPO_STEP}};
 assert(am_arrange_tempo_publish(curve,3,0));assert(am_arrange_independent_publish(base,track_data,NULL,0,3840,1));
 am_arrange_independent_start_at(1920);fixture_running=1;music_expected_bpm=90;music_pulses=0;
 check_arrange_music_callsite(clock,(void*)(base+0x18dbf08),owner,128);
 am_arrange_independent_clear();fixture_running=0;music_expected_bpm=87.5;music_pulses=0;
 check_arrange_music_callsite(clock,(void*)(base+0x18dbf08),owner,128);music_expected_bpm=0;
 // A native pulse exception must not leave the thread permanently nested.
 music_throw=1;music_pulses=0;check_music_catch_clock(am_arrange_music_owner_clock,clock,owner,128);music_throw=0;music_pulses=0;
 check_arrange_music_callsite(clock,(void*)(base+0x18dbf08),owner,128);assert(music_pulses==2&&!music_inside);
 unsigned stats[4];am_arrange_music_owner_stats(stats);assert(stats[0]==5&&stats[1]==1&&stats[2]==0&&stats[3]==5);
 memcpy((void*)(base+0x18dbf0c),saved,8);__builtin___clear_cache((char*)base+0x18dbf0c,(char*)base+0x18dbf14);
 puts("PASS live music owner: production BL/relay preserves x19 owner and w21 frames; real native clock invokes both pulse processors once, entry BPM90 before pulses and Stop restores87.5, stale binding rejected without suppressing stock; no retained model pointers");
}
