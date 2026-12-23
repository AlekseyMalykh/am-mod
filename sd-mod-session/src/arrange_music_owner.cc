#include "arrange_music_owner.h"
#include <math.h>
#include <atomic>
#include <string.h>
#include <pthread.h>

static uintptr_t image;
using std::atomic_load;
using std::atomic_store;
using std::atomic_fetch_add;
using std::atomic_load_explicit;
using std::atomic_fetch_add_explicit;
using std::memory_order_acquire;
using std::memory_order_release;
static thread_local unsigned depth;
static std::atomic<unsigned> blocks{0},rejected{0},nested{0},callbacks{0};
extern "C" void am_arrange_independent_before_music(void*) __attribute__((weak));
static std::atomic<uintptr_t> music_thread{0};
static std::atomic<unsigned> music_serial{0},same_thread{0},different_thread{0},missing_phase{0};
static thread_local unsigned seen_music;
struct MusicDepth {
 MusicDepth(){++depth;}
 ~MusicDepth(){--depth;}
 MusicDepth(const MusicDepth&)=delete;
 MusicDepth&operator=(const MusicDepth&)=delete;
};
void am_arrange_music_owner_render(void){
 unsigned serial=atomic_load_explicit(&music_serial,memory_order_acquire);
 if(!serial||serial==seen_music){atomic_fetch_add(&missing_phase,1);return;}
 seen_music=serial;
 atomic_fetch_add((uintptr_t)pthread_self()==atomic_load(&music_thread)?&same_thread:&different_thread,1);
}
void am_arrange_music_owner_threads(unsigned out[3]){
 out[0]=atomic_load(&same_thread);out[1]=atomic_load(&different_thread);out[2]=atomic_load(&missing_phase);
}
static void*pointer(void*p,unsigned off){void*v;memcpy(&v,(char*)p+off,8);return v;}
int am_arrange_music_owner_supported(uintptr_t base){
 /* The call belongs only to live processing. Offline calls 18b5550/18b98a0
  * retain their original target. x19 is the live owner, w21 buffer length.
  * The same block holds owner+118 mutex, drains Engine commands at 18dbe7c,
  * processes this clock and subsequently renders voices at 18dc00c. */
 static const uint32_t live[]={0xf942c660,0x94219b3e,0xf942e260};
 static const uint32_t drain[]={0xf9411661,0xb901885f,0x91002021,0x9420e361};
 static const uint32_t process[]={0xd503233f,0xa9bb7bfd,0x910003fd,0xa90153f3};
 return base&&!memcmp((void*)(base+0x18dbf04),live,sizeof live)&&
  !memcmp((void*)(base+0x18dbe70),drain,sizeof drain)&&
  !memcmp((void*)(base+0x2142c00),process,sizeof process);
}
void am_arrange_music_owner_bind(uintptr_t base){image=base;}
void am_arrange_music_owner_stats(unsigned out[4]){
 out[0]=atomic_load(&blocks);out[1]=atomic_load(&rejected);
 out[2]=atomic_load(&nested);out[3]=atomic_load(&callbacks);
}
extern "C" void am_arrange_playback_invalid(void) __attribute__((weak));
void am_arrange_music_owner_clock(void*clock,void*owner,unsigned frames){
 struct am_arrange_music_block b{};
 unsigned valid=0;
 if(!depth&&clock&&owner&&frames&&frames<=8192){
  void*engine=pointer(owner,0x5c0),*rate=pointer(clock,0xc0);
  unsigned count;float hz=0;
  memcpy(&count,(char*)clock+72,4);
  if(rate)memcpy(&hz,(char*)rate+80,4);
  if(engine&&pointer(engine,0x788)==clock&&pointer(owner,0x588)==clock&&
     count==frames&&isfinite(hz)&&hz>=8000&&hz<=192000&&hz==(unsigned)hz){
   b.engine=engine;b.clock=clock;b.owner=owner;b.frames=frames;b.rate=(unsigned)hz;
   memcpy(&b.frame,(char*)clock+64,8);valid=1;
  }
 }
 if(depth)atomic_fetch_add(&nested,1);
 else if(!valid)atomic_fetch_add(&rejected,1);
 if(!valid&&!depth&&am_arrange_playback_invalid)am_arrange_playback_invalid();
 MusicDepth scope;
 if(valid){
  atomic_fetch_add(&blocks,1);atomic_store(&music_thread,(uintptr_t)pthread_self());atomic_fetch_add_explicit(&music_serial,1,memory_order_release);
  // Apply Arrange's entry BPM after native pending-tempo publication, BEFORE
  // the pulse generators consume this buffer. Their tick callbacks must not
  // re-enter clock/property mutation. No plan means no stock tempo override.
  if(am_arrange_independent_before_music)am_arrange_independent_before_music(b.engine);
  if(am_arrange_music_owner_before){am_arrange_music_owner_before(&b);atomic_fetch_add(&callbacks,1);}
 }
 ((void(*)(void*))(image+0x2142c00))(clock);
 if(valid&&am_arrange_music_owner_after)am_arrange_music_owner_after(&b);
}
