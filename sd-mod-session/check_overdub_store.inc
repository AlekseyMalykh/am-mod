{
 pt_reset();pt_expect_epoch(0);pt_arrangement a;assert(pt_arr_info(&a));
 int map[128];std::fill(map,map+128,-1);map[0]=36;map[17]=42;map[127]=75;
 step_event drums[3]{};for(unsigned i=0;i<3;++i){drums[i].type=3;drums[i].time=i*240;float v=.5f;std::memcpy(drums[i].data,&v,4);std::int64_t gate=i?120:600;std::memcpy(drums[i].data+24,&gate,8);drums[i].data[32]=(unsigned char)(i==0?36:i==1?42:75);drums[i].data[34]=100;}
 uint64_t clip=0;assert(pt_arr_record_pads(0,0,960,drums,3,"program",map,pt_epoch(),a.revision,&clip));
 pt_arr_clip initial;assert(pt_arr_clip_by_id(clip,&initial));uint64_t reference=0;assert(pt_arr_copy(clip,initial.track,1920,&reference));
 step_event note=drums[1];note.time=120;std::int64_t gate=999;std::memcpy(note.data+24,&gate,8);float velocity=.87f;std::memcpy(note.data,&velocity,4);
 auto receipt=pt_serial();assert(pt_arr_record_into(clip,240,720,&note,1,"program",map,0,pt_epoch(),receipt)&&pt_serial()==receipt+1);
 pt_arr_clip changed,other;assert(pt_arr_clip_by_id(clip,&changed)&&pt_arr_clip_by_id(reference,&other)&&changed.pattern!=other.pattern&&other.pattern==initial.pattern);
 pr_note out[8];int index=pt_pattern_index(changed.pattern);assert(pt_count()==2&&pt_notes((unsigned)index,out,8,nullptr)==4);
 assert(out[2].event.time==360&&!std::memcmp(out[2].event.data,&velocity,4));std::memcpy(&gate,out[2].event.data+24,8);assert(gate==360);
 assert(pt_notes((unsigned)pt_pattern_index(other.pattern),out,8,nullptr)==3);
 assert(pt_history(-1)&&pt_arr_clip_by_id(clip,&changed)&&changed.pattern==initial.pattern&&pt_count()==1);assert(pt_history(1));
 pt_archive_save(nullptr,nullptr,original);Input archive(written);archive.song(arrangement_written);pt_reset();read(archive);pt_expect_epoch(0);
 assert(pt_arr_clip_by_id(clip,&changed)&&pt_notes((unsigned)pt_pattern_index(changed.pattern),out,8,nullptr)==4);
 receipt=pt_serial();assert(!pt_arr_record_into(clip,240,720,&note,1,"program",map,0,pt_epoch(),receipt-1)&&pt_serial()==receipt);
 assert(!pt_arr_record_into(clip,240,720,&note,1,"program",map,0,pt_epoch()-1,receipt)&&pt_serial()==receipt);
 assert(!pt_arr_record_into(clip,240,720,nullptr,0,nullptr,nullptr,0,pt_epoch(),receipt)&&pt_serial()==receipt);
 assert(pt_arr_record_into(clip,240,480,nullptr,0,nullptr,nullptr,1,pt_epoch(),receipt));
 assert(pt_arr_clip_by_id(clip,&changed)&&pt_notes((unsigned)pt_pattern_index(changed.pattern),out,8,nullptr)==2&&out[0].event.time==0&&out[1].event.time==480);
 std::memcpy(&gate,out[0].event.data+24,8);assert(gate==600); /* Replace preserves a gate starting before punch. */
 assert(pt_history(-1)&&pt_notes((unsigned)pt_pattern_index(changed.pattern),out,8,nullptr)==4);assert(pt_history(1));
 /* The other reference repeats with a nonzero offset. Only its visible window is detached. */
 assert(pt_arr_clip_by_id(reference,&other));pt_arr_clip repeated=other;repeated.length=1920;repeated.offset=240;uint64_t looped=0;assert(pt_arr_paste(&repeated,other.track,3840,&looped));
 assert(pt_arr_record_into(looped,4800,5280,nullptr,0,nullptr,nullptr,1,pt_epoch(),pt_serial()));
 assert(pt_arr_clip_by_id(looped,&changed)&&!changed.offset&&changed.length==1920);
 assert(pt_notes((unsigned)pt_pattern_index(changed.pattern),out,8,nullptr)==4&&out[0].event.time==0&&out[1].event.time==240&&out[2].event.time==720&&out[3].event.time==1680);
 assert(pt_arr_clip_by_id(reference,&other)&&other.pattern==initial.pattern&&pt_notes((unsigned)pt_pattern_index(other.pattern),out,8,nullptr)==3);
 /* Fault injection must preserve both the block and its library/history. */
 unsigned failures_into=0;
 for(int fail=0;fail<256;++fail){pt_reset();pt_expect_epoch(0);assert(pt_arr_info(&a));assert(pt_arr_record_pads(0,0,960,drums,3,"program",map,pt_epoch(),a.revision,&clip));
  receipt=pt_serial();pt_archive_save(nullptr,nullptr,original);auto before_library=written,before_song=arrangement_written;
  fail_after=fail;int ok=pt_arr_record_into(clip,240,720,&note,1,"program",map,1,pt_epoch(),receipt);fail_after=-1;if(ok)break;
  ++failures_into;assert(pt_serial()==receipt);pt_archive_save(nullptr,nullptr,original);assert(written==before_library&&arrangement_written==before_song);
 }
 assert(failures_into>10);
 /* Detach legacy Sequence links, including their currently muted rows. */
 pt_reset();pt_expect_epoch(0);sequence_mutes[4][0]=UINT64_C(1)<<17;
 assert(pt_arr_add_link(0,0,4,drums,3,960,"program",map,&clip)&&pt_arr_clip_by_id(clip,&initial));
 assert(pt_arr_record_into(clip,240,720,&note,1,"program",map,0,pt_epoch(),pt_serial())&&pt_arr_clip_by_id(clip,&changed));
 index=pt_pattern_index(changed.pattern);uint64_t muted[2];assert(changed.pattern!=initial.pattern&&pt_link_seq((unsigned)index)==-1&&pt_pattern_mutes_get((unsigned)index,muted)&&(muted[0]&(UINT64_C(1)<<17)));
 assert(pt_link_seq((unsigned)pt_pattern_index(initial.pattern))==4);
 sequence_mutes[4][0]=0;assert(pt_sequence_mutes_refresh());PreparedArrangement detached;assert(pt_prepare_song(detached)&&detached.notes.size()==2);
 /* A private block can be overwritten at the 32-pattern limit without a new slot. */
 pt_reset();pt_expect_epoch(0);assert(pt_arr_info(&a));assert(pt_arr_record_pads(0,0,960,drums,3,"program",map,pt_epoch(),a.revision,&clip));assert(pt_arr_clip_by_id(clip,&initial));
 for(unsigned i=1;i<32;++i){uint64_t empty=0;assert(pt_arr_new_pattern(initial.track,0,1920+i*960,960,&empty));}
 assert(pt_count()==32&&pt_arr_record_into(clip,240,720,&note,1,"program",map,0,pt_epoch(),pt_serial())&&pt_count()==32);
 assert(pt_arr_length(50000)&&pt_arr_copy(clip,initial.track,40000,&reference));receipt=pt_serial();assert(!pt_arr_record_into(clip,240,720,&note,1,"program",map,0,pt_epoch(),receipt)&&pt_serial()==receipt&&pt_count()==32);
 std::cout<<"PASS Overdub/Replace Store: separate shared clips, exact payload and punch tails, silent Replace half-open range, prior gates preserved, offset/repeats flattened only on target, single Undo/Redo, archive reload, stale receipt/epoch, full library and "<<failures_into<<" allocation failures.\n";
}
