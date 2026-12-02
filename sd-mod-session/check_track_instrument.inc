/* Track assignment changes playback, never the recorded pattern payload. */
{
 pt_reset();pt_expect_epoch(0);assert(pt_capture(notes,3,7680,1,"program",map,outputs,0));
 uint64_t row1=0,row2=0,clip1=0,clip2=0;assert(pt_arr_add_track("Piano",&row1)&&pt_arr_add_track("Bass",&row2));
 assert(pt_arr_add_clip(row1,0,0,7680,&clip1)&&pt_arr_add_clip(row2,0,0,7680,&clip2));
 pt_archive_save(nullptr,nullptr,original);auto source_bytes=written;
 pt_track_instrument target{};std::strcpy(target.program,"program");target.pad=16;
 auto receipt=pt_serial();assert(!pt_arr_set_instrument(row1,&target,pt_epoch()+1,receipt)&&pt_serial()==receipt);
 assert(pt_arr_set_instrument(row1,&target,pt_epoch(),receipt));
 assert(!pt_arr_set_instrument(row1,&target,pt_epoch(),receipt));
 unsigned heard=999;assert(pt_arr_audition_target(clip1,0,"program",&heard)==1&&heard==16);
 assert(pt_arr_audition_target(clip2,0,"program",&heard)==2&&heard==0);
 assert(!pt_arr_audition_target(clip1,0,"other",&heard));
 PreparedArrangement p;assert(pt_prepare_song(p));for(const auto&n:p.notes)assert(p.targets[n.target].pad==(n.track==row1?16u:0u));
 assert(pt_history(-1));pt_track_instrument got{};assert(pt_arr_instrument(row1,&got)&&!got.program[0]);assert(pt_history(1));assert(pt_arr_instrument(row1,&got)&&got.pad==16);
 pt_archive_save(nullptr,nullptr,original);assert(written==source_bytes&&arrangement_written.compare(0,5,"AAR4 ")==0);
 Input saved(written);saved.song(arrangement_written);read(saved);pt_expect_epoch(0);assert(pt_arr_instrument(row1,&got)&&got.pad==16);
 pt_entry entry;assert(pt_info(0,&entry));int muted=0;assert(pt_pattern_row_toggle(0,0,entry.revision,&muted)&&muted==1);
 assert(pt_prepare_song(p)&&p.notes.empty()); /* mute belongs to the source row, not replacement pad 16 */
 assert(pt_history(-1));assert(pt_prepare_song(p)&&!p.notes.empty());
 uint64_t blocker=0,duplicate=0;assert(pt_arr_add_clip(row1,0,7680,7680,&blocker));assert(pt_arr_duplicate(&clip1,1,&duplicate));
 pt_arr_clip copy;assert(pt_arr_clip_by_id(duplicate,&copy)&&copy.track!=row1&&pt_arr_instrument(copy.track,&got)&&got.pad==16);
 assert(pt_history(-1)&&!pt_arr_clip_by_id(duplicate,&copy));
 pt_reset();pt_expect_epoch(0);
 std::cout<<"PASS track instruments: independent lane targets, exact payload retained, source-row mute, single Undo/Redo, archive reload, stale refusal, duplicated lane inherits assignment and paired audition resolution.\n";
}
