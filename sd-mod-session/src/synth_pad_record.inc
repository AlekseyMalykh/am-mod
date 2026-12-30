/* UI-owned, explicitly armed session prototype. The native worker validates
 * the empty carrier again before every On; binding has an optional XPJ field. */
#include "pad_midi_note.h"
#include "synth.h"
#include <time.h>
#include "synth_archive.h"
#include "synth_input_policy.h"
#include "synth_tracks.h"
#include "synth_midi_input.h"
#include "pattern_tools.h"
#pragma weak pt_synth_slots
#pragma weak pt_synth_slots_initialized
#pragma weak am_synth_track_identity
#pragma weak am_synth_track_slot
#pragma weak am_synth_midi_record_begin_owned
#pragma weak am_synth_midi_record_pop_owned
#pragma weak am_synth_midi_record_end_owned
#pragma weak batch_piano_record_input
extern uint64_t pt_epoch(void) __attribute__((weak));
extern int step_native_arrange_synth_prepare(void) __attribute__((weak));
extern unsigned song_ui_arrange_midi_status(unsigned*) __attribute__((weak));
extern unsigned step_native_transport_state(void) __attribute__((weak));
extern int song_ui_arrange_service_active(void) __attribute__((weak));
extern int sample_record_ui_arranging(void) __attribute__((weak));
#ifdef MPC_MULTI_INPUT_STAGE3
#include "sample_record_ui.h"
#endif
#ifdef MPC_CHORDS
#include "performance_keys.h"
#include "chords.h"
static struct am_performance_keys performance_keys;
static unsigned performance_ready,performance_scope,performance_audio_keys;
static _Atomic unsigned performance_cancel;
void workflow_performance_cancel(unsigned scope){if(scope<2)atomic_fetch_or(&performance_cancel,1u<<scope);}
static struct am_synth_handle performance_audio_handles[16];
static unsigned performance_audio_slots[16];
extern unsigned sample_record_ui_synth_audio_slot(void) __attribute__((weak));
struct synth_input_event;
static int performance_input(struct synth_input_event*);
static int performance_tick(void);
#endif
#ifdef MPC_SYNTH_NATIVE_PLAYBACK_TRIAL
#include "synth_route.h"
#endif
static void*synth_record_program;
static unsigned synth_record_enabled,synth_record_keys,synth_record_stopping;
static unsigned synth_record_carrier=128;
static uint64_t synth_record_generation,synth_applied_generation,synth_applied_revision;
static uint64_t synth_record_serial,synth_record_ids[16];
static struct am_synth_handle synth_arrange_handles[16];
static unsigned synth_arrange_keys,synth_arrange_slots[16],synth_visual_slot;
static uint64_t synth_seq_selected,synth_seq_generation,synth_seq_instrument,synth_seq_session;
static unsigned synth_seq_requested,synth_seq_slot,synth_seq_keys;
static _Atomic unsigned synth_seq_taking,synth_seq_abort_request;
static _Atomic unsigned synth_seq_published_slot;
static uint64_t synth_preview_instrument,synth_preview_epoch,synth_preview_generation;
int workflow_synth_preview_target(uint64_t id,uint64_t epoch){
 if(!id){synth_preview_instrument=synth_preview_epoch=synth_preview_generation=0;return 1;}
 if(step_native_transport_state&&(step_native_transport_state()&4u))return 0;
 if(!epoch||!pt_epoch||pt_epoch()!=epoch||!am_synth_track_slot||!step_native_arrange_synth_prepare||!step_native_arrange_synth_prepare())return 0;
 unsigned slot=0;if(!am_synth_track_slot(id,epoch,&slot)||!slot||slot>=AM_SYNTH_INSTANCES)return 0;
 synth_preview_instrument=id;synth_preview_epoch=epoch;synth_preview_generation=am_synth_archive_generation();return 1;
}
static unsigned synth_editor_preview_slot(void){
 if(!synth_preview_instrument)return 0;
 unsigned slot=AM_SYNTH_INSTANCES;
 if(!pt_epoch||pt_epoch()!=synth_preview_epoch||am_synth_archive_generation()!=synth_preview_generation||
    !am_synth_track_slot||!am_synth_track_slot(synth_preview_instrument,synth_preview_epoch,&slot))return AM_SYNTH_INSTANCES;
 return slot;
}
extern unsigned song_ui_arrange_synth_slot(void) __attribute__((weak));
static uint64_t synth_default_instrument(void){
 uint64_t ids[3],epoch,receipt;
 return pt_synth_slots&&pt_synth_slots_initialized&&pt_synth_slots_initialized()&&pt_synth_slots(ids,&epoch,&receipt)?ids[0]:0;
}
// UI thread only. Resolve the last editor selection against this project.
unsigned workflow_synth_preferred_number(void){
 uint64_t ids[3],epoch,receipt;
 if(!pt_synth_slots||!pt_synth_slots_initialized||!pt_synth_slots_initialized()||!pt_synth_slots(ids,&epoch,&receipt))return 0;
 uint64_t id=synth_seq_generation==am_synth_archive_generation()?synth_seq_selected:0;
 for(unsigned i=0;id&&i<3;++i)if(ids[i]==id)return i+1;
 return 1;
}
unsigned workflow_synth_live_slot(void){
 if(synth_arrange_keys)return synth_visual_slot;
 unsigned seq_slot=atomic_load_explicit(&synth_seq_published_slot,memory_order_acquire);if(seq_slot)return seq_slot;
 if(synth_preview_instrument)return synth_editor_preview_slot();
 unsigned arranged=song_ui_arrange_synth_slot?song_ui_arrange_synth_slot():0;if(arranged)return arranged;
 uint64_t id=synth_seq_generation==am_synth_archive_generation()?synth_seq_selected:0;
 if(!id)id=synth_default_instrument();
 unsigned slot=0;if(id&&(!am_synth_track_slot||!pt_epoch||!am_synth_track_slot(id,pt_epoch(),&slot)))return AM_SYNTH_INSTANCES;
 return slot;
}
int workflow_synth_record_target(unsigned*pad){if(!pad||!synth_record_enabled||synth_record_carrier>=128)return 0;*pad=synth_record_carrier;return 1;}
/* UI-only value adapter for external MIDI capture. Monitoring already belongs
 * to the ALSA Synth route; building this note must never start another voice. */
