#include "sample_record_ui.h"
#include "repeat_toolbar.h"
extern int music_ui_shift_active(void) __attribute__((weak));
#include "ui_choice_arrows.h"
#include "record_count_in.h"
#include "sample_record_native.h"
#include "synth_archive.h"
#include "rear_native.h"
#include "source_channel.h"
#include "source_input.h"
#include "step_native.h"
#include "pad_workflow_colour.h"
#include <stdatomic.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
extern int step_native_insert_pad_note_at(unsigned,int64_t,uintptr_t);
extern unsigned step_native_transport_playing(void);
extern int rear_native_threshold(float*) __attribute__((weak));
extern int rear_native_threshold_set(float) __attribute__((weak));
#pragma weak rear_native_monitor
#pragma weak rear_native_monitor_set
extern int am_synth_record_mode_set(unsigned) __attribute__((weak));
extern int workflow_synth_record_ensure(void) __attribute__((weak));
extern int am_synth_keys_get(void) __attribute__((weak));
extern unsigned am_synth_record_mode_get(void) __attribute__((weak));
#include "synth_tracks.h"
#include "pattern_tools.h"
#pragma weak pt_arr_synth_channels
#pragma weak pt_arr_synth_by_id
#pragma weak pt_epoch
#pragma weak pt_synth_slots
#pragma weak pt_synth_slots_initialized
#pragma weak am_synth_track_slot
extern int step_native_arrange_synth_prepare(void) __attribute__((weak));
extern int sample_record_synth_slots(struct mixer_synth_shortcut[MIXER_SYNTH_SHORTCUTS],
                                    uint8_t[MIXER_SYNTH_SHORTCUTS]) __attribute__((weak));
extern int am_synth_record_mode_set(unsigned) __attribute__((weak));
extern int workflow_synth_record_error(void) __attribute__((weak));
extern unsigned song_ui_arrange_midi_status(unsigned*) __attribute__((weak));
extern int song_ui_arrange_joint_audio(void) __attribute__((weak));
extern int am_synth_archive_snapshot(struct am_synth_binding*,uint64_t*,unsigned*) __attribute__((weak));
extern void am_synth_keys_set(int) __attribute__((weak));
extern void workflow_synth_pad_queue_cancel(void) __attribute__((weak));
extern void workflow_synth_record_stop(void) __attribute__((weak));
/* Weak declarations keep the legacy/Arrange test and optional-stage builds usable. */
extern int sample_record_native_start_independent(const struct sample_record_config*,unsigned) __attribute__((weak));
extern unsigned sample_record_native_group_count(void) __attribute__((weak));
extern unsigned sample_record_native_group_state(unsigned) __attribute__((weak));
extern unsigned sample_record_native_group_pad(unsigned) __attribute__((weak));
extern unsigned sample_record_native_group_rows(unsigned) __attribute__((weak));
extern int sample_record_native_stop_group(unsigned) __attribute__((weak));
extern int sample_record_native_resume_group(unsigned,unsigned,float) __attribute__((weak));
extern unsigned sample_record_native_state(void) __attribute__((weak));
extern uint64_t sample_record_native_frames(void) __attribute__((weak));
static unsigned next_groups,next_pad[3],finish_pending;
static _Atomic unsigned mixer_capture;
int sample_record_ui_mixer_capturing(void){return atomic_load(&mixer_capture)!=0;}
static unsigned independent_groups(void){return !sample_record_ui_arranging()&&sample_record_native_group_count?sample_record_native_group_count():0;}
static unsigned capture_state(void){return !sample_record_ui_arranging()&&sample_record_native_state?sample_record_native_state():sample_record_state();}
static uint64_t capture_frames(void){return !sample_record_ui_arranging()&&sample_record_native_frames?sample_record_native_frames():sample_record_frames();}
static _Atomic unsigned active,held[112],octave_keys;
static _Atomic uint64_t lights[16];
static struct sample_record_config config;
static unsigned record_tap=SAMPLE_RECORD_SOURCE_FX;
enum { RECORD_SETTING_INSTRUMENT=14 };
/* UI owner stores a stable instrument selection. Zero is the live Synth Input. */
static struct {unsigned shortcut;uint64_t instrument;} seq_synth,arrange_audio_synth;
extern int workflow_synth_seq_select(uint64_t) __attribute__((weak));
void sample_record_ui_arrange_synth(unsigned shortcut,uint64_t instrument){
 arrange_audio_synth.shortcut=shortcut;
 arrange_audio_synth.instrument=instrument;
}
static struct mixer_project mix;
static unsigned initialized,settings,routes,row,setting_row,confirm,replace_mask;
/* Explicit Arrange pad choices are independent of Sample's pad cursor. Zero means Auto. */
static unsigned arrange_pads[3];
static unsigned sample_sources=6; /* Sample audio choices, separate from Arrange/Seq MIDI. */
static unsigned arrange_input_mix;
extern unsigned rear_setting(unsigned,unsigned) __attribute__((weak));
extern int rear_set_setting(unsigned,unsigned,unsigned) __attribute__((weak));
static const char*const input_modes[]={"Stereo","L+R Split","L+R Mix"};
static unsigned setting_edit,setting_value;
static unsigned count_pending,count_overwrite;
static const char*const count_names[]={"Off","1 bar","2 bars"};
int sample_record_ui_arranging(void);
static unsigned count_in_get(void){if(sample_record_ui_arranging()&&record_count_in_arrange_get)return record_count_in_arrange_get();return record_count_in_get?record_count_in_get():0;}
static int count_in_set(unsigned v){if(sample_record_ui_arranging()&&record_count_in_arrange_set)return record_count_in_arrange_set(v);return record_count_in_set?record_count_in_set(v):0;}
static unsigned midi_quantize;
static unsigned midi_record_mode,loop_record_once;
unsigned sample_record_ui_loop_once(void){return loop_record_once;}
static const char*const midi_modes[]={"New block","Overdub","Replace","Loop Overdub"};
unsigned sample_record_ui_midi_mode(void){return config.row[0].enabled&&(!am_synth_record_mode_get||am_synth_record_mode_get()==0)?midi_record_mode:0;}
void sample_record_ui_midi_overdub(void){midi_record_mode=1;}
extern unsigned song_ui_arrange_midi_focus(void) __attribute__((weak));
extern int song_ui_arrange_pads_monitoring(void) __attribute__((weak));
extern int song_ui_arrange_midi_range(char*,unsigned) __attribute__((weak));
static _Atomic unsigned midi_pads;
int sample_record_ui_pads_requested(void){return sample_record_ui_midi_requested()&&atomic_load(&midi_pads);}
static const int64_t midi_grids[]={0,960,480,320,240,160,120,80};
static const char*const midi_grid_names[]={"Off","1/4","1/8","1/8T","1/16","1/16T","1/32","1/32T"};
int64_t sample_record_ui_midi_grid(void){return midi_grids[midi_quantize];}
static unsigned arrange_record_bank; /* 0: current browser bank; 1..8: A..H. */
static unsigned setting_bank_row(void){return !am_synth_record_mode_get||am_synth_record_mode_get()==0?10:7;}
static unsigned setting_id(unsigned index){
 if(sample_record_ui_arranging()&&index==setting_bank_row()+2)return 13;
 if(!sample_record_ui_arranging()&&index==8)return RECORD_SETTING_INSTRUMENT;
 return index==0?0:index==1?12:index-1;
}
static unsigned setting_index(unsigned id){return id==0?0:id==12?1:id+1;}
static int setting_is_bank(unsigned index){return sample_record_ui_arranging()&&setting_id(index)==setting_bank_row();}
static int setting_is_monitor(unsigned index){return setting_id(index)==12;}
static unsigned setting_count(void){return sample_record_ui_arranging()?setting_bank_row()+3:sample_record_synth_slots?9:8;}
static unsigned monitor_choice(void){int m=rear_native_monitor?rear_native_monitor():-1;return m>=0&&m<=2?(unsigned)m:0;}
static const char*const monitor_names[]={"Off","Auto","On"};
static const char*const count_meter_names[]={"Auto (sequence)","2/4","3/4","4/4","5/4","6/8","7/8","9/8","12/8"};
static unsigned last_busy;
/* Sample Record defaults to automatic arming once per window entry. Arrange owns its own arm/play flow. */
static unsigned start_button,auto_pending,handoff_suggest,auto_pick;
static unsigned handoff_wait,handoff_ready,handoff_pad,handoff_rows;
static uint64_t handoff_generation;
static uint64_t project_generation;
static int ready,pending;
static char notice[96];
static unsigned synth_enabled,valid_targets,manual_targets,suggestions_needed=1;
static int suggestion_bank=-1;
static _Atomic unsigned arrange_mode,arrange_minimized,arrange_armed,arrange_exit,arrange_visible;
static struct sample_record_config arrange_capture;
static unsigned arrange_tracks[3],arrange_track_count,arrange_group_tracks[3];
static int input_mix(void){return sample_record_ui_arranging()&&mix.source_split&&arrange_input_mix;}
static unsigned synth_midi(void);
static void arrange_target_track(unsigned i,unsigned track){
 if(!i&&sample_record_ui_arranging()&&synth_midi()){return;}arrange_tracks[i]=track;if(i&&input_mix())arrange_tracks[1]=arrange_tracks[2]=track;}
static void arrange_target_pad(unsigned i,unsigned pad){arrange_pads[i]=pad;if(i&&input_mix())arrange_pads[1]=arrange_pads[2]=pad;}
static void arrange_mix_mode(unsigned enabled){
 unsigned was=arrange_input_mix;arrange_input_mix=enabled;
 if(!sample_record_ui_arranging()||was==enabled)return;
 if(enabled){arrange_tracks[2]=arrange_tracks[1];arrange_pads[2]=arrange_pads[1]?arrange_pads[1]:arrange_pads[2];arrange_pads[1]=arrange_pads[2];}
 else{unsigned track=arrange_track_count;while(track<31&&(track==arrange_tracks[0]||track==arrange_tracks[1]))++track;arrange_tracks[2]=track;arrange_pads[2]=0;}
}
extern void sample_record_arrange_close(void) __attribute__((weak));
extern int pt_arr_audio_reserved(uint64_t[2]) __attribute__((weak));
extern unsigned arrange_audio_cache_missing(void) __attribute__((weak));
extern int sample_record_arrange_begin(void) __attribute__((weak));
extern int sample_record_arrange_prepare(struct sample_record_config*) __attribute__((weak));
extern int sample_record_arrange_complete(const struct sample_record_take_info*,const unsigned*) __attribute__((weak));
extern int sample_record_native_take_info(struct sample_record_take_info*) __attribute__((weak));
extern void sample_record_arrange_release_idle(void) __attribute__((weak));
extern int rear_ui_keys_control(unsigned,unsigned,unsigned) __attribute__((weak));
extern int rear_ui_keys_reset(unsigned,unsigned) __attribute__((weak));
extern void rear_ui_keys_paint(const struct resample_painter*) __attribute__((weak));
extern int rear_ui_pad_keys_active(void) __attribute__((weak));
extern int rear_ui_pad_keys_control(unsigned,unsigned,unsigned) __attribute__((weak));
extern void rear_ui_pad_keys_paint(const struct resample_painter*,unsigned) __attribute__((weak));
extern unsigned phone_native_arrange_pad_lights(unsigned,uint64_t[16]) __attribute__((weak));
static _Atomic unsigned pad_layout_mode;
unsigned sample_record_ui_pad_layout_mode(void){return atomic_load_explicit(&pad_layout_mode,memory_order_acquire);}
static void performance_lights(unsigned bank,unsigned occupied){
 uint64_t palette[16];unsigned mode=phone_native_arrange_pad_lights?phone_native_arrange_pad_lights(bank,palette):0;
 for(unsigned i=0;i<16;++i)atomic_store(&lights[i],mode?palette[i]:pad_workflow_colour(bank*16+i,(occupied&(1u<<i))!=0,0,0,0,0));
 atomic_store_explicit(&pad_layout_mode,mode,memory_order_release);
}
void sample_record_ui_performance_refresh(void){
 if(!sample_record_ui_pads_requested()){atomic_store(&pad_layout_mode,0);return;}
 int bank=step_native_browser_bank(-1);if(bank<0||bank>7)bank=0;
 performance_lights((unsigned)bank,rear_native_bank_occupied((unsigned)bank));
}
void sample_record_ui_arrange_visible(int visible){atomic_store(&arrange_visible,visible!=0);if(!visible)atomic_store(&pad_layout_mode,0);}
void sample_record_ui_arrange(int enabled,unsigned first,unsigned count){
 if(enabled&&!sample_record_ui_arranging()&&initialized){sample_sources=0;for(unsigned i=0;i<3;++i)if(config.row[i].enabled&&(i||synth_enabled))sample_sources|=1u<<i;}
 if(!enabled&&sample_record_ui_arranging()&&initialized){for(unsigned i=0;i<3;++i)config.row[i].enabled=!!(sample_sources&(1u<<i));synth_enabled=!!(sample_sources&1u);}
 auto_pick=auto_pending=next_groups=handoff_wait=handoff_ready=0;
 if(enabled){arrange_track_count=count<32?count:32;for(unsigned i=0;i<3;++i){arrange_pads[i]=0;arrange_tracks[i]=count+(i&& !synth_enabled?i-1:i)<32?count+(i&& !synth_enabled?i-1:i):31;}if(first<count){if(am_synth_record_mode_get&&am_synth_record_mode_get()==0&&config.row[0].enabled)arrange_tracks[0]=first;else arrange_tracks[1]=first;}setting_edit=0;settings=routes=0;}
 if(enabled&&arrange_input_mix)arrange_tracks[2]=arrange_tracks[1];
 atomic_store(&arrange_visible,enabled!=0);atomic_store(&arrange_minimized,0);atomic_store(&arrange_armed,0);atomic_store(&arrange_exit,0);atomic_store(&arrange_mode,enabled!=0);
}
/* 5i: a take must not overlap clips already on its track (the commit refuses it): rows whose
 * track has a clip ending after the take start move to the next free track. */
