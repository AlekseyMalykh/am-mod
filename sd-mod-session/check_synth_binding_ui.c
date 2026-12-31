#define _POSIX_C_SOURCE 200809L
#define MPC_PAD_MIDI_RECORDING_TRIAL 1
#include "src/synth_archive.h"
#include "src/batch_copy.h"
#include "src/pad_midi_note.h"
#ifdef MPC_SYNTH_NATIVE_PLAYBACK_TRIAL
#include "src/synth_route.h"
#endif
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#define FIELD(p,o,T) (*(T*)((char*)(p)+(o)))
static uintptr_t base=1;
static _Atomic uintptr_t copy_context;
static _Alignas(8) unsigned char context[0x100],program[0x16a8],instrument[16];
static void*selected=program;static int occupied;static unsigned empty_carrier=15;
static void*current_program(void){return selected;}
static void*get_instrument(void*p,int pad){assert(p==program&&pad>=0&&pad<128);instrument[0]=(unsigned char)pad;return instrument;}
static int has_sample(void*p){assert(p==instrument);return occupied||instrument[0]!=empty_carrier;}
static struct step_event make_note(unsigned source,int64_t tick,int64_t length,unsigned probability,unsigned channel,float velocity){struct step_event e={0};e.time=tick;e.type=3|(channel<<12);memcpy(e.data,&velocity,4);memcpy(e.data+24,&length,8);e.data[32]=(unsigned char)source;e.data[34]=(unsigned char)probability;return e;}
static void set_choice(void*p,int index,int kind,int value){assert((index==0||index==15)&&!kind);unsigned short mask=1u<<index;short tune=(short)value;memcpy(p,&mask,2);memcpy((char*)p+2,&tune,2);}
static int get_choice(void*p,int index,int fallback){unsigned short mask;memcpy(&mask,p,2);assert(index==0||index==15);if(!(mask&(1u<<index)))return fallback;short tune;memcpy(&tune,(char*)p+2,2);return tune;}
static unsigned repeat_allowed_test,repeat_held_test,repeat_timer_test;static int64_t repeat_clock_test;
static void timer_construct(void*p){memset(p,0,24);}static void timer_start(void*p,int interval){(void)p;assert(interval==4);repeat_timer_test=1;}static void timer_stop(void*p,int stop){(void)p;assert(!stop);repeat_timer_test=0;}
static void*native_api(unsigned offset){if(offset==0xff1a00)return timer_construct;if(offset==0xff9370)return timer_start;if(offset==0xff99b0)return timer_stop;if(offset==0x27e54d0)return make_note;if(offset==0x27e4400)return set_choice;if(offset==0x27e4230)return get_choice;if(offset==0x286bbe0)return get_instrument;if(offset==0x2804760)return has_sample;assert(!"unexpected native call");return NULL;}
#define FN(o,T) ((T)native_api(o))
int batch_piano_input_stop(uintptr_t b,void*c){assert(b==base&&c==context);return 1;}
unsigned batch_piano_synth_held(void){return 0;}
static unsigned arrange_monitor,selected_bank;
static unsigned allow_input,input_ons,input_offs,last_velocity,reject_input,native_input_faults;
int batch_piano_synth_input(uintptr_t b,void*c,void*p,const void*e,unsigned key,uint64_t occurrence){
 assert(allow_input&&b==base&&c==context&&key<16&&occurrence);if(reject_input)return 0;if(e){assert(p==program);const struct step_event*note=e;float velocity;memcpy(&velocity,note->data,4);last_velocity=(unsigned)(velocity*127.f+.5f);++input_ons;}else ++input_offs;return 1;
}
void workflow_synth_record_stop(void);
static unsigned pads_ons,pads_offs,pads_source,pads_velocity;static int pads_tune,pads_slice;
int batch_piano_input(uintptr_t b,void*c,void*p,const void*event,unsigned key){
 assert(b==base&&c==context&&key<16);if(reject_input)return 0;
 if(event){assert(p==program);const struct step_event*n=event;assert(n->data[34]==100);pads_source=n->data[32];pads_tune=get_choice((void*)(n->data+4),0,0);pads_slice=get_choice((void*)(n->data+4),15,0);float v;memcpy(&v,n->data,4);pads_velocity=(unsigned)(v*127+.5f);++pads_ons;}else ++pads_offs;return 1;
}
#include "src/synth_pad_record.inc"
int song_ui_arrange_repeat_enabled(void){return (int)repeat_allowed_test;}
static unsigned repeat_ticks_test=240;
unsigned music_ui_repeat_ticks(void){return repeat_ticks_test;}
int music_ui_repeat_held(void){return (int)repeat_held_test;}int music_ui_repeat_rate(void){return 3;}
int64_t song_ui_arrange_repeat_clock(void){return repeat_clock_test;}
static unsigned scheduled_ons,scheduled_offs;static int64_t scheduled_last;
int song_ui_arrange_midi_input_tick(unsigned key,const struct step_event*on,int64_t tick){assert(key<16&&tick>=scheduled_last);scheduled_last=tick;if(on)++scheduled_ons;else ++scheduled_offs;return 1;}

