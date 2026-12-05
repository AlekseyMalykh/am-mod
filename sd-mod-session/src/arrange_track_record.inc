/* UI owner. This is a destination shortcut over the existing recorder, not a
 * second capture engine. No XPJ schema change; project changes clear all arms. */
static struct {uint64_t id;unsigned kind;} arrange_record_hints[32];
static void arrange_track_record_hint(uint64_t id,unsigned kind){
 if(arrange_arm_epoch!=pt_epoch())arrange_track_record_tick();
 for(unsigned i=0;i<32;++i)if(arrange_record_hints[i].id==id||!arrange_record_hints[i].id||arrange_track_index(arrange_record_hints[i].id)<0){arrange_record_hints[i].id=id;arrange_record_hints[i].kind=kind;return;}
}
static unsigned arrange_track_record_kind(uint64_t id){
 for(unsigned i=0;i<32;++i)if(arrange_record_hints[i].id==id)return arrange_record_hints[i].kind;
 struct pt_track_instrument v;if(pt_arr_instrument(id,&v)&&v.synth)return 2;
 struct pt_arrangement a;unsigned audio=0,midi=0;if(!pt_arr_info(&a))return 0;
 for(unsigned i=0;i<a.clips;++i){struct pt_arr_clip c;if(pt_arr_clip_at(i,&c)&&c.track==id){if(c.audio)audio=1;else midi=1;}}
 if(audio!=midi)return audio?3:1;
 return 0; /* empty/ambiguous old row: ask for its source in the recorder */
}
static int arrange_track_record_prepare(void){
 if(arrange_arm_setup){say("Close source settings before recording");return 0;}
 int midi=arrange_track_index(arrange_arm_midi),audio=arrange_track_index(arrange_arm_audio);
 if(!arrange_arm_owned)return 1;
 if(midi<0&&audio<0){sample_record_ui_arm(0);say("Prepare a track with Sample Rec first");return 0;}
 if(!sample_record_ui_arranging()){
  struct pt_arrangement a;if(!pt_arr_info(&a)||a.read_only)return 0;
  sample_record_ui_arrange(1,(unsigned)(midi>=0?midi:audio),a.tracks);sample_record_ui_tick(1);
 }
 if(!sample_record_ui_track_setup(midi>=0?arrange_arm_source:2,midi>=0?(unsigned)midi:32,audio>=0?(unsigned)audio:32)){
  say(sample_record_ui_notice()[0]?sample_record_ui_notice():"Wait for recorder settings");return 0;
 }
 sample_record_ui_minimize(1);arrange_record_mini_was=1;return 1;
}
static int arrange_track_record_set(uint64_t id,unsigned kind){
 uint64_t midi=arrange_arm_midi,audio=arrange_arm_audio;unsigned source=arrange_arm_source,owned=arrange_arm_owned;
 if(kind==3){arrange_arm_audio=id;if(arrange_arm_midi==id)arrange_arm_midi=0;}
 else{arrange_arm_midi=id;arrange_arm_source=kind==1?0:1;if(arrange_arm_audio==id)arrange_arm_audio=0;}
 if(arrange_arm_midi&&arrange_arm_source==0&&arrange_arm_audio){
  arrange_arm_midi=midi;arrange_arm_audio=audio;arrange_arm_source=source;
  say("Pads MIDI + audio is not enabled yet; prepare one source");return 0;
 }
 arrange_arm_owned=1;
 if(!arrange_track_record_prepare()){arrange_arm_midi=midi;arrange_arm_audio=audio;arrange_arm_source=source;arrange_arm_owned=owned;return 0;}
 arrange_track_record_hint(id,kind);sample_record_ui_arm(0);return 1;
}
static void arrange_track_record_tick(void){
 if(arrange_arm_epoch!=pt_epoch()){
  arrange_arm_epoch=pt_epoch();arrange_arm_midi=arrange_arm_audio=arrange_arm_setup=0;
  arrange_arm_owned=0;memset(arrange_record_hints,0,sizeof arrange_record_hints);return;
 }
 if(arrange_arm_midi&&arrange_track_index(arrange_arm_midi)<0){arrange_arm_midi=0;sample_record_ui_arm(0);}
 if(arrange_arm_audio&&arrange_track_index(arrange_arm_audio)<0){arrange_arm_audio=0;sample_record_ui_arm(0);}
 if(arrange_arm_setup&&sample_record_ui_minimized()&&!rear_native_busy()&&!atomic_load(&arrange_midi_phase)){
  uint64_t id=arrange_arm_setup;arrange_arm_setup=0;
  unsigned kind=sample_record_ui_midi_requested()?(sample_record_ui_pads_requested()?1:2):sample_record_ui_audio_requested()?3:0;
  if(kind&&arrange_track_record_set(id,kind))say("Track prepared / Seq Rec then Play");
  else if(!kind)say("No source enabled: track not prepared");
 }
 if(!sample_record_ui_arranging())arrange_arm_setup=0;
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
  sample_record_ui_arm(0);
  if(kind&&!sample_record_ui_track_setup(kind==1?0:kind==2?1:2,kind==3?32:(unsigned)arrange_row,kind==3?(unsigned)arrange_row:32)){say("Wait for recorder settings");return 1;}
  sample_record_ui_minimize(0);arrange_arm_setup=t.id;
  say("Choose source / Shift+Sample Rec: prepare track");repaint(screen);return 1;
 }
 if(t.id==arrange_arm_midi||t.id==arrange_arm_audio){
  if(t.id==arrange_arm_midi)arrange_arm_midi=0;
  if(t.id==arrange_arm_audio)arrange_arm_audio=0;
  sample_record_ui_arm(0);
  if(arrange_arm_midi||arrange_arm_audio)(void)arrange_track_record_prepare();
  else if(sample_record_ui_arranging()){
   (void)sample_record_ui_track_setup(2,32,32);sample_record_ui_minimize(1);
  }
  say("Track preparation off");
 }else if(arrange_track_record_set(t.id,kind))say("Track prepared / Seq Rec then Play");
 repaint(screen);return 1;
}
static void arrange_track_record_paint(void*g,uint64_t id,int y){
 if(!id)return; /* recorder preview rows do not have a persisted track ID */
 if(id!=arrange_arm_midi&&id!=arrange_arm_audio)return;
 unsigned recording=(id==arrange_arm_midi&&atomic_load(&arrange_midi_phase)==2)||(id==arrange_arm_audio&&arrange_record_take&&sample_record_state()==SAMPLE_RECORD_RUNNING);
 colour(g,0xffff5050u);rect(g,60,y+3,5,1);rect(g,59,y+4,7,5);rect(g,60,y+9,5,1);
 if(!recording){colour(g,0xff181818u);rect(g,61,y+5,3,3);}
}