int workflow_synth_record_note_value(unsigned pitch,unsigned velocity,struct step_event*out){
 if(!out||!synth_record_enabled||current_program()!=synth_record_program||synth_record_carrier>=128||
    synth_record_generation!=am_synth_archive_generation())return 0;
 int source=FIELD(synth_record_program,0x12a8+synth_record_carrier*4,int);
 return source>=0&&source<128&&am_pad_midi_note_make((unsigned)source,pitch,velocity,0,
   FN(0x27e54d0,am_pad_note_factory),FN(0x27e4400,am_pad_note_choice_set),
   FN(0x27e4230,am_midi_choice_get),out);
}
int workflow_synth_input_midi(void){
#ifdef MPC_MULTI_INPUT_STAGE3
 return am_synth_input_midi(am_synth_record_mode_get(),sample_record_ui_active()||sample_record_ui_mixer_capturing(),sample_record_ui_arranging());
#else
 return am_synth_input_midi(am_synth_record_mode_get(),0,0);
#endif
}
#pragma weak am_synth_instance_preview_on
#pragma weak am_synth_instance_owned_off
#pragma weak am_synth_instance_preview_reset
static int synth_arrange_off(unsigned key){if(!synth_arrange_slots[key])return am_synth_owned_off(synth_arrange_handles[key]);int accepted=am_synth_instance_owned_off&&am_synth_instance_owned_off(synth_arrange_slots[key],synth_arrange_handles[key]);if(!accepted&&am_synth_instance_preview_reset)(void)am_synth_instance_preview_reset(synth_arrange_slots[key]);return accepted;}
extern int song_ui_arrange_midi_monitoring(void) __attribute__((weak));
extern int pt_arr_audio_reserved(uint64_t[2]) __attribute__((weak));
extern int pt_arr_audio_reserved_for_synth(uint64_t[2]) __attribute__((weak));
extern int sample_record_ui_reserved(uint64_t[2]) __attribute__((weak));
struct synth_input_event{unsigned key,pitch,velocity,down,epoch,pads;uint64_t generation,at;unsigned modifier;};
static struct synth_input_event synth_inputs[64];
static _Atomic unsigned synth_input_write,synth_input_read,synth_input_fault;
static _Atomic unsigned synth_input_epoch;
static _Atomic int synth_input_error;
static _Atomic unsigned synth_input_fault_serial;
extern unsigned batch_piano_synth_faults(void) __attribute__((weak));
extern unsigned batch_piano_input_faults(void) __attribute__((weak));
static void synth_input_failed(int error){atomic_store(&synth_input_error,error);atomic_fetch_add(&synth_input_fault_serial,1);if(atomic_load(&synth_seq_taking))atomic_store(&synth_seq_abort_request,1);}
static void synth_input_drain(void);
extern int song_ui_arrange_midi_input(unsigned,const struct step_event*) __attribute__((weak));
extern int song_ui_arrange_midi_input_at(unsigned,const struct step_event*,uint64_t) __attribute__((weak));
static void *pads_record_program;static uint64_t pads_record_generation;static int pads_record_map[128];
static unsigned pads_record_keys;
int workflow_pads_mapping(char *key,unsigned capacity,int notes[128]){
 void *program=current_program();if(!program||!key||capacity<128||!notes||am_synth_archive_loading())return 0;
 const char *name=FIELD(program,0xdc8,const char*);if(!name||strnlen(name,128)>=128)return 0;
 for(unsigned i=0;i<128;++i){int n=FIELD(program,0x12a8+i*4,int);notes[i]=n>=0&&n<128&&FIELD(program,0x14a8+(unsigned)n*4,int)==(int)i?n:-1;}
 snprintf(key,capacity,"%s",name);return 1;
}
int workflow_pads_record_prepare(char *key,unsigned capacity,int notes[128]){
 if(!workflow_pads_mapping(key,capacity,notes))return 0;
 memcpy(pads_record_map,notes,sizeof pads_record_map);pads_record_program=current_program();pads_record_generation=am_synth_archive_generation();return 1;
}
int workflow_pads_record_valid(void){
 if(!pads_record_program||current_program()!=pads_record_program||am_synth_archive_loading()||pads_record_generation!=am_synth_archive_generation())return 0;
 for(unsigned i=0;i<128;++i){int n=FIELD(pads_record_program,0x12a8+i*4,int);int value=n>=0&&n<128&&FIELD(pads_record_program,0x14a8+(unsigned)n*4,int)==(int)i?n:-1;if(value!=pads_record_map[i])return 0;}
 return 1;
}
#include "performance_repeat.h"
extern int song_ui_arrange_repeat_enabled(void) __attribute__((weak));
extern int64_t song_ui_arrange_repeat_clock(void) __attribute__((weak));
extern int song_ui_arrange_midi_input_tick(unsigned,const struct step_event*,int64_t) __attribute__((weak));
extern int music_ui_repeat_held(void) __attribute__((weak));
extern unsigned music_ui_repeat_ticks(void) __attribute__((weak));
extern float record_count_in_tempo(void) __attribute__((weak));
static struct am_performance_repeat synth_repeat;static int synth_repeat_ready;
static struct synth_input_event synth_repeat_inputs[16];
static int64_t synth_input_tick=-1;
static void synth_repeat_poll(void);
static void synth_repeat_reset(void){am_performance_repeat_reset(&synth_repeat);synth_repeat_ready=1;}
static uint64_t synth_input_at;
static uint64_t synth_input_now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static void synth_record_note(unsigned key,const struct step_event*note){if(synth_input_tick>=0&&song_ui_arrange_midi_input_tick){song_ui_arrange_midi_input_tick(key,note,synth_input_tick);return;}if(song_ui_arrange_midi_input_at)song_ui_arrange_midi_input_at(key,note,synth_input_at?synth_input_at:synth_input_now());else if(song_ui_arrange_midi_input)song_ui_arrange_midi_input(key,note);}

