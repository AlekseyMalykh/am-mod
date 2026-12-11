#define main header_main
#include "check_headers.c"
#undef main
static unsigned applied,published;static int reject;
typedef float (*volume_setter)(void*,const float*);
static float accepted_level;
static float accept_volume(void*p,const float*v){(void)p;++applied;if(reject)return NAN;accepted_level=*v;return *v;}
static void publish_volume(void*p,float v){++published;FIELD(p,0x50,float)=v;}
static unsigned char app[0xe0],audio[0x150],core[0x520],owner[0x5c8],engine[0x790],clock_object[8],metro[0x2b0];
static void native_ready(int ready){
 FIELD((void*)base,0x71e3dc8,void*)=ready?app:NULL;
 FIELD(app,0,uintptr_t)=base+0x6e07288;FIELD(app,0xd8,void*)=audio;
 FIELD(audio,0,uintptr_t)=base+0x6e0c430;FIELD(audio,0x148,void*)=core;
 FIELD(core,0,uintptr_t)=base+0x6e0cf38;FIELD(core,0x518,void*)=owner;
 FIELD(owner,0x5c0,void*)=engine;FIELD(owner,0x588,void*)=clock_object;
 FIELD(engine,0x788,void*)=clock_object;FIELD(engine,0x748,void*)=metro;
 FIELD(metro,0x230+0x68,uintptr_t)=1;FIELD(metro,0x230+0x70,volume_setter)=accept_volume;
 FIELD(metro,0x230+0x50,float)=.96f;
}
int main(void){
 void*mem=mmap(NULL,0x7200000,7,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(mem!=MAP_FAILED);base=(uintptr_t)mem;
 stub(0x13bb930,publish_volume);
 music_reset();assert(music_metronome_volume()==80);
 native_ready(0);metrovolume_restore();assert(!applied);
 native_ready(1);metrovolume_restore();assert(metrovolume_percent()==80);
 assert(metrovolume_set(23)&&music_metronome_volume()==23&&metrovolume_percent()==23);
 static struct music_project saved;music_snapshot(&saved);assert(saved.metronome_volume==23);
 music_reset();metrovolume_restore();assert(metrovolume_percent()==80);
 music_replace(&saved);metrovolume_restore();assert(metrovolume_percent()==23&&accepted_level==.23f);
 unsigned count=applied;metrovolume_restore();assert(count==applied);
 assert(metrovolume_set(0));music_snapshot(&saved);music_reset();music_replace(&saved);metrovolume_restore();assert(metrovolume_percent()==0);
 assert(metrovolume_set(100));music_snapshot(&saved);music_reset();music_replace(&saved);
 native_ready(0);metrovolume_restore();native_ready(1);reject=1;metrovolume_restore();assert(metrovolume_percent()==96);
 reject=0;metrovolume_restore();assert(metrovolume_percent()==100);
 assert(!metrovolume_set(101)&&music_metronome_volume()==100);
 reject=1;assert(!metrovolume_set(10)&&music_metronome_volume()==100);reject=0;
 assert(published>0);puts("PASS metronome volume: new project 80, per-project restore 23/0/100, delayed readiness and rejected setter retry");
 return 0;
}
