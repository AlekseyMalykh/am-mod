/* UI owner. This is a destination shortcut over the existing recorder, not a
 * second capture engine. No XPJ schema change; project changes clear all arms. */
#include "mixer_model.h"
extern int sample_record_synth_slots(struct mixer_synth_shortcut[MIXER_SYNTH_SHORTCUTS],
                                    uint8_t[MIXER_SYNTH_SHORTCUTS]) __attribute__((weak));
struct arrange_record_synth_choice {
 unsigned slot;
 struct mixer_synth_shortcut target;
};
static struct arrange_record_hint {uint64_t id;unsigned kind;struct arrange_record_synth_choice synth,audio_synth;} arrange_record_hints[32];
static struct arrange_record_synth_choice arrange_source_synth_draft[2]; /* MIDI, Audio */
static struct arrange_record_synth_choice arrange_record_synth_from_slot(unsigned);
static struct {uint64_t track,epoch;struct arrange_record_synth_choice synth;} arrange_source_synth_armed;
/* Stable destination IDs for Synth Audio, Rear L/ST and Rear R. */
static uint64_t arrange_arm_audio_slots[3];
static unsigned arrange_source_pick,arrange_source_apply,arrange_record_prepare_pending;
static int arrange_arm_input_source=1;
static const char*const arrange_source_names[]={"Off","Pads MIDI","Synth MIDI","Rear Stereo","Rear L","Rear R","Synth Audio","USB Stereo","USB L","USB R","Mic","Automation"};
enum { ARRANGE_SOURCE_AUTOMATION=sizeof arrange_source_names/sizeof *arrange_source_names-1 };
static const struct arrange_record_hint*arrange_record_hint_find(uint64_t id){
 for(unsigned i=0;id&&i<32;++i)if(arrange_record_hints[i].id==id)return arrange_record_hints+i;
 return NULL;
}
static struct arrange_record_synth_choice arrange_record_preferred_synth(uint64_t id,unsigned audio){
 if(!audio){struct pt_arrangement a;struct pt_arr_track row;if(pt_arr_info(&a))for(unsigned k=0;k<a.tracks;++k)if(pt_arr_track_at(k,&row)&&row.id==id&&row.synth_slot)return arrange_record_synth_from_slot(row.synth_slot);}
 const struct arrange_record_hint*h=arrange_record_hint_find(id);
 return h?(audio?h->audio_synth:h->synth):(struct arrange_record_synth_choice){0};
}
static void arrange_track_record_sync_synth(void){
 struct arrange_record_synth_choice c=arrange_record_preferred_synth(arrange_arm_audio_slots[0],1);
 sample_record_ui_arrange_synth(c.slot,c.target.instrument);
}
/* A slot is a picker shortcut. The recorder keeps the chosen instrument ID
 * even if the shortcut is reassigned before Play. */
