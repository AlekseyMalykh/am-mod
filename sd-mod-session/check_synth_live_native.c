#define main unused_fx_probe
#include "check_fx_native.c"
#undef main
#include "src/midi_native.c"
#include "src/arrange_independent.h"
#include "src/arrange_tempo_clock.h"
#include "src/arrange_tempo_runtime.h"
#include <pthread.h>
/* Project metadata and engine services are fixtures. Track command building,
 * both stock filters, accepted virtual call and native due heap are real ELF. */
static uint64_t project_generation=1;
static void*fixture_engine;
static void fixture_engine_event(void*engine,uint64_t offset,void*track,const struct step_event*event,unsigned kind,unsigned tag){
 (void)engine;(void)kind;(void)tag;
 FN(0x29caa30,void(*)(void*,uint64_t,const struct step_event*,void*))(track,offset,event,NULL);
}
void check_synth_accept_unqueued(void*engine,uint64_t offset,void*track,const struct step_event*event,unsigned kind,unsigned tag){fixture_engine_event(engine,offset,track,event,kind,tag);}
extern void check_synth_throw_engine_event(void*,uint64_t,void*,const struct step_event*,unsigned,unsigned);
extern void check_synth_catch_engine_event(am_synth_engine_event_fn,void*,void*,const struct step_event*);
static void dispatch_bound(void*track,uint64_t offset,const struct step_event*event,void*out){
 assert(!out&&fixture_engine);
 am_synth_native_event_scope(fixture_engine,offset,track,event,3,0,fixture_engine_event,synth_event_begin,synth_event_end);
 assert(!synth_event_scope);
}
static void mismatched_schedule(void*engine,uint64_t offset,void*track,const struct step_event*event,unsigned kind,unsigned tag){
 fixture_engine_event(engine,offset,track,event,kind,tag);
 unsigned char entry[96]={0};struct step_event changed=*event;++changed.time;memcpy(entry,&changed,sizeof changed);
 int64_t end=10500;memcpy(entry+56,&end,8);memcpy(entry+80,&track,8);unsigned channel=(event->type>>12)&15;memcpy(entry+76,&channel,4);entry[64]=50;
 synth_native_schedule((char*)engine+0x6c8,entry);
}
static void*no_optional_program_extension(void*p,const void*from,const void*to,int64_t hint){(void)p;(void)from;(void)to;(void)hint;return NULL;}
void*check_native_symbol(const char*name,void*fn){return !strcmp(name,"__dynamic_cast")?(void*)no_optional_program_extension:fn;}
uint64_t am_synth_archive_generation(void){return project_generation;}
int am_synth_archive_loading(void){return 0;}
static _Alignas(8) unsigned char track_data[0x3000],second_track[0x3000],program_data[0x3000],instrument_data[16],music_data[0x8a0];
static uintptr_t backend_vtable[4];static unsigned backend_count,occupied,change_on_notification;
static uint64_t backend_offset;static unsigned drain_tail_count,drain_filter_count,position_count,drain_gate_open;
static unsigned midi_layer,midi_count;static uintptr_t midi_backend[4],midi_vtable[4];
static unsigned char midi_clock_engine[96],midi_clock[32];
static struct {struct am_midi_wire wire;struct am_midi_message message;} midi_log[8];
static void midi_queue_sink(void*manager,int route,const void*record){
 assert(manager==(void*)0x12345000&&route==321&&midi_count<8);
 assert(am_midi_wire_read(record,&midi_log[midi_count].wire,&midi_log[midi_count].message));++midi_count;
}
static void*drain_nested_engine;static am_synth_drain_fn real_drain;
static am_synth_track_cancel_fn real_track_cancel;
void check_synth_remove_then_fail(void*engine,void*track){real_track_cancel(engine,track);}
extern void check_synth_throw_track_cancel(void*,void*);
extern void check_synth_catch_track_cancel(am_synth_track_cancel_fn,void*,void*);
static void nested_drain(void*engine,uint64_t offset,unsigned flags){
 struct am_synth_drain_scope*outer=synth_drain;assert(outer&&outer->engine==engine);
 native_synth_drain=real_drain;synth_native_drain(drain_nested_engine,offset,flags);assert(synth_drain==outer);
 real_drain(engine,offset,flags);native_synth_drain=nested_drain;
}
void check_synth_mark_partial_drain(void*engine){assert(synth_drain&&synth_drain->engine==engine);synth_drain_filter(track_data+0x750,3,0);}
extern void check_synth_throw_drain(void*,uint64_t,unsigned);
extern void check_synth_catch_drain(am_synth_drain_fn,void*);
static void synth_fault(int signal,siginfo_t*info,void*context){
 ucontext_t*u=context;fprintf(stderr,"TRACE lr=%lx x0=%lx x1=%lx x2=%lx\n",(unsigned long)(u->uc_mcontext.regs[30]-base),(unsigned long)u->uc_mcontext.regs[0],(unsigned long)u->uc_mcontext.regs[1],(unsigned long)u->uc_mcontext.regs[2]);fault(signal,info,context);
}
static void backend_sink(void*owner,uint64_t offset,int route,void*out,const void*command){
 assert(owner==program_data+0xdf0&&route==321&&(!out||out==track_data+0x228||out==second_track+0x228));assert(((const unsigned char*)command)[0]>=50&&((const unsigned char*)command)[0]<=52);
 backend_offset=offset;++backend_count;
 if(midi_layer)FN(0x28a8d00,void(*)(void*,uint64_t,int,const void*))(midi_backend,offset,route,command);
}
static void backend_off_sink(void*owner,uint64_t offset,int route,unsigned channel,unsigned note){
 assert(owner==program_data+0xdf0&&midi_layer);
 FN(0x28a8eb0,void(*)(void*,uint64_t,int,unsigned,unsigned))(midi_backend,offset,route,channel,note);
}
static void notification(void*owner,int changed){
 assert((owner==track_data+0x228||owner==second_track+0x228)&&changed==1);
 unsigned action=change_on_notification;change_on_notification=0;
 if(action==1)am_synth_route_stop();
 if(action==2){struct am_synth_binding b;assert(am_synth_binding_capture("native-synth-program",15,&b));++project_generation;assert(am_synth_route_publish(&b,project_generation));}
}
static void *instrument_get(void*p,int pad){assert(p==program_data&&pad>=13&&pad<=15);return instrument_data;}
static int sample_exists(void*p){assert(p==instrument_data);return occupied;}
static unsigned drain_gate(void*filter,unsigned kind,unsigned flags){(void)filter;(void)flags;assert(kind==2||kind==3);++drain_filter_count;return drain_gate_open;}
static void drain_tail(void*owner,unsigned offset,unsigned flags){(void)owner;(void)offset;(void)flags;++drain_tail_count;}
static void position_notice(void*owner,uint64_t code,uint64_t count,const void*position){(void)owner;(void)position;assert(code==16&&count==1);}
static void position_sink(void*owner,unsigned offset,void*out,uint64_t tick){(void)owner;(void)offset;(void)out;(void)tick;++position_count;}
static void optional_release_bookkeeping(void){}
static unsigned deterministic_random(void){return 50;}
static unsigned no_source_transpose(void*property){assert(property==track_data+0x890||property==second_track+0x890);return 0;}
static void release_sink(void*engine,uint64_t offset,void*track,unsigned note,unsigned tag,unsigned channel,unsigned kind,unsigned scheduled){
 (void)engine;(void)offset;(void)track;(void)note;(void)tag;(void)channel;(void)kind;(void)scheduled;
 if(live_release&&live_release->synth_handled)assert(live_release->synth_source_channel==channel);
}
static void patch(uintptr_t offset,void*target){
 uint32_t words[]={0x58000050,0xd61f0200};memcpy((void*)(base+offset),words,8);memcpy((void*)(base+offset+8),&target,8);
 __builtin___clear_cache((char*)base+offset,(char*)base+offset+16);
}
static void filter_init(unsigned char*filter){
 filter[0x98]=255;memset(filter+0x130,255,16);float high=1;memcpy(filter+0xe4,&high,4);
}
static unsigned count_synth(void){unsigned count=0;for(unsigned i=0;i<LIVE_COUNT;++i)count+=!!live[i].synth.occurrence;return count;}
static struct live_note *latest(void){struct live_note*n=NULL;for(unsigned i=0;i<LIVE_COUNT;++i)if(live[i].synth_handled&&(!n||live[i].id>n->id))n=live+i;assert(n);return n;}
static float bank_energy[9];
static int bank_emit(void*context,unsigned output,const float*l,const float*r,unsigned frames){(void)context;assert(output<9);for(unsigned i=0;i<frames;++i){assert(isfinite(l[i])&&isfinite(r[i]));bank_energy[output]+=fabsf(l[i])+fabsf(r[i]);}return 1;}
static void bank_render(void){memset(bank_energy,0,sizeof bank_energy);assert(am_synth_tracks_render(256,bank_emit,NULL));}
static void render(void){float left[256]={0},right[256]={0};am_synth_render_add(left,right,256);}
static void push(void*scheduler,const struct step_event*event,uint64_t end,void*track){
 unsigned char entry[96]={0};memcpy(entry,event,sizeof *event);memcpy(entry+56,&end,8);entry[64]=50;
 unsigned channel=2,kind=3;memcpy(entry+72,&kind,4);memcpy(entry+76,&channel,4);memcpy(entry+80,&track,8);entry[88]=1;
 FN(0x212bc10,void(*)(void*,const void*))((char*)scheduler+0x6c8,entry);
}
static void due(void*scheduler,const struct step_event*event,uint64_t end){
 push(scheduler,event,end,track_data);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,end,96);
}
#include "check_synth_repeat.inc"
extern int check_arrangement_native_engine_plan(uintptr_t,void*,void(*)(void*,const struct step_event*,unsigned,int64_t));
static int phone_gate_fixture,phone_preview_calls,phone_preview_veto=1;
static int phone_preview(void*track,const struct step_event*event,unsigned tag){
 assert(track&&event);++phone_preview_calls;return phone_preview_veto&&tag==0x7ffffffe;
}
static unsigned arrangement_no_record(void*mode){(void)mode;return 0;}
static uint64_t arrangement_position(void*clock){assert(clock==music_data);return 0;}
static unsigned arrangement_notice_count;
static void arrangement_notice(void*owner,uint64_t tick,uint64_t position,const struct step_event*event){
 (void)owner;(void)tick;assert(!position&&event&&(event->type&255u)==3u);++arrangement_notice_count;
}
static void arrangement_drain_until(void*scheduler,uint64_t until){
 /* The low-level native due path accepts its exact heap boundary. Passing a
  * later UI/seek tick can spin at 21185f4..21185fc. The production adapter
  * must use the existing scheduler, not call this path with a guessed clock. */
 for(unsigned budget=0;;++budget){
  uintptr_t begin,end;memcpy(&begin,(char*)scheduler+0x6c8,8);memcpy(&end,(char*)scheduler+0x6d0,8);
  assert(end>=begin&&(end-begin)%96==0);if(begin==end)return;
  uint64_t next;memcpy(&next,(void*)(begin+56),8);if(next>until)return;
  assert(budget<32);memcpy(music_data+200,&next,8);
  FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,next,96);
  uintptr_t after;memcpy(&after,(char*)scheduler+0x6d0,8);assert(after<end);
 }
}
static _Alignas(8) unsigned char fixture_pulse[0x80];
static unsigned fixture_running;
static unsigned fixture_is_running(void*self){(void)self;return fixture_running;}
static void init_real_clock(void){
 const unsigned offsets[]={0x108,0x160,0x1b8,0x210};
 for(unsigned i=0;i<4;++i){void*p=music_data+offsets[i];FN(0x236f0d0,void(*)(void*))(p);assert(!pthread_mutex_init((pthread_mutex_t*)((char*)p+32),NULL));}
 float rate=44100;memcpy(fixture_pulse+48,&rate,4);void*p=fixture_pulse;memcpy(music_data+0xf8,&p,8);
 FN(0x2142f90,void(*)(void*,double))(music_data,87.5);
}
#include "check_arrange_music_owner.inc"
static void arrange_noop_tick(void*engine,unsigned offset,int64_t until,void*context){(void)engine;(void)offset;(void)until;(void)context;}
static void independent_clock_probe(void*scheduler,const struct step_event*events,unsigned count,int64_t length){
 unsigned char player[0xc8]={0},sequence[0x488]={0},position[0x138]={0},transport[0x150]={0};
 void*saved_transport;memcpy(&saved_transport,(char*)scheduler+0x768,8);
 uintptr_t methods[4]={0,0,0,(uintptr_t)fixture_is_running};void*playing=methods;void*object=&playing;memcpy(transport+0x148,&object,8);object=transport;memcpy((char*)scheduler+0x768,&object,8);
 struct am_arrange_tempo_point curve[]={{0,120,AM_TEMPO_LINEAR},{960,180,AM_TEMPO_STEP},{1920,90,AM_TEMPO_STEP}};assert(am_arrange_tempo_publish(curve,3,0));
 void*saved_player,*saved_position;memcpy(&saved_player,(char*)scheduler+0x448,8);memcpy(&saved_position,(char*)scheduler+0x790,8);
 void*pointer=player;memcpy((char*)scheduler+0x448,&pointer,8);pointer=sequence;memcpy(player+0xc0,&pointer,8);int slot=127;memcpy(sequence+0x480,&slot,4);
 pointer=position;memcpy((char*)scheduler+0x790,&pointer,8);
 __typeof__(am_arrange_independent_original2) saved_tick2=am_arrange_independent_original2;
 am_arrange_independent_original2=arrange_noop_tick;assert(am_arrange_independent_publish(base,track_data,events,count,length,1));
 const int64_t origin=1000000;
 for(unsigned restart=0;restart<2;++restart){
 fixture_running=0;int64_t stale=restart?14541:0;memcpy(position+0x130,&stale,8);
 am_arrange_independent_before_music(scheduler);
 am_arrange_independent_tick2((char*)scheduler+0x98,96,origin,NULL);
 am_arrange_independent_start_at(0);fixture_running=1;
 unsigned delivered=backend_count;
 for(int64_t at=12;at<=length;at+=12){
  int64_t now=origin+at;arrangement_drain_until(scheduler,(uint64_t)now);memcpy(music_data+200,&now,8);memcpy(position+0x130,&at,8);
  drain_gate_open=1;phone_preview_veto=0;am_arrange_independent_before_music(scheduler);am_arrange_independent_tick2((char*)scheduler+0x98,96,now,NULL);drain_gate_open=0;
  if(at==12)assert(count_synth()==3&&backend_count==delivered+3);
  /* Absolute musical clock is a million ticks; actual audio offset is 96. */
  assert(backend_offset==96);
  if(at==480||at==960||at==1920){double bps;memcpy(&bps,music_data+0x158,8);assert(fabs(bps*60-(at==480?150:at==960?180:90))<.0001);}
 }
 assert(backend_count==delivered+count);am_arrange_independent_clear();
 fixture_running=0;am_arrange_independent_before_music(scheduler);am_arrange_independent_tick2((char*)scheduler+0x98,96,origin+length,NULL);
 double restored;memcpy(&restored,music_data+0x158,8);assert(fabs(restored*60-87.5)<.0001);
 FN(0x211e610,am_synth_track_cancel_fn)(scheduler,track_data);assert(!count_synth());
 if(!restart)assert(am_arrange_independent_publish(base,track_data,events,count,length,1));
 }
 am_arrange_independent_original2=saved_tick2;
 memcpy((char*)scheduler+0x448,&saved_player,8);memcpy((char*)scheduler+0x790,&saved_position,8);memcpy((char*)scheduler+0x768,&saved_transport,8);
 puts("PASS independent clock -> real native sequence input -> Track/backend: all seven notes keep frame offset 96 with musical origin 1000000; no absolute tick is delivered as audio offset; three simultaneous Synth voices, native releases, real cached BPM follows curve and restores on Stop");
}
static void arrangement_engine_probe(void*scheduler,const struct step_event*events,unsigned count,int64_t length){
 if(phone_gate_fixture){
  struct step_event muted=events[0];muted.type|=0x200;int previous=phone_preview_calls;
  FN(0x2119d00,am_synth_engine_event_fn)(scheduler,0,track_data,&muted,3,0);
  assert(!count_synth()&&phone_preview_calls==previous);
  FN(0x2119d00,am_synth_engine_event_fn)(scheduler,0,track_data,events,3,0x7ffffffe);
  assert(!count_synth()&&phone_preview_calls==previous+1);
  puts("PASS preserved phone Engine gate: muted On and preview receiver veto return through signed LR before native allocation; no Synth voice");
 }
 assert(count==7&&length==30720&&!count_synth());
 /* The stock sequence entry has two additional Track-policy branches and
  * sequencer position/notification services, before/after the common Engine.
  * Services remain fixtures: do not mistake this for a native frame clock or
  * a retained Project/Track lease. Restore all private-image patches below. */
 unsigned char saved_record[16],saved_position[16],saved_notice[16];
 memcpy(saved_record,(void*)(base+0x2133800),16);memcpy(saved_position,(void*)(base+0x2142f00),16);memcpy(saved_notice,(void*)(base+0x21560f0),16);
 patch(0x2133800,arrangement_no_record);patch(0x2142f00,arrangement_position);patch(0x21560f0,arrangement_notice);
 struct step_event events_before[7];memcpy(events_before,events,sizeof events_before);
 /* Rejecting the stock input policy must suppress sound while preserving
  * the stock notification path. Do not bypass it with common Engine calls. */
 unsigned old_backend=backend_count;drain_gate_open=0;phone_preview_veto=0;
 FN(0x211a230,void(*)(void*,int64_t,uint64_t,void*,const struct step_event*))(scheduler,10000,96,track_data,events);
 assert(!count_synth()&&backend_count==old_backend);
 unsigned notices_before=arrangement_notice_count;
 const uint64_t origin=10000;double energy=0;unsigned initial=0;
 for(unsigned i=0;i<count;++i){
  uint64_t now=origin+(uint64_t)events[i].time;
  arrangement_drain_until(scheduler,now);
  unsigned expected=0;for(unsigned j=0;j<i;++j){int64_t duration;memcpy(&duration,events[j].data+24,8);expected+=events[j].time+duration>events[i].time;}
  assert(count_synth()==expected);memcpy(music_data+200,&now,8);
  drain_gate_open=1;FN(0x211a230,void(*)(void*,int64_t,uint64_t,void*,const struct step_event*))(scheduler,(int64_t)now,96,track_data,events+i);drain_gate_open=0;
  assert(count_synth()==expected+1);if(!events[i].time)++initial;
  float left[256]={0},right[256]={0};am_synth_render_add(left,right,256);
  for(unsigned f=0;f<256;++f){assert(isfinite(left[f])&&isfinite(right[f]));energy+=fabsf(left[f])+fabsf(right[f]);}
 }
 assert(initial==3&&energy>0);
 assert(arrangement_notice_count==notices_before+count);phone_preview_veto=1;
 assert(!memcmp(events_before,events,sizeof events_before));
 arrangement_drain_until(scheduler,origin+(uint64_t)length);
 assert(count_synth()==1); /* the second 4-bar part retains its long tail */
 FN(0x211e610,am_synth_track_cancel_fn)(scheduler,track_data);assert(!count_synth());
 uintptr_t begin,end;memcpy(&begin,(char*)scheduler+0x6c8,8);memcpy(&end,(char*)scheduler+0x6d0,8);assert(begin==end);
 independent_clock_probe(scheduler,events,count,length);
 memcpy((void*)(base+0x2133800),saved_record,16);memcpy((void*)(base+0x2142f00),saved_position,16);memcpy((void*)(base+0x21560f0),saved_notice,16);
 __builtin___clear_cache((char*)base+0x2133800,(char*)base+0x2156100);

 assert(am_synth_owned_reset()); /* isolate later legacy DSP assertions, including release envelopes */
 struct am_synth_state state;for(unsigned i=0;i<500;++i){render();if(!am_synth_peek(&state)||!state.voices)break;}
 assert(!am_synth_peek(&state)||!state.voices);
 puts("PASS Arrange Engine: compiled parallel 2/4/8 parts -> seven stock sequence-input 211a230 calls through real Engine dispatch, three simultaneous On, native due heap, nonzero Synth PCM, tail beyond arrangement end and native Track cancellation; fixture transport/delivery/services, no Arrange UI Start or sample-audio proof.");
}
int main(int argc,char**argv){
 assert(argc==2||argc==3);struct sigaction sa={.sa_sigaction=synth_fault,.sa_flags=SA_SIGINFO};sigaction(SIGSEGV,&sa,NULL);sigaction(SIGILL,&sa,NULL);sigaction(SIGABRT,&sa,NULL);sigaction(SIGALRM,&sa,NULL);
 load(argv[1]);phase="Synth native accepted command";
 patch(0x2768e10,notification);patch(0x286bbe0,instrument_get);patch(0x2804760,sample_exists);
 patch(0x282fe30,drain_gate);patch(0x20f9140,drain_tail);patch(0x212c440,position_notice);patch(0x2146140,position_sink);
 patch(0x2830410,optional_release_bookkeeping);patch(0x282e950,optional_release_bookkeeping);patch(0x212cba0,optional_release_bookkeeping);
 patch(0x3b89890,deterministic_random);
 if(argc==3){
  assert(!strcmp(argv[2],"--phone-gate")||!strcmp(argv[2],"--fast-phone-gate"));phone_gate_fixture=1;
  memcpy((void*)(base+0x6d3e34c),synth_phone_gate_words,sizeof synth_phone_gate_words);
  *(uint32_t*)(base+0x2119d04)=0x15309192;patch(0x6d3e260,phone_preview);
  *(uint32_t*)(base+0x6d3e34c)^=1;
  assert(!am_midi_native_install(base)&&!image&&*(uint32_t*)(base+0x2119d00)==0xd503233f);
  *(uint32_t*)(base+0x6d3e34c)^=1;
  __builtin___clear_cache((char*)base,(char*)base+0x7500000);
  if(!strcmp(argv[2],"--fast-phone-gate")){
   assert(resample_fast_native_install(base)&&resample_fast_native_dispatch_bridge(base));
   assert(!resample_fast_native_dispatch_bridge(base+4096));
  }
 }
 assert(am_midi_native_install(base));init_real_clock();check_music_owner();native_release=release_sink;
 void*p=program_data;memcpy(track_data+0xbb8,&p,8);const char*key="native-synth-program";memcpy(program_data+0xdc8,&key,8);
 int sound=15,note=50,route=321;memcpy(program_data+0x12a8+sound*4,&note,4);memcpy(program_data+0x14a8+note*4,&sound,4);memcpy(track_data+0x6f0,&route,4);
 float one=1;memcpy(track_data+0xb00,&one,4);memcpy(track_data+0x2088+note*4,&one,4);
 filter_init(track_data+0x2888);filter_init(program_data+0xdf0);
 backend_vtable[2]=(uintptr_t)backend_sink;backend_vtable[3]=(uintptr_t)backend_off_sink;uintptr_t table=(uintptr_t)backend_vtable;memcpy(program_data+0xdf0,&table,8);
 struct am_synth_binding binding;assert(am_synth_binding_capture(key,15,&binding));assert(am_synth_route_publish(&binding,project_generation));
 struct step_event event=FN(0x27e54d0,struct step_event(*)(unsigned,int64_t,int64_t,unsigned,unsigned,float))(50,960,240,100,2,.8f);
 FN(0x27e4400,void(*)(void*,int,int,int))(event.data+4,0,0,7);
 void(*dispatch)(void*,uint64_t,const struct step_event*,void*)=dispatch_bound;
 unsigned char scheduler[0x800]={0};fixture_engine=scheduler;struct step_event before=event;
 phase="real common Engine event scope";
 uintptr_t transpose_vtable[3]={0,0,(uintptr_t)no_source_transpose};void*transpose_table=transpose_vtable;memcpy(track_data+0x890,&transpose_table,8);
 void*music=music_data;memcpy(scheduler+0x788,&music,8);uint64_t origin_tick=10000;memcpy(music_data+200,&origin_tick,8);
 drain_gate_open=1;FN(0x2119d00,am_synth_engine_event_fn)(scheduler,96,track_data,&event,3,0);drain_gate_open=0;
 assert(count_synth()==1&&!synth_event_scope&&latest()->synth_heap==(uintptr_t)scheduler+0x6c8&&latest()->synth_has_anchor&&latest()->synth_anchor==10000);
 uintptr_t heap_begin,heap_end;memcpy(&heap_begin,scheduler+0x6c8,8);memcpy(&heap_end,scheduler+0x6d0,8);assert(heap_end-heap_begin==96);
 uint64_t native_end;memcpy(&native_end,(void*)(heap_begin+56),8);assert(native_end==origin_tick+240);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,native_end,96);assert(!count_synth());render();backend_count=0;
 phase="prepared parallel Arrange through real Engine and Synth DSP";
 alarm(15);
 assert(check_arrangement_native_engine_plan(base,scheduler,arrangement_engine_probe));
 alarm(0);
 memcpy(music_data+200,&origin_tick,8);backend_count=0;
 /* Raw Track calls without a proven Engine context do not guess ownership. */
 FN(0x29caa30,void(*)(void*,uint64_t,const struct step_event*,void*))(track_data,0,&event,NULL);assert(!count_synth());backend_count=0;
 phase="first stock Track dispatch";dispatch(track_data,96,&event,NULL);assert(count_synth()==1&&backend_count==1&&backend_offset==96&&synth_last_offset==96);
 assert(!memcmp(&before,&event,sizeof event));render();struct am_synth_state state;assert(am_synth_peek(&state)&&state.voices==1&&(state.notes[67/32]&(1u<<(67%32))));
 dispatch(track_data,112,&event,NULL);assert(count_synth()==2&&backend_count==2);uint64_t second=latest()->id;
 due(scheduler,&event,1200);assert(count_synth()==1&&latest()->id==second&&latest()->synth.occurrence);
 due(scheduler,&event,1440);assert(!count_synth());render();
 /* Real stock filters reject before the tap, without a second decision. */
 unsigned backend_before=backend_count;track_data[0x4f0]=1;dispatch(track_data,0,&event,NULL);track_data[0x4f0]=0;
 track_data[0x2888+0x98]=3;dispatch(track_data,0,&event,NULL);track_data[0x2888+0x98]=255;
 program_data[0xdf0+0x98]=3;dispatch(track_data,0,&event,NULL);program_data[0xdf0+0x98]=255;
 assert(!count_synth()&&backend_count==backend_before);
 occupied=1;dispatch(track_data,0,&event,NULL);occupied=0;assert(!count_synth()&&backend_count==backend_before+1);
 const char*other="other-program";memcpy(program_data+0xdc8,&other,8);dispatch(track_data,0,&event,NULL);memcpy(program_data+0xdc8,&key,8);assert(!count_synth());
 am_midi_native_key_begin((void*)0x1234,0,1);dispatch(track_data,0,&event,NULL);am_midi_native_key_end();assert(!count_synth());
 change_on_notification=1;dispatch(track_data,0,&event,NULL);assert(!count_synth()); /* Stop after live_start, before accepted tap */
 change_on_notification=2;dispatch(track_data,0,&event,NULL);assert(!count_synth()); /* source scope captured before Load */
 /* Early aggregate Off retains tombstones: their later scheduled Off must
  * never cut the next identical occurrence after reuse of a lower slot. */
 dispatch(track_data,0,&event,NULL);dispatch(track_data,0,&event,NULL);assert(count_synth()==2);
 live_release_note(scheduler,0,track_data,50,0,2,3,0);assert(!count_synth());
 dispatch(track_data,0,&event,NULL);struct live_note*newer=latest();uint64_t newer_id=newer->id;
 due(scheduler,&event,1680);assert(newer->id==newer_id&&newer->synth.occurrence);
 due(scheduler,&event,1920);assert(newer->synth.occurrence);due(scheduler,&event,2160);assert(!count_synth());
 /* Binding loss is not Stop: old heap entries remain ordered. */
 dispatch(track_data,0,&event,NULL);am_synth_route_clear();assert(am_synth_route_publish(&binding,project_generation));
 dispatch(track_data,0,&event,NULL);newer=latest();due(scheduler,&event,2400);assert(newer->synth.occurrence);due(scheduler,&event,2640);assert(!count_synth());
 /* A UI Stop request cannot prove that old native due entries disappeared. */
 phase="Stop request with delayed old due entry";
 dispatch(track_data,0,&event,NULL);push(scheduler,&event,2800,track_data);am_synth_route_stop();
 dispatch(track_data,0,&event,NULL);newer=latest();push(scheduler,&event,2900,track_data);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,2800,96);assert(newer->synth.occurrence);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,2900,96);assert(!count_synth());
 /* Actual native drain confirms heap cancellation, even when its native
  * release gate refuses the old note. A foreign Engine cannot cancel ours. */
 phase="native heap drain and full-pool recovery";
 unsigned char foreign[0x800]={0},foreign_track[0x3000]={0};dispatch(track_data,0,&event,NULL);
 push(foreign,&event,3000,foreign_track);unsigned tails=drain_tail_count;
 FN(0x2119550,void(*)(void*,uint64_t,unsigned))(foreign,96,0);assert(count_synth()==1&&drain_tail_count==tails+1&&!synth_drain);
 push(scheduler,&event,3000,track_data);FN(0x2119550,void(*)(void*,uint64_t,unsigned))(scheduler,96,0);assert(!count_synth()&&!synth_drain);
 for(unsigned i=0;i<LIVE_COUNT;++i){dispatch(track_data,0,&event,NULL);assert(latest()->synth_handled);push(scheduler,&event,4000+i,track_data);if(i%16==15)render();}
 am_synth_route_stop();dispatch(track_data,0,&event,NULL);assert(!count_synth()); /* fail closed until native confirms cancellation */
 FN(0x2119550,void(*)(void*,uint64_t,unsigned))(scheduler,96,0);
 for(unsigned i=0;i<LIVE_COUNT;++i)assert(!live[i].used);
 dispatch(track_data,0,&event,NULL);assert(count_synth()==1);due(scheduler,&event,4500);assert(!count_synth());
 /* Native position/queued callbacks use two OTHER due-release callsites.
  * Each must release one occurrence rather than aggregate every same note. */
 phase="native alternate due release paths";
 for(unsigned which=0;which<2;++which){
  dispatch(track_data,0,&event,NULL);dispatch(track_data,0,&event,NULL);assert(count_synth()==2);newer=latest();
  uint64_t tick=5000+which*1000;push(scheduler,&event,tick,track_data);push(scheduler,&event,tick+100,track_data);
  void(*position)(void*,uint64_t,uint64_t,void*)=FN(which?0x2118ed0:0x2118c20,void(*)(void*,uint64_t,uint64_t,void*));
  void*owner=which?(void*)(scheduler+0x98):(void*)scheduler;
  position(owner,96,tick,NULL);assert(newer->synth.occurrence&&count_synth()==1);
  position(owner,96,tick+100,NULL);assert(!count_synth());
 }
 assert(position_count==4&&drain_filter_count>=LIVE_COUNT+2);
 phase="interrupted and nested native drain scopes";
 dispatch(track_data,0,&event,NULL);push(scheduler,&event,7000,track_data);struct live_note*cancelled=latest();uint64_t cancelled_id=cancelled->id;
 real_drain=native_synth_drain;native_synth_drain=check_synth_throw_drain;
 check_synth_catch_drain(synth_native_drain,scheduler);native_synth_drain=real_drain;
 assert(!synth_drain&&cancelled->used&&cancelled->id==cancelled_id&&cancelled->synth_handled&&!cancelled->synth.occurrence);
 dispatch(track_data,0,&event,NULL);newer=latest();push(scheduler,&event,7100,track_data);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,7000,96);assert(newer->synth.occurrence);
 drain_nested_engine=foreign;native_synth_drain=nested_drain;synth_native_drain(scheduler,96,0);native_synth_drain=real_drain;
 assert(!count_synth()&&!synth_drain);
 phase="Synth plus native MIDI backend on confirmed drain";
 midi_vtable[3]=base+0x28a8020;midi_backend[0]=(uintptr_t)midi_vtable;midi_backend[1]=(uintptr_t)midi_clock_engine;midi_backend[2]=(uintptr_t)midi_clock;midi_backend[3]=0x12345000;
 float rate=48000;memcpy(midi_clock_engine+80,&rate,4);uint64_t origin=1234000;memcpy(midi_clock+16,&origin,8);
 void(*saved_queue)(void*,int,const void*)=native_queue;native_queue=midi_queue_sink;midi_layer=1;
 dispatch(track_data,96,&event,NULL);push(scheduler,&event,8000,track_data);
 dispatch(track_data,112,&event,NULL);push(scheduler,&event,8100,track_data);
 assert(count_synth()==2&&midi_count==2&&midi_log[0].wire.id!=midi_log[1].wire.id);
 drain_gate_open=1;synth_native_drain(scheduler,96,0);drain_gate_open=0;assert(!count_synth()&&midi_count==4);
 for(unsigned i=0;i<2;++i){
  assert((midi_log[i].message.data[0]&0xf0)==0x90&&(midi_log[i+2].message.data[0]&0xf0)==0x80);
  assert(midi_log[i].wire.id==midi_log[i+2].wire.id&&midi_log[i].message.data[1]==midi_log[i+2].message.data[1]);
 }
 midi_layer=0;native_queue=saved_queue;
 phase="accepted On with failed native scheduling";
 memcpy(second_track,track_data,sizeof second_track);
 dispatch(second_track,0,&event,NULL);struct live_note*event_peer=latest();push(scheduler,&event,10400,second_track);
 am_synth_engine_event_fn real_engine_event=native_synth_engine_event;native_synth_engine_event=check_synth_throw_engine_event;
 check_synth_catch_engine_event(synth_engine_event,scheduler,track_data,&event);native_synth_engine_event=real_engine_event;
 assert(!synth_event_scope&&count_synth()==1&&event_peer->synth.occurrence);
 dispatch(track_data,0,&event,NULL);assert(count_synth()==1&&synth_track_blocked((uintptr_t)scheduler+0x6c8,(uintptr_t)track_data));
 FN(0x211e610,am_synth_track_cancel_fn)(scheduler,track_data);assert(!synth_track_blocked((uintptr_t)scheduler+0x6c8,(uintptr_t)track_data));
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,10400,96);assert(!count_synth());
 native_synth_engine_event=mismatched_schedule;FN(0x2119d00,am_synth_engine_event_fn)(scheduler,96,track_data,&event,3,0);native_synth_engine_event=real_engine_event;
 assert(!count_synth()&&synth_track_blocked((uintptr_t)scheduler+0x6c8,(uintptr_t)track_data));
 FN(0x211e610,am_synth_track_cancel_fn)(scheduler,track_data);assert(!synth_track_blocked((uintptr_t)scheduler+0x6c8,(uintptr_t)track_data));
 phase="native tail clamping preserves release identity";
 memcpy(second_track,track_data,sizeof second_track);
 unsigned char play_position[0x200]={0};void*position_model=play_position;memcpy(scheduler+0x790,&position_model,8);
 unsigned char record_service[0x200]={0},record_model[0xa00]={0};void*recorder=record_service,*record_mode=record_model;memcpy(scheduler+0x768,&recorder,8);memcpy(record_service+0x188,&record_mode,8);
 check_synth_repeat(scheduler,&event,play_position);
 struct step_event longer=event;int64_t long_duration=600;memcpy(longer.data+24,&long_duration,8);
 drain_gate_open=1;FN(0x2119d00,am_synth_engine_event_fn)(scheduler,96,track_data,&longer,3,0);struct live_note*long_voice=latest();
 FN(0x2119d00,am_synth_engine_event_fn)(scheduler,96,track_data,&event,3,0);struct live_note*short_voice=latest();drain_gate_open=0;
 assert(long_voice->synth_anchor==short_voice->synth_anchor);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,10240,96);assert(count_synth()==1&&long_voice->synth.occurrence);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,10600,96);assert(!count_synth());
 for(int boundary=120;boundary>=-10;boundary-=boundary==120?120:10){
  drain_gate_open=1;FN(0x2119d00,am_synth_engine_event_fn)(scheduler,96,track_data,&event,3,0);
  struct live_note*clamped=latest();FN(0x2119d00,am_synth_engine_event_fn)(scheduler,96,second_track,&event,3,0);drain_gate_open=0;
  struct live_note*clamp_peer=latest();assert(count_synth()==2&&clamped->synth_has_anchor&&clamp_peer->synth_has_anchor);
  unsigned backend_before_clamp=backend_count;
  FN(0x211e7b0,void(*)(void*,void*,uint64_t,int64_t))(scheduler,track_data,0,boundary);
  assert(count_synth()==2&&backend_count==backend_before_clamp); /* no second On, retrigger or forced Off */
  memcpy(&heap_begin,scheduler+0x6c8,8);struct am_midi_event changed;
  assert(am_midi_event_copy((void*)heap_begin,FN(0x27e4230,am_midi_choice_get),AM_MIDI_EVENT_NOTE_ON,&changed));
  memcpy(&native_end,(void*)(heap_begin+56),8);
  assert(native_end==(uint64_t)(10000+boundary)&&changed.duration==boundary&&clamped->source.duration==240);
  assert(!live_same(&clamped->source,&changed)&&synth_release_same(clamped,scheduler,(void*)heap_begin,&changed));
  FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,native_end-1,96);assert(count_synth()==2);
  FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,native_end,96);assert(count_synth()==1&&clamp_peer->synth.occurrence);
  FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,10240,96);assert(!count_synth());
 }
 /* Identical source notes from different loop origins retain distinct anchors
  * after both native due times are clamped to the SAME boundary. */
 drain_gate_open=1;FN(0x2119d00,am_synth_engine_event_fn)(scheduler,96,track_data,&event,3,0);struct live_note*loop_first=latest();
 origin_tick=10060;memcpy(music_data+200,&origin_tick,8);FN(0x2119d00,am_synth_engine_event_fn)(scheduler,96,track_data,&event,3,0);drain_gate_open=0;
 struct live_note*loop_second=latest();assert(loop_first->synth_anchor!=loop_second->synth_anchor);
 origin_tick=10000;memcpy(music_data+200,&origin_tick,8);FN(0x211e7b0,void(*)(void*,void*,uint64_t,int64_t))(scheduler,track_data,0,120);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,10120,96);assert(!count_synth());
 struct step_event other_channel=event;other_channel.type=(other_channel.type&~0xf000u)|(3u<<12);
 midi_count=0;midi_layer=1;native_queue=midi_queue_sink;
 drain_gate_open=1;FN(0x2119d00,am_synth_engine_event_fn)(scheduler,96,track_data,&other_channel,3,0);
 FN(0x2119d00,am_synth_engine_event_fn)(scheduler,96,track_data,&event,3,0);drain_gate_open=0;
 FN(0x211e7b0,void(*)(void*,void*,uint64_t,int64_t))(scheduler,track_data,0,120);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,10120,96);assert(!count_synth()); /* callback asserts captured channel per occurrence */
 assert(midi_count==4);
 for(unsigned i=0;i<2;++i){unsigned matches=0;for(unsigned j=2;j<4;++j)if(midi_log[i].wire.id==midi_log[j].wire.id){
   assert((midi_log[j].message.data[0]&0xf0)==0x80&&(midi_log[i].message.data[0]&15)==(midi_log[j].message.data[0]&15));++matches;
  }assert(matches==1);
 }
 midi_layer=0;native_queue=saved_queue;
 phase="native single Track cancellation and Engine isolation";
 memcpy(second_track,track_data,sizeof second_track);render();am_synth_note(72,100,1);
 dispatch(track_data,0,&event,NULL);struct live_note*first_track_voice=latest();uint64_t first_track_id=first_track_voice->id;push(scheduler,&event,9000,track_data);
 dispatch(second_track,0,&event,NULL);struct live_note*second_track_voice=latest();push(scheduler,&event,9200,second_track);
 fixture_engine=foreign;dispatch(track_data,0,&event,NULL);struct live_note*other_engine_voice=latest();push(foreign,&event,9300,track_data);fixture_engine=scheduler;
 assert(count_synth()==3);FN(0x211e610,am_synth_track_cancel_fn)(scheduler,track_data);
 assert(count_synth()==2&&second_track_voice->synth.occurrence&&other_engine_voice->synth.occurrence&&!synth_track_cancel);
 render();assert(am_synth_peek(&state)&&(state.notes[67/32]&(1u<<(67%32)))&&(state.notes[72/32]&(1u<<(72%32))));
 dispatch(track_data,0,&event,NULL);newer=latest();assert(newer->id!=first_track_id);push(scheduler,&event,9400,track_data);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,9200,96);assert(newer->synth.occurrence&&other_engine_voice->synth.occurrence);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,9400,96);assert(count_synth()==1&&other_engine_voice->synth.occurrence);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(foreign,9300,96);assert(!count_synth());
 /* A failed cancellation may already have removed entries. Keep the affected
  * Track blocked until a successful retry, without resetting another Track. */
 dispatch(track_data,0,&event,NULL);cancelled=latest();push(scheduler,&event,9500,track_data);
 dispatch(second_track,0,&event,NULL);second_track_voice=latest();push(scheduler,&event,9600,second_track);
 real_track_cancel=native_synth_track_cancel;native_synth_track_cancel=check_synth_throw_track_cancel;
 check_synth_catch_track_cancel(synth_native_track_cancel,scheduler,track_data);native_synth_track_cancel=real_track_cancel;
 assert(!synth_track_cancel&&cancelled->synth_cancel_pending&&!cancelled->synth.occurrence&&second_track_voice->synth.occurrence);
 dispatch(track_data,0,&event,NULL);assert(count_synth()==1); /* Track A refused, B still owned */
 FN(0x211e610,am_synth_track_cancel_fn)(scheduler,track_data);assert(!synth_track_blocked((uintptr_t)scheduler+0x6c8,(uintptr_t)track_data));
 dispatch(track_data,0,&event,NULL);push(scheduler,&event,9700,track_data);assert(count_synth()==2);
 FN(0x211e610,am_synth_track_cancel_fn)(scheduler,track_data);assert(count_synth()==1&&second_track_voice->synth.occurrence);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,9600,96);assert(!count_synth());am_synth_note(72,0,0);
 /* Captured MIDI releases stay scoped even when both Tracks share pitch. */
 midi_count=0;native_queue=midi_queue_sink;midi_layer=1;
 dispatch(track_data,0,&event,NULL);push(scheduler,&event,9800,track_data);
 dispatch(second_track,0,&event,NULL);second_track_voice=latest();push(scheduler,&event,9900,second_track);
 assert(midi_count==2);FN(0x211e610,am_synth_track_cancel_fn)(scheduler,track_data);
 assert(count_synth()==1&&second_track_voice->synth.occurrence&&midi_count==3&&midi_log[2].wire.id==midi_log[0].wire.id);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,9900,96);assert(midi_count==4&&midi_log[3].wire.id==midi_log[1].wire.id&&!count_synth());
 midi_count=0;dispatch(track_data,0,&event,NULL);push(scheduler,&event,10000,track_data);
 dispatch(second_track,0,&event,NULL);second_track_voice=latest();push(scheduler,&event,10100,second_track);
 native_synth_track_cancel=check_synth_throw_track_cancel;check_synth_catch_track_cancel(synth_native_track_cancel,scheduler,track_data);native_synth_track_cancel=real_track_cancel;
 assert(midi_count==3&&midi_log[2].wire.id==midi_log[0].wire.id);
 dispatch(track_data,0,&event,NULL);assert(midi_count==3&&count_synth()==1&&second_track_voice->synth.occurrence);
 FN(0x211e610,am_synth_track_cancel_fn)(scheduler,track_data);assert(midi_count==3);
 FN(0x21185a0,void(*)(void*,uint64_t,uint64_t))(scheduler,10100,96);assert(midi_count==4&&midi_log[3].wire.id==midi_log[1].wire.id&&!count_synth());
 midi_layer=0;native_queue=saved_queue;
 ++project_generation;assert(am_synth_route_publish(&binding,project_generation));dispatch(track_data,0,&event,NULL);assert(count_synth()==1);due(scheduler,&event,3120);
 /* Saturate queue after On: Off cannot hang; owned-only panic is independent
  * of native MIDI forwarding and a free command slot. */
 render();dispatch(track_data,0,&event,NULL);struct am_synth_handle h;while(am_synth_owned_on(60,80,&h)){}while(am_synth_try_note(60,0,0)){}
 uint64_t faults=synth_faults;due(scheduler,&event,3360);assert(synth_faults==faults+1&&!count_synth());
 render();for(unsigned i=0;i<300;++i)render();assert(!am_synth_peek(&state)||!state.voices);
 #include "check_arrange_voice_reconcile.inc"
 #include "check_synth_track_native.inc"
 void*storage;memcpy(&storage,scheduler+0x6c8,8);free(storage);memcpy(&storage,foreign+0x6c8,8);free(storage);
 memcpy(&storage,scheduler+0x6e8,8);free(storage);
 puts("PASS native Synth: real common Engine scope/scheduling, native Track cancel with cross-Track/Engine isolation and retry after partial failure, native tail clamping with positive/zero/negative remaining duration and loop identities, stock Track/filters/MIDI, three due paths, drain/exception scopes, queue-full panic");return 0;
}
