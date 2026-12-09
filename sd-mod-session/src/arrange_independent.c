#include "arrange_independent.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#define CAP AM_ARRANGE_INDEPENDENT_CAPACITY
#define SLOTS 3u
#define ENTRY 0x211aa30u
#define SOURCE 0x7ffffff7u /* the stock player's own event source (18b01f0) */

struct plan {
 void *track;uintptr_t track_vptr;
 int64_t span;uint64_t epoch;unsigned count;
 struct step_event events[CAP];
};
static struct plan plans[SLOTS];
static _Atomic(struct plan*) active;
static _Atomic unsigned generation;
static unsigned next_slot; /* UI owner */
static uintptr_t image_base;
void (*am_arrange_independent_original)(void*,unsigned,int64_t,void*);

/* Audio owner state. */
static unsigned seen_generation;
static void *last_engine;
static int64_t last_limit,last_tick;
static unsigned have_last;
static _Atomic unsigned emitted,late,refused;
/* Device diagnostics, printed by clear(): why a plan did (not) play. */
static _Atomic unsigned calls,not_service,still,locates,wraps,advances;
static _Atomic long long first_lead;static _Atomic unsigned have_lead;
static int64_t last_advance;

static int service_playing(void *engine){
 void *player=*(void**)((char*)engine+0x448);
 void *seq=player?*(void**)((char*)player+0xc0):NULL;
 return seq&&*(int*)((char*)seq+0x480)==127;
}
static int64_t local_tick(void *engine){
 void *position=*(void**)((char*)engine+0x790);
 if(!position)return -1;
 return *(int64_t*)((char*)position+0x130);
}

int am_arrange_independent_publish(uintptr_t image,void *track,const struct step_event *events,
                                   unsigned count,int64_t span,uint64_t epoch){
 if(!image||!track||count>CAP||(count&&!events)||span<=0)return 0;
 image_base=image;
 struct plan *current=atomic_load_explicit(&active,memory_order_acquire);
 /* Three slots: the audio owner reads at most the active plan and, for the
  * remainder of one engine tick, the previous one. */
 struct plan *p=plans+next_slot;
 if(p==current){next_slot=(next_slot+1)%SLOTS;p=plans+next_slot;}
 next_slot=(next_slot+1)%SLOTS;
 p->track=track;p->track_vptr=*(uintptr_t*)track;p->span=span;p->epoch=epoch;p->count=count;
 if(count)memcpy(p->events,events,count*sizeof *events);
 /* Insertion sort is enough: the renderer already emits in time order. */
 for(unsigned i=1;i<count;++i){struct step_event e=p->events[i];unsigned j=i;
  while(j&&p->events[j-1].time>e.time){p->events[j]=p->events[j-1];--j;}p->events[j]=e;}
 atomic_store_explicit(&active,p,memory_order_release);
 atomic_fetch_add_explicit(&generation,1,memory_order_acq_rel);
 fprintf(stderr,"ARRANGE_INDEPENDENT publish events=%u span=%lld epoch=%llu track=%p\n",
  count,(long long)span,(unsigned long long)epoch,track);
 return 1;
}

void am_arrange_independent_clear(void){
 if(!atomic_load_explicit(&active,memory_order_acquire))return;
 atomic_store_explicit(&active,NULL,memory_order_release);
 atomic_fetch_add_explicit(&generation,1,memory_order_acq_rel);
 fprintf(stderr,"ARRANGE_INDEPENDENT clear emitted=%u late=%u refused=%u\n",
  atomic_load(&emitted),atomic_load(&late),atomic_load(&refused));
 fprintf(stderr,"ARRANGE_INDEPENDENT diag calls=%u not_service=%u still=%u advances=%u locates=%u wraps=%u first_lead=%lld\n",
  atomic_load(&calls),atomic_load(&not_service),atomic_load(&still),atomic_load(&advances),atomic_load(&locates),atomic_load(&wraps),
  atomic_load(&have_lead)?atomic_load(&first_lead):-1LL);
 atomic_store(&emitted,0);atomic_store(&late,0);atomic_store(&refused,0);
 atomic_store(&calls,0);atomic_store(&not_service,0);atomic_store(&still,0);atomic_store(&locates,0);
 atomic_store(&wraps,0);atomic_store(&advances,0);atomic_store(&have_lead,0);
}

unsigned am_arrange_independent_active(void){
 return atomic_load_explicit(&active,memory_order_acquire)!=NULL;
}