static struct arrange_record_synth_choice arrange_record_synth_from_slot(unsigned slot){
 struct mixer_synth_shortcut options[MIXER_SYNTH_SHORTCUTS];
 uint8_t channels[MIXER_SYNTH_SHORTCUTS];
 if(!slot||slot>MIXER_SYNTH_SHORTCUTS||!sample_record_synth_slots||!sample_record_synth_slots(options,channels))
  return (struct arrange_record_synth_choice){0};
 struct mixer_synth_shortcut target=options[slot-1];
 struct pt_track_instrument sound;
 if(!target.kind||(target.kind==MIXER_SYNTH_INSTRUMENT&&!pt_arr_synth_by_id(target.instrument,&sound,NULL,0)))
  return (struct arrange_record_synth_choice){0};
 return (struct arrange_record_synth_choice){slot,target};
}
static int arrange_record_synth_resolve(struct arrange_record_synth_choice c,struct pt_track_instrument*out){
 if(!c.slot)return 0;
 if(c.target.kind==MIXER_SYNTH_INSTRUMENT)return pt_arr_synth_by_id(c.target.instrument,out,NULL,0)?1:-1;
 if(c.target.kind!=MIXER_SYNTH_INPUT)return -1;
 if(!pt_arr_input_synth(out)){
  memset(out,0,sizeof *out);out->synth=1;out->follow_input=1;
  for(unsigned i=0;i<36;++i)out->parameters[i]=(unsigned char)(am_synth_instance_param_get?am_synth_instance_param_get(0,i):0);
 }
 return 1;
}
static void arrange_record_synth_label(struct arrange_record_synth_choice c,char*out,unsigned capacity){
 if(!c.slot){snprintf(out,capacity,"Auto");return;}
 struct pt_track_instrument instrument;
 char name[32]="Synth Input";
 if(c.target.kind==MIXER_SYNTH_INSTRUMENT&&!pt_arr_synth_by_id(c.target.instrument,&instrument,name,sizeof name))
  snprintf(name,sizeof name,"Unavailable");
 snprintf(out,capacity,"Synth %u / %.29s",c.slot,name);
}
static int arrange_track_record_synth(uint64_t id,struct pt_track_instrument*out){
 struct pt_arrangement a;struct pt_arr_track row;if(id&&pt_arr_info(&a))for(unsigned k=0;k<a.tracks;++k)if(pt_arr_track_at(k,&row)&&row.id==id&&row.synth_slot)return pt_arr_instrument(id,out)?1:-1;
 if(!arrange_arm_owned||!id||id!=arrange_arm_midi||arrange_arm_source!=1)return 0;
 if(sample_record_ui_armed()&&arrange_source_synth_armed.track==id&&arrange_source_synth_armed.epoch==pt_epoch())
  return arrange_record_synth_resolve(arrange_source_synth_armed.synth,out);
 return arrange_record_synth_resolve(arrange_record_preferred_synth(id,0),out);
}
static int arrange_track_record_synth_arm(void){
 struct arrange_record_synth_choice c=arrange_arm_owned&&arrange_arm_source==1?
    arrange_record_preferred_synth(arrange_arm_midi,0):(struct arrange_record_synth_choice){0};
 struct pt_track_instrument sound;
 if(arrange_record_synth_resolve(c,&sound)<0){say("Assigned Synth is unavailable");return 0;}
 arrange_source_synth_armed.track=arrange_arm_midi;
 arrange_source_synth_armed.epoch=pt_epoch();arrange_source_synth_armed.synth=c;return 1;
}
static void arrange_track_record_synth_armed_label(char*out,unsigned capacity){
 if(!arrange_source_synth_armed.synth.slot){snprintf(out,capacity,"MIDI armed: Play records notes");return;}
 char value[47];
 arrange_record_synth_label(arrange_source_synth_armed.synth,value,sizeof value);
 snprintf(out,capacity,"%.32s / MIDI armed",value);
}
static void arrange_track_record_audio_summary(void){
 arrange_arm_audio=0;for(unsigned i=0;i<3;++i)if(arrange_arm_audio_slots[i]){arrange_arm_audio=arrange_arm_audio_slots[i];break;}
}
static int arrange_track_record_prepared(uint64_t id){
 if(!id)return 0;
 if(id==arrange_arm_midi)return 1;
 for(unsigned i=0;i<3;++i)if(arrange_arm_audio_slots[i]==id)return 1;
 return 0;
}
static void arrange_track_record_hint(uint64_t id,unsigned kind){
 if(arrange_arm_epoch!=pt_epoch())arrange_track_record_tick();
 for(unsigned i=0;i<32;++i)if(arrange_record_hints[i].id==id){arrange_record_hints[i].kind=kind;return;}
 for(unsigned i=0;i<32;++i)if(!arrange_record_hints[i].id||arrange_track_index(arrange_record_hints[i].id)<0){
  arrange_record_hints[i]=(struct arrange_record_hint){.id=id,.kind=kind};return;
 }
}
static unsigned arrange_track_record_kind(uint64_t id){
 for(unsigned i=0;i<32;++i)if(arrange_record_hints[i].id==id)return arrange_record_hints[i].kind;
 /* Recording preferences belong to the row, never to its existing blocks. */
 return 0;
}
static void arrange_track_record_sync(void){
 arrange_track_record_sync_synth();
 unsigned active=arrange_arm_midi||arrange_arm_audio||sample_record_ui_armed()||
  arrange_record_take||atomic_load(&arrange_midi_phase)||arrange_midi_audio;
 atomic_store(&arrange_performance_input,sample_record_ui_arranging()&&
  (active||!sample_record_ui_minimized()));
}
static int arrange_sample_record_lit(void){
 if(sample_record_ui_arranging()&&!sample_record_ui_minimized())return 2;
 if(arrange_track_focus){struct pt_arr_track t;return pt_arr_track_at((unsigned)arrange_row,&t)&&arrange_track_record_prepared(t.id)?2:0;}
 return arrange_arm_midi||arrange_arm_audio||sample_record_ui_armed()||
  arrange_record_take||atomic_load(&arrange_midi_phase)||arrange_midi_audio?2:0;
}
static const char*arrange_track_record_label(uint64_t id){
 static const char*const labels[]={"In: Off","In: Pads MIDI","In: Synth MIDI","In: Rear ST","In: Rear L","In: Rear R","In: Synth Audio","In: USB ST","In: USB L","In: USB R","In: Mic"};
 unsigned kind=arrange_track_record_kind(id);return labels[kind<11?kind:0];
}
static int arrange_performance_layout(unsigned code){
 return atomic_load(&arrange_performance_input)&&sample_record_ui_pads_source()&&
  (code==0x28||song_ui_arrange_pads_monitoring()||sample_record_ui_armed()||arrange_record_take||atomic_load(&arrange_midi_phase)||(!arrange_selected&&!arrange_multi_count));
}
static int arrange_track_record_prepare(void){
 arrange_record_prepare_pending=0;
 if(arrange_arm_setup){say("Close source settings before recording");return 0;}
 int midi=arrange_track_index(arrange_arm_midi),audio=arrange_track_index(arrange_arm_audio);
 if(!arrange_arm_owned)return 1;
 if(midi<0&&audio<0){sample_record_ui_arm(0);say("Prepare a track with Sample Rec first");return 0;}
 if(!sample_record_ui_arranging()){
  struct pt_arrangement a;if(!pt_arr_info(&a)||a.read_only)return 0;
  sample_record_ui_arrange(1,(unsigned)(midi>=0?midi:audio),a.tracks);sample_record_ui_tick(1);
 }
 unsigned lanes[3];for(unsigned i=0;i<3;++i){int lane=arrange_track_index(arrange_arm_audio_slots[i]);lanes[i]=lane>=0?(unsigned)lane:32;}
 int ready=sample_record_ui_track_routes(midi>=0?arrange_arm_source:2,midi>=0?(unsigned)midi:32,lanes,arrange_arm_input_source);
 if(ready!=1){arrange_record_prepare_pending=ready==0;
  say(sample_record_ui_notice()[0]?sample_record_ui_notice():"Wait for recorder settings");return 0;
 }
 arrange_track_record_sync_synth();sample_record_ui_minimize(1);arrange_record_mini_was=1;return 1;
}
static int arrange_track_record_set(uint64_t id,unsigned kind){
 arrange_record_prepare_pending=0;
 if(!id||kind>10||arrange_track_index(id)<0)return 0;
 if((kind==1||kind==2)&&arrange_arm_midi&&arrange_arm_midi!=id&&arrange_arm_source!=kind-1){say("One MIDI capture source at a time; disarm the other MIDI track");return 0;}
 int physical=kind==3||kind==4||kind==5||kind==7||kind==8||kind==9||kind==10;
 int input=kind>=7&&kind<=9?5:kind==10?0:1;
 if(physical&&input!=arrange_arm_input_source){
  for(unsigned i=1;i<3;++i)if(arrange_arm_audio_slots[i]&&arrange_arm_audio_slots[i]!=id){say("Rear / USB / Mic share one input pair; disarm the other source");return 0;}
 }
 uint64_t midi=arrange_arm_midi,audio=arrange_arm_audio;unsigned source=arrange_arm_source,owned=arrange_arm_owned;
 int old_input=arrange_arm_input_source;if(physical)arrange_arm_input_source=input;
 uint64_t saved[3];memcpy(saved,arrange_arm_audio_slots,sizeof saved);
 if(arrange_arm_midi==id)arrange_arm_midi=0;
 for(unsigned i=0;i<3;++i)if(arrange_arm_audio_slots[i]==id)arrange_arm_audio_slots[i]=0;
 if(kind==1||kind==2){arrange_arm_midi=id;arrange_arm_source=kind-1;}
 else if(kind==3||kind==7||kind==10){arrange_arm_audio_slots[1]=arrange_arm_audio_slots[2]=id;}
 else if(kind==4||kind==5||kind==8||kind==9){
  if(arrange_arm_audio_slots[1]&&arrange_arm_audio_slots[1]==arrange_arm_audio_slots[2])arrange_arm_audio_slots[1]=arrange_arm_audio_slots[2]=0;
  arrange_arm_audio_slots[kind==4||kind==8?1:2]=id;
 }else if(kind==6)arrange_arm_audio_slots[0]=id;
 arrange_track_record_audio_summary();
 arrange_arm_owned=1;
 if(!arrange_arm_midi&&!arrange_arm_audio){unsigned none[3]={32,32,32};(void)sample_record_ui_track_routes(2,32,none,arrange_arm_input_source);}
 else if(!arrange_track_record_prepare()){arrange_arm_midi=midi;arrange_arm_audio=audio;arrange_arm_source=source;arrange_arm_owned=owned;arrange_arm_input_source=old_input;memcpy(arrange_arm_audio_slots,saved,sizeof saved);return 0;}
 arrange_track_record_hint(id,kind);sample_record_ui_arm(0);arrange_track_record_sync();return 1;
}
static void arrange_track_record_tick(void){
 if(arrange_arm_epoch!=pt_epoch()){
  arrange_arm_epoch=pt_epoch();arrange_arm_midi=arrange_arm_audio=arrange_arm_setup=0;
  memset(arrange_arm_audio_slots,0,sizeof arrange_arm_audio_slots);arrange_source_apply=0;
  memset(&arrange_source_synth_armed,0,sizeof arrange_source_synth_armed);
  arrange_arm_owned=0;memset(arrange_record_hints,0,sizeof arrange_record_hints);arrange_track_record_sync();return;
 }
 if(arrange_arm_midi&&arrange_track_index(arrange_arm_midi)<0){arrange_arm_midi=0;sample_record_ui_arm(0);}
 for(unsigned i=0;i<3;++i)if(arrange_arm_audio_slots[i]&&arrange_track_index(arrange_arm_audio_slots[i])<0){arrange_arm_audio_slots[i]=0;sample_record_ui_arm(0);}
 arrange_track_record_audio_summary();
 if(arrange_menu==18&&arrange_arm_setup&&arrange_track_index(arrange_arm_setup)<0){arrange_arm_setup=0;arrange_source_apply=0;arrange_menu=0;say("Track removed; recording source cancelled");}
 if(arrange_menu==18&&arrange_source_apply){
  uint64_t id=arrange_arm_setup;arrange_arm_setup=0;
  if(arrange_track_record_set(id,arrange_source_pick)){
   if(arrange_source_pick==2||arrange_source_pick==6)for(unsigned i=0;i<32;++i)if(arrange_record_hints[i].id==id){
    if(arrange_source_pick==2)arrange_record_hints[i].synth=arrange_source_synth_draft[0];
    else arrange_record_hints[i].audio_synth=arrange_source_synth_draft[1];
    break;
   }
   arrange_source_apply=0;arrange_menu=0;say(arrange_source_pick?"Track prepared / Seq Rec then Play":"Track preparation off");
  }
  else{arrange_arm_setup=id;if(!arrange_record_prepare_pending)arrange_source_apply=0;}
 }
 arrange_track_record_sync();
}
static int arrange_track_record_button(unsigned settings){
 if(rear_native_busy()||atomic_load(&arrange_midi_phase)||arrange_midi_audio){say("Finish recording before preparing tracks");return 1;}
 struct pt_arr_track t;struct pt_arrangement a;
 if(!pt_arr_info(&a)||a.read_only||!pt_arr_track_at((unsigned)arrange_row,&t)){say("Select an existing track first");return 1;}
 unsigned kind=arrange_track_record_kind(t.id);
 if(!settings&&!kind){
  if(t.synth_slot)kind=2;
  else settings=1;
 }
 if(settings){
  arrange_arm_setup=t.id;
  arrange_source_pick=kind;arrange_source_apply=0;arrange_menu=18;
  arrange_source_synth_draft[0]=arrange_record_preferred_synth(t.id,0);
  arrange_source_synth_draft[1]=arrange_record_preferred_synth(t.id,1);
  repaint(screen);return 1;
 }
 if(arrange_track_record_prepared(t.id)){
  if(!arrange_track_record_set(t.id,0)){repaint(screen);return 1;}
  arrange_track_record_hint(t.id,kind);
  say("Track preparation off");
 }else if(arrange_track_record_set(t.id,kind))say("Track prepared / Seq Rec then Play");
 repaint(screen);return 1;
}
static void arrange_track_record_paint(void*g,uint64_t id,unsigned index,int y){
 unsigned phase=atomic_load(&arrange_midi_phase);
 unsigned prepared=arrange_track_record_prepared(id);
 unsigned recording=(id&&id==arrange_arm_midi&&phase==2);
 if(phase&&index==arrange_midi_lane){prepared=1;if(phase==2)recording=1;}
 struct sample_record_arrange_preview preview;sample_record_ui_preview(&preview);
 for(unsigned i=0;i<preview.count;++i)if(preview.group[i].track==index){
  prepared=1;if(arrange_record_take&&preview.state==SAMPLE_RECORD_RUNNING)recording=1;
 }
 if(!prepared)return;
 colour(g,0xffff5050u);rect(g,60,y+3,5,1);rect(g,59,y+4,7,5);rect(g,60,y+9,5,1);
 if(!recording){colour(g,0xff181818u);rect(g,61,y+5,3,3);}
}