static int arrange_track_taken(unsigned t,uint32_t busy,const unsigned*to,unsigned maps){
 if((busy>>t)&1u)return 1;
 for(unsigned j=0;j<3;++j)if(arrange_tracks[j]==t)return 1;
 for(unsigned k=0;k<maps;++k)if(to[k]==t)return 1;
 return 0;
}
void sample_record_ui_arrange_avoid(uint32_t busy,unsigned existing){
 unsigned map_from[3],map_to[3],maps=0;
 for(unsigned i=0;i<3;++i){
  unsigned old=arrange_tracks[i];
  if(old>=32||!(busy&(1u<<old)))continue;
  unsigned m=0;
  while(m<maps&&map_from[m]!=old)++m;
  if(m==maps){
   unsigned t=existing;
   while(t<32&&arrange_track_taken(t,busy,map_to,maps))++t;
   if(t>=32)continue;
   map_from[maps]=old;map_to[maps]=t;++maps;
  }
  arrange_tracks[i]=map_to[m];
 }
}
void sample_record_ui_arrange_committed(const unsigned tracks[3],unsigned count){for(unsigned i=0;i<3;++i)for(unsigned g=0;g<count&&g<3;++g)if(arrange_tracks[i]==arrange_group_tracks[g]){arrange_tracks[i]=tracks[g];break;}}
void sample_record_ui_arrange_track_count(unsigned count){arrange_track_count=count<32?count:32;}
int sample_record_ui_minimized(void){return atomic_load(&arrange_minimized)!=0;}
/* Arrange Record (device report 5h): Seq Rec arms (its LED blinks), Play starts the take with playback,
 * Stop / Seq Rec end the take while playback goes on, Seq Rec while playing records a new piece.
 * Window buttons: B1 back to Arrange, B2 Settings, B3 Minimize. Transport keys belong to Arrange. */
int sample_record_ui_armed(void){return sample_record_ui_arranging()&&atomic_load(&arrange_armed)!=0;}
void sample_record_ui_arm(int armed){atomic_store(&arrange_armed,armed&&sample_record_ui_arranging());}
int sample_record_ui_exit_requested(void){return atomic_exchange(&arrange_exit,0)!=0;}
void sample_record_ui_minimize(int minimized){if(sample_record_ui_arranging()){setting_edit=0;atomic_store(&arrange_minimized,minimized!=0);}}
int sample_record_ui_arranging(void){return atomic_load(&arrange_mode)!=0;}
void sample_record_ui_performance_show(void){if(sample_record_ui_arranging()&&!confirm){settings=routes=setting_edit=0;}}
static void track_name(char*s,size_t size,unsigned track){if(track<arrange_track_count)snprintf(s,size,"T%02u",track+1);else snprintf(s,size,"New%u",track-arrange_track_count+1);}

static unsigned synth_midi(void){return sample_record_ui_arranging()&&(am_synth_record_mode_get?am_synth_record_mode_get()==0:!synth_enabled);}
/* Sample Record captures audio: its Synth source must remain discoverable
 * even after Arrange/Seq selected MIDI recording for the same instrument. */
