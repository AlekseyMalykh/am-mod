/* Private Store copy only. Never infer an existing block's sound from its row. */
SynthInstrument*find_synth(State&s,Id id){for(auto&i:s.routing.instruments)if(i.id==id)return &i;return nullptr;}
const SynthInstrument*find_synth(const State&s,Id id){for(const auto&i:s.routing.instruments)if(i.id==id)return &i;return nullptr;}
Id source_synth(const State&s,Id row){auto i=s.routing.sources.find(row);return i==s.routing.sources.end()?0:i->second;}
bool synth_source_output(const State&s,const SynthInstrument&i){
    if(!i.follow_input||i.direct_output)return false;
    for(const auto&t:s.song.tracks)if(t.out>0&&t.out<9&&source_synth(s,t.id)==i.id)return false;
    return true;
}
void set_source_instrument(State&s,Id row,const TrackInstrument&sound,Id requested=0){
    auto t=std::find_if(s.song.tracks.begin(),s.song.tracks.end(),[&](const ArrangementTrack&t){return t.id==row;});
    if(t==s.song.tracks.end())throw std::runtime_error("Recording row changed");
    if(sound.synth){Id id=requested?requested:source_synth(s,row);auto i=find_synth(s,id);
        if(requested&&!i)throw std::runtime_error("Instrument changed: retry");
        if(!i){if(s.routing.instruments.size()>=8)reclaim_unused_instruments(s.routing);
            if(s.routing.instruments.size()>=8||s.routing.next_instrument==UINT64_MAX)throw std::runtime_error("Synth instrument limit (8)");
            SynthInstrument v;v.id=s.routing.next_instrument++;v.name=t->name;v.sound=sound;v.mix=InstrumentMix(sound.output,t->level,t->pan);s.routing.instruments.push_back(v);i=&s.routing.instruments.back();
        }else if(!requested){i->sound=sound;i->mix.output=sound.output;}
        s.routing.sources[row]=i->id;t->instrument=i->sound;
    }else {if(requested)throw std::runtime_error("Invalid Pads instrument reference");s.routing.sources[row]=0;t->instrument=sound;}
}
Id set_input_source(State&s,Id row,const TrackInstrument&sound){
 Id id=0;for(const auto&i:s.routing.instruments)if(i.follow_input){id=i.id;break;}
 if(!id)s.routing.sources[row]=0;
 set_source_instrument(s,row,sound,id);id=source_synth(s,row);auto*i=find_synth(s,id);
 if(!i)throw std::runtime_error("Current Synth changed: retry");
 i->follow_input=true;i->name="Mixer Synth";return id;
}
void settle_instruments(State&s){
    std::set<Id>rows,clips;
    for(auto&t:s.song.tracks){rows.insert(t.id);if(!s.routing.sources.count(t.id)){
            unsigned output=t.out==255||(!t.out&&t.instrument.output)?t.instrument.output:t.out;
            set_source_instrument(s,t.id,t.instrument);
            if(auto i=find_synth(s,source_synth(s,t.id)))i->mix.output=output;
        }
        if(auto i=find_synth(s,source_synth(s,t.id)))t.instrument=i->sound;}
    for(auto i=s.routing.sources.begin();i!=s.routing.sources.end();)if(!rows.count(i->first))i=s.routing.sources.erase(i);else ++i;
    for(auto i=s.routing.synth_outputs.begin();i!=s.routing.synth_outputs.end();)if(!rows.count(i->first))i=s.routing.synth_outputs.erase(i);else ++i;
    for(const auto&c:s.song.clips){clips.insert(c.id);if(s.routing.blocks.count(c.id))continue;BlockInstrument b;
        for(const auto&t:s.song.tracks)if(t.id==c.track){if(!c.audio_asset.empty())b.audio_mix=InstrumentMix(t.out,t.level,t.pan);
            else {b.synth=source_synth(s,t.id);if(!b.synth&&!t.instrument.synth){b.program_key=t.instrument.program_key;b.pad=t.instrument.pad;}}break;}
        s.routing.blocks.emplace(c.id,b);
    }
    for(auto i=s.routing.blocks.begin();i!=s.routing.blocks.end();)if(!clips.count(i->first))i=s.routing.blocks.erase(i);else ++i;
}
void copy_block_binding(State&s,Id from,Id to){auto b=s.routing.blocks.find(from);if(b==s.routing.blocks.end())throw std::runtime_error("Copied instrument changed");s.routing.blocks[to]=b->second;}
void clip_binding_value(const State&s,Id id,pt_arr_clip&out){const auto&b=s.routing.blocks.at(id);out.bound=1;out.epoch=epoch.load();out.instrument=b.synth;out.pad=b.pad;std::snprintf(out.program,sizeof out.program,"%s",b.program_key.c_str());}
void paste_block_binding(State&s,const pt_arr_clip&source,Id to){
    if(source.bound){if(source.epoch!=epoch.load()||!std::memchr(source.program,0,sizeof source.program))throw std::runtime_error("Clipboard project changed");BlockInstrument b;b.synth=source.instrument;b.program_key=source.program;b.pad=source.pad;s.routing.blocks[to]=b;}
    else copy_block_binding(s,source.id,to);
}
TrackInstrument block_sound(const State&s,Id clip,Id*id=nullptr){
    auto b=s.routing.blocks.find(clip);if(b==s.routing.blocks.end())throw std::runtime_error("Block instrument changed");
    auto binding=playback_block_binding(s.routing,clip);TrackInstrument v;if(id)*id=binding.synth;
    if(binding.synth){auto i=find_synth(s,binding.synth);if(!i)throw std::runtime_error("Instrument missing");v=i->sound;v.output=i->mix.output;}
    else {for(const auto&c:s.song.clips)if(c.id==clip&&c.audio_asset.empty()&&s.routing.synth_outputs.count(c.track))throw std::runtime_error("Selected Synth slot is empty");v.program_key=binding.program_key;v.pad=binding.pad;}return v;
}
void instrument_value(const TrackInstrument&v,Id id,pt_track_instrument&out){out={};std::snprintf(out.program,sizeof out.program,"%s",v.program_key.c_str());out.pad=v.pad;out.synth=v.synth;out.output=v.output;out.id=id;std::copy(v.parameters.begin(),v.parameters.end(),out.parameters);}
Arrangement portable_block_setup(const State&s,const ArrangementClip&c){
    Arrangement a;Id row=0;if(a.add_track("Pattern instrument",s.library,row)!=Result::ok)throw std::runtime_error("Cannot save instrument");
    auto&t=a.tracks[0];Id id=0;t.instrument=block_sound(s,c.id,&id);
    for(const auto&row:s.song.tracks)if(row.id==c.track){t.out=row.out;t.level=row.level;t.pan=row.pan;}
    if(id){const auto&i=*find_synth(s,id);if(i.fx.count||i.mute||i.solo||i.fx_bypass)throw std::runtime_error("Synth channel FX: template export not enabled yet");t.out=i.mix.output;t.level=i.mix.level;t.pan=i.mix.pan;}
    return a;
}
