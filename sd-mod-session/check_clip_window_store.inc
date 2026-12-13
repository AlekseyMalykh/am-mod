{
 pt_reset();pt_expect_epoch(0);int mapping[128],bus[128];for(int i=0;i<128;++i){mapping[i]=i;bus[i]=1;}
 pr_note note{};note.sound=0;note.event.type=3;note.event.data[34]=100;float velocity=.7f;std::memcpy(note.event.data,&velocity,4);int64_t gate=120;std::memcpy(note.event.data+24,&gate,8);
 assert(pt_capture(&note,1,960,1,"window-kit",mapping,bus,0));pt_entry original_pattern;assert(pt_info(0,&original_pattern));
 uint64_t row,other,a,b;assert(pt_arr_add_track("Window",&row)&&pt_arr_add_track("Original",&other));
 assert(pt_arr_add_clip(row,0,0,2400,&a)&&pt_arr_add_clip(other,0,0,960,&b));
 pr_note view[8];auto serial=pt_serial();assert(pt_clip_notes(a,view,8,nullptr)==3&&pt_serial()==serial);
 assert(view[0].event.time==0&&view[1].event.time==960&&view[2].event.time==1920&&pt_clip_notes(a,view,2,nullptr)<0);
 assert(pt_clip_notes(a,view,8,nullptr)==3);step_event removed=view[1].event,added=removed;added.time=1200;
 pr_plan plan{};plan.revision=original_pattern.revision;plan.removed=&removed;plan.removed_count=1;plan.added=&added;plan.added_count=1;
 assert(pt_commit_clip(0,&plan,a,serial));pt_arr_clip edited,untouched;assert(pt_arr_clip_by_id(a,&edited)&&edited.length==2400&&edited.pattern!=original_pattern.id&&!edited.offset);
 assert(pt_arr_clip_by_id(b,&untouched)&&untouched.pattern==original_pattern.id&&untouched.length==960);
 assert(pt_clip_notes(a,view,8,nullptr)==3&&view[1].event.time==1200);
 assert(pt_notes(0,view,8,nullptr)==1&&view[0].event.time==0);
 assert(pt_history(-1)&&pt_arr_clip_by_id(a,&edited)&&edited.pattern==original_pattern.id&&edited.length==2400&&pt_count()==1);
 assert(pt_history(1)&&pt_arr_clip_by_id(a,&edited)&&edited.pattern!=original_pattern.id&&pt_history(-1));
 int muted=-1;assert(pt_clip_row_toggle(a,original_pattern.id,original_pattern.revision,pt_serial(),0,&muted)&&muted==1);
 uint64_t masks[2];assert(!pt_pattern_mutes_get(0,masks));assert(pt_history(-1));
 assert(pt_arr_resize(a,480)&&pt_clip_notes(a,view,8,nullptr)==1);removed=view[0].event;added=removed;added.time=240;
 assert(pt_commit_clip(0,&plan,a,pt_serial())&&pt_arr_clip_by_id(a,&edited)&&edited.length==480);
 pt_entry short_pattern;assert(pt_info((unsigned)pt_pattern_index(edited.pattern),&short_pattern)&&short_pattern.length==480);
 assert(pt_arr_add_track("Offset",&row)&&pt_arr_add_clip(row,0,0,2400,&a));uint64_t right;assert(pt_arr_cut(a,240,&right));
 assert(pt_clip_notes(right,view,8,nullptr)==2&&view[0].event.time==720&&view[1].event.time==1680);
 removed=view[0].event;added=removed;added.time=960;assert(pt_commit_clip(0,&plan,right,pt_serial()));
 assert(pt_arr_clip_by_id(right,&edited)&&edited.length==2160&&!edited.offset&&pt_clip_notes(right,view,8,nullptr)==2&&view[0].event.time==960);
 auto before_copy=edited;view[0].selected=1;view[1].selected=0;uint64_t copied=0;
 assert(pt_arr_separate_clip(right,edited.pattern,pt_serial(),view,2,1,&copied));
 assert(pt_arr_clip_by_id(right,&edited)&&edited.pattern==before_copy.pattern&&edited.offset==before_copy.offset);
 assert(pt_arr_clip_by_id(copied,&untouched)&&untouched.length==2160&&!untouched.offset&&pt_history(-1));
 pt_archive_save(nullptr,nullptr,original);Input archive(written);archive.song(arrangement_written);pt_reset();pt_expect_epoch(0);read(archive);
 assert(pt_arr_clip_by_id(right,&edited)&&edited.length==2160&&pt_clip_notes(right,view,8,nullptr)==2);
 pt_reset();pt_expect_epoch(0);assert(pt_capture(&note,1,960,1,"window-kit",mapping,bus,0));assert(pt_info(0,&original_pattern));
 assert(pt_arr_add_track("Rollback",&row)&&pt_arr_add_clip(row,0,0,2400,&a));assert(pt_clip_notes(a,view,8,nullptr)==3);
 removed=view[1].event;added=removed;added.time=1200;plan.revision=original_pattern.revision;
 unsigned failed=0;for(int fail=0;fail<256;++fail){serial=pt_serial();fail_after=fail;int ok=pt_commit_clip(0,&plan,a,serial);fail_after=-1;
  if(ok){assert(pt_history(-1));break;}++failed;assert(pt_serial()==serial&&pt_count()==1&&pt_arr_clip_by_id(a,&edited)&&edited.pattern==original_pattern.id&&edited.length==2400);}
 assert(failed>0);pt_reset();pt_expect_epoch(0);
 puts("PASS clip-window Store: repeat/trim/offset view is read-only and block-local; note/mute edits materialize only current clip; one Undo/Redo, other placements/source intact, copy separate and archive, allocation rollback");
}
