{
 pt_reset();pt_expect_epoch(0);pt_arrangement a;assert(pt_arr_info(&a));
 int map[128];std::fill(map,map+128,-1);map[0]=36;map[17]=42;map[127]=75;
 step_event drums[3]{};for(unsigned i=0;i<3;++i){drums[i].type=3;drums[i].time=i*240;float v=.5f;std::memcpy(drums[i].data,&v,4);std::int64_t gate=120;std::memcpy(drums[i].data+24,&gate,8);drums[i].data[32]=(unsigned char)(i==0?36:i==1?42:75);drums[i].data[34]=100;}
 uint64_t clip=0;auto serial_before=pt_serial();assert(pt_arr_record_pads(0,0,960,drums,3,"program",map,pt_epoch(),a.revision,&clip));
 assert(pt_serial()==serial_before+1&&pt_arr_info(&a)&&a.tracks==1&&a.clips==1);pt_arr_clip c;assert(pt_arr_clip_by_id(clip,&c));
 pr_note out[3];assert(pt_notes(0,out,3,nullptr)==3&&out[0].sound==0&&out[1].sound==17&&out[2].sound==127);
 PreparedArrangement prepared;assert(pt_prepare_song(prepared)&&prepared.targets.size()==3&&prepared.notes.size()==3);
 assert(pt_history(-1)&&!pt_count());assert(pt_arr_info(&a)&&!a.tracks&&!a.clips);assert(pt_history(1));
 pt_archive_save(nullptr,nullptr,original);Input archive(written);archive.song(arrangement_written);pt_reset();read(archive);pt_expect_epoch(0);
 assert(pt_arr_clip_by_id(clip,&c)&&pt_notes(0,out,3,nullptr)==3&&out[2].sound==127&&out[1].event.time==240);
 assert(pt_arr_info(&a));serial_before=pt_serial();assert(!pt_arr_record_pads(c.track,960,960,drums,3,"program",map,pt_epoch(),a.revision-1,&clip)&&pt_serial()==serial_before);
 map[1]=36;assert(!pt_arr_record_pads(c.track,960,960,drums,3,"program",map,pt_epoch(),a.revision,&clip)&&pt_serial()==serial_before);map[1]=-1;
 for(int fail=0;fail<256;++fail){pt_reset();pt_expect_epoch(0);assert(pt_arr_info(&a));serial_before=pt_serial();fail_after=fail;
  int ok=pt_arr_record_pads(0,0,960,drums,3,"program",map,pt_epoch(),a.revision,&clip);fail_after=-1;if(ok)break;
  assert(pt_serial()==serial_before&&pt_arr_info(&a)&&!a.clips&&!a.tracks&&!pt_count());}
 std::cout<<"PASS Pads Store: three bank routes, prepared playback, archive reload, one Undo/Redo, stale/ambiguous map rejection and allocation failure atomicity.\n";
}

{
 // A legacy one-pad pattern has no stored route for A02. Extension needs a verified matching Program.
 pt_reset();pt_expect_epoch(0);Library legacy;LibraryEntry entry;entry.name="Legacy one pad";Route route;route.program_key="program";route.pad=0;route.source_note=36;
 PatternEvent event;event.id=1;event.route=0;event.native.type=3;event.native.data[32]=36;event.native.data[34]=100;float velocity=.6f;std::memcpy(event.native.data,&velocity,4);std::int64_t gate=120;std::memcpy(event.native.data+24,&gate,8);
 assert(Pattern::restore(1,0,1,960,{route},{event},nullptr,entry.pattern)==Result::ok);legacy.entries.push_back(entry);legacy.next=2;Input archive(library_encode(legacy));read(archive);pt_expect_epoch(0);
 int targets[128];pr_note note;assert(pt_notes(0,&note,1,nullptr)==1&&pt_pad_targets(0,targets)==1);note.sound=1;step_event encoded;auto stable=pt_serial();
 for(unsigned probe:{2u,3u,4u}){pad_mapping_probe=probe;assert(!pt_encode(0,&note,&encoded)&&pt_pad_targets(0,targets)==1&&pt_serial()==stable);}
 pad_mapping_probe=1;assert(pt_pad_targets(0,targets)==2&&targets[1]==42&&pt_encode(0,&note,&encoded)&&encoded.data[32]==42&&pt_serial()==stable);
 pt_entry info;assert(pt_info(0,&info));pr_plan plan{};plan.revision=info.revision;plan.removed=&event.native;plan.removed_count=1;plan.added=&encoded;plan.added_count=1;
 assert(pt_commit(0,&plan)&&pt_notes(0,&note,1,nullptr)==1&&note.sound==1&&pt_serial()==stable+1);assert(pt_history(-1)&&pt_notes(0,&note,1,nullptr)==1&&note.sound==0&&pt_note_number(0,1)==42);assert(pt_history(1));
 pt_archive_save(nullptr,nullptr,original);Input saved(written);pad_mapping_probe=0;pt_reset();read(saved);assert(pt_notes(0,&note,1,nullptr)==1&&note.sound==1&&pt_note_number(0,1)==42);
 std::cout<<"PASS legacy single-pad vertical move: verified Program/map only, preview read-only, new route/event one Undo, archive retains destination; wrong Program, changed mapping and ambiguity refuse\n";
}
