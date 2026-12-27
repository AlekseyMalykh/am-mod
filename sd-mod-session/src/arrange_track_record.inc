/* UI owner. This is a destination shortcut over the existing recorder, not a
 * second capture engine. No XPJ schema change; project changes clear all arms. */
static struct {uint64_t id;unsigned kind;} arrange_record_hints[32];
/* Stable destination IDs for Synth Audio, Rear L/ST and Rear R. */
static uint64_t arrange_arm_audio_slots[3];
static unsigned arrange_source_pick,arrange_source_apply,arrange_record_prepare_pending;
static int arrange_arm_input_source=1;
static const char*const arrange_source_names[]={"Off","Pads MIDI","Synth MIDI","Rear Stereo","Rear L","Rear R","Synth Audio","USB Stereo","USB L","USB R","Mic"};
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
 for(unsigned i=0;i<32;++i)if(arrange_record_hints[i].id==id||!arrange_record_hints[i].id||arrange_track_index(arrange_record_hints[i].id)<0){arrange_record_hints[i].id=id;arrange_record_hints[i].kind=kind;return;}
}
static unsigned arrange_track_record_kind(uint64_t id){
 for(unsigned i=0;i<32;++i)if(arrange_record_hints[i].id==id)return arrange_record_hints[i].kind;
 /* Recording preferences belong to the row, never to its existing blocks. */
 return 0;
}
static void arrange_track_record_sync(void){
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
 sample_record_ui_minimize(1);arrange_record_mini_was=1;return 1;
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
  arrange_arm_owned=0;memset(arrange_record_hints,0,sizeof arrange_record_hints);arrange_track_record_sync();return;
 }
 if(arrange_arm_midi&&arrange_track_index(arrange_arm_midi)<0){arrange_arm_midi=0;sample_record_ui_arm(0);}
 for(unsigned i=0;i<3;++i)if(arrange_arm_audio_slots[i]&&arrange_track_index(arrange_arm_audio_slots[i])<0){arrange_arm_audio_slots[i]=0;sample_record_ui_arm(0);}
 arrange_track_record_audio_summary();
 if(arrange_menu==18&&arrange_arm_setup&&arrange_track_index(arrange_arm_setup)<0){arrange_arm_setup=0;arrange_source_apply=0;arrange_menu=0;say("Track removed; recording source cancelled");}
 if(arrange_menu==18&&arrange_source_apply){
  uint64_t id=arrange_arm_setup;arrange_arm_setup=0;
  if(arrange_track_record_set(id,arrange_source_pick)){arrange_source_apply=0;arrange_menu=0;say("Track source saved / Sample Rec: prepare");}
  else{arrange_arm_setup=id;if(!arrange_record_prepare_pending)arrange_source_apply=0;}
 }
 arrange_track_record_sync();
}
static int arrange_track_record_button(unsigned settings){
 if(rear_native_busy()||atomic_load(&arrange_midi_phase)||arrange_midi_audio){say("Finish recording before preparing tracks");return 1;}
 struct pt_arr_track t;struct pt_arrangement a;
 if(!pt_arr_info(&a)||a.read_only||!pt_arr_track_at((unsigned)arrange_row,&t)){say("Select an existing track first");return 1;}
 unsigned kind=arrange_track_record_kind(t.id);
 if(!settings&&!kind){say("Shift+Sample Rec: choose track source");return 1;}
 if(settings){
  if(!sample_record_ui_arranging())arrange_record_open();
  if(!sample_record_ui_arranging())return 1;
  sample_record_ui_arm(0);sample_record_ui_minimize(1);arrange_arm_setup=t.id;
  arrange_source_pick=kind;arrange_source_apply=0;arrange_menu=18;
  say("Choose this track's recording source");repaint(screen);return 1;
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
