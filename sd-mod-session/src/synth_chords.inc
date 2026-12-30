/* UI owner. Physical roots own press-time notes; the existing MIDI input
 * ledger records each sounding chord tone. No native Sample/Tune objects. */
static struct chord_voices synth_chord_roots;
static struct {unsigned used,pitch,audio,owner;struct am_synth_handle handle;} synth_chord_slots[16];
static int synth_chord_pool[16],synth_chord_count,synth_chord_base=48,synth_chord_arp;
static uint64_t synth_chord_session;
static float synth_chord_velocity=1;
static _Atomic unsigned synth_chord_cancel,synth_chord_error;
void workflow_synth_chords_cancel(void){atomic_store(&synth_chord_cancel,1);}
int workflow_synth_chords_error(void){return (int)atomic_load(&synth_chord_error);}
static int synth_chord_emit(int relative,int on,float velocity){
 int note=synth_chord_base+relative;if(note<0||note>127)return 0;
 unsigned slot=0;while(slot<16&&(!synth_chord_slots[slot].used||synth_chord_slots[slot].pitch!=(unsigned)note))++slot;
 if(!on){if(slot==16)return 1;if(synth_chord_slots[slot].audio){unsigned owner=synth_chord_slots[slot].owner;
   int released=owner?am_synth_instance_owned_off(owner,synth_chord_slots[slot].handle):am_synth_owned_off(synth_chord_slots[slot].handle);
   if(!released){atomic_store(&synth_chord_cancel,1);return 0;}}else workflow_synth_pad(slot,(unsigned)note,0,0);synth_chord_slots[slot].used=0;return 1;}
 if(slot<16)return 1;
 for(slot=0;slot<16&&synth_chord_slots[slot].used;++slot){}if(slot==16){atomic_store(&synth_chord_error,1);return 0;}
 unsigned value=(unsigned)lroundf(fmaxf(1.f,fminf(127.f,velocity*127.f))),audio=!workflow_synth_input_midi();
 unsigned owner=audio?synth_performance_audio_target():0;
 int ok;
 if(!audio)ok=workflow_synth_record_ensure()>0&&workflow_synth_pad(slot,(unsigned)note,value,1);
 else if(!owner)ok=am_synth_owned_on((unsigned)note,value,&synth_chord_slots[slot].handle);
 else ok=owner<AM_SYNTH_INSTANCES&&am_synth_instance_preview_on&&am_synth_instance_owned_off&&
     am_synth_instance_preview_on(owner,(unsigned)note,value,&synth_chord_slots[slot].handle);
 if(ok)synth_chord_slots[slot].owner=owner;
 if(ok){synth_chord_slots[slot].used=1;synth_chord_slots[slot].pitch=(unsigned)note;synth_chord_slots[slot].audio=audio;}return ok;
}
static void synth_chord_silence(void){for(unsigned n=0;n<16;++n)if(synth_chord_slots[n].used)synth_chord_emit((int)synth_chord_slots[n].pitch-synth_chord_base,0,1);}
static void synth_chord_service(void){if(!atomic_exchange(&synth_chord_cancel,0))return;synth_chord_silence();memset(&synth_chord_roots,0,sizeof synth_chord_roots);synth_chord_count=synth_chord_arp=0;chords_roots(0,-1);}
static void synth_chord_refresh(void){
 if(!synth_chord_roots.held||!chords_active()||chords_scope()!=1)return;
 struct chord_config c;chords_get(&c);struct chord_voices next=synth_chord_roots;
 int off[CHORD_POOL_NOTES],on[CHORD_POOL_NOTES],a=0,b=0;
 if(!chords_revoice(&next,&c,off,on,&a,&b,CHORD_POOL_NOTES)){atomic_store(&synth_chord_error,1);return;}
 for(unsigned i=0;i<241;++i)if(next.references[i]&&(synth_chord_base+(int)i-120<0||synth_chord_base+(int)i-120>127)){atomic_store(&synth_chord_error,2);return;}
 atomic_store(&synth_chord_error,0);
 if(!a&&!b){synth_chord_roots=next;return;}
 if(synth_chord_arp)synth_chord_silence();
 for(int i=0;i<a;++i){
  if(!synth_chord_arp)synth_chord_emit(off[i],0,1);
  for(int k=0;k<synth_chord_count;++k)if(synth_chord_pool[k]==off[i]){memmove(synth_chord_pool+k,synth_chord_pool+k+1,(size_t)(--synth_chord_count-k)*sizeof(int));break;}
 }
 synth_chord_roots=next;
 for(int i=0;i<b;++i){synth_chord_pool[synth_chord_count++]=on[i];if(!synth_chord_arp)synth_chord_emit(on[i],1,synth_chord_velocity);}
}
void workflow_synth_chords_tick(void){synth_chord_service();synth_chord_refresh();}
int workflow_synth_chords_arp_notes(int*out,unsigned capacity,float*velocity){synth_chord_service();if(!out||!capacity)return 0;unsigned n=(unsigned)synth_chord_count;if(n>capacity)n=capacity;for(unsigned i=0;i<n;++i)out[i]=synth_chord_pool[i];if(velocity)*velocity=1;return (int)n;}
int workflow_synth_chords_arp_emit(int note,int on,float velocity){synth_chord_service();return synth_chord_emit(note,on,velocity);}
void workflow_synth_chords_arp_gate(int on,int enabled){
 synth_chord_service();if(enabled<=0){synth_chord_silence();memset(&synth_chord_roots,0,sizeof synth_chord_roots);synth_chord_count=0;chords_roots(0,-1);synth_chord_arp=0;return;}
 if((on!=0)==synth_chord_arp)return;
 synth_chord_silence();synth_chord_arp=on!=0;
 if(!on)for(int i=0;i<synth_chord_count;++i)synth_chord_emit(synth_chord_pool[i],1,1);
}
void workflow_synth_chords_pad(unsigned pad,unsigned down,unsigned velocity,uint64_t serial){
 synth_chord_service();if(pad>=16)return;if(pad>=8){if(!down||(chords_active()&&chords_scope()==1&&serial==chords_session())){chords_parameter(pad,down);synth_chord_refresh();}return;}
 if(down&&(!chords_active()||chords_scope()!=1||serial!=chords_session()))return;
 if(serial!=synth_chord_session){if(!down)return;synth_chord_silence();memset(&synth_chord_roots,0,sizeof synth_chord_roots);synth_chord_count=0;synth_chord_session=serial;unsigned base=48;am_synth_pad_info(0,&base);synth_chord_base=(int)base;}
 synth_chord_refresh();if(down)synth_chord_velocity=(float)velocity/127.f;
 struct chord_config config;chords_get(&config);struct chord_voices next=synth_chord_roots;int notes[CHORD_NOTES];int count=chords_transition(&next,&config,pad,down!=0,notes);
 if(down){if(synth_chord_count+count>16){atomic_store(&synth_chord_error,1);return;}for(int i=0;i<count;++i)if(synth_chord_base+notes[i]<0||synth_chord_base+notes[i]>127){atomic_store(&synth_chord_error,2);return;}atomic_store(&synth_chord_error,0);}
 synth_chord_roots=next;
 for(int i=0;i<count;++i){if(down){synth_chord_pool[synth_chord_count++]=notes[i];if(!synth_chord_arp)synth_chord_emit(notes[i],1,(float)velocity/127.f);}else{if(!synth_chord_arp)synth_chord_emit(notes[i],0,1);for(int k=0;k<synth_chord_count;++k)if(synth_chord_pool[k]==notes[i]){memmove(synth_chord_pool+k,synth_chord_pool+k+1,(size_t)(synth_chord_count-k-1)*sizeof(int));--synth_chord_count;break;}}}
 chords_roots(synth_chord_roots.held,down?(int)pad:-1);if(!synth_chord_count)synth_chord_silence();
}