int workflow_synth_pad(unsigned,unsigned,unsigned,int);
/* One native pad receiver -> UI owner. No native calls or archive mutex here. */
static int synth_pad_input_queue(unsigned key,unsigned pitch,unsigned velocity,int down,unsigned kind){
 if(key>=16||pitch>=128||velocity>=128)return 0;
 unsigned write=atomic_load_explicit(&synth_input_write,memory_order_relaxed),read=atomic_load_explicit(&synth_input_read,memory_order_acquire);
 if(write-read>=64){atomic_store(&synth_input_fault,1);synth_input_failed(-5);return 1;}
 synth_inputs[write%64]=(struct synth_input_event){key,pitch,velocity,down!=0,atomic_load(&synth_input_epoch),kind,am_synth_archive_generation(),synth_input_now(),0};
 atomic_store_explicit(&synth_input_write,write+1,memory_order_release);return 1;
}
int workflow_synth_pad_queue(unsigned key,unsigned pitch,unsigned velocity,int down){return synth_pad_input_queue(key,pitch,velocity,down,0);}
int workflow_synth_audio_pad_queue(unsigned key,unsigned pitch,unsigned velocity,int down){return synth_pad_input_queue(key,pitch,velocity,down,2);}
static int pads_record_queue(unsigned key,unsigned pad,unsigned velocity,int down,unsigned modifier){
 if(key>=16||pad>=128||velocity>=128||modifier>256)return 0;
 unsigned write=atomic_load_explicit(&synth_input_write,memory_order_relaxed),read=atomic_load_explicit(&synth_input_read,memory_order_acquire);
 if(write-read>=64){atomic_store(&synth_input_fault,1);synth_input_failed(-5);return 1;}
 synth_inputs[write%64]=(struct synth_input_event){key,pad,velocity,down!=0,atomic_load(&synth_input_epoch),1,am_synth_archive_generation(),synth_input_now(),modifier};
 atomic_store_explicit(&synth_input_write,write+1,memory_order_release);return 1;
}
int workflow_pads_record_queue(unsigned key,unsigned pad,unsigned velocity,int down){return pads_record_queue(key,pad,velocity,down,0);}
int workflow_pads_record_tuned_queue(unsigned key,unsigned pad,unsigned velocity,unsigned pitch,int down){if(pitch>=128){synth_input_failed(-7);return 1;}return pads_record_queue(key,pad,velocity,down,pitch+1);}
/* modifier 1..128 = MIDI pitch + 1; 129..256 = native Slice 1..128. */
int workflow_pads_record_chopped_queue(unsigned key,unsigned pad,unsigned velocity,unsigned slice,int down){if(!slice||slice>128){synth_input_failed(-7);return 1;}return pads_record_queue(key,pad,velocity,down,128+slice);}
int workflow_synth_record_error(void){return atomic_load(&synth_input_error);}
/* A later successful On may clear the displayed error, but cannot repair a lost
 * event in an active take. Include music-worker rejections before UI polling. */
