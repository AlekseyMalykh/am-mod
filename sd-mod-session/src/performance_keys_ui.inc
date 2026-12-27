/* Included after synth_input_apply: all model/native access stays on UI. */
static int performance_emit(void*unused,unsigned key,const struct am_keys_note*n,int down,int64_t tick){
 (void)unused;struct synth_input_event e={0};e.key=key;e.down=down!=0;
 e.pads=(unsigned)(n->tone>>32);e.pitch=(unsigned)(n->tone>>16)&65535u;e.modifier=(unsigned)n->tone&65535u;
 e.velocity=n->velocity;e.epoch=atomic_load(&synth_input_epoch);e.generation=am_synth_archive_generation();e.at=synth_input_now();
 synth_input_tick=tick;synth_input_apply(e);synth_input_tick=-1;
 unsigned bit=1u<<key;return !down||((e.pads==2?performance_audio_keys:e.pads?pads_record_keys:synth_record_keys)&bit)!=0;
}
static unsigned performance_pattern(void){return music_performance(performance_scope,0)?music_performance(performance_scope,1):ARP_CHORD;}
static unsigned performance_rate(void){struct chord_config c;chords_get(&c);return c.repeat?chords_arp_rate_ticks[c.repeat_rate]:music_ui_repeat_ticks?music_ui_repeat_ticks():240;}
/* Arp selects the held-note pattern; Note Repeat alone opens its gate. */
static int performance_repeat_held(void){struct chord_config c;chords_get(&c);return c.repeat||(music_ui_repeat_held&&music_ui_repeat_held());}
static int performance_tick(void){
 if(!am_keys_step(&performance_keys,performance_repeat_held(),performance_pattern(),performance_rate(),synth_repeat_clock(),performance_emit,NULL)){
  synth_input_failed(-7);workflow_synth_record_stop();return 0;
 }
 return performance_keys.physical!=0;
}
static unsigned performance_chords(const struct synth_input_event*e){
 if(e->pads==1)return e->modifier>=1&&e->modifier<=128&&chords_active()&&chords_scope()==0;
 return music_performance(1,2);
}
static int performance_input(struct synth_input_event*input){
 struct synth_input_event e=*input;unsigned scope=e.pads==1?0:1;
 unsigned chords=performance_chords(&e);
 if(!performance_ready){am_keys_reset(&performance_keys);performance_ready=1;}
 if(!e.down&&(performance_keys.physical&(1u<<e.key))){
  if(!am_keys_release(&performance_keys,e.key,synth_repeat_clock(),performance_emit,NULL)){synth_input_failed(-7);workflow_synth_record_stop();}
  if(!performance_scope&&chords_active())chords_roots(performance_keys.physical&255u,-1);
  return 1;
 }
 if(!music_performance(scope,0)&&!chords&&e.pads!=2&&!performance_keys.physical)return 0;
 if(e.pads==1&&chords&&e.key>=8){chords_parameter(e.key,(int)e.down);return 1;}
 if(!e.down)return 1;
 if(performance_keys.physical&&performance_scope!=scope){synth_input_failed(-7);workflow_synth_record_stop();}
 if(!e.pads&&workflow_synth_record_ensure()<=0)return 1;
 performance_scope=scope;synth_repeat_reset();
 if(!performance_tick()&&performance_keys.physical)return 1;
 struct am_keys_note notes[CHORD_NOTES];unsigned count=1;
 int pitches[CHORD_NOTES]={e.pads==1?(e.modifier&&e.modifier<=128?(int)e.modifier-1:60):(int)e.pitch};
 if(chords){struct chord_config c;chords_get(&c);
  if(e.pads==1){uint64_t v=music_published();c.root=(int)(v&15)-1;c.tonic=(int)((v>>20)&15);c.scale=(int)((v>>24)&7);c.semi=(int)((v>>12)&255)-96;c.valid=c.root>=0;
   int n=chords_make(&c,e.key,pitches);if(n<=0)return 1;count=(unsigned)n;for(unsigned i=0;i<count;++i)pitches[i]+=60;
  }else{unsigned layout,root,scale,octave,transpose;am_synth_keys_get_cfg(&layout,&root,&scale,&octave,&transpose,NULL);(void)layout;(void)octave;(void)transpose;
   int tonic=0,mode=0;music_get_key(&tonic,&mode);if(root)tonic=(int)root-1;if(scale)mode=(int)scale-1;
   int degree=-1;for(unsigned i=0;i<7;++i)if((tonic+chords_degree(mode,i))%12==(int)e.pitch%12){degree=(int)i;break;}
   c.root=(int)e.pitch%12;c.tonic=c.root;c.scale=mode;c.semi=0;c.valid=1;
   if(degree>=0){c.tonic=tonic;int n=chords_make(&c,(unsigned)degree,pitches);count=n>0?(unsigned)n:0;int origin=(tonic-c.root+12)%12+chords_degree(mode,(unsigned)degree);for(unsigned i=0;i<count;++i)pitches[i]-=origin;}
   else{c.types=1;int n=chords_make(&c,0,pitches);count=n>0?(unsigned)n:0;}
   for(unsigned i=0;i<count;++i)pitches[i]+=(int)e.pitch;
  }
 }
 if(!count)return 1;
 for(unsigned i=0;i<count;++i){if(pitches[i]<0||pitches[i]>127){synth_input_failed(-7);return 1;}
  unsigned pitch=e.pads==1?e.pitch:(unsigned)pitches[i];unsigned modifier=e.pads==1?chords?(unsigned)pitches[i]+1:e.modifier:0;
  notes[i]=(struct am_keys_note){((uint64_t)e.pads<<32)|((uint64_t)pitch<<16)|modifier,pitches[i],e.velocity};
 }
 if(!am_keys_press(&performance_keys,e.key,notes,count,synth_repeat_clock(),performance_emit,NULL)){synth_input_failed(-7);workflow_synth_record_stop();return 1;}
 if(!scope&&chords_active())chords_roots(performance_keys.physical&255u,(int)e.key);
 performance_tick();return 1;
}

/* Adopt keys which were already down when Arp/Chords was enabled. Finish
 * the old gates before assigning the generated voices to output slots. */
static void performance_adopt(void){
 if(!synth_repeat_ready||!synth_repeat.held||performance_keys.physical)return;
 unsigned held=synth_repeat.held;struct synth_input_event events[16];memcpy(events,synth_repeat_inputs,sizeof events);
 unsigned scope=1;for(unsigned i=0;i<16;++i)if(held&(1u<<i)){scope=events[i].pads==1?0:1;break;}
 if(!music_performance(scope,0)){
  for(unsigned i=0;i<16;++i)if((held&(1u<<i))&&!performance_chords(events+i))return;
 }
 for(unsigned i=0;i<16;++i)if(held&(1u<<i)){struct synth_input_event e=events[i];e.down=0;e.at=synth_input_now();synth_input_apply(e);}
 synth_repeat_reset();
 for(unsigned i=0;i<16;++i)if(held&(1u<<i)){events[i].down=1;events[i].at=synth_input_now();if(!performance_input(events+i)){synth_input_failed(-7);workflow_synth_record_stop();break;}}
}
