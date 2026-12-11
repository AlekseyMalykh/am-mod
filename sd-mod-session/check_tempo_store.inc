{
 pt_reset();pt_expect_epoch(0);step_event note{};note.type=3;note.data[32]=0;note.data[34]=100;float velocity=.7f;std::memcpy(note.data,&velocity,4);
 uint64_t first,second;assert(pt_arr_add_sequence_copy_tempo(0,0,0,&note,1,960,"program",map,160,&first));
 pt_arr_clip clip;assert(pt_arr_clip_by_id(first,&clip)&&clip.source_bpm==160);double bpm;assert(pt_arr_tempo_at(0,&bpm)&&bpm==160);
 assert(pt_arr_add_sequence_copy_tempo(clip.track,960,1,&note,1,960,"program",map,90,&second));assert(pt_arr_tempo_at(960,&bpm)&&bpm==160);
 auto receipt=pt_serial();am_arrange_tempo_point curve[]={{0,120,AM_TEMPO_LINEAR},{960,180,AM_TEMPO_STEP},{1920,90,AM_TEMPO_STEP}};
 assert(pt_arr_tempo_set(curve,3,pt_epoch(),receipt)&&pt_serial()==receipt+1&&pt_arr_tempo_at(480,&bpm)&&bpm==150&&pt_arr_tempo_at(1920,&bpm)&&bpm==90);
 assert(pt_history(-1)&&pt_arr_tempo_at(480,&bpm)&&bpm==160&&pt_history(1)&&pt_arr_tempo_at(480,&bpm)&&bpm==150);
 assert(!pt_arr_tempo_set(curve,3,pt_epoch(),receipt));receipt=pt_serial();curve[1].tick=0;
 assert(!pt_arr_tempo_set(curve,3,pt_epoch(),receipt)&&pt_serial()==receipt&&pt_arr_tempo_at(480,&bpm)&&bpm==150);curve[1].tick=960;
 pt_archive_save(nullptr,nullptr,original);Input saved(written);saved.song(arrangement_written);pt_reset();read(saved);pt_expect_epoch(0);
 assert(pt_arr_tempo_at(480,&bpm)&&bpm==150&&pt_arr_clip_by_id(second,&clip)&&clip.source_bpm==90);
 uint64_t copied;assert(pt_arr_copy_independent(second,clip.track,2880,&copied)&&pt_arr_clip_by_id(copied,&clip)&&clip.source_bpm==90);
 std::cout<<"PASS tempo Store: sequence BPM seed, curve precedence, linear/step evaluation, one Undo/Redo, stale/invalid edits preserve state, project roundtrip and independent copy retain source BPM.\n";
}