unsigned batch_piano_synth_faults(void){return native_input_faults;}
int song_ui_arrange_midi_monitoring(void){return arrange_monitor;}
unsigned song_ui_arrange_synth_slot(void){return selected_bank;}
extern void test_synth_load_binding(const struct am_synth_binding*);
extern void test_synth_load_opaque(void);
void am_synth_ui_binding_probe(void){
 atomic_store(&copy_context,(uintptr_t)context);FIELD(program,0xdc8,const char*)="Drum binding";
 for(unsigned i=0;i<128;++i){FIELD(program,0x12a8+i*4,int)=(int)i;FIELD(program,0x14a8+i*4,int)=(int)i;}
 am_synth_archive_reset();assert(am_synth_record_mode_set(AM_SYNTH_RECORD_MIDI));unsigned cutoff=am_synth_param_get(1);
 workflow_synth_record_tick();assert(am_synth_param_get(1)==cutoff&&!synth_record_enabled);
 occupied=1;assert(workflow_synth_record_toggle()==-1);occupied=0;
 assert(workflow_synth_record_toggle()==1);workflow_synth_record_tick();assert(synth_record_enabled);
 struct am_synth_binding b;uint64_t revision;unsigned mode;
 assert(am_synth_archive_snapshot(&b,&revision,&mode)&&mode==AM_SYNTH_ARCHIVE_KNOWN);
 assert(b.carrier==15&&!strcmp(b.program_key,"Drum binding"));
#ifdef MPC_SYNTH_NATIVE_PLAYBACK_TRIAL
 struct am_synth_route_snapshot route;assert(am_synth_route_read(am_synth_archive_generation(),&route));
 assert(route.carrier==15&&!strcmp(route.program_key,b.program_key));
#endif
 am_synth_param_set(1,17);workflow_synth_record_tick();assert(am_synth_archive_snapshot(&b,&revision,&mode)&&b.parameters[1]==17);
 workflow_synth_record_disarm();assert(!synth_record_enabled);
 assert(!workflow_synth_pad(0,60,100,1)); /* ordinary Sample pads no longer record Synth */
 assert(workflow_synth_record_toggle()==1); /* can be armed again explicitly */
 assert(workflow_synth_record_toggle()==0);assert(am_synth_archive_snapshot(&b,&revision,&mode)&&mode==AM_SYNTH_ARCHIVE_KNOWN);
 assert(workflow_synth_record_toggle()==1);workflow_synth_record_tick();
 b.parameters[1]=88;test_synth_load_binding(&b);workflow_synth_record_tick();
 assert(am_synth_param_get(1)==88&&!synth_record_enabled); /* same pointer, different loaded project */
 assert(workflow_synth_record_toggle()==1);workflow_synth_record_tick();selected=NULL;workflow_synth_record_tick();assert(!synth_record_enabled);selected=program;
 am_synth_archive_reset();workflow_synth_record_tick();assert(am_synth_param_get(1)==88); /* legacy load does not change global preset */
#ifdef MPC_SYNTH_NATIVE_PLAYBACK_TRIAL
 assert(!am_synth_route_read(am_synth_archive_generation(),&route));
#endif
 /* Sample keyboard queue routes values to the same production native worker adapter. */
 allow_input=1;am_synth_archive_reset();assert(am_synth_record_mode_set(AM_SYNTH_RECORD_MIDI));workflow_synth_record_tick();empty_carrier=127;
 assert(workflow_synth_record_ensure()==1);assert(am_synth_archive_snapshot(&b,&revision,&mode)&&b.carrier==127);
 unsigned target=0;uint64_t id=42;
 assert(workflow_synth_seq_target(&target,&id)&&target==127&&!id);
 workflow_synth_record_disarm();assert(!workflow_synth_seq_target(&target,&id));

 assert(workflow_synth_pad_queue(4,64,73,1));workflow_synth_record_tick();assert(input_ons==1&&last_velocity==73&&synth_record_enabled);
 assert(workflow_synth_pad_queue(4,64,0,0));workflow_synth_record_tick();assert(input_offs==1&&!synth_record_keys);
 assert(am_synth_record_mode_set(AM_SYNTH_RECORD_AUDIO));assert(workflow_synth_pad_queue(4,64,101,1));workflow_synth_record_tick();assert(input_ons==1&&!synth_record_enabled);
 assert(am_synth_record_mode_set(AM_SYNTH_RECORD_MIDI));assert(workflow_synth_pad_queue(4,64,101,1));workflow_synth_pad_queue_cancel();workflow_synth_record_tick();assert(input_ons==1);
 assert(workflow_synth_pad_queue(4,64,101,1));am_synth_archive_reset();workflow_synth_record_tick();assert(input_ons==1);
 assert(am_synth_record_mode_set(AM_SYNTH_RECORD_MIDI));
 uint64_t before_fault=workflow_synth_record_fault_serial();
 for(unsigned i=0;i<65;++i){assert(workflow_synth_pad_queue(4,64,101,1));}assert(workflow_synth_record_error()==-5&&workflow_synth_record_fault_serial()!=before_fault);workflow_synth_record_tick();assert(workflow_synth_record_error()==-5&&input_ons==1&&!synth_record_enabled);
 occupied=1;assert(workflow_synth_pad_queue(4,64,101,1));workflow_synth_record_tick();assert(workflow_synth_record_error()==-1&&input_ons==1);occupied=0;
 assert(workflow_synth_record_ensure()==1&&workflow_synth_record_error()==0);assert(workflow_synth_record_fault_serial()!=before_fault);
 before_fault=workflow_synth_record_fault_serial();reject_input=1;workflow_synth_pad(4,64,101,1);assert(workflow_synth_record_error()==-7&&workflow_synth_record_fault_serial()!=before_fault);reject_input=0;
 before_fault=workflow_synth_record_fault_serial();++native_input_faults;assert(workflow_synth_record_fault_serial()!=before_fault);
 workflow_synth_record_disarm();allow_input=0;
 arrange_monitor=1;assert(workflow_synth_record_ensure()==1);unsigned before_ons=input_ons,before_offs=input_offs;
 assert(workflow_synth_pad_queue(4,64,100,1));workflow_synth_record_tick();assert(synth_arrange_keys==(1u<<4)&&input_ons==before_ons);
 assert(workflow_synth_pad_queue(4,64,0,0));workflow_synth_record_tick();assert(!synth_arrange_keys&&!synth_record_keys&&input_offs==before_offs);
 assert(workflow_synth_pad_queue(5,65,90,1));workflow_synth_record_tick();assert(synth_arrange_keys==(1u<<5));workflow_synth_record_disarm();assert(!synth_arrange_keys);
 selected_bank=1;assert(workflow_synth_record_ensure()==1);assert(workflow_synth_pad_queue(6,60,100,1));workflow_synth_record_tick();assert(synth_arrange_slots[6]==1&&workflow_synth_live_slot()==1);
 selected_bank=2;assert(workflow_synth_pad_queue(7,67,100,1));workflow_synth_record_tick();assert(synth_arrange_slots[7]==2&&workflow_synth_live_slot()==2);selected_bank=0;assert(workflow_synth_live_slot()==2);
 assert(workflow_synth_pad_queue(6,60,0,0));workflow_synth_record_tick();assert(!(synth_arrange_keys&(1u<<6))&&(synth_arrange_keys&(1u<<7)));
 for(unsigned i=0;i<50;++i){float l[256]={0},rr[256]={0};am_synth_instance_render(1,l,rr,256);memset(l,0,sizeof l);memset(rr,0,sizeof rr);am_synth_instance_render(2,l,rr,256);}assert(!am_synth_instance_active(1)&&am_synth_instance_active(2));workflow_synth_record_disarm();assert(!workflow_synth_live_slot());
 puts("PASS selected Synth record monitoring: captured instance per physical key survives later selection changes, distinct voice queues and matched release without native preview calls");
 arrange_monitor=0;puts("PASS Arrange Synth monitoring: owned DSP handles, zero native preview/record input calls, matched Off and panic cleanup");
 char name[128];int map[128];assert(workflow_pads_record_prepare(name,sizeof name,map)&&map[0]==0&&map[17]==17&&map[127]==127);
 unsigned synth_ons=input_ons;uint64_t binding_before;assert(am_synth_archive_snapshot(&b,&binding_before,&mode));
 assert(workflow_pads_record_queue(0,0,71,1));assert(workflow_pads_record_queue(1,17,93,1));workflow_synth_record_tick();
 assert(pads_ons==2&&pads_source==17&&pads_velocity==93&&input_ons==synth_ons&&pads_record_keys==3);
 assert(workflow_pads_record_queue(0,127,0,0));workflow_synth_record_tick();assert(pads_offs==1&&pads_record_keys==2);
 assert(workflow_pads_record_queue(1,17,0,0));workflow_synth_record_tick();assert(pads_offs==2&&!pads_record_keys);
 assert(am_synth_archive_snapshot(&b,&revision,&mode)&&revision==binding_before); /* Pads never allocates/rebinds a Synth carrier. */
 FIELD(program,0x12a8,int)=5;assert(!workflow_pads_record_valid());FIELD(program,0x12a8,int)=0;assert(workflow_pads_record_valid());
 before_fault=workflow_synth_record_fault_serial();reject_input=1;assert(workflow_pads_record_queue(0,127,91,1));workflow_synth_record_tick();assert(workflow_synth_record_fault_serial()!=before_fault&&pads_ons==2);reject_input=0;
 assert(workflow_pads_record_queue(0,127,91,1));workflow_synth_pad_queue_cancel();workflow_synth_record_tick();assert(pads_ons==2);
 assert(workflow_pads_record_queue(0,127,91,1));am_synth_archive_reset();workflow_synth_record_tick();assert(pads_ons==2);
 puts("PASS Pads monitor queue: A/B/H source mapping and velocity, paired bank-independent release, no Synth binding changes, stale map/project/queue rejection and sticky failure serial");

 puts("PASS automatic carrier beyond A16; Synth MIDI mode: normal record ensure, queued On/Off with exact velocity, Audio excludes note recording, Stop/project epochs discard pending input, overflow panic, occupied carrier rejected");
 /* Repeat the same physical receiver path used by Arrange, not playback events. */
 repeat_allowed_test=repeat_held_test=1;repeat_clock_test=scheduled_last=0;scheduled_ons=scheduled_offs=0;arrange_monitor=1;selected_bank=0;assert(am_synth_record_mode_set(AM_SYNTH_RECORD_MIDI));assert(workflow_synth_record_ensure()>0);assert(workflow_synth_pad_queue(4,64,73,1));workflow_synth_record_tick();assert(repeat_timer_test&&synth_arrange_keys==(1u<<4));repeat_clock_test=120;synth_repeat_callback(NULL);repeat_clock_test=240;synth_repeat_callback(NULL);repeat_clock_test=360;synth_repeat_callback(NULL);repeat_clock_test=480;synth_repeat_callback(NULL);assert(scheduled_ons==2&&scheduled_offs==2);assert(workflow_synth_pad_queue(4,64,0,0));workflow_synth_record_tick();synth_repeat_callback(NULL);assert(repeat_timer_test&&!synth_record_keys&&!synth_repeat.held);arrange_monitor=0;synth_repeat_callback(NULL);assert(!repeat_timer_test);
 workflow_synth_record_disarm();repeat_clock_test=scheduled_last=0;scheduled_ons=scheduled_offs=0;arrange_monitor=0;assert(workflow_pads_record_prepare(name,sizeof name,map));unsigned pad_before=pads_ons;assert(workflow_pads_record_queue(1,17,93,1));workflow_synth_record_tick();repeat_clock_test=240;synth_repeat_callback(NULL);assert(pads_ons==pad_before+2&&pads_source==17&&pads_velocity==93&&scheduled_ons==1&&scheduled_offs==1);repeat_allowed_test=0;synth_repeat_callback(NULL);assert(!repeat_timer_test&&!pads_record_keys&&!synth_repeat.held);repeat_held_test=0;
 /* Tune is captured on Down; two physical keys play one chosen sample. */
 repeat_allowed_test=repeat_held_test=0;assert(workflow_pads_record_prepare(name,sizeof name,map));
 assert(workflow_pads_record_tuned_queue(2,17,91,65,1));workflow_synth_record_tick();assert(pads_source==17&&pads_tune==5&&pads_velocity==91);
 assert(workflow_pads_record_tuned_queue(3,17,77,53,1));workflow_synth_record_tick();assert(pads_source==17&&pads_tune==-7&&pads_velocity==77&&pads_record_keys==12);
 assert(workflow_pads_record_queue(2,99,0,0));workflow_synth_record_tick();assert(pads_record_keys==8);
 assert(workflow_pads_record_queue(3,100,0,0));workflow_synth_record_tick();assert(!pads_record_keys);
 before_fault=workflow_synth_record_fault_serial();pad_before=pads_ons;assert(workflow_pads_record_tuned_queue(2,0,91,128,1));workflow_synth_record_tick();assert(pads_ons==pad_before&&workflow_synth_record_fault_serial()!=before_fault);
 assert(workflow_pads_record_chopped_queue(2,17,91,23,1));workflow_synth_record_tick();assert(pads_source==17&&pads_slice==23&&!pads_tune&&pads_velocity==91);
 assert(workflow_pads_record_chopped_queue(3,17,77,4,1));workflow_synth_record_tick();assert(pads_source==17&&pads_slice==4&&pads_record_keys==12);
 assert(workflow_pads_record_queue(2,99,0,0)&&workflow_pads_record_queue(3,100,0,0));workflow_synth_record_tick();assert(!pads_record_keys);
 before_fault=workflow_synth_record_fault_serial();pad_before=pads_ons;assert(workflow_pads_record_chopped_queue(2,17,91,0,1));workflow_synth_record_tick();assert(pads_ons==pad_before&&workflow_synth_record_fault_serial()!=before_fault);
 puts("PASS Pads Chop: same source row, queued Slice/velocity, overlapping keys, physical Off ownership, invalid Slice rejected");
 puts("PASS Pads Tune: queued source/pitch/velocity snapshots, overlapping keys share sample with distinct Tune, Off keeps original key owner after source changes");
 puts("PASS Recorder Note Repeat: production physical Synth and Pads queue, native timer, DSP handle gates, recorded edges, captured bank/velocity, source close stops voices, no playback feedback");
 /* The 4ms input service runs before the next 50ms workflow/redraw tick. */
 arrange_monitor=1;repeat_allowed_test=repeat_held_test=0;assert(workflow_pads_record_prepare(name,sizeof name,map));workflow_synth_record_tick();assert(repeat_timer_test);
 pad_before=pads_ons;unsigned off_before=pads_offs;assert(workflow_pads_record_queue(1,17,83,1)&&pads_ons==pad_before);
 synth_repeat_callback(NULL);assert(pads_ons==pad_before+1&&pads_record_keys==2&&pads_velocity==83);
 assert(workflow_pads_record_queue(1,17,0,0));synth_repeat_callback(NULL);assert(pads_offs==off_before+1&&!pads_record_keys);
 assert(workflow_pads_record_queue(1,17,83,1));workflow_synth_pad_queue_cancel();synth_repeat_callback(NULL);assert(pads_ons==pad_before+1&&!pads_record_keys);
 assert(workflow_pads_record_prepare(name,sizeof name,map)&&workflow_pads_record_queue(1,17,83,1));am_synth_archive_reset();synth_repeat_callback(NULL);assert(pads_ons==pad_before+1&&!pads_record_keys);
 arrange_monitor=0;synth_repeat_callback(NULL);assert(!repeat_timer_test);
 puts("PASS fast physical MIDI input: native 4ms callback drains Pads On/Off before workflow/redraw, exact velocity, Stop epoch and project generation discard queued notes, monitor close stops timer");
 test_synth_load_opaque();workflow_synth_record_tick();assert(workflow_synth_record_toggle()==-2);
 assert(am_synth_archive_snapshot(&b,&revision,&mode)&&mode==AM_SYNTH_ARCHIVE_OPAQUE);
 puts("PASS Synth UI binding: empty carrier, key capture, preset edits/load, same-pointer project change, opaque read-only, legacy preset isolation");
}