static unsigned show_synth(void){return !sample_record_ui_arranging()||synth_enabled||synth_midi();}
static unsigned slot(unsigned i){return i+(show_synth()?0:1);}
static unsigned rows(void){return (mix.source_split?2:1)+show_synth();}
static unsigned slot_source(unsigned i){return i==0?0:i==1?(mix.source_split?2:1):3;}
static unsigned source(unsigned i){return slot_source(slot(i));}
static int busy(void){return count_pending||rear_native_busy()||(song_ui_arrange_midi_status&&song_ui_arrange_midi_status(NULL)!=0);}
unsigned sample_record_ui_record_tap(void){return record_tap;}
int sample_record_ui_record_tap_set(unsigned tap){if(tap>2||busy()||independent_groups()||finish_pending)return 0;record_tap=tap;return 1;}
int sample_record_ui_input_source(unsigned synth){
 if(synth>1||busy()||independent_groups()||finish_pending)return 0;
 sample_sources=synth?1u:6u;
 if(initialized&&!sample_record_ui_arranging()){
  synth_enabled=synth;config.row[0].enabled=synth;
  config.row[1].enabled=config.row[2].enabled=!synth;row=0;
  if(!synth&&am_synth_keys_set)am_synth_keys_set(0);
 }
 suggestions_needed=1;notice[0]=0;return 1;
}
int sample_record_ui_sample_open(void){
 if(!sample_record_ui_arranging())return 1;
 /* Drain a completed take in its original context before changing destinations.
  * Never transfer a running/count-in/saving take to the native pad recorder. */
 sample_record_ui_tick(1);
 if(busy())return 0;
 if(sample_record_arrange_release_idle)sample_record_arrange_release_idle();
 else {sample_record_ui_arrange(0,0,0);sample_record_ui_tick(0);}
 return !sample_record_ui_arranging();
}
static void pad_name(char*s,unsigned pad){snprintf(s,8,"%c%02u",'A'+pad/16,pad%16+1);}
static const char*tap_name(unsigned tap){static const char*names[]={"Dry","Source FX","Track FX"};return names[tap<3?tap:1];}
static void hint(const char*s){snprintf(notice,sizeof notice,"%s",s);}
static int recording_reserved(uint64_t mask[2]){
 mask[0]=mask[1]=0;if(pt_arr_audio_reserved&&!pt_arr_audio_reserved(mask))return 0;
 if(am_synth_archive_snapshot){struct am_synth_binding b;uint64_t revision;unsigned mode;if(!am_synth_archive_snapshot(&b,&revision,&mode))return 0;if(mode==AM_SYNTH_ARCHIVE_KNOWN&&b.carrier<128)mask[b.carrier/64]|=UINT64_C(1)<<(b.carrier%64);}
 return 1;
}
static int free_record_pad(unsigned pad){
 uint64_t reserved[2]={0};if(pad>=128)return 0;
 if(!recording_reserved(reserved)){hint("Audio destinations unavailable");return 0;}
 if((rear_native_bank_occupied(pad/16)&(1u<<(pad%16)))||((reserved[pad/64]>>(pad%64))&1u)){hint("Pad occupied or reserved");return 0;}return 1;
}
static struct sample_record_config plan(void){struct sample_record_config result=config;result.tap=record_tap;result.sequence=rear_native_current_sequence();if(sample_record_ui_arranging()){result.to_seq=1;result.to_arrange=1;}for(unsigned i=0;i<3;++i){result.row[i].source=slot_source(i);result.row[i].output=mix.source_output[slot_source(i)];}if(!synth_enabled||synth_midi())result.row[0].enabled=0;if(!mix.source_split)result.row[2].enabled=0;return result;}
void sample_record_ui_preview(struct sample_record_arrange_preview*out){
 if(!out)return;
 memset(out,0,sizeof *out);out->start=out->end=-1;if(!sample_record_ui_arranging())return;
 /* Count-in retains joint audio lanes; MIDI-only punch has no audio lanes. */
 if(!rear_native_busy()&&song_ui_arrange_midi_status&&song_ui_arrange_midi_status(NULL)&&!(song_ui_arrange_joint_audio&&song_ui_arrange_joint_audio()))return;
 out->state=capture_state();out->start=sample_record_start_tick();out->end=sample_record_end_tick();out->frames=capture_frames();
 int capturing=busy();struct sample_record_config take=capturing?arrange_capture:plan();
 unsigned targets[3];for(unsigned i=0;i<3;++i)if(take.row[i].enabled){unsigned target=capturing?take.row[i].pad:arrange_tracks[i],g=0;while(g<out->count&&targets[g]!=target)++g;
  if(g==out->count){targets[g]=target;out->group[g].track=capturing?(take.loop_count?arrange_track_count:arrange_group_tracks[g]):arrange_tracks[i];++out->count;}
  out->group[g].sources|=1u<<take.row[i].source;
  if(!capturing){float peak[2];source_channel_peaks(take.row[i].source,peak);for(unsigned ch=0;ch<2;++ch)out->group[g].peak[ch]+=peak[ch];}
 }
 if(capturing)for(unsigned g=0;g<out->count;++g)sample_record_peaks(g,out->group[g].peak);
}
static unsigned record_bank_start(void){int bank=sample_record_ui_arranging()&&arrange_record_bank?(int)arrange_record_bank-1:step_native_browser_bank(-1);return bank>=0&&bank<8?(unsigned)bank:0;}
static unsigned arrange_free_pad(const unsigned used[8]){
 unsigned first=record_bank_start()*16;
 unsigned count=arrange_record_bank?128-first:128;
 for(unsigned i=0;i<count;++i){unsigned pad=(first+i)%128;if(!(used[pad/16]&(1u<<(pad%16))))return pad;}
 return 128;
}
static void suggest_targets(void){
 if((!sample_record_ui_arranging()&&!handoff_suggest)||!ready||pending||busy()||!suggestions_needed)return;
 unsigned bank=record_bank_start();unsigned used[8],reserved[8]={0};uint64_t audio_reserved[2]={0};if(!recording_reserved(audio_reserved)){hint("Audio destinations unavailable");return;}for(unsigned b=0;b<8;++b)used[b]=rear_native_bank_occupied(b)|(unsigned)((audio_reserved[b/4]>>((b%4)*16))&65535);
 struct sample_record_config take=plan();for(unsigned i=0;i<3;++i)if(take.row[i].enabled&&(valid_targets&(1u<<i))&&(manual_targets&(1u<<i)))reserved[config.row[i].pad/16]|=1u<<(config.row[i].pad%16);
 unsigned missing=0;
 for(unsigned visible=0;visible<rows();++visible){unsigned i=slot(visible),bit=1u<<i;if(!take.row[i].enabled||(manual_targets&bit))continue;
  unsigned pad=config.row[i].pad;if((valid_targets&bit)&&!((used[pad/16]|reserved[pad/16])&(1u<<(pad%16)))){reserved[pad/16]|=1u<<(pad%16);continue;}
  unsigned banks=sample_record_ui_arranging()&&arrange_record_bank?8-bank:8;
  valid_targets&=~bit;for(unsigned b=0;b<banks&&!(valid_targets&bit);++b){unsigned next=(bank+b)%8;for(unsigned p=0;p<16;++p)if(!((used[next]|reserved[next])&(1u<<p))){config.row[i].pad=next*16+p;valid_targets|=bit;reserved[next]|=1u<<p;break;}}
  if(!(valid_targets&bit))missing=1;
 }
 suggestions_needed=0;if(missing)hint("No free pads; choose a target manually");
}
static void set_target(unsigned pad){unsigned i=slot(row);config.row[i].pad=pad;valid_targets|=1u<<i;manual_targets|=1u<<i;suggestions_needed=1;notice[0]=0;}
static void toggle_synth(void){synth_enabled^=1;if(synth_enabled){config.row[0].enabled=1;if(!sample_record_ui_arranging())row=0;if(sample_record_ui_arranging()&&(arrange_tracks[0]==arrange_tracks[1]||(mix.source_split&&arrange_tracks[0]==arrange_tracks[2]))){for(unsigned t=arrange_track_count;t<32;++t)if(t!=arrange_tracks[1]&&(!mix.source_split||t!=arrange_tracks[2])){arrange_tracks[0]=t;break;}}}else if(am_synth_keys_set)am_synth_keys_set(0);if(row>=rows())row=rows()-1;suggestions_needed=1;notice[0]=0;}
extern unsigned workflow_synth_preferred_number(void) __attribute__((weak));
static unsigned record_default_number(void){
 unsigned n=workflow_synth_preferred_number?workflow_synth_preferred_number():0;
 return n&&n<=3?n:1;
}
static int record_synth_selection(unsigned shortcut,struct mixer_synth_shortcut*out){
 if(!shortcut){uint64_t ids[3],epoch,receipt;
  if(pt_synth_slots&&pt_synth_slots_initialized&&pt_synth_slots_initialized()&&pt_synth_slots(ids,&epoch,&receipt)){
   uint64_t id=ids[record_default_number()-1];
   *out=(struct mixer_synth_shortcut){.kind=id?MIXER_SYNTH_INSTRUMENT:MIXER_SYNTH_EMPTY,.instrument=id};return id!=0;
  }
  *out=(struct mixer_synth_shortcut){.kind=MIXER_SYNTH_INPUT};return 1;}
 struct mixer_synth_shortcut slots[MIXER_SYNTH_SHORTCUTS];
 uint8_t channels[MIXER_SYNTH_SHORTCUTS];
 if(shortcut>MIXER_SYNTH_SHORTCUTS||!sample_record_synth_slots||!sample_record_synth_slots(slots,channels))return 0;
 *out=slots[shortcut-1];return out->kind!=MIXER_SYNTH_EMPTY;
}
static void record_synth_label(unsigned shortcut,uint64_t id,char*out,unsigned capacity){
 if(!shortcut&&!id){struct mixer_synth_shortcut choice;if(record_synth_selection(0,&choice)&&choice.instrument){id=choice.instrument;shortcut=record_default_number();}}
 char name[32]="Synth Input";
 if(id){
  struct pt_track_instrument instrument;
  if(!pt_arr_synth_by_id||!pt_arr_synth_by_id(id,&instrument,name,sizeof name))snprintf(name,sizeof name,"Unavailable");
 }
 if(shortcut)snprintf(out,capacity,"Synth %u / %.29s",shortcut,name);
 else snprintf(out,capacity,"%s",name);
}
static int record_synth_setup(struct sample_record_config*take){
 uint64_t instrument=take->to_arrange?arrange_audio_synth.instrument:seq_synth.instrument;
 if(!instrument){struct mixer_synth_shortcut choice;if(record_synth_selection(take->to_arrange?arrange_audio_synth.shortcut:seq_synth.shortcut,&choice))instrument=choice.instrument;}
 if(!take->row[0].enabled||!instrument)return 1;
 if(take->tap==SAMPLE_RECORD_TRACK_FX){hint("Choose Dry or Source FX for an individual Synth");return 0;}
 struct am_synth_channel channels[AM_SYNTH_CHANNELS];
 uint64_t epoch=0;
 int n=pt_arr_synth_channels?pt_arr_synth_channels(channels,AM_SYNTH_CHANNELS,&epoch):0;
 for(int i=0;i<n;++i)if(channels[i].id==instrument){
  if(channels[i].shared_source&&take->tap==SAMPLE_RECORD_SOURCE_FX){hint("Shared Synth Source: choose Dry for an individual Synth");return 0;}
  unsigned slot=0;
  if(!step_native_arrange_synth_prepare||!step_native_arrange_synth_prepare()||
     !am_synth_track_slot||!am_synth_track_slot(instrument,epoch,&slot)){
   hint("Synth voice unavailable; check the current program and its free pads");return 0;
  }
  take->synth_id=instrument;
  take->synth_epoch=epoch;
  take->row[0].output=channels[i].output;
  return 1;
 }
 hint("Selected Synth is unavailable");return 0;
}
unsigned sample_record_ui_synth_audio_slot(void){
 if(sample_record_ui_mixer_capturing()||(!sample_record_ui_arranging()&&!sample_record_ui_active()))return 0;
 uint64_t id=sample_record_ui_arranging()?arrange_audio_synth.instrument:seq_synth.instrument;
 int capturing=rear_native_busy()&&!count_pending;
 if(capturing)id=arrange_capture.synth_id;
 if(!id){struct mixer_synth_shortcut choice;if(record_synth_selection(0,&choice))id=choice.instrument;}
 if(!id)return 0;
 uint64_t epoch=capturing?arrange_capture.synth_epoch:pt_epoch?pt_epoch():0;
 unsigned slot;
 return am_synth_track_slot&&am_synth_track_slot(id,epoch,&slot)?slot:AM_SYNTH_INSTANCES;
}
static int setting_maximum(unsigned index){unsigned id=setting_id(index);return id==RECORD_SETTING_INSTRUMENT?MIXER_SYNTH_SHORTCUTS:setting_is_monitor(index)?2:setting_is_bank(index)?8:id==9?3:id==0||id==3||((id==1||id==2)&&sample_record_ui_arranging())?2:id==4?61:id==5?2:id==6?8:id==7?7:1;}
static unsigned setting_current(void){unsigned id=setting_id(setting_row);
 if(id==RECORD_SETTING_INSTRUMENT)return seq_synth.shortcut;
 if(setting_is_monitor(setting_row))return monitor_choice();
 if(setting_is_bank(setting_row))return arrange_record_bank;
 if(id==13)return loop_record_once;
 if(id==9)return midi_record_mode;
 if(id==5)return count_in_get();
 if(id==6)return record_count_in_meter_get?record_count_in_meter_get():0;
 if(id==8)return atomic_load(&midi_pads);
 if(id==7)return midi_quantize;
 if(id==0)return source_input_choice(rear_native_source());
 if(id==1)return mix.source_split?(input_mix()?2:1):0;
 if(id==2)return sample_record_ui_arranging()?(!synth_midi()?2:atomic_load(&midi_pads)?0:1):synth_enabled;
 if(id==3)return record_tap;
 return config.threshold>0?(unsigned)lroundf(fmaxf(0,fminf(60,20*log10f(config.threshold)+60)))+1:0;
}
static void close_idle_groups(void){if(!busy()&&independent_groups()){next_groups=0;finish_pending=1;rear_native_stop();}}
static int arrange_source_set(unsigned source){
 unsigned audio=source==2;
 if(am_synth_record_mode_set&&!am_synth_record_mode_set(audio)){hint("Record source unavailable");return 0;}
 if(audio!=synth_enabled)toggle_synth();
 if(workflow_synth_pad_queue_cancel)workflow_synth_pad_queue_cancel();
 if(workflow_synth_record_stop)workflow_synth_record_stop();
 atomic_store(&midi_pads,source==0);config.row[0].enabled=1;
 if(source==0){config.row[1].enabled=config.row[2].enabled=0;if(arrange_tracks[0]>=arrange_track_count)arrange_tracks[0]=arrange_track_count<32?arrange_track_count:31;if(am_synth_keys_set)am_synth_keys_set(0);}
 suggestions_needed=1;return 1;
}
static int set_threshold_db(float db){
 if(rear_native_threshold_set&&!rear_native_threshold_set(db)){hint("Threshold unavailable");return 0;}
 config.threshold=db<=-96.f?0:powf(10.f,db/20.f);
 return 1;
}
static void setting_save(void){unsigned id=setting_id(setting_row);
 close_idle_groups();
 if(id==1&&(!ready||pending)){hint("Wait for mixer settings");return;}
 if(id==RECORD_SETTING_INSTRUMENT){
  struct mixer_synth_shortcut target;
  if(!record_synth_selection(setting_value,&target)){hint("No instrument in this Synth slot");return;}
  if(workflow_synth_seq_select&&!workflow_synth_seq_select(target.instrument)){hint("Finish the MIDI take before changing Synth");return;}
  seq_synth.shortcut=setting_value;seq_synth.instrument=target.instrument;
  if(target.instrument&&step_native_arrange_synth_prepare)(void)step_native_arrange_synth_prepare();
 }else if(setting_is_monitor(setting_row)){if(!rear_native_monitor_set||!rear_native_monitor_set(setting_value)){hint("Input monitor unavailable");return;}}
 else if(id==0){if(!rear_native_source_set(source_input_id(setting_value))){hint("Input source unavailable");return;}}
 else if(id==1){if(!sample_record_mix_set(0,3,setting_value?1.f:0.f)){hint("Mixer settings unavailable");return;}
  if(source_input_external(rear_native_source())&&rear_set_setting&&!rear_set_setting(0,REAR_MODE,setting_value==2?REAR_MIX:setting_value?REAR_DUAL:REAR_STEREO)){hint("Stop recording to change input mode");return;}
  arrange_mix_mode(sample_record_ui_arranging()&&setting_value==2);
  suggestions_needed=1;}
 else if(id==2){if(step_native_transport_state()&4u){hint("Stop MIDI recording before changing type");return;}if(sample_record_ui_arranging()){if(!arrange_source_set(setting_value))return;}else{if(setting_value!=synth_enabled)toggle_synth();config.row[0].enabled=setting_value;}}
 else if(id==3)record_tap=setting_value;
 else if(id==5){if(!count_in_set(setting_value)){hint("Finish count-in first");return;}}
 else if(id==6){if(record_count_in_meter_set&&!record_count_in_meter_set(setting_value)){hint("Finish count-in first");return;}}
 else if(id==8){if(!arrange_source_set(setting_value?0:1))return;}
 else if(id==13){loop_record_once=setting_value;sample_record_ui_arm(0);}
 else if(id==9){midi_record_mode=setting_value;sample_record_ui_arm(0);if(setting_value&&song_ui_arrange_midi_focus){unsigned lane=song_ui_arrange_midi_focus();if(lane<32)arrange_tracks[0]=lane;}}
 else if(setting_is_bank(setting_row)){arrange_record_bank=setting_value;valid_targets&=manual_targets;suggestions_needed=1;}
 else if(id==7)midi_quantize=setting_value;
 else if(!set_threshold_db(setting_value?(float)setting_value-61:-96.f))return;
 setting_edit=0;notice[0]=0;
}
static void start(unsigned overwrite){
 if(finish_pending){hint("Wait for the samples to save");return;}
 if(setting_edit){hint("Press DATA to save settings first");return;}
 if(!ready){hint("Mixer input is not ready");return;}if(pending){hint("Wait for mixer settings");return;}
 struct sample_record_config take=plan();
 if(!record_synth_setup(&take))return;
 /* Synth preparation can claim an empty carrier; choose recording pads after processing it. */
 suggestions_needed=1;handoff_suggest=1;suggest_targets();handoff_suggest=0;
 if(!sample_record_ui_arranging())for(unsigned i=0;i<3;++i)if(take.row[i].enabled){
  if(!(valid_targets&(1u<<i))){hint("Choose a pad for each enabled input");return;}
  take.row[i].pad=config.row[i].pad;
  if(!free_record_pad(take.row[i].pad))return;
 }
 if(!sample_record_ui_arranging()){if(start_button)take.threshold=0;else if(take.threshold<=0)take.threshold=.001f;} /* Auto starts on signal; Button + To Seq starts at Play including silence. */
 if(sample_record_ui_arranging()){
  uint64_t reserved[2]={0};if(!recording_reserved(reserved)){hint("Audio destinations unavailable");return;}
  unsigned used[8];for(unsigned b=0;b<8;++b)used[b]=rear_native_bank_occupied(b)|(unsigned)((reserved[b/4]>>((b%4)*16))&65535);unsigned n=0;
  for(unsigned i=0;i<3;++i)if(take.row[i].enabled&&arrange_pads[i]){
   unsigned pad=arrange_pads[i]-1;
   if(used[pad/16]&(1u<<(pad%16))){hint("Recording pad occupied or reserved");return;}
   for(unsigned j=0;j<i;++j)if(take.row[j].enabled&&arrange_pads[j]){
    if(arrange_tracks[i]==arrange_tracks[j]&&arrange_pads[i]!=arrange_pads[j]){hint("Shared Arrange track needs the same pad");return;}
    if(arrange_tracks[i]!=arrange_tracks[j]&&arrange_pads[i]==arrange_pads[j]){hint("Separate Arrange tracks need separate pads");return;}
   }
  }
  /* Reserve all manual pads before Auto allocates, including a manual choice on a later row. */
  for(unsigned i=0;i<3;++i)if(take.row[i].enabled&&arrange_pads[i]){unsigned pad=arrange_pads[i]-1;used[pad/16]|=1u<<(pad%16);}
  for(unsigned i=0;i<3;++i)if(take.row[i].enabled){unsigned g=0;while(g<n&&arrange_group_tracks[g]!=arrange_tracks[i])++g;
   if(g==n){unsigned choice=0;for(unsigned j=i;j<3;++j)if(take.row[j].enabled&&arrange_tracks[j]==arrange_tracks[i]&&arrange_pads[j])choice=arrange_pads[j];unsigned pad=choice?choice-1:arrange_free_pad(used);if(pad==128){hint("Arrange needs free sample pads");return;}arrange_group_tracks[n++]=arrange_tracks[i];take.row[i].pad=pad;used[pad/16]|=1u<<(pad%16);}
   else{for(unsigned j=0;j<i;++j)if(take.row[j].enabled&&arrange_tracks[j]==arrange_tracks[i]){take.row[i].pad=take.row[j].pad;break;}}
  }
 }
 unsigned pads[3];unsigned count=sample_record_groups(&take,pads);if(!count){hint(synth_midi()?"Synth MIDI: record notes, not an audio take":take.to_seq&&!take.sequence?"Choose a sequence for To Seq":"Enable at least one input");return;}
 if(!overwrite){unsigned used=0;for(unsigned g=0;g<count;++g)if(rear_native_bank_occupied(pads[g]/16)&(1u<<(pads[g]%16)))used|=1u<<g;if(used){replace_mask=used;confirm=1;return;}}
 if((!sample_record_ui_arranging()&&!take.to_seq)||step_native_transport_playing()){
  if(record_count_in_wait){float bpm=record_count_in_tempo?record_count_in_tempo():120.f;int wait=record_count_in_wait(RCI_SAMPLE,bpm);if(wait){if(wait<0){hint("Count-in: choose a valid tempo / meter");return;}count_pending=1;count_overwrite=overwrite;hint("Count-in / Stop cancels");return;}}
 }
 count_pending=0;
 if(sample_record_ui_arranging()&&sample_record_arrange_prepare){
  if(!sample_record_arrange_prepare(&take)){hint("Loop audio: check range and enabled input rows");return;}
  if(take.loop_count){
   count=sample_record_groups(&take,pads);if(count!=1){hint("Loop audio needs one mixed WAV destination");return;}
   for(unsigned i=0;i<3;++i)if(take.row[i].enabled&&arrange_pads[i]&&arrange_pads[i]-1!=pads[0]){hint("Loop mix: choose one pad or Auto");return;}
   uint64_t reserved[2]={0};if(!recording_reserved(reserved))return;unsigned used[8];for(unsigned b=0;b<8;++b)used[b]=rear_native_bank_occupied(b)|(unsigned)((reserved[b/4]>>((b%4)*16))&65535);
   for(unsigned p=0;p<take.loop_count;++p){unsigned pad=p?arrange_free_pad(used):pads[0];if(pad>=128){take.loop_count=p;break;}take.loop_pads[p][0]=pad;used[pad/16]|=1u<<(pad%16);}
   if(!take.loop_count){hint("No free sample pads for audio Loop");return;}
  }
 }
 confirm=0;if((!sample_record_ui_arranging()&&sample_record_native_start_independent?sample_record_native_start_independent(&take,overwrite):sample_record_native_start(&take,overwrite))){notice[0]=0;last_busy=1;arrange_capture=take;if(record_count_in_finish)record_count_in_finish(RCI_SAMPLE);if(sample_record_ui_arranging()&&(!sample_record_arrange_begin||!sample_record_arrange_begin())){sample_record_native_cancel();hint("Arrange playback could not start");}else if(sample_record_ui_arranging()&&arrange_audio_cache_missing&&arrange_audio_cache_missing())hint("Missing audio skipped; recording armed");}else{if(record_count_in_active&&(record_count_in_active()==RCI_SAMPLE||(sample_record_ui_arranging()&&record_count_in_active()==RCI_ARRANGE)))record_count_in_cancel();hint("Recorder unavailable; stop other recording");}
}
/* Arrange: Play (armed) or Seq Rec while playing starts a take; 1 when the recorder took it. */
const char*sample_record_ui_notice(void){return notice;}
int sample_record_ui_mixer_record(int stop_only){
 if(sample_record_ui_mixer_capturing()){
  if(busy()){rear_native_stop();hint("Saving Synth audio");return 1;}
  hint("Wait for the Synth sample to save");return 0;
 }
 if(stop_only)return 0;
 if(busy()||independent_groups()||finish_pending||count_pending||sample_record_ui_arranging()){
  hint("Finish the current take before recording Synth audio");return 0;
 }
 struct mixer_project snapshot;int wait=0;
 if(!sample_record_mix_snapshot(&snapshot,&wait)||wait){hint("Mixer input is not ready");return 0;}
 uintptr_t sequence=rear_native_current_sequence();if(!sequence){hint("Choose a sequence for To Seq");return 0;}
 uint64_t reserved[2];if(!recording_reserved(reserved))return 0;
 unsigned pad=0;
 for(;pad<128;++pad)if(!(rear_native_bank_occupied(pad/16)&(1u<<(pad%16)))&&!((reserved[pad/64]>>(pad%64))&1u))break;
 if(pad==128){hint("No free sample pad for Synth audio");return 0;}
 struct sample_record_config take={0};
 take.row[0]=(struct sample_record_row){1,SOURCE_SYNTH,snapshot.source_output[SOURCE_SYNTH],pad};
 take.tap=SAMPLE_RECORD_SOURCE_FX;take.rate=44100;take.to_seq=1;take.sequence=sequence;
 /* Auto begins on the first audible source block, independently of Play. */
 take.threshold=.001f;take.limit=config.limit;
 if(!sample_record_native_start(&take,0)){hint("Synth audio recording unavailable");return 0;}
 arrange_capture=take;atomic_store(&mixer_capture,1);snprintf(notice,sizeof notice,"Audio > %c%02u + Seq; Sample Rec / Stop: save",'A'+pad/16,pad%16+1);return 1;
}
int sample_record_ui_start_take(void){if(!sample_record_ui_arranging()||busy())return 0;start(0);return busy()!=0;}
int sample_record_ui_start_joint(void){
 if(!sample_record_ui_arranging()||count_pending||rear_native_busy())return 0;
 start(0);return count_pending||rear_native_busy();
}
void sample_record_ui_tick(int visible){
 /* Native pad layers belong to the UI thread, not the input router. */
 atomic_store(&octave_keys,visible&&!sample_record_ui_arranging()&&
              (sample_record_ui_keys_mode()||sample_record_ui_pad_keys_mode()));
 unsigned previous=atomic_exchange(&active,visible!=0);
 if(count_pending){if(!visible||!record_count_in_active||record_count_in_active()!=RCI_SAMPLE){count_pending=0;if(record_count_in_cancel)record_count_in_cancel();}else if(record_count_in_due(RCI_SAMPLE)){unsigned overwrite=count_overwrite;count_pending=0;start(overwrite);if(!count_pending&&record_count_in_active()==RCI_SAMPLE)record_count_in_cancel();}}

 if(previous&&!visible&&record_count_in_active&&record_count_in_active()==RCI_SAMPLE)record_count_in_cancel();
 if(previous&&!visible&&!sample_record_ui_mixer_capturing()&&(busy()||independent_groups())){
  if(sample_record_ui_arranging()){if(capture_state()<=SAMPLE_RECORD_RUNNING)sample_record_native_cancel();}
  else{next_groups=auto_pending=0;finish_pending=1;rear_native_stop();}
 }
 if(workflow_synth_record_error){static int last_error;int error=workflow_synth_record_error();if(error<0&&error!=last_error)hint(error==-1?"Synth MIDI: No free Synth note slot":"Synth MIDI input unavailable; retry Seq Rec");last_error=error;}
 if(last_busy&&!busy()&&rear_native_status()==3)hint(rear_native_message());
 last_busy=busy()!=0;
 uint64_t generation=sample_record_mix_generation();if(generation!=project_generation){if(count_pending){count_pending=0;if(record_count_in_cancel)record_count_in_cancel();}next_groups=0;if(independent_groups()){finish_pending=1;rear_native_stop();}if(previous){auto_pick=auto_pending=0;valid_targets=manual_targets=0;for(unsigned i=0;i<3;++i){config.row[i].pad=0;arrange_pads[i]=0;}}handoff_wait=handoff_ready=0;project_generation=generation;seq_synth.shortcut=0;seq_synth.instrument=0;sample_record_ui_arrange_synth(0,0);setting_edit=0;confirm=0;notice[0]=0;suggestions_needed=1;}
 unsigned pads[3],count,to_seq;int64_t tick;uintptr_t sequence;
 if(sample_record_native_result(pads,&count,&tick,&sequence,&to_seq)){
  atomic_store(&mixer_capture,0);
  if(handoff_wait==1)handoff_ready=1;
  for(unsigned i=0;i<3;++i)for(unsigned p=0;p<count;++p)if(config.row[i].pad==pads[p]){valid_targets&=~(1u<<i);manual_targets&=~(1u<<i);}
  if(sample_record_ui_arranging())for(unsigned i=0;i<3;++i)for(unsigned p=0;p<count;++p)if(arrange_pads[i]==pads[p]+1)arrange_pads[i]=0;
  suggestions_needed=1;
  if(sample_record_ui_arranging()){
   struct sample_record_take_info info;if(sample_record_native_take_info&&sample_record_native_take_info(&info)&&sample_record_arrange_complete&&sample_record_arrange_complete(&info,arrange_group_tracks))hint("Audio clips saved; save project");else hint("Pads saved; audio clips not added");
  }else if(to_seq){unsigned failed=0;if(sequence!=rear_native_current_sequence()||tick<0)failed=count;else for(unsigned g=0;g<count;++g)if(step_native_insert_pad_note_at(pads[g],tick,sequence)<=0)++failed;
   if(failed)hint("Pads saved; To Seq could not add all notes");else hint("Pads saved + added to sequence");
  }else hint("Recorded pads saved");
 }
 if(sample_record_ui_mixer_capturing()&&!busy())atomic_store(&mixer_capture,0);
 /* Each saved destination can be replaced while other destinations keep capturing. */
 for(unsigned g=0;g<independent_groups();++g)if((next_groups&(1u<<g))&&sample_record_native_group_state(g)==SAMPLE_RECORD_IDLE){
  unsigned bits=sample_record_native_group_rows(g);float threshold=start_button?0:config.threshold>0?config.threshold:.001f;
  if(ready&&!pending&&record_count_in_wait){float bpm=record_count_in_tempo?record_count_in_tempo():120.f;int wait=record_count_in_wait(RCI_SAMPLE,bpm);if(wait>0)continue;if(wait<0){hint("Count-in: choose a valid tempo / meter");next_groups&=~(1u<<g);continue;}}
  if(ready&&!pending&&sample_record_native_resume_group(g,next_pad[g],threshold)){
   for(unsigned i=0;i<3;++i)if(bits&(1u<<i)){config.row[i].pad=next_pad[g];valid_targets|=1u<<i;manual_targets|=1u<<i;}
   if(record_count_in_finish)record_count_in_finish(RCI_SAMPLE);
   next_groups&=~(1u<<g);hint(start_button?"Recording on selected pad":"Waiting for signal on selected pad");
  }else if(!busy()){if(record_count_in_cancel)record_count_in_cancel();next_groups&=~(1u<<g);hint("Choose a free pad after saving");}
 }
 if(finish_pending&&!busy()&&!independent_groups()){finish_pending=0;next_groups=0;valid_targets=manual_targets=0;row=0;auto_pending=!start_button;}
 if(!visible){setting_edit=0;auto_pick=auto_pending=handoff_wait=handoff_ready=0;return;}
 if(!previous&&!sample_record_ui_arranging()){
  valid_targets=manual_targets=0;confirm=replace_mask=routes=auto_pick=0;row=0;
  for(unsigned i=0;i<3;++i)config.row[i].pad=0; /* no inherited Sample cursor or previous recording destination */
  auto_pending=!start_button;notice[0]=0;
 }
 if(!initialized){mixer_defaults(&mix);memset(&config,0,sizeof config);config.rate=44100;float db;if(rear_native_threshold&&rear_native_threshold(&db)&&isfinite(db)&&db>-96.f)config.threshold=powf(10.f,fminf(0,db)/20.f);for(unsigned i=0;i<3;++i)config.row[i].enabled=1;for(unsigned i=0;i<3;++i)config.row[i].pad=0;config.row[0].enabled=synth_enabled=!!(sample_sources&1u);initialized=1;}
 if(sample_record_ui_arranging()&&am_synth_record_mode_get&&!busy()&&!independent_groups()&&synth_enabled!=am_synth_record_mode_get())toggle_synth();
 /* Keep the physical input selected on entry when Synth Audio is off. Its
  * disabled row remains reachable immediately above, rather than vanishing. */
 if(!previous&&!sample_record_ui_arranging()&&!synth_enabled)row=1;
 struct mixer_project snapshot;int wait=0;ready=sample_record_mix_snapshot(&snapshot,&wait);if(ready){if(mix.source_split!=snapshot.source_split)suggestions_needed=1;mix=snapshot;pending=wait;
 }if(ready&&!busy()&&sample_record_ui_arranging()&&source_input_external(rear_native_source())&&rear_setting)arrange_mix_mode(mix.source_split&&rear_setting(0,REAR_MODE)==REAR_MIX);
 if(!busy()&&rear_native_threshold){float db;if(rear_native_threshold(&db)&&isfinite(db))config.threshold=db<=-96?0:powf(10.f,fminf(0,db)/20.f);}
 if(row>=rows())row=rows()-1;
 if(settings&&setting_row>=setting_count()){setting_row=setting_count()-1;setting_edit=0;}
 int bank=step_native_browser_bank(-1);if(bank<0||bank>7)bank=0;unsigned occupied=rear_native_bank_occupied((unsigned)bank);
 if(bank!=suggestion_bank){suggestion_bank=bank;suggestions_needed=1;}if(!previous)suggestions_needed=1;suggest_targets();
 if(handoff_wait&&!busy()){
  if(handoff_generation!=project_generation||sample_record_ui_arranging()||(handoff_wait==1&&!handoff_ready&&rear_native_status()==3)){
   handoff_wait=handoff_ready=0;hint("Pad change cancelled: recording was not saved");
  }else if(ready&&!pending&&(handoff_ready||handoff_wait==2)){
   for(unsigned i=0;i<3;++i)if(handoff_rows&(1u<<i)){config.row[i].pad=handoff_pad;valid_targets|=1u<<i;manual_targets|=1u<<i;}
   suggestions_needed=1;handoff_wait=handoff_ready=0;handoff_suggest=1;start(0);handoff_suggest=0;
  }
 }
 if(auto_pick&&!busy()&&ready&&!pending){handoff_suggest=1;suggestions_needed=1;suggest_targets();handoff_suggest=0;auto_pick=0;}
 if(auto_pending&&!sample_record_ui_arranging()&&!start_button&&!busy()&&!independent_groups()&&!finish_pending&&ready&&!pending&&!settings&&!setting_edit&&!confirm){
  struct sample_record_config take=plan();int all=1,any=0;
  for(unsigned i=0;i<3;++i)if(take.row[i].enabled){any=1;if(!(valid_targets&(1u<<i)))all=0;}
  if(any&&all){auto_pending=0;start(0);}
 }
 struct timespec blink_time;timespec_get(&blink_time,TIME_UTC);int blink=(blink_time.tv_nsec/250000000)%2;
 if(sample_record_ui_pads_requested()){performance_lights((unsigned)bank,occupied);return;}
 atomic_store(&pad_layout_mode,0);
 unsigned recording=busy()&&capture_state()==SAMPLE_RECORD_RUNNING;
 for(unsigned i=0;i<16;++i){unsigned target=(unsigned)bank*16+i;uint64_t colour=pad_target_colour(target,(occupied&(1u<<i))!=0,0,0,0);
  for(unsigned source_row=0;source_row<rows();++source_row){unsigned i=slot(source_row);if(config.row[i].enabled&&(valid_targets&(1u<<i))&&config.row[i].pad==target)colour=pad_light(0x1fd8a0,.60f);}
  if((valid_targets&(1u<<slot(row)))&&config.row[slot(row)].pad==target)colour=pad_light(0x00c8ff,1.f);
  if(independent_groups()){
   for(unsigned g=0;g<independent_groups();++g)if(sample_record_native_group_state(g)==SAMPLE_RECORD_RUNNING&&sample_record_native_group_pad(g)==target){colour=pad_light(0xff0000u,blink?1.f:.08f);break;}
  }else if(recording)for(unsigned sr=0;sr<3;++sr)if(arrange_capture.row[sr].enabled&&arrange_capture.row[sr].pad==target){colour=pad_light(0xff0000u,blink?1.f:.08f);break;}
  atomic_store(&lights[i],colour);
 }
}
int sample_record_ui_active(void){return atomic_load(&active)!=0;}
int sample_record_ui_pad_owns(void){return (!sample_record_ui_arranging()||atomic_load(&arrange_visible))&&sample_record_ui_active()&&!sample_record_ui_minimized()&&!(am_synth_keys_get&&am_synth_keys_get());}
unsigned sample_record_ui_to_seq(void){return config.to_seq;}
unsigned sample_record_ui_synth_enabled(void){return synth_enabled;}
int sample_record_ui_midi_requested(void){return sample_record_ui_arranging()&&synth_midi()&&config.row[0].enabled;}
int sample_record_ui_pads_source(void){return sample_record_ui_arranging()&&synth_midi()&&atomic_load(&midi_pads);}
int sample_record_ui_midi_only(void){return sample_record_ui_midi_requested()&&!config.row[1].enabled&&(!mix.source_split||!config.row[2].enabled);}
int sample_record_ui_audio_requested(void){struct sample_record_config p=plan();return p.row[1].enabled||p.row[2].enabled;}
int sample_record_ui_joint_routes(void){
 struct sample_record_config p=plan();unsigned old[3];memcpy(old,arrange_tracks,sizeof old);
 unsigned midi=arrange_tracks[0];
 for(unsigned i=1;i<3;++i)if(p.row[i].enabled&&arrange_tracks[i]==midi){
  unsigned t=arrange_track_count;while(t<32&&(t==midi||t==arrange_tracks[1]||t==arrange_tracks[2]))++t;
  if(t==32){memcpy(arrange_tracks,old,sizeof old);hint("Separate MIDI/audio tracks required");return 0;}
  for(unsigned j=i;j<3;++j)if(p.row[j].enabled&&arrange_tracks[j]==midi)arrange_tracks[j]=t;
 }
 return 1;
}
unsigned sample_record_ui_midi_lane(void){return arrange_tracks[0];}
void sample_record_ui_midi_destination(unsigned lane){if(lane<32)arrange_tracks[0]=lane;}
int sample_record_ui_track_setup(unsigned source,unsigned midi_lane,unsigned audio_lane){
 if(!sample_record_ui_arranging()||busy()||!ready||pending||source>2||midi_lane>32||audio_lane>32)return 0;
 /* Remember physical rows before disabling them for a MIDI-only destination. */
 static unsigned input_rows=1;
 unsigned enabled=(config.row[1].enabled?1u:0u)|(config.row[2].enabled?2u:0u);
 if(enabled)input_rows=enabled;
 if(source<2&&midi_lane<32&&!arrange_source_set(source))return 0;
 config.row[0].enabled=source<2&&midi_lane<32;
 config.row[1].enabled=audio_lane<32&&(input_rows&1u);
 config.row[2].enabled=audio_lane<32&&(input_rows&2u);
 if(audio_lane<32&&!mix.source_split&&!config.row[1].enabled)config.row[1].enabled=1;
 if(midi_lane<32)arrange_tracks[0]=midi_lane;
 if(audio_lane<32)arrange_tracks[1]=arrange_tracks[2]=audio_lane;
 setting_edit=0;settings=routes=0;row=0;suggestions_needed=1;
 return 1;
}
int sample_record_ui_track_routes(unsigned source,unsigned midi_lane,const unsigned audio_lanes[3],int input_source){
 if(!audio_lanes||source>2||midi_lane>32||!sample_record_ui_arranging()||busy()||!ready)return -1;
 for(unsigned i=0;i<3;++i)if(audio_lanes[i]>32)return -1;
 if(midi_lane<32&&audio_lanes[0]<32){hint("MIDI and Synth Audio share one capture source");return -1;}
 if(pending)return 0;
 int physical=audio_lanes[1]<32||audio_lanes[2]<32;
 if(physical&&input_source!=0&&input_source!=1&&input_source!=5)return -1;
 if(physical&&rear_native_source()!=input_source){
  if(!rear_native_source_set(input_source)){hint("Input source unavailable");return -1;}
  hint("Selecting input source...");return 0;
 }
 int split=physical&&!(audio_lanes[1]<32&&audio_lanes[1]==audio_lanes[2]);
 if(physical&&split!=(mix.source_split!=0)){
  if(!sample_record_mix_set(0,3,split?1.f:0.f)){hint("Input split unavailable");return -1;}
  hint("Applying separate L/R inputs...");return 0;
 }
 if(midi_lane<32){if(source>1||!arrange_source_set(source))return -1;}
 else if(audio_lanes[0]<32){if(!arrange_source_set(2))return -1;}
 config.row[0].enabled=midi_lane<32||audio_lanes[0]<32;
 config.row[1].enabled=audio_lanes[1]<32;config.row[2].enabled=split&&audio_lanes[2]<32;
 if(midi_lane<32)arrange_tracks[0]=midi_lane;
 else if(audio_lanes[0]<32)arrange_tracks[0]=audio_lanes[0];
 for(unsigned i=1;i<3;++i)if(audio_lanes[i]<32)arrange_tracks[i]=audio_lanes[i];
 setting_edit=0;settings=routes=0;row=0;suggestions_needed=1;return 1;
}
int sample_record_ui_reserved(uint64_t mask[2]){
 if(!mask)return 0;
 mask[0]=mask[1]=0;int capturing=busy();struct sample_record_config take=capturing?arrange_capture:plan();
 if(!capturing&&!sample_record_ui_active())return 1;
 for(unsigned i=0;i<3;++i)if(take.row[i].enabled){unsigned pad=128;
  if(capturing){pad=take.row[i].pad;for(unsigned g=0;g<independent_groups();++g)if(sample_record_native_group_rows(g)&(1u<<i))pad=sample_record_native_group_pad(g);}
  else if(sample_record_ui_arranging()){if(arrange_pads[i])pad=arrange_pads[i]-1;}
  else if(valid_targets&(1u<<i))pad=config.row[i].pad;
  if(pad<128)mask[pad/64]|=UINT64_C(1)<<(pad%64);
 }
 return 1;
}
extern int rear_ui_keys_octave(int,int) __attribute__((weak));
int sample_record_ui_owns(unsigned kind,unsigned code){
 if(kind==2&&code<112&&atomic_load(&held[code]))return 1;
 if(!sample_record_ui_active()||sample_record_ui_minimized()||(sample_record_ui_arranging()&&!atomic_load(&arrange_visible)))return 0;
 if(kind==1)return (code>=0x10&&code<=0x12)||code==0x14||code==0x64;
 if(kind!=2)return 0;
 if(sample_record_ui_arranging())return (code>=0x0c&&code<=0x0e)||(code>=0x6b&&code<=0x6d)||code==0x6f;
 if((code==0x36||code==0x37)&&rear_ui_keys_octave)
  return atomic_load(&octave_keys)!=0;
 if(code==0x0b)return 1; /* Sample Record owns the paired hold; never enter stock Note Repeat screen. */

 return (code>=0x0c&&code<=0x0e)||(code>=0x6b&&code<=0x6d)||code==0x6f||code==0x50||(code==0x49&&(busy()||independent_groups()||finish_pending))||(code==0x51&&(busy()||independent_groups()));
}
int sample_record_ui_button(unsigned code,int down){return sample_record_ui_button_at(code,down,0);}
int sample_record_ui_button_at(unsigned code,int down,unsigned shift){
 static int seq_forward;
 if(!sample_record_ui_owns(2,code))return 0;
 if(code==0x50&&!down&&seq_forward){seq_forward=0;return 0;}
 if(down&&code==0x50&&am_synth_keys_get&&am_synth_keys_get()&&!busy()&&!independent_groups()&&
    !count_pending&&!finish_pending&&!confirm&&!settings&&!routes){
  if(!shift&&am_synth_record_mode_set&&workflow_synth_record_ensure&&
     (!am_synth_record_mode_set(0)||workflow_synth_record_ensure()<=0)){
   hint("Synth MIDI unavailable");atomic_store(&held[code],1);return 1;
  }
  seq_forward=1;return 0;
 }
 if(!down){
  unsigned paired=atomic_exchange(&held[code],0);
  return (code==0x36||code==0x37)?(int)paired:1;
 }
 if(code==0x36||code==0x37){
  if(shift||(!sample_record_ui_keys_mode()&&!sample_record_ui_pad_keys_mode()))return 0;
 }
 if(atomic_exchange(&held[code],1))return 1;
 if(code==0x36||code==0x37){
  int direction=atomic_load(&held[code==0x36?0x37:0x36])?0:code==0x36?1:-1;
  rear_ui_keys_octave(sample_record_ui_keys_mode(),direction);return 1;
 }
 if(code==0x0b)return 1;
 if((code==0x51||code==0x49||code==0x50)&&record_count_in_cancel)record_count_in_cancel();
 if(count_pending&&(code==0x51||code==0x50||code==0x0c||code==0x0e)){count_pending=0;if(record_count_in_cancel)record_count_in_cancel();hint("Count-in cancelled");return 1;}
 unsigned button=code>=0x6b&&code<=0x6d?code-0x6b:code>=0x0c&&code<=0x0e?code-0x0c:3;
 if((code==0x51||code==0x49||code==0x50||code==0x0e)&&record_count_in_active&&record_count_in_active()==RCI_SAMPLE&&!count_pending){record_count_in_cancel();next_groups=0;}
 if(code==0x49){auto_pick=auto_pending=next_groups=handoff_wait=handoff_ready=0;confirm=0;finish_pending=1;rear_native_stop();hint("Saving recorded pads");return 1;}
 if(confirm){if(button==0)confirm=0;else if(button==2)start(replace_mask);return 1;}
 if(button==1&&shift){setting_edit=0;settings=0;routes^=1;if(row>=rows())row=rows()-1;if(routes&&!busy())auto_pick=auto_pending=0;notice[0]=0;return 1;}
 if(routes&&button==0){routes=0;if(row>=rows())row=rows()-1;return 1;}
 if(routes&&button==1){routes=0;if(row>=rows())row=rows()-1;settings=1;setting_edit=0;return 1;}
 if(sample_record_ui_arranging()&&button<3){
  if(button==0&&shift){sample_record_ui_minimize(1);return 1;}
  if(button==0){atomic_store(&arrange_exit,1);return 1;}                 /* B1: back to Arrange */
  if(button==1){setting_edit=0;notice[0]=0;settings^=1;return 1;}        /* B2: Settings */
  sample_record_ui_minimize(1);return 1;                                  /* B3: Minimize */
 }
 if(code==0x51||code==0x50||button==2){
  auto_pick=auto_pending=next_groups=handoff_wait=handoff_ready=0;
  if(independent_groups()){finish_pending=1;rear_native_stop();}
  else if(busy()){if(capture_state()<=SAMPLE_RECORD_WAITING)sample_record_native_cancel();else rear_native_stop();}
  else if(code!=0x51){if(start_button)start(0);else{auto_pending=1;auto_pick=1;}}
  return 1;
 }
 if(button==0&&shift&&sample_record_ui_arranging()){sample_record_ui_minimize(1);return 1;}
 if(button==0){setting_edit=0;notice[0]=0;settings^=1;return 1;}
 if(button==1&&sample_record_ui_arranging()){sample_record_ui_minimize(1);return 1;}
 if(button==1){close_idle_groups();if(!busy()&&!sample_record_ui_arranging())config.to_seq^=1;else hint("Stop or cancel Arm before changing To Seq");return 1;}
 /* Auto already arms the physical inputs on entry. DATA may replace a waiting
  * take, but must never interrupt a running capture or count-in. */
 int rearm=0;
 if(code==0x6f&&!settings&&!sample_record_ui_arranging()&&!slot(row)&&busy()){
  if(!ready||pending||count_pending||finish_pending||!rear_native_busy()||capture_state()!=SAMPLE_RECORD_WAITING){
   hint("Finish recording before changing Synth");return 1;
  }
  rearm=1;next_groups=auto_pick=handoff_wait=handoff_ready=0;
  if(independent_groups()){finish_pending=1;rear_native_stop();}
  else sample_record_native_cancel();
 }
 /* DATA in Settings may disarm a waiting Auto take. Never cancel a
  * running take or silently swallow a click during save/count-in. */
 if(code==0x6f&&settings&&busy()){
  if(sample_record_ui_arranging()||count_pending||finish_pending||!rear_native_busy()||
     capture_state()!=SAMPLE_RECORD_WAITING){
   hint("Finish recording before editing settings");return 1;
  }
  next_groups=auto_pick=handoff_wait=handoff_ready=0;
  auto_pending=!start_button;
  if(independent_groups()){finish_pending=1;rear_native_stop();}
  else sample_record_native_cancel();
  rearm=1;
 }
 if(code==0x6f&&(rearm||!busy())){
  if(!settings){if(!sample_record_ui_arranging()&&slot(row)==0){
    close_idle_groups();if(!ready||pending){hint("Wait for mixer settings");return 1;}
    if(!config.row[0].enabled||!synth_enabled){if(!synth_enabled)toggle_synth();config.row[0].enabled=1;
     if(!shift)config.row[1].enabled=config.row[2].enabled=0;
     hint(shift?"Synth Audio added":"Synth Audio only / physical inputs off");}
    else{if(synth_enabled)toggle_synth();config.row[0].enabled=0;hint("Synth Audio disabled");}suggestions_needed=1;auto_pending=!start_button;
   }else if(!sample_record_ui_arranging()||shift){close_idle_groups();config.row[slot(row)].enabled^=1;notice[0]=0;suggestions_needed=1;}
   else if(sample_record_ui_arranging()&&slot(row)==0){if(!ready||pending){hint("Wait for mixer settings");return 1;}settings=1;setting_row=setting_index(2);setting_value=setting_current();setting_edit=1;notice[0]=0;}}
  else if(setting_edit)setting_save();
  else if(setting_id(setting_row)!=1||ready){setting_value=setting_current();setting_edit=1;notice[0]=0;}
  else hint("Wait for mixer settings");
 }
 return 1;
}
static void set_start_button(unsigned button){
 if(button==start_button)return;
 if((busy()||independent_groups())&&capture_state()>SAMPLE_RECORD_WAITING){hint("Finish recording before changing Start mode");return;}
 if(independent_groups()){finish_pending=1;next_groups=0;rear_native_stop();}
 else if(busy())sample_record_native_cancel(); /* switching an armed Auto take must not save an empty sample */
 handoff_wait=handoff_ready=0;start_button=button;auto_pending=!button;notice[0]=0;
}
int sample_record_ui_control(unsigned cc,unsigned value,unsigned shift){
 if(!sample_record_ui_owns(1,cc))return 0;
 if(sample_record_ui_pad_keys_mode()&&rear_ui_pad_keys_control&&rear_ui_pad_keys_control(cc,value,shift))return 1;
 if(sample_record_ui_keys_mode()&&rear_ui_keys_control&&rear_ui_keys_control(cc,value,shift))return 1;
 if(confirm)return 1;
 if(routes){
  if(cc==0x64){int delta=value>64?(int)value-128:value==64?0:(int)value;if(delta){int next=(int)row+(delta>0?1:-1);row=(unsigned)(next<0?0:next>=(int)rows()?(int)rows()-1:next);}return 1;}
  if(busy()||finish_pending){hint("Finish recording before changing routes");return 1;}
  if(!ready||pending){hint("Wait for mixer settings");return 1;}
  close_idle_groups();notice[0]=0;
  if(cc==0x10||cc==0x14){if(!sample_record_mix_set(source(row),2,(float)(value*9/128)))hint("Mixer output unavailable");}
  else if(slot(row)==0&&synth_midi()&&sample_record_ui_arranging()&&cc==0x11)midi_quantize=value*8/128;
  else if(slot(row)==0&&synth_midi()&&(cc!=0x12||!sample_record_ui_arranging()))hint("Synth MIDI: Seq Rec + Play records notes");
  else if(cc==0x11)record_tap=value*3/128;
  else if(cc==0x12){unsigned i=slot(row);if(sample_record_ui_arranging()){if(shift){if(free_record_pad(value))arrange_target_pad(i,1+value);}else arrange_target_track(i,value*(arrange_track_count+3<32?arrange_track_count+3:32)/128);}else if(free_record_pad(value))set_target(value);}
  return 1;
 }
 if(cc==0x12&&sample_record_ui_arranging()&&slot(row)==0&&synth_midi())return 1;
 if(cc==0x12&&!sample_record_ui_arranging()){set_start_button(value>=64);return 1;}
 if(cc==0x64){int delta=value>64?(int)value-128:value==64?0:(int)value;
  if(settings&&setting_edit){if(!busy()){int maximum=setting_maximum(setting_row);int next=(int)setting_value+delta;setting_value=(unsigned)(next<0?0:next>maximum?maximum:next);}return 1;}
  if(delta){int current=(int)(settings?setting_row:row)+(delta>0?1:-1),last=settings?(int)setting_count()-1:(int)rows()-1;unsigned next=(unsigned)(current<0?0:current>last?last:current);if(settings)setting_row=next;else row=next;}return 1;
 }
 if(settings){if(busy()||setting_edit)return 1;if(cc==0x10){if(!rear_native_source_set(source_input_id(value*3/128)))hint("Input source unavailable");}
  else if(cc==0x11)set_threshold_db(value?-60.f+value*60.f/127.f:-96.f);
  else if(cc==0x12)record_tap=value*3/128;
 }else if(cc==0x10||cc==0x14){if(shift){if(!busy()){close_idle_groups();sample_record_mix_set(source(row),2,(float)(value*9/128));}}
  else{float db=value<=103?-60.f+value*60.f/103.f:(value-103)*.25f;sample_record_mix_set(source(row),0,db);}}
 else if(cc==0x11)sample_record_mix_set(source(row),1,value==64?0:((float)value-64)/(value<64?64:63));
 else if(cc==0x12&&!busy()){if(sample_record_ui_arranging())arrange_target_track(slot(row),value*(arrange_track_count+3<32?arrange_track_count+3:32)/128);else set_target(value);}
 return 1;
}
int sample_record_ui_reset(unsigned column,unsigned shift){
 if(column<3&&sample_record_ui_owns(1,0x10+column)&&sample_record_ui_keys_mode()&&rear_ui_keys_reset&&rear_ui_keys_reset(column,shift))return 1;
 if(routes&&slot(row)==0&&synth_midi()&&sample_record_ui_arranging()&&column==1){if(!sample_record_ui_owns(1,0x11))return 0;if(!busy()&&!finish_pending)midi_quantize=0;return 1;}
 if(routes&&column<=3){if(slot(row)==0&&synth_midi()&&(column==1||(column==2&&!sample_record_ui_arranging())))return 1;if(!sample_record_ui_owns(1,column==3?0x14:0x10+column))return 0;if(busy()||finish_pending)return 1;close_idle_groups();if(column==0||column==3)sample_record_mix_set(source(row),2,0);else if(column==1)record_tap=SAMPLE_RECORD_SOURCE_FX;else if(sample_record_ui_arranging()){if(shift)arrange_target_pad(slot(row),0);else arrange_target_track(slot(row),arrange_track_count<32?arrange_track_count:31);}else{valid_targets&=~(1u<<slot(row));manual_targets&=~(1u<<slot(row));}notice[0]=0;return 1;}
if(column==3){if(!sample_record_ui_owns(1,0x14))return 0;if(!shift||!busy()){if(shift)close_idle_groups();sample_record_mix_set(source(row),shift?2:0,0);}return 1;}if(column>2||!sample_record_ui_owns(1,0x10+column))return 0;if(column==2&&!sample_record_ui_arranging()){set_start_button(0);return 1;}if(!settings){if(column==0&&(!shift||!busy())){if(shift)close_idle_groups();sample_record_mix_set(source(row),shift?2:0,0);}else if(column==1)sample_record_mix_set(source(row),1,0);}return 1;}
void sample_record_ui_pad(unsigned pad,int down){
 if(!down||pad>=16||!sample_record_ui_pad_owns()||confirm||sample_record_ui_arranging())return;
 int bank=step_native_browser_bank(-1);if(bank<0||bank>7)return;unsigned target=(unsigned)bank*16+pad;
 if(finish_pending){hint("Wait for the samples to save");return;}
 unsigned groups=independent_groups();
 if(groups){
  auto_pending=0;
  for(unsigned g=0;g<groups;++g)if(sample_record_native_group_pad(g)==target&&sample_record_native_group_state(g)!=SAMPLE_RECORD_IDLE){
   next_groups&=~(1u<<g);sample_record_native_stop_group(g);
   unsigned bits=sample_record_native_group_rows(g);for(unsigned v=0;v<rows();++v)if(bits&(1u<<slot(v))){row=v;break;}
   hint("Saving this pad; other pads continue");return;
  }
  if(rear_native_bank_occupied((unsigned)bank)&(1u<<pad)){hint("Pad occupied: choose a free pad");return;}
  unsigned selected=slot(row),g=0;while(g<groups&&!(sample_record_native_group_rows(g)&(1u<<selected)))++g;
  if(g==groups){hint("Finish recording before enabling another input");return;}
  if(next_groups&(1u<<g)){next_pad[g]=target;return;}
  unsigned state=sample_record_native_group_state(g);
  if(state>SAMPLE_RECORD_RUNNING){hint("Wait for this sample to save");return;}
  next_pad[g]=target;next_groups|=1u<<g;
  if(state!=SAMPLE_RECORD_IDLE)sample_record_native_stop_group(g);
  hint(state==SAMPLE_RECORD_IDLE?"Arming selected pad":"Saving this pad; other pads continue");return;
 }
 if(busy()){
  unsigned state=capture_state(),selected=slot(row),old=arrange_capture.row[selected].pad;
  if(target==old&&!handoff_wait)return;
  if(!arrange_capture.row[selected].enabled){hint("Enable this input before changing its recording pad");return;}
  if(rear_native_bank_occupied((unsigned)bank)&(1u<<pad)){hint("Pad occupied: choose a free pad");return;}
  for(unsigned i=0;i<3;++i)if(arrange_capture.row[i].enabled&&arrange_capture.row[i].pad==target){hint("This pad already records another input");return;}
  if(handoff_wait){handoff_pad=target;return;}
  if(state>SAMPLE_RECORD_RUNNING){hint("Wait for the sample to save");return;}
  handoff_rows=0;for(unsigned i=0;i<3;++i)if(arrange_capture.row[i].enabled&&arrange_capture.row[i].pad==old)handoff_rows|=1u<<i;
  handoff_pad=target;handoff_generation=project_generation;handoff_ready=0;auto_pending=0;
  if(state==SAMPLE_RECORD_RUNNING){handoff_wait=1;rear_native_stop();hint("Saving current pad; recording continues on the new pad");}
  else{handoff_wait=2;sample_record_native_cancel();hint("Changing the armed recording pad");}
  return;
 }
 if(routes&&slot(row)==0&&synth_midi()){hint("Synth MIDI: enable its row, then Seq Rec + Play");return;}
 if(!free_record_pad(target))return;
 set_target(target);
 /* Each enabled source needs an explicit destination. Guide the next pad press to the next missing row. */
 for(unsigned next=1;next<rows();++next){unsigned candidate=(row+next)%rows(),i=slot(candidate);if(config.row[i].enabled&&!(valid_targets&(1u<<i))){row=candidate;break;}}
 if(!start_button)auto_pending=1;
}

