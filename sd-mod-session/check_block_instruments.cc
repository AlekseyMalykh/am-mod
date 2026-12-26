#include "src/block_instruments.h"
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <new>
using namespace am_pattern;
static int fail_after=-1;
void*operator new(std::size_t n){if(fail_after==0){fail_after=-1;throw std::bad_alloc();}if(fail_after>0)--fail_after;auto p=std::malloc(n?n:1);if(!p)throw std::bad_alloc();return p;}
__attribute__((noinline)) void operator delete(void*p)noexcept{std::free(p);}
void*operator new(std::size_t n,const std::nothrow_t&)noexcept{try{return ::operator new(n);}catch(...){return nullptr;}}
void operator delete(void*p,const std::nothrow_t&)noexcept{::operator delete(p);}
static Library library(){Library l;Route route;route.program_key="kit";route.pad=5;route.source_note=60;
    PatternEvent e;e.id=1;e.native.type=3;e.native.time=0;e.native.data[32]=60;float velocity=.75f;std::memcpy(e.native.data,&velocity,4);std::int64_t gate=200;std::memcpy(e.native.data+24,&gate,8);
    LibraryEntry v;v.name="Notes";assert(Pattern::restore(1,0,1,960,{route},{e},nullptr,v.pattern)==Result::ok);l.entries.push_back(v);l.next=2;return l;}
