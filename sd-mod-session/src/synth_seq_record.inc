/* UI owner. Seq notes use persistent empty carriers and the native recorder;
 * ALSA remains the sole monitor of external notes. Arrange owns its own lease. */
int workflow_synth_record_ensure(void);
int workflow_synth_seq_recording(void){
 return atomic_load(&synth_seq_taking)||(synth_seq_requested&&synth_record_enabled&&
  am_synth_record_mode_get()==AM_SYNTH_RECORD_MIDI&&step_native_transport_state&&(step_native_transport_state()&4u));
}
static int synth_seq_context(void){
 return !(sample_record_ui_arranging&&sample_record_ui_arranging())&&
  !(song_ui_arrange_service_active&&song_ui_arrange_service_active());
}
/* UI only. Never infer the recording pad from slot order or from H16. */
int workflow_synth_seq_target(unsigned *pad,uint64_t *instrument){
 if(!synth_seq_requested||!synth_record_enabled||synth_seq_selected!=synth_seq_instrument||
    synth_record_generation!=am_synth_archive_generation()||am_synth_archive_loading()||
    am_synth_record_mode_get()!=AM_SYNTH_RECORD_MIDI||!synth_seq_context()||
    current_program()!=synth_record_program||!workflow_synth_record_target(pad))return 0;
 if(instrument)*instrument=synth_seq_instrument;
 return 1;
}
int workflow_synth_seq_select(uint64_t id){
 if(synth_seq_session&&id!=synth_seq_instrument)return 0;
 if(am_synth_record_mode_get()==AM_SYNTH_RECORD_MIDI&&step_native_transport_state&&
    (step_native_transport_state()&4u)&&synth_record_enabled&&id!=synth_seq_instrument)return 0;
 if(id!=synth_seq_selected)atomic_store_explicit(&synth_seq_published_slot,0,memory_order_release);
 synth_seq_selected=id;synth_seq_generation=am_synth_archive_generation();synth_seq_requested=1;return 1;
}
static int synth_seq_prepare(void){
 synth_seq_instrument=0;synth_seq_slot=0;
 atomic_store_explicit(&synth_seq_published_slot,0,memory_order_release);
 synth_seq_generation=am_synth_archive_generation();synth_seq_requested=1;
 if(!synth_seq_selected)return 1;
 if(!step_native_arrange_synth_prepare||!step_native_arrange_synth_prepare()||!pt_epoch||!am_synth_track_identity)return -7;
 struct am_track_synth_route route;
 if(!am_synth_track_identity(pt_epoch(),synth_seq_selected,&route)||route.carrier>=128||!route.slot)return -7;
 struct am_synth_binding binding;uint64_t revision=0;unsigned mode=0;
 if(!am_synth_archive_snapshot(&binding,&revision,&mode)||mode!=AM_SYNTH_ARCHIVE_KNOWN)return -3;
 unsigned i=0;while(i<binding.seq_count&&binding.seq[i].instrument!=synth_seq_selected)++i;
 if(i<binding.seq_count&&binding.seq[i].carrier!=route.carrier)return -7;
 if(i==binding.seq_count){
  if(i==AM_SYNTH_SEQ_BINDINGS)return -1;
  binding.seq[binding.seq_count++]=(struct am_synth_seq_binding){synth_seq_selected,(unsigned char)route.carrier};
  if(am_synth_archive_replace(&binding,revision)!=AM_SYNTH_EDIT_OK)return -3;
 }
 synth_seq_instrument=synth_seq_selected;synth_seq_slot=route.slot;synth_record_carrier=route.carrier;
 atomic_store_explicit(&synth_seq_published_slot,route.slot,memory_order_release);return 1;
}
static uint64_t synth_seq_external_keys[16];
static uint64_t synth_seq_fault_start;
static void synth_seq_release_external(void){
 void*c=(void*)atomic_load(&copy_context);
 for(unsigned i=0;i<16;++i)if(synth_seq_external_keys[i]){
  if(c&&batch_piano_record_input)(void)batch_piano_record_input(base,c,NULL,NULL,16+i,synth_seq_external_keys[i],synth_record_generation);
  synth_seq_external_keys[i]=0;
 }
}
static int synth_seq_drain(void){
 if(!synth_seq_session||!am_synth_midi_record_pop_owned)return 1;
 struct am_synth_midi_record_event e;int result=0;
 for(unsigned n=0;n<256;++n){
  result=am_synth_midi_record_pop_owned(synth_seq_session,&e);if(result<=0)break;
  unsigned i=0;
  while(i<16&&synth_seq_external_keys[i]!=e.id)++i;
  if(e.down){
   if(i<16)continue;
   i=0;while(i<16&&synth_seq_external_keys[i])++i;if(i==16)return 0;
   struct step_event note;void*c=(void*)atomic_load(&copy_context);
   if(!c||!batch_piano_record_input||!workflow_synth_record_note_value(e.note,e.velocity,&note)||
      !batch_piano_record_input(base,c,synth_record_program,&note,16+i,e.id,synth_record_generation))return 0;
   synth_seq_external_keys[i]=e.id;
  }else if(i<16){void*c=(void*)atomic_load(&copy_context);
   if(!c||!batch_piano_record_input||!batch_piano_record_input(base,c,NULL,NULL,16+i,e.id,synth_record_generation))return 0;
   synth_seq_external_keys[i]=0;
  }
 }
 return result==-2?2:result>=0;
}
static void synth_seq_finish(int drain){
 if(!synth_seq_session)return;
 if(drain&&!synth_seq_drain())synth_input_failed(-5);
 if(am_synth_midi_record_end_owned)am_synth_midi_record_end_owned(synth_seq_session);
 synth_seq_session=0;synth_seq_release_external();
}
extern void phone_native_inject_button(unsigned,unsigned) __attribute__((weak));
static void synth_seq_poll(void){
 unsigned state=step_native_transport_state?step_native_transport_state():0;
 if(!synth_seq_context()||am_synth_record_mode_get()!=AM_SYNTH_RECORD_MIDI||(state&5u)!=5u){
  atomic_store(&synth_seq_taking,0);synth_seq_finish(1);return;
 }
 if(!synth_seq_requested)return;
 if(atomic_exchange(&synth_seq_abort_request,0)||
    (synth_seq_session&&workflow_synth_record_fault_serial()!=synth_seq_fault_start))goto synth_seq_abort;
 if((!synth_record_enabled||synth_seq_selected!=synth_seq_instrument)&&workflow_synth_record_ensure()<=0)goto synth_seq_abort;
 atomic_store(&synth_seq_taking,1);
 if(!synth_seq_session&&am_synth_midi_record_begin_owned&&pt_epoch){
  synth_seq_session=am_synth_midi_record_begin_owned(am_synth_archive_generation(),pt_epoch(),synth_seq_instrument);
  synth_seq_fault_start=workflow_synth_record_fault_serial();
 }
 int status=synth_seq_drain();
 if(status==2){atomic_store(&synth_seq_taking,0);synth_seq_finish(0);synth_seq_requested=0;return;}
 if(synth_seq_session&&!status){
  goto synth_seq_abort;
 }
 return;
synth_seq_abort:
 atomic_store(&synth_seq_taking,0);synth_seq_finish(0);synth_seq_requested=0;synth_input_failed(-5);
 if(phone_native_inject_button){phone_native_inject_button(0x51,1);phone_native_inject_button(0x51,0);}
}