int sample_record_ui_light(unsigned pad,uint64_t*out){if(pad>=16||!out)return 0;if(sample_record_ui_arranging()){if(!song_ui_arrange_pads_monitoring||!song_ui_arrange_pads_monitoring())return 0;}else if(!sample_record_ui_pad_owns())return 0;*out=atomic_load(&lights[pad]);return 1;}
#define WHITE 0xffffffffu
#define GREY 0xff9ba5b0u
#define AMBER 0xffffc247u
#define RED 0xffff4040u
static void text(const struct resample_painter*p,const char*s,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre){p->text(p->user,s,x,y,w,h,size,colour,centre);}
static void rect(const struct resample_painter*p,int x,int y,int w,int h,uint32_t colour){if(w>0&&h>0)p->rect(p->user,x,y,w,h,colour);}
/* Arrange uses the same red record-ready circle in Sources and track rows.
 * Sample's source enable marker retains its ordinary green appearance. */
static void source_marker(const struct resample_painter*p,int y,unsigned enabled,unsigned recording){
 if(!sample_record_ui_arranging()){rect(p,13,y+5,6,6,enabled?0xff1fd8a0u:0xff555555u);return;}
 uint32_t ink=enabled?RED:0xff555555u;
 rect(p,14,y+4,5,1,ink);rect(p,13,y+5,7,5,ink);rect(p,14,y+10,5,1,ink);
 if(!enabled||!recording)rect(p,15,y+6,3,3,0xff141b21u);
}
#include "ui_controls.h"
static void knob(const struct resample_painter*p,unsigned i,const char*label,const char*value){
 am_ui_knob(p,i,label,value,0,AM_UI_PANEL,AM_UI_RULE,GREY,AMBER);
}
static void output_name(char*s,size_t n,unsigned output){if(output)snprintf(s,n,"Mixer %c",'A'+output-1);else snprintf(s,n,"Master");}
static const char*record_b3_label(void){
 if(sample_record_ui_arranging())return "Minimize";
 if(finish_pending)return "Saving";
 if(busy()){
  unsigned state=capture_state();
  if(state==SAMPLE_RECORD_RUNNING)return "Stop";
  if(state>=SAMPLE_RECORD_FINISHING)return "Saving";
  return "Cancel"; /* Preparing, Count-in or waiting for Play/signal. */
 }
 if(independent_groups())return "Finish";
 return start_button?"Start":"Arm";
}
static uint32_t record_b3_ink(void){return busy()||finish_pending?RED:sample_record_ui_arranging()?AMBER:WHITE;}
static void route_paint(const struct resample_painter*p){
 char value[96],out[16],pad[16],lane[16];unsigned capturing=busy()!=0;
 struct sample_record_config take=capturing?arrange_capture:plan();
 if(capturing&&independent_groups())for(unsigned i=0;i<3;++i)for(unsigned g=0;g<independent_groups();++g)if(sample_record_native_group_rows(g)&(1u<<i))take.row[i].pad=sample_record_native_group_pad(g);
 text(p,"Sources",0,3,106,25,14,WHITE,1);text(p,"Settings",106,3,106,25,14,WHITE,1);
 text(p,record_b3_label(),212,3,108,25,14,record_b3_ink(),1);
 text(p,capturing?"Recording routes":"Recording routes / DATA: source",10,35,300,21,15,WHITE,0);
 for(unsigned v=0;v<rows();++v){unsigned i=slot(v);int y=59+(int)v*31;
  am_ui_row(p,8,y,304,29,v==row,0);
  source_marker(p,y,!i&&synth_midi()?config.row[0].enabled:take.row[i].enabled,capture_state()==SAMPLE_RECORD_RUNNING);
  if(!i)snprintf(value,sizeof value,"%s",sample_record_ui_arranging()&&atomic_load(&midi_pads)?"Pads":"Synth");else snprintf(value,sizeof value,"%s %s",source_input_name(rear_native_source()),mix.source_split?(i==1?"L":"R"):"ST");
  text(p,value,23,y+1,91,14,11,WHITE,0);output_name(out,sizeof out,take.row[i].output);text(p,out,116,y+1,78,14,11,AMBER,0);
  if(capturing)pad_name(pad,take.row[i].pad);else if(sample_record_ui_arranging()){if(arrange_pads[i])pad_name(pad,arrange_pads[i]-1);else snprintf(pad,sizeof pad,"Auto");}
  else if((valid_targets&(1u<<i))&&(manual_targets&(1u<<i)))pad_name(pad,config.row[i].pad);else snprintf(pad,sizeof pad,"Auto");
  if(sample_record_ui_arranging()){track_name(lane,sizeof lane,arrange_tracks[i]);snprintf(value,sizeof value,"%s > %s",pad,lane);}else snprintf(value,sizeof value,"Pad %s",pad);
  if(!i&&synth_midi()){snprintf(value,sizeof value,"MIDI notes");}
  text(p,value,200,y+1,104,14,11,WHITE,0);if(!i&&synth_midi())snprintf(value,sizeof value,sample_record_ui_arranging()?(sample_record_ui_pads_requested()?"Pads > MIDI notes > Arrange":"Synth > MIDI notes > Arrange"):"Synth > MIDI > current sequence");else snprintf(value,sizeof value,"%s > %s > %s",out,tap_name(take.tap),pad);text(p,value,23,y+15,279,13,10,GREY,0);
 }
 const char*detail=slot(row)==0&&synth_midi()?"MIDI notes: Seq Rec + Play / edit in Roll":take.tap==SAMPLE_RECORD_TRACK_FX?"Track FX: entire Mixer bus incl. other sounds":take.tap==SAMPLE_RECORD_DRY?"Dry: source before FX; Level / Pan included":"Source FX: source FX + Level / Pan";
 text(p,detail,10,154,300,16,10,AMBER,0);
 text(p,*notice?notice:pending?"Applying Mixer output...":sample_record_ui_arranging()?"Shift+K3: pad / reset: Auto; DATA: source":"K3: free pad / reset: Auto; DATA: source",10,174,300,19,10,GREY,0);
 unsigned i=slot(row);output_name(out,sizeof out,take.row[i].output);knob(p,0,"Mixer output",out);if(!i&&synth_midi()){knob(p,1,sample_record_ui_arranging()?"MIDI Quantize":"Synth record",sample_record_ui_arranging()?midi_grid_names[midi_quantize]:"MIDI");if(sample_record_ui_arranging()){knob(p,2,"Destination","Auto track");}else knob(p,2,"Destination","Sequence");return;}knob(p,1,"Record tap (all)",tap_name(take.tap));
 if(sample_record_ui_arranging()){track_name(lane,sizeof lane,arrange_tracks[i]);if(capturing)pad_name(pad,take.row[i].pad);else if(arrange_pads[i])pad_name(pad,arrange_pads[i]-1);else snprintf(pad,sizeof pad,"Auto");snprintf(value,sizeof value,"%s / %s",lane,pad);knob(p,2,"Lane / Shift: Pad",value);}
 else{if(capturing)pad_name(pad,take.row[i].pad);else if((valid_targets&(1u<<i))&&(manual_targets&(1u<<i)))pad_name(pad,config.row[i].pad);else snprintf(pad,sizeof pad,"Auto");knob(p,2,"Recording pad",pad);}
}
static void record_paint_inner(const struct resample_painter*p){
 if(!p||!p->rect||!p->text)return;
 rect(p,0,0,320,240,0xff000000u);
 am_ui_buttons(p,0);
 if(confirm){am_ui_buttons(p,0);text(p,"Cancel",2,2,102,25,13,WHITE,1);text(p,"Replace",214,2,104,25,13,RED,1);rect(p,8,57,304,122,AM_UI_PANEL);text(p,"Replace occupied pads?",18,70,284,26,18,WHITE,1);
  struct sample_record_config take=plan();unsigned pads[3],count=sample_record_groups(&take,pads);char names[48]="";for(unsigned g=0;g<count;++g)if(replace_mask&(1u<<g)){char name[8];pad_name(name,pads[g]);if(*names)strcat(names,"  ");strcat(names,name);}text(p,names,18,109,284,26,17,AMBER,1);text(p,"Shared pad: sources are summed",18,144,284,20,11,GREY,1);return;
 }
 if(routes){route_paint(p);return;}
 unsigned state=capture_state(),midi_notes=0,midi_state=song_ui_arrange_midi_status?song_ui_arrange_midi_status(&midi_notes):0;char value[64];
 if(sample_record_ui_arranging()){text(p,"Back",0,3,106,25,14,WHITE,1);text(p,settings?"Sources":"Settings",106,3,106,25,14,WHITE,1);text(p,"Minimize",212,3,108,25,14,AMBER,1);}
 else{text(p,settings?"Sources":"Settings",0,3,106,25,14,WHITE,1);text(p,config.to_seq?"To Seq On":"To Seq Off",106,3,106,25,14,config.to_seq?AMBER:GREY,1);text(p,record_b3_label(),212,3,108,25,14,record_b3_ink(),1);}
 text(p,sample_record_ui_arranging()&&sample_record_ui_midi_requested()?(midi_record_mode==3?"Loop Overdub":midi_record_mode==1?"MIDI Overdub":midi_record_mode==2?"MIDI Replace":"Arrange MIDI Record"):sample_record_ui_arranging()?"Arrange Audio Record":"Sample Record",10,35,177,22,15,WHITE,0);snprintf(value,sizeof value,"%s %.1fs",state==SAMPLE_RECORD_RUNNING?"REC":"",(double)capture_frames()/44100);if(midi_state)snprintf(value,sizeof value,"%s %u notes",midi_state==2?"REC":"",midi_notes);if(busy()&&arrange_capture.loop_count)snprintf(value,sizeof value,"%s Loop %u/%u",state==SAMPLE_RECORD_RUNNING?"REC":state==SAMPLE_RECORD_WAITING?"Wait":"Save",sample_record_loop_pass(),arrange_capture.loop_count);text(p,value,190,35,120,22,13,midi_state==2||state==SAMPLE_RECORD_RUNNING?RED:GREY,1);
 if(settings){const char*labels[]={"Input","Input mode","Synth audio","Record tap","Threshold","Count-in","Count-in meter","MIDI Quantize","MIDI source","MIDI mode","Record bank"};unsigned count=setting_count(),first=setting_row>5?setting_row-5:0;if(first>count-6)first=count-6;int height=19;for(unsigned i=first;i<count&&i<first+6;++i){unsigned id=setting_id(i);int y=59+(int)(i-first)*height;am_ui_row(p,8,y,304,height-1,i==setting_row,setting_edit);text(p,id==RECORD_SETTING_INSTRUMENT?"Instrument":id==13?"Loop record":setting_is_monitor(i)?"Monitor":setting_is_bank(i)?"Record bank":id==2&&sample_record_ui_arranging()?"Record source":labels[id],15,y,140,height,12,WHITE,0);
   if(id==RECORD_SETTING_INSTRUMENT){
    if(setting_edit&&i==setting_row){struct mixer_synth_shortcut candidate;
     if(record_synth_selection(setting_value,&candidate))record_synth_label(setting_value,candidate.instrument,value,sizeof value);
     else snprintf(value,sizeof value,"Synth %u / Empty",setting_value);
    }else record_synth_label(seq_synth.shortcut,seq_synth.instrument,value,sizeof value);
   }else if(setting_is_monitor(i))snprintf(value,sizeof value,"%s",monitor_names[setting_edit&&i==setting_row?setting_value:monitor_choice()]);
   else if(setting_is_bank(i)){unsigned choice=setting_edit&&i==setting_row?setting_value:arrange_record_bank;if(choice)snprintf(value,sizeof value,"%c onward",'A'+choice-1);else snprintf(value,sizeof value,"Current bank");}
   else if(id==2&&sample_record_ui_arranging()){unsigned source=setting_edit&&i==setting_row?setting_value:setting_current();if(!(setting_edit&&i==setting_row))source=!synth_midi()?2:atomic_load(&midi_pads)?0:1;snprintf(value,sizeof value,"%s",source==0?"Pads MIDI":source==1?"Synth MIDI":"Synth Audio");}
   else if(id==13)snprintf(value,sizeof value,"%s",(setting_edit&&i==setting_row?setting_value:loop_record_once)?"One pass":"Cycle");
   else if(id==9)snprintf(value,sizeof value,"%s",midi_modes[setting_edit&&i==setting_row?setting_value:midi_record_mode]);
   else if(id==8)snprintf(value,sizeof value,"%s",(setting_edit&&i==setting_row?setting_value:atomic_load(&midi_pads))?"Pads":"Synth");
   else if(id==5)snprintf(value,sizeof value,"%s",count_names[setting_edit&&i==setting_row?setting_value:count_in_get()]);
   else if(id==6)snprintf(value,sizeof value,"%s",count_meter_names[setting_edit&&i==setting_row?setting_value:record_count_in_meter_get?record_count_in_meter_get():0]);
   else if(id==7)snprintf(value,sizeof value,"%s",midi_grid_names[setting_edit&&i==setting_row?setting_value:midi_quantize]);
   else if(setting_edit&&i==setting_row){if(id==0)snprintf(value,sizeof value,"%s",source_input_name(source_input_id(setting_value)));else if(id==1)snprintf(value,sizeof value,"%s",input_modes[setting_value]);else if(id==2)snprintf(value,sizeof value,setting_value?"On":"Off");else if(id==3)snprintf(value,sizeof value,"%s",tap_name(setting_value));else if(setting_value)snprintf(value,sizeof value,"%d dB",(int)setting_value-61);else snprintf(value,sizeof value,!sample_record_ui_arranging()&&!start_button?"-60 dB Auto":"Off");}
   else if(id==0)snprintf(value,sizeof value,"%s",source_input_name(rear_native_source()));else if(id==1)snprintf(value,sizeof value,"%s",input_modes[mix.source_split?(input_mix()?2:1):0]);else if(id==2)snprintf(value,sizeof value,synth_enabled?"On":"Off");else if(id==3)snprintf(value,sizeof value,"%s",tap_name(record_tap));else if(config.threshold>0)snprintf(value,sizeof value,"%.0f dB",20*log10f(config.threshold));else snprintf(value,sizeof value,!sample_record_ui_arranging()&&!start_button?"-60 dB Auto":"Off");
   int editing=setting_edit&&i==setting_row;
   text(p,value,158+(editing?10:0),y,145-(editing?20:0),height,12,editing?AMBER:WHITE,1);
   if(editing)ui_choice_arrows(p,158,y,145,height,ui_choice_directions((int)setting_value,0,setting_maximum(i)),AMBER);
  }
  knob(p,0,"Input",source_input_name(rear_native_source()));if(config.threshold>0)snprintf(value,sizeof value,"%.0f dB",20*log10f(config.threshold));else snprintf(value,sizeof value,!sample_record_ui_arranging()&&!start_button?"-60 dB Auto":"Off");knob(p,1,"Threshold",value);if(sample_record_ui_arranging())knob(p,2,"Record tap",tap_name(record_tap));else knob(p,2,"Start mode",start_button?"Button":"Auto");
 }else{
  for(unsigned i=0;i<rows();++i){unsigned id=source(i),target_slot=slot(i);int y=61+(int)i*36;am_ui_row(p,8,y,304,33,i==row,0);
   source_marker(p,y,config.row[target_slot].enabled,capture_state()==SAMPLE_RECORD_RUNNING);if(!target_slot){
    unsigned synth_shortcut=sample_record_ui_arranging()?arrange_audio_synth.shortcut:seq_synth.shortcut;
    if(!synth_shortcut&&!synth_midi()&&pt_synth_slots_initialized&&pt_synth_slots_initialized())synth_shortcut=record_default_number();
    if(synth_shortcut&&!synth_midi())snprintf(value,sizeof value,"Synth %u",synth_shortcut);
    else snprintf(value,sizeof value,"%s",!sample_record_ui_arranging()?"Synth Audio":atomic_load(&midi_pads)?"Pads":"Synth");
   }else snprintf(value,sizeof value,"%s %s",source_input_name(rear_native_source()),mix.source_split?(target_slot==1?"L":"R"):"ST");text(p,value,23,y+1,79,18,12,WHITE,0);
   unsigned output=mix.source_output[id];if(output)snprintf(value,sizeof value,"%c",'A'+output-1);else snprintf(value,sizeof value,"M");text(p,value,102,y+1,21,18,12,AMBER,1);text(p,">",124,y+1,12,18,12,GREY,1);if(!target_slot&&synth_midi())snprintf(value,sizeof value,"MIDI");else if(sample_record_ui_arranging()&&!target_slot&&sample_record_ui_pads_requested())snprintf(value,sizeof value,"Auto");else if(sample_record_ui_arranging())track_name(value,sizeof value,arrange_tracks[target_slot]);else if(valid_targets&(1u<<target_slot))pad_name(value,config.row[target_slot].pad);else snprintf(value,sizeof value,"Auto");text(p,value,138,y+1,45,18,12,WHITE,1);
   float db=mix.source[id].mix.level_db,pan=mix.source[id].mix.pan;if(isfinite(db))snprintf(value,sizeof value,"%+.1f",db);else snprintf(value,sizeof value,"Off");text(p,value,187,y+1,64,18,12,WHITE,1);if(fabsf(pan)<.005f)snprintf(value,sizeof value,"C");else snprintf(value,sizeof value,"%c%.0f",pan<0?'L':'R',fabsf(pan)*100);text(p,value,254,y+1,48,18,12,GREY,1);
   float peaks[2];source_channel_peaks(id,peaks);for(unsigned ch=0;ch<2;++ch){float dbfs=peaks[ch]>0?20*log10f(peaks[ch]):-60;int width=(int)lroundf(fmaxf(0,fminf(1,(dbfs+60)/60))*286);rect(p,14,y+22+(int)ch*4,286,3,0xff343434u);rect(p,14,y+22+(int)ch*4,width,3,dbfs>=0?RED:0xff1fd8a0u);}
  }
  unsigned id=source(row);float db=mix.source[id].mix.level_db,pan=mix.source[id].mix.pan;if(isfinite(db))snprintf(value,sizeof value,"%+.1f dB",db);else snprintf(value,sizeof value,"Off");knob(p,0,"Level / Out",value);if(fabsf(pan)<.005f)snprintf(value,sizeof value,"Centre");else snprintf(value,sizeof value,"%c%.0f",pan<0?'L':'R',fabsf(pan)*100);knob(p,1,id>=2?"Pan":"Balance",value);if(sample_record_ui_arranging())track_name(value,sizeof value,arrange_tracks[slot(row)]);else if(valid_targets&(1u<<slot(row)))pad_name(value,config.row[slot(row)].pad);else snprintf(value,sizeof value,"Auto");if(sample_record_ui_arranging()){if(!slot(row)&&synth_midi())knob(p,2,"Destination","Auto track");else knob(p,2,"Track",value);}else knob(p,2,"Start mode",start_button?"Button":"Auto");
 }
 char summary[96];struct sample_record_config take=plan();take.to_seq=0;unsigned pads[3],groups=sample_record_groups(&take,pads),inputs=0;for(unsigned i=0;i<3;++i)inputs+=take.row[i].enabled!=0;
 if(sample_record_ui_arranging()){groups=0;unsigned destinations[3];for(unsigned i=0;i<3;++i)if(take.row[i].enabled){unsigned g=0;while(g<groups&&destinations[g]!=arrange_tracks[i])++g;if(g==groups)destinations[groups++]=arrange_tracks[i];}snprintf(summary,sizeof summary,busy()?"Recording: Stop / Seq Rec ends the take":sample_record_ui_armed()?"Armed: Play / Shift+Play starts recording":!settings&&slot(row)==0?"DATA: Pads/Synth / Shift+DATA: enable":"%u inputs > %u tracks  Seq Rec arms",inputs,groups);}
 else{unsigned missing=0;for(unsigned i=0;i<3;++i)if(take.row[i].enabled&&!(valid_targets&(1u<<i)))++missing;
  if(missing)snprintf(summary,sizeof summary,"%u Auto pads / B3: arm / Shift+B2: routes",missing);
  else snprintf(summary,sizeof summary,"%u inputs > %u pads  %s",inputs,groups,start_button?"B3: Start / Fader: Level":"Shift+B2: routes");}
 if(input_mix()&&!busy()&&!sample_record_ui_armed()&&!(slot(row)==0&&synth_midi()))snprintf(summary,sizeof summary,"L+R Mix: one WAV / separate L/R controls");
 const char*status=notice;if(!*status&&settings)status=setting_edit?"Turn DATA to edit; press to save":"DATA: select; press to edit";if(!*status)status=!ready?"Mixer input is not ready":pending?"Applying mixer settings":state==SAMPLE_RECORD_WAITING?(start_button&&config.to_seq&&!(step_native_transport_playing())?"Waiting for Play":"Waiting for signal"):state==SAMPLE_RECORD_FINISHING?"Saving WAV files":summary;
 char target[96];if(!*notice&&sample_record_ui_arranging()&&sample_record_ui_midi_mode()&&song_ui_arrange_midi_range&&song_ui_arrange_midi_range(target,sizeof target))status=target;
 text(p,status,10,174,300,19,11,GREY,0);
 if(sample_record_ui_pad_keys_mode()&&rear_ui_pad_keys_paint)rear_ui_pad_keys_paint(p,0);
 else if(sample_record_ui_keys_mode()&&rear_ui_keys_paint)rear_ui_keys_paint(p);
}

int sample_record_ui_keys_mode(void){return !sample_record_ui_pads_source()&& !routes&&!settings&&!confirm&&am_synth_keys_get&&am_synth_keys_get();}
int sample_record_ui_pad_keys_mode(void){return sample_record_ui_pads_source()&&!routes&&!settings&&!confirm&&rear_ui_pad_keys_active&&rear_ui_pad_keys_active();}

void sample_record_ui_paint(const struct resample_painter*p){
 record_paint_inner(p);am_repeat_toolbar_paint(p,music_ui_shift_active?music_ui_shift_active():0);
}
