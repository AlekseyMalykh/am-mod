/* Store integration: block playback and the next-take source are distinct. */
{
 pt_reset();pt_expect_epoch(0);
 assert(pt_capture(nullptr,0,7680,1,"program",map,outputs,3));
 uint64_t used[2]={~UINT64_C(0),~UINT64_C(0)};assert(pt_pattern_source_pads(used)&&!used[0]&&!used[1]);
 assert(pt_note_number(0,127)>=0);
 pt_reset();assert(pt_capture(notes,3,7680,1,"program",map,outputs,0));
 uint64_t row1=0,row2=0,row3=0,clip1=0,clip2=0;assert(pt_arr_add_track("Bass",&row1)&&pt_arr_add_track("Lead",&row2)&&pt_arr_add_track("Universal",&row3));
 assert(pt_arr_add_clip(row1,0,0,7680,&clip1));
 pt_archive_save(nullptr,nullptr,original);auto source_bytes=written;
 pt_track_instrument target{};std::strcpy(target.program,"program");target.pad=16;
 auto receipt=pt_serial();assert(!pt_arr_set_instrument(row1,&target,pt_epoch()+1,receipt)&&pt_serial()==receipt);
 assert(pt_arr_set_instrument(row1,&target,pt_epoch(),receipt)&&!pt_arr_set_instrument(row1,&target,pt_epoch(),receipt));
 unsigned heard=999;assert(pt_arr_audition_target(clip1,0,"program",&heard)==2&&heard==0); // source edits do not retarget an existing block
 assert(pt_arr_set_clip_instrument(clip1,&target,pt_epoch(),pt_serial()));
 assert(pt_arr_audition_target(clip1,0,"program",&heard)==1&&heard==16&&!pt_arr_audition_target(clip1,0,"other",&heard));
 assert(pt_history(-1)&&pt_arr_audition_target(clip1,0,"program",&heard)==2);assert(pt_history(1)&&pt_arr_audition_target(clip1,0,"program",&heard)==1);
 pt_track_instrument synth{};synth.synth=1;synth.output=1;synth.parameters[1]=100;synth.parameters[4]=100;synth.parameters[6]=100;
 assert(pt_arr_set_instrument(row1,&synth,pt_epoch(),pt_serial()));pt_track_instrument bass{},lead{},got{};
 assert(pt_arr_instrument(row1,&bass)&&bass.id&&bass.synth);synth.parameters[0]=2;synth.output=8;
 assert(pt_arr_set_instrument(row2,&synth,pt_epoch(),pt_serial())&&pt_arr_instrument(row2,&lead)&&lead.id!=bass.id);
 assert(pt_arr_assign_synth(clip1,bass.id,pt_epoch(),pt_serial()));assert(pt_arr_add_clip(row2,0,0,7680,&clip2));
 assert(pt_arr_clip_instrument(clip2,&got)&&got.id==lead.id);
 assert(pt_arr_move(clip1,row3,0)&&pt_arr_clip_instrument(clip1,&got)&&got.id==bass.id&&pt_arr_instrument(row3,&got)&&!got.synth);
 PreparedArrangement p;assert(pt_prepare_song(p));for(const auto&n:p.notes)assert(p.targets[n.target].synth_track==(n.clip==clip1?bass.id:lead.id));
 synth_binding_probe=1;assert(pt_arr_audition_target(clip1,0,"program",&heard)==3&&heard==unsigned(bass.id%8+1));synth_binding_probe=0;
 pt_track_synth all[8];assert(pt_arr_synths(all,8)==2);
 uint64_t copied=0;assert(pt_arr_copy_independent(clip1,row1,0,&copied)&&pt_arr_clip_instrument(copied,&got)&&got.id==bass.id&&pt_arr_synths(all,8)==2);
 uint64_t right=0;assert(pt_arr_cut(copied,3840,&right)&&pt_arr_clip_instrument(right,&got)&&got.id==bass.id);
 assert(pt_arr_assign_synth(right,lead.id,pt_epoch(),pt_serial())&&!pt_arr_join(copied,right));assert(pt_history(-1)&&pt_arr_join(copied,right));
 assert(pt_arr_source_synth(row1,lead.id,pt_epoch(),pt_serial())&&pt_arr_clip_instrument(copied,&got)&&got.id==bass.id);
 assert(!pt_arr_delete_synth(bass.id,pt_epoch(),pt_serial()));
 uint64_t independent=0;assert(pt_arr_copy_synth(bass.id,"Independent",pt_epoch(),pt_serial(),&independent));
 assert(pt_arr_assign_synth(clip1,independent,pt_epoch(),pt_serial()));assert(pt_history(-1)&&pt_arr_clip_instrument(clip1,&got)&&got.id==bass.id);assert(pt_history(1)&&pt_arr_clip_instrument(clip1,&got)&&got.id==independent);
 assert(pt_arr_track_mix(row1,5,-125,21)); // applies to source Lead, not Bass blocks now on that row
 assert(pt_arr_synths(all,8)==3);for(unsigned i=0;i<3;++i)if(all[i].id==lead.id)assert(all[i].output==5&&all[i].level==-125&&all[i].pan==21);else if(all[i].id==bass.id)assert(all[i].output==1&&all[i].level==0);
 pt_archive_save(nullptr,nullptr,original);assert(arrangement_written.compare(0,5,"AAI2 ")==0);Input saved(written);saved.song(arrangement_written);read(saved);pt_expect_epoch(0);
 assert(pt_arr_clip_instrument(clip1,&got)&&got.id==independent&&pt_arr_clip_instrument(copied,&got)&&got.id==bass.id&&pt_arr_instrument(row1,&got)&&got.id==lead.id);
 assert(pt_arr_synths(all,8)==3&&pt_prepare_song(p));
 // Bass loses its final binding when its row is deleted: it is no longer prepared for DSP.
 assert(pt_arr_remove_track(row1)&&pt_arr_clip_instrument(clip1,&got)&&got.id==independent&&pt_arr_synths(all,8)==2);assert(pt_history(-1)&&pt_arr_clip_instrument(copied,&got)&&got.id==bass.id);
 // New IDs are not reused when branching after Undo.
 uint64_t discarded=0,fresh=0;assert(pt_arr_copy_synth(bass.id,"Discard",pt_epoch(),pt_serial(),&discarded)&&pt_history(-1));assert(pt_arr_copy_synth(bass.id,"Fresh",pt_epoch(),pt_serial(),&fresh)&&fresh>discarded);
 receipt=pt_serial();assert(!pt_arr_assign_synth(clip1,bass.id,pt_epoch(),receipt-1)&&pt_serial()==receipt);assert(pt_arr_delete_synth(fresh,pt_epoch(),receipt));
 // Recorder keeps the instrument captured for this take even if the row source differs.
 pt_arrangement song;assert(pt_arr_info(&song));step_event take=notes[0].event;take.time=0;uint64_t recorded=0;
 assert(pt_arr_record_synth_setup(row1,7680,960,&take,1,"program",0,&bass,pt_epoch(),song.revision,&recorded));
 assert(pt_arr_clip_instrument(recorded,&got)&&got.id==bass.id&&pt_arr_instrument(row1,&got)&&got.id==lead.id);
 // Audio mix publication is keyed by block, preserving its original row mix after a move.
 assert(pt_arr_track_mix(row3,6,-75,22));assert(pt_arr_info(&song));pt_arr_audio_take audio{};audio.track=2;audio.pad=9;audio.sources=1;audio.rate=44100;audio.frames=44100;audio.start=0;audio.length=960;strcpy(audio.asset,"block-mix.wav");unsigned resolved[3];uint64_t audio_clip=0;
 assert(pt_arr_add_audio(&audio,1,pt_epoch(),song.revision,&audio_clip,resolved));assert(pt_arr_track_mix(row2,3,-120,-50));assert(pt_arr_move(audio_clip,row2,0));pt_arr_mix_sync();assert(captured_mix_count==1&&captured_mixes[0].id==audio_clip&&captured_mixes[0].out==6&&captured_mixes[0].db==-7.5f&&captured_mixes[0].pan==.44f);
 pt_archive_save(nullptr,nullptr,original);Input audio_saved(written);audio_saved.song(arrangement_written);read(audio_saved);pt_arr_mix_sync();assert(captured_mixes[0].id==audio_clip&&captured_mixes[0].out==6&&captured_mixes[0].db==-7.5f);
 // Channel edits are independent of row/clip IDs and survive the XPJ bridge.
 am_synth_channel channels[8]{};uint64_t channel_epoch=0;assert(pt_arr_synth_channels(channels,8,&channel_epoch)==3&&channel_epoch==pt_epoch());
 auto original_channel=channels[0];auto channel=channels[0];channel.fx.count=1;channel.fx.stage[0].kind=FX_STAGE_NATIVE;channel.fx.stage[0].native_id=1234;channel.fx.stage[0].parameter[0]=.75f;channel.mute=1;channel.pan=12;
 receipt=pt_serial();assert(!pt_arr_set_synth_channel(&channel,pt_epoch()+1,receipt)&&pt_serial()==receipt);
 assert(pt_arr_set_synth_channel(&channel,pt_epoch(),receipt)&&!pt_arr_set_synth_channel(&channel,pt_epoch(),receipt));
 assert(pt_arr_synth_channels(channels,8,&channel_epoch)==3&&channels[0].mute&&channels[0].fx.stage[0].parameter[0]==.75f);
 assert(pt_history(-1)&&pt_arr_synth_channels(channels,8,&channel_epoch)==3&&!channels[0].mute&&!channels[0].fx.count&&channels[0].pan==original_channel.pan);
 assert(pt_history(1));pt_archive_save(nullptr,nullptr,original);assert(arrangement_written.compare(0,5,"AAI3 ")==0);Input channel_saved(written);channel_saved.song(arrangement_written);read(channel_saved);pt_expect_epoch(0);
 assert(pt_arr_synth_channels(channels,8,&channel_epoch)==3&&channels[0].id==channel.id&&channels[0].pan==12&&channels[0].fx.stage[0].parameter[0]==.75f);
 uint64_t refused_template=999;receipt=pt_serial();assert(!pt_library_save(recorded,"FX template",receipt,&refused_template)&&refused_template==999&&pt_serial()==receipt);
 // Real legacy AAR6 migrates on archive load, then writes the new container.
 pt_archive_save(nullptr,nullptr,original);Library lib;assert(library_decode(written,nullptr,lib)==Result::ok);
 Arrangement old;Id legacy_row=0,legacy_clip=0;assert(old.add_track("Legacy",lib,legacy_row)==Result::ok);old.tracks[0].instrument.synth=true;old.tracks[0].instrument.output=synth.output;std::copy(synth.parameters,synth.parameters+36,old.tracks[0].instrument.parameters.begin());old.tracks[0].out=4;old.tracks[0].level=-80;old.tracks[0].pan=-17;
 assert(old.add_clip(legacy_row,lib.entries[0].pattern.id(),0,960,0,lib,legacy_clip)==Result::ok);Input legacy(written);legacy.song(arrangement_encode(old,lib));read(legacy);pt_expect_epoch(0);
 assert(pt_arr_clip_instrument(legacy_clip,&got)&&got.synth&&got.parameters[0]==2&&pt_arr_synths(all,8)==1&&all[0].output==4&&all[0].level==-80&&all[0].pan==-17);
 pt_archive_save(nullptr,nullptr,original);assert(arrangement_written.compare(0,5,"AAI2 ")==0);
 // Portable AAR6 presets retain an effective Out that differs from the old Synth output field.
 Arrangement preset=old;preset.clips.clear();lib.entries[0].setup=arrangement_encode(preset,lib);Input portable(library_encode(lib));read(portable);pt_expect_epoch(0);uint64_t inserted=0;
 assert(pt_library_insert(lib.entries[0].pattern.id(),0,0,1,pt_serial(),&inserted)&&pt_arr_synths(all,8)==1&&all[0].output==4&&all[0].level==-80&&all[0].pan==-17);
 pt_reset();pt_expect_epoch(0);
 for(unsigned i=0;i<8;++i){uint64_t row=0;assert(pt_arr_add_instrument_track("Synth",&synth,&row));}assert(pt_arr_synths(all,8)==8);
 uint64_t ninth=0;receipt=pt_serial();assert(!pt_arr_add_instrument_track("Ninth",&synth,&ninth)&&!ninth&&pt_serial()==receipt);
 pt_reset();pt_expect_epoch(0);
 std::cout<<"PASS block instrument Store: sources separate from blocks, shared copies, real Undo/Redo, Piano Roll audition identity, stable ID high-water, protected deletion, captured recorder source, AAR6 migration and AAI1 archive reload, independent mix, stale refusal and instance limit.\n";
}