static unsigned first_at(const struct plan *p,int64_t tick){
 unsigned lo=0,hi=p->count;
 while(lo<hi){unsigned mid=(lo+hi)/2;if(p->events[mid].time<tick)lo=mid+1;else hi=mid;}
 return lo;
}

static void emit_range(void *engine,const struct plan *p,int64_t from,int64_t to,
                       int64_t base_tick,int64_t t0,int64_t t1,int64_t ticks){
 /* Events with from<=time<to; time mapped linearly from ticks to engine time. */
 typedef void(*entry_fn)(void*,int64_t,const void*,void*,unsigned,unsigned,unsigned);
 entry_fn entry=(entry_fn)(image_base+ENTRY);
 for(unsigned i=first_at(p,from);i<p->count&&p->events[i].time<to;++i){
  struct step_event e=p->events[i];
  int64_t rel=e.time-from+base_tick;
  int64_t when=ticks>0?t0+(int64_t)((long double)(t1-t0)*rel/ticks):t1;
  if(when<t0){when=t0;atomic_fetch_add_explicit(&late,1,memory_order_relaxed);}
  if(!atomic_exchange_explicit(&have_lead,1,memory_order_relaxed))atomic_store_explicit(&first_lead,(long long)(when-t1),memory_order_relaxed);
  e.time=0;e.type&=~0x300u;
  entry(engine,when,&e,p->track,0,SOURCE,1);
  atomic_fetch_add_explicit(&emitted,1,memory_order_relaxed);
 }
}

void am_arrange_independent_tick(void *engine,unsigned a,int64_t limit,void *c){
 int64_t before=engine?local_tick(engine):-1;
 am_arrange_independent_original(engine,a,limit,c);
 if(!engine)return;
 int64_t after=local_tick(engine);
 struct plan *p=atomic_load_explicit(&active,memory_order_acquire);
 unsigned g=atomic_load_explicit(&generation,memory_order_acquire);
 if(!p){have_last=0;seen_generation=g;return;}
 atomic_fetch_add_explicit(&calls,1,memory_order_relaxed);
 if(g!=seen_generation||engine!=last_engine){
  /* New plan or engine: start emitting from the current native position. */
  seen_generation=g;last_engine=engine;last_limit=limit;last_tick=before;have_last=1;last_advance=0;
 }
 if(*(uintptr_t*)p->track!=p->track_vptr){
  atomic_fetch_add_explicit(&refused,1,memory_order_relaxed);
  atomic_store_explicit(&active,NULL,memory_order_release);return;
 }
 if(before<0||after<0||!service_playing(engine)){
  atomic_fetch_add_explicit(&not_service,1,memory_order_relaxed);
  last_limit=limit;last_tick=after;return;}
 /* indep4: the device showed the stock player moves the position outside this
  * call as well, so the musical window is everything since the previous tick
  * (last_tick -> after). Jumps are still never played through: forward more
  * than one plausible tick is a locate, backwards is a loop wrap only when the
  * wrap distance matches the running speed. */
 int64_t from=last_tick,to=after,t0=last_limit,t1=limit;
 last_tick=after;last_limit=limit;
 if(to==from){atomic_fetch_add_explicit(&still,1,memory_order_relaxed);return;}
 const int64_t max_advance=4000;
 if(to>from){
  if(to-from>max_advance){atomic_fetch_add_explicit(&locates,1,memory_order_relaxed);return;}
  last_advance=to-from;atomic_fetch_add_explicit(&advances,1,memory_order_relaxed);
  emit_range(engine,p,from,to,0,t0,t1,to-from);return;
 }
 int64_t head=from<p->span?p->span-from:0,ticks=head+to;
 int64_t limit_wrap=last_advance*4>64?last_advance*4:64;
 if(from>p->span||!last_advance||ticks>limit_wrap||ticks>max_advance){
  atomic_fetch_add_explicit(&locates,1,memory_order_relaxed);return;}
 atomic_fetch_add_explicit(&wraps,1,memory_order_relaxed);
 if(head)emit_range(engine,p,from,p->span,0,t0,t1,ticks);
 emit_range(engine,p,0,to,head,t0,t1,ticks);
}

static const uint32_t words[4]={0xd503233f,0xd10583ff,0x90028264,0xf941cc84};
int am_arrange_independent_hook_words(const uint32_t **w){*w=words;return 4;}
