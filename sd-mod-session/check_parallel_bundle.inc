{
 pt_reset();pt_expect_epoch(0);uint64_t pad_row,left_row,right_row;
 assert(pt_arr_add_track("Pads",&pad_row)&&pt_arr_add_track("Left",&left_row)&&pt_arr_add_track("Right",&right_row));
 pt_arrangement a;assert(pt_arr_info(&a));
 pt_arr_audio_take audio[2]{};for(unsigned i=0;i<2;++i){audio[i].track=i+1;audio[i].pad=i+8;audio[i].sources=1u<<(i+2);audio[i].tap=1;audio[i].rate=44100;audio[i].frames=11025;audio[i].start=960;audio[i].length=480;std::snprintf(audio[i].asset,sizeof audio[i].asset,"RecordInputs-parallel/%c.wav",'L'+int(i));}
 step_event note{};note.type=3;note.data[32]=36;note.data[34]=100;float velocity=.75f;std::memcpy(note.data,&velocity,4);int64_t gate=240;std::memcpy(note.data+24,&gate,8);
 int mapping[128];std::fill(mapping,mapping+128,-1);mapping[0]=36;mapping[17]=42;
 auto receipt=pt_serial();unsigned resolved[3]{};uint64_t first=0;
 // Audio is staged first. A bad Pads map must roll back that entire draft.
 mapping[1]=36;assert(!pt_arr_record_pads_bundle(0,960,480,&note,1,"parallel-program",mapping,audio,2,pt_epoch(),a.revision,&first,resolved));
 assert(pt_serial()==receipt&&pt_arr_info(&a)&&a.clips==0&&a.tracks==3&&pt_count()==0);mapping[1]=-1;
 assert(pt_arr_record_pads_bundle(0,960,480,&note,1,"parallel-program",mapping,audio,2,pt_epoch(),a.revision,&first,resolved));
 assert(pt_serial()==receipt+1&&resolved[0]==1&&resolved[1]==2&&pt_arr_info(&a)&&a.clips==3&&a.tracks==3);
 assert(pt_history(-1)&&pt_arr_info(&a)&&a.clips==0&&pt_count()==0&&pt_history(1)&&pt_arr_info(&a)&&a.clips==3);
 pt_reset();pt_expect_epoch(0);
 std::cout<<"PASS Pads+two-input bundle Store: exact per-source routes, invalid MIDI map rolls back already-staged audio, successful three-block publication is one Undo/Redo\n";
}