uint64_t workflow_synth_record_fault_serial(void){return ((uint64_t)atomic_load(&synth_input_fault_serial)<<32)|((batch_piano_synth_faults?batch_piano_synth_faults():0)+(batch_piano_input_faults?batch_piano_input_faults():0));}
void workflow_synth_pad_queue_cancel(void){atomic_fetch_add(&synth_input_epoch,1);}
/* UI owner only. Native readers/writers publish one coherent metadata state;
 * no archive mutex is acquired by the audio render or event receiver. */
static void synth_binding_tick(void){
 if(am_synth_archive_loading()){
#ifdef MPC_SYNTH_NATIVE_PLAYBACK_TRIAL
  am_synth_route_clear();
#endif
  return;
 }
 struct am_synth_binding binding;uint64_t revision,generation=am_synth_archive_generation();unsigned mode;
 if(!am_synth_archive_snapshot(&binding,&revision,&mode))return;
 if(mode!=AM_SYNTH_ARCHIVE_KNOWN){
#ifdef MPC_SYNTH_NATIVE_PLAYBACK_TRIAL
  am_synth_route_clear();
#endif
  synth_applied_generation=synth_applied_revision=0;return;
 }
 if(am_synth_archive_loading()||generation!=am_synth_archive_generation())return;
 if(generation!=synth_applied_generation||revision!=synth_applied_revision){
  workflow_synth_record_stop();am_synth_owned_reset();
  for(unsigned i=0;i<AM_SYNTH_PARAMS;++i)am_synth_param_set(i,binding.parameters[i]);
  synth_applied_generation=generation;synth_applied_revision=revision;
 }else{
  unsigned changed=0;for(unsigned i=0;i<AM_SYNTH_PARAMS;++i){unsigned v=am_synth_param_get(i);changed|=v!=binding.parameters[i];binding.parameters[i]=(unsigned char)v;}
  if(changed&&am_synth_archive_replace(&binding,revision)==AM_SYNTH_EDIT_OK)synth_applied_revision=revision+1;
 }
#ifdef MPC_SYNTH_NATIVE_PLAYBACK_TRIAL
 if(!am_synth_archive_loading()&&generation==am_synth_archive_generation())am_synth_route_publish(&binding,generation);
#endif
}
#include "synth_seq_record.inc"
void workflow_synth_record_stop(void){
 atomic_store(&synth_seq_taking,0);
 synth_seq_finish(1);
 synth_repeat_reset();
#ifdef MPC_CHORDS
 for(unsigned key=0;key<16;++key)if(performance_audio_keys&(1u<<key)){
  unsigned slot=performance_audio_slots[key];
  if(!slot)am_synth_owned_off(performance_audio_handles[key]);
  else if(am_synth_instance_owned_off&&!am_synth_instance_owned_off(slot,performance_audio_handles[key])&&am_synth_instance_preview_reset)
   am_synth_instance_preview_reset(slot);
 }
 performance_audio_keys=0;am_keys_reset(&performance_keys);performance_ready=1;
#endif
 for(unsigned key=0;key<16;++key)if(synth_arrange_keys&(1u<<key)){if(!synth_arrange_off(key))synth_input_failed(-7);}
 synth_arrange_keys=synth_seq_keys=0;
 synth_record_keys=0;pads_record_keys=0;synth_record_stopping=1;
 void*c=(void*)atomic_load(&copy_context);
 if(c)batch_piano_input_stop(base,c);
}
void workflow_synth_record_disarm(void){
 atomic_store_explicit(&synth_seq_published_slot,0,memory_order_release);
 workflow_synth_record_stop();synth_record_enabled=0;synth_record_program=NULL;synth_record_carrier=128;synth_visual_slot=0;
}
static void synth_input_validate(void){
 if(synth_seq_generation&&synth_seq_generation!=am_synth_archive_generation()){
  atomic_store_explicit(&synth_seq_published_slot,0,memory_order_release);
  synth_seq_selected=synth_seq_instrument=synth_seq_requested=0;synth_seq_generation=am_synth_archive_generation();
 }
#ifdef MPC_CHORDS
 if(atomic_exchange(&performance_cancel,0)&(1u<<performance_scope))workflow_synth_record_stop();
#endif
 if(pads_record_keys&&!workflow_pads_record_valid())workflow_synth_record_stop();
 if(am_synth_record_mode_get()==AM_SYNTH_RECORD_AUDIO&&synth_record_enabled)workflow_synth_record_disarm();
 if(synth_record_enabled&&(current_program()!=synth_record_program||am_synth_archive_loading()||synth_record_generation!=am_synth_archive_generation())){
  workflow_synth_record_stop();synth_record_enabled=0;synth_record_program=NULL;
 }
}
extern void am_synth_tracks_live_slot(unsigned) __attribute__((weak));
void workflow_synth_record_tick(void){
 if(am_synth_tracks_live_slot){unsigned slot=synth_record_enabled&&am_synth_keys_get()?workflow_synth_live_slot():AM_SYNTH_INSTANCES;am_synth_tracks_live_slot(slot);}
 synth_input_validate();
 synth_binding_tick();
 if(pt_synth_slots_initialized&&pt_synth_slots_initialized()&&step_native_arrange_synth_prepare)(void)step_native_arrange_synth_prepare();
 {struct am_synth_binding binding;uint64_t revision=0;unsigned mode=0;
  if(step_native_arrange_synth_prepare&&am_synth_archive_snapshot(&binding,&revision,&mode)&&mode==AM_SYNTH_ARCHIVE_KNOWN&&binding.seq_count)
   (void)step_native_arrange_synth_prepare();
 }
 if(synth_record_stopping){
  void*c=(void*)atomic_load(&copy_context);
  if(c&&batch_piano_input_stop(base,c)&&!batch_piano_synth_held())synth_record_stopping=0;
 }
 synth_input_drain();synth_seq_poll();synth_repeat_poll();
}
int workflow_synth_record_toggle(void){
 workflow_synth_record_stop();
 if(synth_record_enabled){synth_record_enabled=0;synth_record_program=NULL;synth_record_carrier=128;synth_visual_slot=0;return 0;}
 void*program=current_program();if(!program)return -1;
 struct am_synth_binding binding;uint64_t revision;unsigned mode;
 if(!am_synth_archive_snapshot(&binding,&revision,&mode)||am_synth_archive_loading())return -3;
 if(mode==AM_SYNTH_ARCHIVE_OPAQUE)return -2;
 const char*key=FIELD(program,0xdc8,const char*);
 if(!key)return -3;
 /* Existing notes retain their stable binding. Never migrate them to a new pad implicitly. */
 if(mode==AM_SYNTH_ARCHIVE_KNOWN&&strcmp(binding.program_key,key))return -6;
 uint64_t reserved[2]={0},recording[2]={0};
 if(pt_arr_audio_reserved_for_synth){if(!pt_arr_audio_reserved_for_synth(reserved))return -3;}
 else if(pt_arr_audio_reserved&&!pt_arr_audio_reserved(reserved))return -3;
 if(sample_record_ui_reserved&&!sample_record_ui_reserved(recording))return -3;
 reserved[0]|=recording[0];reserved[1]|=recording[1];
 unsigned carrier=128;
 for(int pad=mode==AM_SYNTH_ARCHIVE_KNOWN?binding.carrier:127;pad>=0;--pad){
  if(!(reserved[(unsigned)pad/64]&(UINT64_C(1)<<((unsigned)pad%64)))){
   int note=FIELD(program,0x12a8+(unsigned)pad*4,int);
   void*instrument=FN(0x286bbe0,void*(*)(void*,int))(program,pad);
   if(note>=0&&note<128&&FIELD(program,0x14a8+(unsigned)note*4,int)==pad&&instrument&&!FN(0x2804760,int(*)(void*))(instrument)){carrier=(unsigned)pad;break;}
  }
  if(mode==AM_SYNTH_ARCHIVE_KNOWN)break;
 }
 if(carrier>=128)return -1;
 struct am_synth_binding saved=binding;
 if(!am_synth_binding_capture(key,carrier,&binding))return -3;
 if(mode==AM_SYNTH_ARCHIVE_KNOWN){binding.seq_count=saved.seq_count;memcpy(binding.seq,saved.seq,sizeof binding.seq);}
 if(am_synth_archive_replace(&binding,revision)!=AM_SYNTH_EDIT_OK)return -3;
 synth_record_generation=am_synth_archive_generation();synth_record_program=program;synth_record_carrier=carrier;synth_record_enabled=1;return 1;
}
int workflow_synth_record_ensure(void){
 if(am_synth_record_mode_get()!=AM_SYNTH_RECORD_MIDI)return -4;
 if(synth_seq_context()&&!synth_seq_selected){uint64_t id=synth_default_instrument();if(id){synth_seq_selected=id;synth_seq_generation=am_synth_archive_generation();}}
 if(synth_record_enabled&&current_program()==synth_record_program&&synth_record_generation==am_synth_archive_generation()&&synth_seq_instrument==(synth_seq_context()?synth_seq_selected:0)){if(synth_seq_context()){synth_seq_requested=1;synth_seq_generation=am_synth_archive_generation();}atomic_store(&synth_input_error,0);return 1;}
 workflow_synth_record_disarm();int result=workflow_synth_record_toggle();
 if(result>0){synth_binding_tick();void*c=(void*)atomic_load(&copy_context);if(c&&batch_piano_input_stop(base,c)&&!batch_piano_synth_held())synth_record_stopping=0;}
 if(result>0&&synth_seq_context())result=synth_seq_prepare();
 else synth_seq_instrument=0;
 if(result>0)atomic_store(&synth_input_error,0);else{workflow_synth_record_disarm();synth_input_failed(result);}return result;
}
#ifdef MPC_CHORDS
static unsigned synth_performance_audio_target(void){
 /* Mixer editor identity wins over a retained Sample Record source. */
 if(synth_preview_instrument)return synth_editor_preview_slot();
 unsigned slot=sample_record_ui_synth_audio_slot?sample_record_ui_synth_audio_slot():0;
 return slot?slot:workflow_synth_live_slot();
}
#endif
static void synth_input_apply(struct synth_input_event e){
#ifdef MPC_CHORDS
  if(e.pads==2){unsigned bit=1u<<e.key;
   if(e.down&&!(performance_audio_keys&bit)){
    unsigned slot=synth_performance_audio_target();
    int accepted=!slot?am_synth_owned_on(e.pitch,e.velocity,performance_audio_handles+e.key):
     slot<AM_SYNTH_INSTANCES&&am_synth_instance_preview_on&&
     am_synth_instance_preview_on(slot,e.pitch,e.velocity,performance_audio_handles+e.key);
    if(accepted){performance_audio_slots[e.key]=slot;performance_audio_keys|=bit;}
   }else if(!e.down&&(performance_audio_keys&bit)){
    unsigned slot=performance_audio_slots[e.key];
    int accepted=!slot?am_synth_owned_off(performance_audio_handles[e.key]):
     am_synth_instance_owned_off&&am_synth_instance_owned_off(slot,performance_audio_handles[e.key]);
    if(accepted)performance_audio_keys&=~bit;else synth_input_failed(-7);
   }
   return;
  }
#endif
  if(e.pads){
   void *c=(void*)atomic_load(&copy_context);unsigned bit=1u<<e.key;
   if(!workflow_pads_record_valid()){

    char name[128];int notes[128];
    if((song_ui_arrange_midi_status&&song_ui_arrange_midi_status(NULL))||!workflow_pads_record_prepare(name,sizeof name,notes)){synth_input_failed(-7);return;}
   }
   if(!c){synth_input_failed(-7);return;}
   if(e.down){
    if(pads_record_keys&bit)return;
    int source=FIELD(pads_record_program,0x12a8+e.pitch*4,int);
    if(source<0||source>=128||FIELD(pads_record_program,0x14a8+(unsigned)source*4,int)!=(int)e.pitch){synth_input_failed(-7);return;}
    struct step_event note=FN(0x27e54d0,struct step_event(*)(unsigned,int64_t,int64_t,unsigned,unsigned,float))((unsigned)source,0,0,100,0,(float)e.velocity/127.f);
    if(e.modifier&&e.modifier<=128&&!am_pad_midi_note_make((unsigned)source,e.modifier-1,e.velocity,0,
      FN(0x27e54d0,am_pad_note_factory),FN(0x27e4400,am_pad_note_choice_set),
      FN(0x27e4230,am_midi_choice_get),&note)){synth_input_failed(-7);return;}
    if(e.modifier>128){unsigned slice=e.modifier-128;
     FN(0x27e4400,am_pad_note_choice_set)(note.data+4,15,0,(int)slice);
     if(FN(0x27e4230,am_midi_choice_get)(note.data+4,15,0)!=(int)slice){synth_input_failed(-7);return;}
    }
    if(!batch_piano_input(base,c,pads_record_program,&note,e.key)){synth_input_failed(-7);return;}
    pads_record_keys|=bit;synth_input_at=e.at;synth_record_note(e.key,&note);synth_input_at=0;
   }else if(pads_record_keys&bit){
    if(!batch_piano_input(base,c,NULL,NULL,e.key)){synth_input_failed(-7);return;}
    pads_record_keys&=~bit;synth_input_at=e.at;synth_record_note(e.key,NULL);synth_input_at=0;
   }
   return;
  }
  if(e.down&&workflow_synth_record_ensure()<=0)return;
  synth_input_at=e.at;workflow_synth_pad(e.key,e.pitch,e.velocity,(int)e.down);synth_input_at=0;
}
static int64_t synth_repeat_clock(void){int64_t tick=song_ui_arrange_repeat_clock?song_ui_arrange_repeat_clock():-1;if(tick>=0)return tick;float bpm=record_count_in_tempo?record_count_in_tempo():120.f;if(bpm<20||bpm>999)bpm=120;return (int64_t)(synth_input_now()*(double)bpm*960./60000.);}
#ifdef MPC_CHORDS
#include "performance_keys_ui.inc"
#endif
static void synth_input_drain(void){
 unsigned read=atomic_load_explicit(&synth_input_read,memory_order_relaxed),write=atomic_load_explicit(&synth_input_write,memory_order_acquire);
 if(atomic_exchange(&synth_input_fault,0)){workflow_synth_record_disarm();atomic_store(&synth_input_error,-5);atomic_store_explicit(&synth_input_read,write,memory_order_release);return;}
 for(unsigned n=0;n<64&&read!=write;++n,++read){struct synth_input_event e=synth_inputs[read%64];if(e.generation!=am_synth_archive_generation()||e.epoch!=atomic_load(&synth_input_epoch)){workflow_synth_record_disarm();continue;}
  #ifdef MPC_CHORDS
  if(performance_input(&e))continue;
  #endif
  synth_input_apply(e);if(!synth_repeat_ready)synth_repeat_reset();unsigned bit=1u<<e.key;if(!e.down||((e.pads?pads_record_keys:synth_record_keys)&bit)){if(e.down)synth_repeat_inputs[e.key]=e;am_performance_repeat_key(&synth_repeat,e.key,(int)e.down,synth_repeat_clock());}
 }atomic_store_explicit(&synth_input_read,read,memory_order_release);
}

