/* Reproduce the device: 31 retained note patterns plus an unused empty entry. */
{
 pt_reset();pt_expect_epoch(0);int map[128];std::fill(map,map+128,-1);map[0]=36;step_event note{};note.type=3;note.data[32]=36;note.data[34]=100;float velocity=.6f;std::memcpy(note.data,&velocity,4);std::int64_t gate=120;std::memcpy(note.data+24,&gate,8);
 std::vector<std::pair<Id,step_event>>retained;
 for(unsigned i=0;i<31;++i){pt_arrangement a;assert(pt_arr_info(&a));Id clip;note.time=i;assert(pt_arr_record_pads(0,0,960,&note,1,"program",map,pt_epoch(),a.revision,&clip));pt_arr_clip c;assert(pt_arr_clip_by_id(clip,&c));retained.push_back({c.pattern,note});assert(pt_library_keep(c.pattern,1,pt_serial()));assert(pt_arr_remove_track(c.track));}
 Id empty;assert(pt_arr_new_pattern(0,0,0,960,&empty));pt_arr_clip c;assert(pt_arr_clip_by_id(empty,&c)&&pt_arr_remove_track(c.track));pt_arrangement a;assert(pt_count()==32&&pt_arr_info(&a)&&!a.tracks&&!a.clips);
 auto stable=pt_serial();pt_archive_save(nullptr,nullptr,original);auto library_before=written,song_before=arrangement_written;
 assert(pt_arr_pattern_room(1)==1&&pt_serial()==stable&&pt_count()==32);pt_archive_save(nullptr,nullptr,original);assert(written==library_before&&arrangement_written==song_before);
 fail_after=0;assert(pt_arr_pattern_room(1)==-1);fail_after=-1;assert(pt_serial()==stable&&pt_count()==32);
 note.time=120;Id recorded;assert(pt_arr_record_pads(0,0,960,&note,1,"program",map,pt_epoch(),a.revision,&recorded)&&pt_serial()==stable+1&&pt_count()==32&&pt_arr_pattern_room(1)==0);
 for(const auto&e:retained){int index=pt_pattern_index(e.first);pr_note saved;assert(index>=0&&pt_notes((unsigned)index,&saved,1,nullptr)==1&&!std::memcmp(&saved.event,&e.second,sizeof e.second));}
 assert(pt_history(-1)&&pt_arr_pattern_room(1)==1&&pt_arr_info(&a)&&!a.clips&&!a.tracks&&pt_count()==32);assert(pt_history(1)&&pt_arr_pattern_room(1)==0&&pt_arr_info(&a)&&a.clips==1);
 std::cout<<"PASS capacity preflight: full count with reclaimable empty entry allows take, zero preview/history writes, 31 retained note patterns byte-exact, one Undo restores empty slot, real full refuses, allocation failure preserves Store\n";
}
{
 // A shared block also needs a fresh pattern; cleanup must not leave stale iterators.
 pt_reset();pt_expect_epoch(0);int map[128];std::fill(map,map+128,-1);map[0]=36;step_event note{};note.type=3;note.data[32]=36;note.data[34]=100;float velocity=.6f;std::memcpy(note.data,&velocity,4);std::int64_t gate=120;std::memcpy(note.data+24,&gate,8);
 Id target=0,reference=0;pt_arr_clip c;for(unsigned i=0;i<31;++i){pt_arrangement a;assert(pt_arr_info(&a));Id clip;assert(pt_arr_record_pads(0,0,960,&note,1,"program",map,pt_epoch(),a.revision,&clip)&&pt_arr_clip_by_id(clip,&c));if(!i){target=clip;assert(pt_arr_copy(target,c.track,1920,&reference));}else {assert(pt_library_keep(c.pattern,1,pt_serial()));assert(pt_arr_remove_track(c.track));}}
 Id empty;assert(pt_arr_new_pattern(0,0,0,960,&empty)&&pt_arr_clip_by_id(empty,&c)&&pt_arr_remove_track(c.track));auto stable=pt_serial();assert(pt_count()==32&&pt_arr_pattern_room(1)==1);
 assert(pt_arr_record_into(target,240,480,&note,1,"program",map,0,pt_epoch(),stable)&&pt_serial()==stable+1&&pt_count()==32);pt_arr_clip other;assert(pt_arr_clip_by_id(target,&c)&&pt_arr_clip_by_id(reference,&other)&&c.pattern!=other.pattern);pr_note out[2];assert(pt_notes((unsigned)pt_pattern_index(c.pattern),out,2,nullptr)==2&&pt_notes((unsigned)pt_pattern_index(other.pattern),out,2,nullptr)==1);
 assert(pt_history(-1)&&pt_arr_pattern_room(1)==1&&pt_arr_clip_by_id(target,&c)&&c.pattern==other.pattern);
 std::cout<<"PASS shared record clone reclaims only unused empty entry, safe target reacquisition, prior reference preserved and one Undo\n";
}