static TrackInstrument synth(){TrackInstrument s;s.synth=true;s.output=3;s.parameters[1]=100;s.parameters[4]=100;s.parameters[6]=100;return s;}
static void audio(Arrangement&s,Id row){ArrangementClip c;c.id=s.next++;c.track=row;c.length=c.audio_ticks=960;c.audio_asset="take.wav";c.audio_frames=44100;c.audio_rate=44100;c.audio_pad=9;c.audio_sources=1;s.clips.push_back(c);}
static std::string bytes(const PreparedArrangement&p){std::string v;for(const auto&n:p.notes){v+=std::to_string(n.clip)+":"+std::to_string(n.native.time)+":";v.append((const char*)&n.native.type,4);v.append((const char*)n.native.data,37);}return v;}
static void migration_versions(const Library&l){for(unsigned version=1;version<=6;++version){Arrangement old;Id row,clip;
    assert(old.add_track("Legacy",l,row)==Result::ok);old.tracks[0].out=255;
    if(version==2||version==3){audio(old,row);if(version==3){old.clips[0].offset=100;old.clips[0].length=800;}}
    else {assert(old.add_clip(row,1,0,960,0,l,clip)==Result::ok);if(version==4){old.tracks[0].instrument.program_key="kit";old.tracks[0].instrument.pad=16;}if(version>=5)old.tracks[0].instrument=synth();}
    if(version==6){old.tracks[0].out=7;old.tracks[0].level=-125;old.tracks[0].pan=27;}
    auto encoded=arrangement_encode(old,l);assert(encoded.substr(0,5)=="AAR"+std::to_string(version)+" ");
    InstrumentArrangement s;assert(block_instruments_decode(encoded,l,s)==Result::ok);assert(arrangement_encode(s.layout,l)==encoded);
    PreparedArrangement before,after;assert(prepare_arrangement(old,l,7,before)==Result::ok);assert(prepare_block_instruments(s,l,7,after)==Result::ok);assert(bytes(before)==bytes(after));
    for(unsigned n=0;n<before.notes.size();++n){const auto&a=before.targets[before.notes[n].target];const auto&b=after.targets[after.notes[n].target];assert(a.pad==b.pad&&a.program_key==b.program_key&&a.source_note==b.source_note&&a.explicit_program==b.explicit_program);if(a.synth_track)assert(b.synth_track==s.sources.at(a.synth_track));}
    if(version>=5){assert(s.instruments.size()==1&&s.instruments[0].sound.parameters==old.tracks[0].instrument.parameters);assert(s.instruments[0].mix.output==(version==6?7u:3u));assert(s.instruments[0].mix.level==(version==6?-125:0));}
    if(version==2||version==3)assert(s.blocks.begin()->second.audio_mix.output==255);
    auto modern=block_instruments_encode(s,l);InstrumentArrangement back;assert(block_instruments_decode(modern,l,back)==Result::ok&&block_instruments_encode(back,l)==modern);
    auto previous=modern;previous.replace(0,5,"AAI1 ");assert(block_instruments_decode(previous,l,back)==Result::ok&&block_instruments_encode(back,l)==modern);
}}
int main(){const auto l=library();migration_versions(l);Arrangement old;Id bass,lead,pads,a,b,p;
    assert(old.add_track("Bass",l,bass)==Result::ok&&old.add_track("Lead",l,lead)==Result::ok&&old.add_track("Pads",l,pads)==Result::ok);
    old.tracks[0].instrument=synth();old.tracks[0].level=-90;old.tracks[0].pan=-20;old.tracks[1].instrument=synth();old.tracks[1].instrument.parameters[0]=2;
    assert(old.add_clip(bass,1,0,960,0,l,a)==Result::ok&&old.add_clip(lead,1,0,960,0,l,b)==Result::ok&&old.add_clip(pads,1,1920,960,0,l,p)==Result::ok);
    InstrumentArrangement s;assert(migrate_block_instruments(old,l,s)==Result::ok);assert(s.instruments.size()==2);auto bass_id=s.blocks.at(a).synth,lead_id=s.blocks.at(b).synth;assert(bass_id!=lead_id);
    auto before=s;assert(s.move_clip(a,pads,0,l)==Result::ok&&s.blocks.at(a).synth==bass_id&&s.sources==before.sources);PreparedArrangement prepared;assert(prepare_block_instruments(s,l,7,prepared)==Result::ok);for(const auto&n:prepared.notes)if(n.clip==a)assert(prepared.targets[n.target].synth_track==bass_id);
    Id copy=0;assert(s.copy_clip(a,bass,0,l,copy)==Result::ok&&s.blocks.at(copy).synth==bass_id&&s.instruments.size()==2);assert(s.sources==before.sources);
    auto stable=block_instruments_encode(s,l);Id bad=999;assert(s.copy_clip(a,pads,0,l,bad)==Result::invalid&&bad==999&&block_instruments_encode(s,l)==stable);
    Id right=0;assert(s.cut_clip(copy,480,l,right)==Result::ok&&s.blocks.at(right).synth==bass_id);assert(s.assign_clip(right,lead_id,l)==Result::ok&&s.join_clips(copy,right,l)==Result::invalid);assert(s.assign_clip(right,bass_id,l)==Result::ok&&s.join_clips(right,copy,l)==Result::ok);
    assert(s.erase_instrument(bass_id,l)==Result::invalid);assert(s.source(bass,lead_id,l)==Result::ok&&s.blocks.at(a).synth==bass_id);
    Id take=0;assert(s.add_clip(bass,1,960,960,0,l,take)==Result::ok&&s.blocks.at(take).synth==lead_id);
    assert(s.source(bass,0,l)==Result::ok&&s.blocks.at(take).synth==lead_id);assert(s.erase_clip(take,l)==Result::ok);
    Id separate=0;assert(s.copy_instrument(bass_id,"Bass copy",l,separate)==Result::ok);assert(s.assign_clip(a,separate,l)==Result::ok);assert(s.instruments.size()==3);s.instruments.back().sound.parameters[0]=3;assert(s.instruments.front().sound.parameters[0]==0);
    /* Value snapshots are the payload for future Store Undo/Redo integration. */
    auto snapshot=s;assert(s.erase_track(bass,l)==Result::ok&&s.blocks.at(a).synth==separate);assert(s.instruments.size()==3);s=snapshot;
    audio(s.layout,pads);s.layout.clips.back().start=3840;auto wav=s.layout.clips.back().id;BlockInstrument binding;binding.audio_mix=InstrumentMix(6,-180,35);s.blocks.emplace(wav,binding);
    /* Move audio without adopting the destination row's level/pan/out. */
    assert(s.move_clip(wav,lead,1920,l)==Result::ok&&s.blocks.at(wav).audio_mix.output==6&&s.blocks.at(wav).audio_mix.level==-180&&s.blocks.at(wav).audio_mix.pan==35);
    assert(s.assign_clip(wav,bass_id,l)==Result::invalid);
    /* Stable instrument channels survive copying, migration and the new wire version. */
    s.instruments[0].mute=1;s.instruments[0].fx.count=1;s.instruments[0].fx.stage[0].kind=FX_STAGE_NATIVE;s.instruments[0].fx.stage[0].native_id=123;s.instruments[0].fx.stage[0].parameter[0]=.75f;
    s.instruments[0].fx.stage[0].parameter[31]=.375f;s.instruments[0].fx.count=2;auto&eq=s.instruments[0].fx.stage[1];eq.kind=FX_STAGE_EQ;eq.eq.count=1;eq.eq.output_db=-1.25;eq.eq.band[0]={1200,-3.5,.7,FX_EQ_BELL,1};
    s.instruments[1].solo=1;s.instruments[1].fx_bypass=1;
    {Id clone=0;assert(s.copy_instrument(s.instruments[0].id,"FX copy",l,clone)==Result::ok);assert(s.instruments.back().mute&&s.instruments.back().fx.stage[0].parameter[0]==.75f);assert(s.erase_instrument(clone,l)==Result::ok);}
    auto encoded=block_instruments_encode(s,l);assert(encoded.compare(0,5,"AAI3 ")==0);InstrumentArrangement back;assert(block_instruments_decode(encoded,l,back)==Result::ok&&block_instruments_encode(back,l)==encoded);assert(back.instruments[0].fx.stage[0].parameter[31]==.375f&&back.instruments[0].fx.stage[1].eq.band[0].q==.7);
    auto output=back;for(std::size_t n=0;n<encoded.size();++n)assert(block_instruments_decode(encoded.substr(0,n),l,output)!=Result::ok&&block_instruments_encode(output,l)==encoded);
    auto corrupt=encoded;corrupt[40]=corrupt[40]=='0'?'1':'0';assert(block_instruments_decode(corrupt,l,output)==Result::invalid);assert(block_instruments_decode("AAI5 future\n",l,output)==Result::unsupported);
    {auto shared=s;shared.instruments[0].follow_input=true;auto wire=block_instruments_encode(shared,l);assert(wire.compare(0,5,"AAI4 ")==0);InstrumentArrangement loaded;
     assert(block_instruments_decode(wire,l,loaded)==Result::ok&&loaded.instruments[0].follow_input&&!loaded.instruments[1].follow_input&&block_instruments_encode(loaded,l)==wire);
     for(std::size_t n=0;n<wire.size();++n)assert(block_instruments_decode(wire.substr(0,n),l,loaded)!=Result::ok&&block_instruments_encode(loaded,l)==wire);
     shared.instruments[1].follow_input=true;assert(shared.validate(l)==Result::invalid);shared.instruments[1].follow_input=false;
     Id duplicate=0;assert(shared.copy_instrument(shared.instruments[0].id,"Legacy copy",l,duplicate)==Result::ok&&!shared.instruments.back().follow_input);
    }
    auto invalid=s;invalid.blocks.at(a).synth=123456;assert(invalid.validate(l)==Result::stale);invalid=s;invalid.instruments.push_back(invalid.instruments[0]);assert(invalid.validate(l)==Result::invalid);
    /* An unreferenced instance may be removed; a used or record-source instance may not. */
    Id spare=0;assert(s.copy_instrument(bass_id,"Unused",l,spare)==Result::ok&&s.erase_instrument(spare,l)==Result::ok);assert(s.erase_instrument(lead_id,l)==Result::invalid);
    while(s.instruments.size()<8){assert(s.copy_instrument(bass_id,"Spare",l,spare)==Result::ok);}
    assert(s.copy_instrument(bass_id,"Reclaimed",l,spare)==Result::ok&&s.instruments.size()<8);
    Id retained_row=0;assert(s.layout.add_track("Retained",l,retained_row)==Result::ok);s.sources[retained_row]=spare;
    while(s.instruments.size()<8){assert(s.copy_instrument(bass_id,"Used",l,spare)==Result::ok);Id row=0;assert(s.layout.add_track("Source",l,row)==Result::ok);s.sources[row]=spare;}
    stable=block_instruments_encode(s,l);bad=999;assert(s.copy_instrument(bass_id,"Ninth",l,bad)==Result::limit&&bad==999&&block_instruments_encode(s,l)==stable);
    unsigned failures=0;bool success=false;
    for(int point=0;point<1024;++point){auto candidate=before;auto original=block_instruments_encode(candidate,l);Id created=999;fail_after=point;try{auto r=candidate.copy_clip(a,pads,0,l,created);fail_after=-1;assert(r==Result::ok&&created!=999);success=true;break;}catch(const std::bad_alloc&){fail_after=-1;++failures;assert(created==999&&block_instruments_encode(candidate,l)==original);}}assert(success&&failures);
    std::cout<<"PASS block instruments: AAR1-6 migration, unchanged note payload/mix, block-owned Synth IDs, shared copies, split/join guards, independent instrument clone, retained row sources, protected deletion, audio mix migration, value snapshots, versioned roundtrip/truncation/corruption, instance limit, "<<failures<<" allocation failures atomic. Store/UI/XPJ/DSP integration pending.\n";
}
