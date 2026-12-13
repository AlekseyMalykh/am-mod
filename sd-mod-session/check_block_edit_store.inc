{
 pt_reset();pt_expect_epoch(0);
 int mapping[128],bus[128];for(int i=0;i<128;++i){mapping[i]=i;bus[i]=1;}
 auto capture_note=[&](int sound,int64_t at,int64_t duration,int64_t length){
  pr_note n{};n.sound=sound;n.event.type=3;n.event.time=at;n.event.data[32]=(unsigned char)mapping[sound];n.event.data[34]=100;
  float v=.75f;std::memcpy(n.event.data,&v,4);std::memcpy(n.event.data+24,&duration,8);
  assert(pt_capture(&n,1,length,1,"block-edit-kit",mapping,bus,0));
 };
 capture_note(0,0,1200,960);capture_note(16,120,120,480);
 uint64_t row,other,a,b,other_clip;assert(pt_arr_add_track("Join",&row)&&pt_arr_add_track("Other",&other));
 assert(pt_arr_add_clip(row,0,0,1920,&a)&&pt_arr_add_clip(row,1,1920,960,&b)&&pt_arr_add_clip(other,0,0,960,&other_clip));
 pt_arrangement song;assert(pt_arr_info(&song));
 // Offset/partial/repeat semantics: split away the first quarter of the left block.
 uint64_t offset_clip;assert(pt_arr_cut(a,240,&offset_clip));assert(pt_arr_remove(a));a=offset_clip;
 PreparedArrangement before;assert(pt_prepare_song(before));auto old_count=pt_count();auto receipt=pt_serial();
 assert(pt_arr_join(b,a)&&pt_serial()==receipt+1); // reversed argument order is accepted
 pt_arr_clip merged,foreign;assert(pt_arr_clip_by_id(a,&merged)&&merged.start==240&&merged.length==2640&&merged.offset==0);
 assert(!pt_arr_clip_by_id(b,&foreign)&&pt_arr_clip_by_id(other_clip,&foreign)&&foreign.length==960);
 PreparedArrangement after;assert(pt_prepare_song(after)&&before.notes.size()==after.notes.size());
 for(unsigned i=0;i<before.notes.size();++i){assert(!std::memcmp(&before.notes[i].native,&after.notes[i].native,sizeof(step_event)));
  const auto&x=before.targets[before.notes[i].target];const auto&y=after.targets[after.notes[i].target];assert(x.program_key==y.program_key&&x.pad==y.pad&&x.source_note==y.source_note&&x.synth_track==y.synth_track);}
 assert(pt_count()==old_count+1&&pt_history(-1)&&pt_arr_clip_by_id(a,&merged)&&merged.length==1680&&pt_arr_clip_by_id(b,&foreign)&&pt_count()==old_count);
 assert(pt_history(1)&&pt_arr_clip_by_id(a,&merged)&&merged.length==2640&&!pt_arr_clip_by_id(b,&foreign));
 assert(pt_history(-1));receipt=pt_serial();assert(!pt_arr_join(a,other_clip)&&pt_serial()==receipt);
 assert(pt_arr_move(b,row,3000));receipt=pt_serial();assert(!pt_arr_join(a,b)&&pt_serial()==receipt);assert(pt_history(-1));
 // Allocate-failure injection must not leave a pattern or lose either source block.
 unsigned failures_join=0;
 for(int fail=0;fail<256;++fail){auto stable=pt_serial();fail_after=fail;int ok=pt_arr_join(a,b);fail_after=-1;
  if(ok){assert(pt_history(-1));break;}
  ++failures_join;assert(pt_serial()==stable&&pt_count()==old_count&&pt_arr_clip_by_id(a,&merged)&&pt_arr_clip_by_id(b,&foreign));
 }
 assert(failures_join>0&&pt_arr_join(a,b));
 pt_archive_save(nullptr,nullptr,original);Input joined_archive(written);joined_archive.song(arrangement_written);
 pt_reset();pt_expect_epoch(0);read(joined_archive);assert(pt_arr_clip_by_id(a,&merged)&&merged.length==2640);
 assert(pt_arr_info(&song));auto old_song_length=song.length;
 assert(pt_arr_edit_clip(a,row,merged.start,old_song_length+960,song.revision));assert(pt_arr_info(&song)&&song.length==merged.start+old_song_length+960);
 assert(pt_history(-1)&&pt_arr_info(&song)&&song.length==old_song_length);
 // Paste growth also changes just the edited placement, in the same history entry.
 pt_reset();pt_expect_epoch(0);assert(pt_capture(nullptr,0,240,1,"block-edit-kit",mapping,bus,3));
 assert(pt_arr_add_track("Paste",&row)&&pt_arr_add_track("Shared",&other));
 assert(pt_arr_add_clip(row,0,0,240,&a)&&pt_arr_add_clip(other,0,0,240,&other_clip));
 pt_entry empty;assert(pt_info(0,&empty));step_event added[2]{};
 for(unsigned i=0;i<2;++i){added[i].type=3;added[i].time=i?1920:0;added[i].data[32]=0;added[i].data[34]=100;float v=.5f;std::memcpy(added[i].data,&v,4);int64_t gate=480;std::memcpy(added[i].data+24,&gate,8);}
 pr_plan plan{};plan.revision=empty.revision;plan.added=added;plan.added_count=2;plan.paste_length=2400;
 receipt=pt_serial();assert(pt_commit_clip(0,&plan,a,receipt)&&pt_serial()==receipt+1);
 assert(pt_arr_clip_by_id(a,&merged)&&merged.length==2400&&pt_arr_clip_by_id(other_clip,&foreign)&&foreign.length==240);
 assert(pt_history(-1)&&pt_info(0,&empty)&&empty.length==240&&!empty.count&&pt_arr_clip_by_id(a,&merged)&&merged.length==240);
 assert(pt_history(1)&&pt_arr_clip_by_id(a,&merged)&&merged.length==2400);assert(pt_history(-1));
 capture_note(16,0,120,480);assert(pt_arr_add_clip(row,1,480,480,&b));assert(pt_info(0,&empty));plan.revision=empty.revision;
 receipt=pt_serial();assert(!pt_commit_clip(0,&plan,a,receipt)&&pt_serial()==receipt&&pt_info(0,&empty)&&empty.length==240&&!empty.count);
 assert(!pt_commit_clip(0,&plan,a,receipt-1)&&pt_serial()==receipt);
 plan.paste_length=0;assert(!pt_commit_clip(0,&plan,UINT64_MAX,receipt)&&pt_serial()==receipt);
 // Notes outside the placed window must not introduce false route conflicts.
 pt_reset();pt_expect_epoch(0);capture_note(0,0,120,960);mapping[0]=1;mapping[1]=0;capture_note(0,480,120,960);
 assert(pt_arr_add_track("Trimmed join",&row)&&pt_arr_add_clip(row,0,0,240,&a)&&pt_arr_add_clip(row,1,240,240,&b));
 assert(pt_arr_join(a,b)&&pt_arr_clip_by_id(a,&merged)&&merged.length==480);
 pt_reset();pt_expect_epoch(0);
 puts("PASS block editing Store: distinct adjacent MIDI patterns flatten offsets/repeats with exact playback/gates/routes; one Undo/Redo, archive, allocation rollback, row/gap refusal; block/song length atomic; paste grows only current placement with overlap/stale rollback");
}
