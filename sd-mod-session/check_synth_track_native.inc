{
 phase="independent Synth tracks through accepted native Engine events";
 struct am_track_synth configs[2]={0};for(unsigned i=0;i<2;++i){configs[i].id=401+i;configs[i].carrier=14-i;configs[i].output=1+i;for(unsigned p=0;p<36;++p)configs[i].parameters[p]=(unsigned char)am_synth_instance_param_get(0,p);configs[i].parameters[0]=i*2;configs[i].parameters[5]=0;configs[i].parameters[4]=127;configs[i].parameters[6]=100;int source=51+(int)i,pad=14-(int)i;memcpy(program_data+0x12a8+pad*4,&source,4);memcpy(program_data+0x14a8+source*4,&pad,4);}
 assert(am_synth_tracks_publish(key,1,project_generation,configs,2));
 struct step_event a=event,b=event;a.data[32]=51;b.data[32]=52;
 dispatch(track_data,0,&a,NULL);dispatch(track_data,0,&b,NULL);assert(count_synth()==2&&latest()->synth_slot==2);bank_render();assert(bank_energy[1]>0&&bank_energy[2]>0);
 struct am_midi_event second;assert(am_midi_event_copy(&b,(am_midi_choice_get)(base+0x27e4230),AM_MIDI_EVENT_NOTE_ON,&second));uint16_t mask;memcpy(&mask,b.data+4,2);struct am_arrange_voice_key keep;am_arrange_voice_key_make(&keep,&second,mask,b.data+6);
 am_midi_native_arrange_reconcile(scheduler,track_data,&keep,1);assert(count_synth()==1&&latest()->synth_slot==2);
 for(unsigned i=0;i<20;++i){bank_render();}assert(bank_energy[1]<.000001f&&bank_energy[2]>0);
 due(scheduler,&a,25000);assert(count_synth()==1);due(scheduler,&b,26000);assert(!count_synth());for(unsigned i=0;i<20;++i){bank_render();}assert(bank_energy[1]<.000001f&&bank_energy[2]<.000001f);
 am_synth_tracks_clear();puts("PASS independent native Synth tracks: two accepted Engine destinations and distinct PCM buses, scoped live mute, delayed old Off and exact native due release isolation");
}
