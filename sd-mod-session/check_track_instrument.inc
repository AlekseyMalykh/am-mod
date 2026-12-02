/* Track assignment changes playback, never the recorded pattern payload. */
{
 pt_reset();pt_expect_epoch(0);
 /* Device regression: an empty editable pattern has 128 routes, no occupied pads. */
 assert(pt_capture(nullptr,0,7680,1,"program",map,outputs,3));
 uint64_t used[2]={~UINT64_C(0),~UINT64_C(0)};assert(pt_pattern_source_pads(used)&&!used[0]&&!used[1]);
 assert(pt_note_number(0,127)>=0); /* Mapping availability must not mean occupancy. */
 pt_reset();pt_expect_epoch(0);assert(pt_capture(notes,3,7680,1,"program",map,outputs,0));
 uint64_t expected[2]={0};for(unsigned i=0;i<3;++i)expected[notes[i].sound/64]|=UINT64_C(1)<<(notes[i].sound%64);
 assert(pt_pattern_source_pads(used)&&used[0]==expected[0]&&used[1]==expected[1]);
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
 pt_track_instrument synth{};synth.synth=1;synth.output=1;synth.parameters[1]=100;synth.parameters[4]=100;synth.parameters[6]=100;
 assert(pt_arr_set_instrument(row1,&synth,pt_epoch(),pt_serial()));synth.parameters[0]=2;synth.output=8;assert(pt_arr_set_instrument(row2,&synth,pt_epoch(),pt_serial()));
 assert(pt_prepare_song(p));for(const auto&n:p.notes)assert(p.targets[n.target].synth_track==n.track);
 pt_arrangement song;assert(pt_arr_info(&song));pt_arr_audio_take wav{};wav.track=2;wav.pad=4;wav.sources=1;wav.rate=44100;wav.frames=44100;wav.length=960;std::strcpy(wav.asset,"track-synth-test.wav");uint64_t audio_clip=0;unsigned audio_rows[3];assert(pt_arr_add_audio(&wav,1,pt_epoch(),song.revision,&audio_clip,audio_rows));
 pt_archive_save(nullptr,nullptr,original);assert(arrangement_written.compare(0,5,"AAR5 ")==0);Input mixed(written);mixed.song(arrangement_written);read(mixed);pt_expect_epoch(0);
 pt_track_synth all[8];assert(pt_arr_synths(all,8)==2);assert(pt_arr_instrument(row1,&got)&&got.synth&&got.parameters[0]==0&&got.output==1);assert(pt_arr_instrument(row2,&got)&&got.synth&&got.parameters[0]==2&&got.output==8);assert(pt_arr_clip_by_id(audio_clip,&copy)&&copy.audio&&copy.audio_frames==44100);
 assert(pt_arr_duplicate(&clip1,1,&duplicate)&&pt_arr_clip_by_id(duplicate,&copy)&&copy.track!=row1);assert(pt_arr_synths(all,8)==3&&pt_arr_instrument(copy.track,&got)&&got.synth&&got.output==1);assert(pt_history(-1)&&pt_arr_synths(all,8)==2);
 for(unsigned i=0;i<6;++i){uint64_t id;assert(pt_arr_add_track("Synth",&id)&&pt_arr_set_instrument(id,&synth,pt_epoch(),pt_serial()));}assert(pt_arr_synths(all,8)==8);
 uint64_t ninth;assert(pt_arr_add_track("Ninth",&ninth));auto stable=pt_serial();assert(!pt_arr_set_instrument(ninth,&synth,pt_epoch(),stable)&&pt_serial()==stable);assert(pt_arr_instrument(ninth,&got)&&!got.synth);
 pt_reset();pt_expect_epoch(0);
 std::cout<<"PASS track instruments: independent lane targets, exact payload retained, source-row mute, single Undo/Redo, archive reload, stale refusal, duplicated lane inherits assignment and paired audition resolution.\n";
}
