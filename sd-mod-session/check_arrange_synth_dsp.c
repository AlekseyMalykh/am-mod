#define am_synth_instance_render real_am_synth_instance_render
#define am_synth_instance_owned_on real_am_synth_instance_owned_on
#define am_synth_instance_owned_off real_am_synth_instance_owned_off
#include "src/synth.c"
#undef am_synth_instance_render
#undef am_synth_instance_owned_on
#undef am_synth_instance_owned_off
#include <assert.h>
static unsigned cursor[9],ons,offs,failures;
static uint64_t base_frame,on_frame[4096],off_frame[4096];
static unsigned on_note[4096];
extern void check_invalidate_synth_binding(void) __attribute__((weak));
static unsigned invalidate_on;
void check_synth_trace_begin(uint64_t frame){memset(cursor,0,sizeof cursor);base_frame=frame;}
void check_synth_trace_reset(void){ons=offs=failures=0;invalidate_on=0;check_synth_trace_begin(0);}
unsigned check_synth_ons(void){return ons;}
unsigned check_synth_offs(void){return offs;}
unsigned check_synth_failures(void){return failures;}
uint64_t check_synth_on_frame(unsigned i){assert(i<ons);return on_frame[i];}
uint64_t check_synth_off_frame(unsigned i){assert(i<offs);return off_frame[i];}
unsigned check_synth_on_note(unsigned i){assert(i<ons);return on_note[i];}
void check_synth_invalidate_on(void){invalidate_on=1;}
void am_synth_instance_render(unsigned slot,float*l,float*r,unsigned frames){real_am_synth_instance_render(slot,l,r,frames);cursor[slot]+=frames;}
int am_synth_instance_owned_on(unsigned slot,unsigned note,unsigned velocity,struct am_synth_handle*out){
 int ok=real_am_synth_instance_owned_on(slot,note,velocity,out);
 if(ok){assert(ons<4096);on_note[ons]=note;on_frame[ons++]=base_frame+cursor[slot];if(invalidate_on&&check_invalidate_synth_binding){invalidate_on=0;check_invalidate_synth_binding();}}
 else ++failures;
 return ok;
}
int am_synth_instance_owned_off(unsigned slot,struct am_synth_handle handle){int ok=real_am_synth_instance_owned_off(slot,handle);if(ok){assert(offs<4096);off_frame[offs++]=base_frame+cursor[slot];}return ok;}
void check_synth_reset(unsigned slot){assert(am_synth_instance_clear(slot));float l[128]={0},r[128]={0};real_am_synth_instance_render(slot,l,r,128);}
unsigned check_synth_sounding(unsigned slot,unsigned preview){unsigned count=0;for(unsigned i=0;i<VOICES;++i){const struct voice*v=instances[slot].voices+i;if(v->owner.id&&!!(v->owner.id&(UINT64_C(1)<<59))==preview&&v->env!=ENV_OFF&&v->env!=ENV_RELEASE)++count;}return count;}
void check_synth_fill(unsigned slot){struct synth_instance*old=instance_scope;instance_scope=instances+slot;for(unsigned n=0;n<QUEUE;++n)assert(try_push(2u<<16|71u,0));instance_scope=old;}