int workflow_synth_pad(unsigned key,unsigned pitch,unsigned velocity,int down){
 if(key>=16)return 0;
 unsigned bit=1u<<key;void*c=(void*)atomic_load(&copy_context);
 if(!down){
  if(!(synth_record_keys&bit))return 0;
  if(synth_arrange_keys&bit){
   if((synth_seq_keys&bit)&&(!c||!batch_piano_record_input||!batch_piano_record_input(base,c,NULL,NULL,key,synth_record_ids[key],synth_record_generation))){synth_input_failed(-7);workflow_synth_record_stop();return 1;}
   synth_seq_keys&=~bit;
   if(synth_arrange_off(key)){synth_arrange_keys&=~bit;synth_record_keys&=~bit;synth_record_note(key,NULL);}
   else{synth_input_failed(-7);workflow_synth_record_stop();}
   return 1;
  }
  if(c&&batch_piano_synth_input(base,c,NULL,NULL,key,synth_record_ids[key])){synth_record_note(key,NULL);synth_record_keys&=~bit;}
  else{synth_input_failed(-7);workflow_synth_record_stop();}
  return 1;
 }
 if(!synth_record_enabled||am_synth_record_mode_get()!=AM_SYNTH_RECORD_MIDI)return 0;
 unsigned direct=(song_ui_arrange_midi_monitoring&&song_ui_arrange_midi_monitoring())||
                 (!synth_seq_context()&&synth_preview_instrument);
 if((!direct&&!c)||current_program()!=synth_record_program||synth_record_stopping){synth_input_failed(-7);return 1;}
 if(synth_record_keys&bit)return 1;
 if(synth_record_carrier>=128){synth_input_failed(-7);return 1;}
 int source=FIELD(synth_record_program,0x12a8+synth_record_carrier*4,int);struct step_event note;
 if(source<0||source>=128||!am_pad_midi_note_make((unsigned)source,pitch,velocity,0,
   FN(0x27e54d0,am_pad_note_factory),FN(0x27e4400,am_pad_note_choice_set),
   FN(0x27e4230,am_midi_choice_get),&note)){synth_input_failed(-7);return 1;}
 if(!++synth_record_serial)++synth_record_serial;
 if(direct){
  unsigned slot=song_ui_arrange_synth_slot?song_ui_arrange_synth_slot():0;
  /* A retained Arrange monitor must not steal an explicit Mixer preview.
   * During a take the recorder keeps its armed destination. */
  if(synth_preview_instrument&&(!song_ui_arrange_midi_monitoring||!song_ui_arrange_midi_monitoring()||
     ((!step_native_transport_state||!(step_native_transport_state()&4u))&&
      (!song_ui_arrange_midi_status||!song_ui_arrange_midi_status(NULL)))))slot=synth_editor_preview_slot();
  int accepted=am_synth_instance_preview_on?am_synth_instance_preview_on(slot,pitch,velocity,synth_arrange_handles+key):!slot&&am_synth_owned_on(pitch,velocity,synth_arrange_handles+key);
  if(accepted){synth_visual_slot=slot;synth_arrange_slots[key]=slot;synth_arrange_keys|=bit;synth_record_keys|=bit;synth_record_note(key,&note);}
  else synth_input_failed(-7);
 }else if(synth_seq_instrument){
  if(!am_synth_instance_preview_on||!am_synth_instance_owned_off||!batch_piano_record_input){synth_input_failed(-7);return 1;}
  if(!am_synth_instance_preview_on(synth_seq_slot,pitch,velocity,synth_arrange_handles+key)){synth_input_failed(-7);return 1;}
  if(!batch_piano_record_input(base,c,synth_record_program,&note,key,synth_record_serial,synth_record_generation)){am_synth_instance_owned_off(synth_seq_slot,synth_arrange_handles[key]);synth_input_failed(-7);return 1;}
  synth_visual_slot=synth_seq_slot;synth_arrange_slots[key]=synth_seq_slot;synth_record_ids[key]=synth_record_serial;
  synth_arrange_keys|=bit;synth_seq_keys|=bit;synth_record_keys|=bit;
 }else if(batch_piano_synth_input(base,c,synth_record_program,&note,key,synth_record_serial)){
  synth_visual_slot=0;synth_record_note(key,&note);
  synth_record_ids[key]=synth_record_serial;synth_record_keys|=bit;
 }else synth_input_failed(-7);
 fprintf(stderr,"SYNTH_PAD_RECORD key=%u pitch=%u velocity=%u id=%llu queued=%u\n",
   key,pitch,velocity,(unsigned long long)synth_record_serial,!!(synth_record_keys&bit));
 return 1;
}

