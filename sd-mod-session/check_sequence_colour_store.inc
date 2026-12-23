{
 pt_reset();pt_expect_epoch(0);step_event note{};note.type=3;note.data[32]=0;note.data[34]=100;
 float velocity=.7f;std::memcpy(note.data,&velocity,4);
 uint64_t first,second,third;auto receipt=pt_serial();
 assert(pt_arr_add_sequence_copy_coloured(0,0,3,&note,1,960,"program",map,120,0x8830ff,&first));
 assert(pt_serial()==receipt+1&&pt_pattern_colour(0)==0x8830ff&&pt_link_seq(0)==-1);
 assert(pt_history(-1)&&pt_count()==0&&pt_history(1)&&pt_pattern_colour(0)==0x8830ff);
 pt_arr_clip clip;assert(pt_arr_clip_by_id(first,&clip));
 assert(pt_arr_add_sequence_copy_coloured(clip.track,960,3,&note,1,960,"program",map,120,0x8830ff,&second));
 assert(pt_arr_add_sequence_copy_coloured(clip.track,1920,3,&note,1,960,"program",map,120,0x00c8ff,&third));
 assert(pt_pattern_colour(0)==0x8830ff&&pt_pattern_colour(1)==0x8830ff&&pt_pattern_colour(2)==0x00c8ff);
 receipt=pt_serial();assert(!pt_arr_add_sequence_copy_coloured(clip.track,2880,3,&note,1,960,"program",map,120,0x1000000,&third)&&pt_serial()==receipt&&pt_count()==3);
 uint64_t copied;assert(pt_arr_copy_independent(first,clip.track,3840,&copied)&&pt_arr_clip_by_id(copied,&clip));
 assert(pt_pattern_colour((unsigned)pt_pattern_index(clip.pattern))==0x8830ff);
 pt_archive_save(nullptr,nullptr,original);Input saved(written);saved.song(arrangement_written);
 pt_reset();read(saved);pt_expect_epoch(0);
 assert(pt_pattern_colour(0)==0x8830ff&&pt_pattern_colour(1)==0x8830ff&&pt_pattern_colour(2)==0x00c8ff);
 assert(pt_arr_clip_by_id(copied,&clip)&&pt_pattern_colour((unsigned)pt_pattern_index(clip.pattern))==0x8830ff);
 std::cout<<"PASS Seq insertion colour: one atomic Undo/Redo, repeated source stable, new source colour leaves existing copies intact, independent copy and archive roundtrip, invalid RGB refused.\n";
}