/* Same native 4 ms UI Timer as the Chords repeater. Its callback owns no
 * project pointers; physical input snapshots and the existing safe queues do. */
struct synth_repeat_timer {uintptr_t*vtable;int64_t id;int32_t interval,padding;};
static struct synth_repeat_timer repeat_timer;static uintptr_t repeat_vtable[3];static int repeat_timer_created,repeat_timer_running;
static int synth_repeat_emit(void*unused,unsigned key,int down,int64_t tick){(void)unused;struct synth_input_event e=synth_repeat_inputs[key];if(e.generation!=am_synth_archive_generation()||e.epoch!=atomic_load(&synth_input_epoch))return 0;e.down=down!=0;e.at=synth_input_now();synth_input_tick=tick;synth_input_apply(e);synth_input_tick=-1;unsigned bit=1u<<key;return !down||((e.pads?pads_record_keys:synth_record_keys)&bit)!=0;}
static int synth_repeat_step(void){
#ifdef MPC_CHORDS
 performance_adopt();
 if(performance_ready&&performance_keys.physical)return performance_tick();
#endif
 if(!synth_repeat_ready){synth_repeat_reset();}int gate=song_ui_arrange_repeat_enabled&&song_ui_arrange_repeat_enabled();
 if(!gate){if(synth_repeat.enabled)workflow_synth_record_stop();return 0;}
 unsigned ticks=music_ui_repeat_ticks?music_ui_repeat_ticks():240;int held=music_ui_repeat_held&&music_ui_repeat_held();
 if(!am_performance_repeat_step(&synth_repeat,held,ticks,synth_repeat_clock(),synth_repeat_emit,NULL)){synth_input_failed(-7);workflow_synth_record_stop();return 0;}
 return held&&synth_repeat.held;
}
static void synth_repeat_noop(void*p){(void)p;}
static int synth_input_fast_needed(void){
 if(synth_seq_session)return 1;
#ifdef MPC_CHORDS
 if(performance_ready&&performance_keys.physical)return 1;
#endif
 return (song_ui_arrange_midi_monitoring&&song_ui_arrange_midi_monitoring())||synth_record_keys||pads_record_keys||synth_arrange_keys||atomic_load_explicit(&synth_input_read,memory_order_relaxed)!=atomic_load_explicit(&synth_input_write,memory_order_acquire);
}
static void synth_repeat_callback(void*p){
 (void)p;
 /* The same UI owner handles physical edges every 4ms, without the 50ms
  * screen redraw/archive poll. Native references still cross only through
  * the existing validated music-worker queue, never the input receiver. */
 synth_input_validate();synth_input_drain();synth_seq_poll();int repeating=synth_repeat_step();
 if(!repeating&&!synth_input_fast_needed()&&repeat_timer_running){FN(0xff99b0,void(*)(void*,int))(&repeat_timer,0);repeat_timer_running=0;}
}
static void synth_repeat_poll(void){
 int repeating=synth_repeat_step();if(!repeating&&!synth_input_fast_needed())return;
 if(!repeat_timer_created){FN(0xff1a00,void(*)(void*))(&repeat_timer);repeat_vtable[0]=repeat_vtable[1]=(uintptr_t)synth_repeat_noop;repeat_vtable[2]=(uintptr_t)synth_repeat_callback;repeat_timer.vtable=repeat_vtable;repeat_timer_created=1;}
 if(!repeat_timer_running){FN(0xff9370,void(*)(void*,int))(&repeat_timer,4);repeat_timer_running=1;}
}

#ifdef MPC_CHORDS
#include "synth_chords.inc"
#endif
