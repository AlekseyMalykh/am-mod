namespace {
static Result join_arrange_pair(State&s,uint64_t first,uint64_t second){
  ArrangementClip a,b;bool found_a=false,found_b=false;
  for(const auto&c:s.song.clips){if(c.id==first){a=c;found_a=true;}if(c.id==second){b=c;found_b=true;}}
  if(!found_a||!found_b)return Result::stale;
  if(a.start>b.start)std::swap(a,b);
  if(a.track!=b.track||a.start+a.length!=b.start)throw std::runtime_error("Join needs adjacent blocks on one track");
  auto quick=s.routing.join_clips(first,second,s.library);
  if(quick==Result::ok){s.arr_mode=1;return quick;}
  if(!a.audio_asset.empty()||!b.audio_asset.empty())throw std::runtime_error("Audio join: adjacent parts of the same source/settings");
  if(a.muted!=b.muted)throw std::runtime_error("Match block mute states before joining");
  const auto left_binding=s.routing.blocks.at(a.id),right_binding=s.routing.blocks.at(b.id);
  if(left_binding.synth!=right_binding.synth||left_binding.program_key!=right_binding.program_key||left_binding.pad!=right_binding.pad)
   throw std::runtime_error("MIDI join needs the same block instrument");
  if(a.length>library_tick_limit-b.length||s.song.revision==UINT64_MAX||s.library.revision==UINT64_MAX||s.library.next==UINT64_MAX)return Result::limit;
  auto entry_for=[&](Id id)->LibraryEntry{for(const auto&e:s.library.entries)if(e.pattern.id()==id)return e;throw std::runtime_error("Join source pattern missing");};
  const auto left=entry_for(a.pattern),right=entry_for(b.pattern);
  std::vector<Route>routes;std::vector<PatternEvent>events;
  std::array<int,128>mute;mute.fill(-1);
  auto append_clip=[&](const ArrangementClip&c,const LibraryEntry&entry)->Result{
   const auto&p=entry.pattern;
   for(const auto&e:p.events()){
    int64_t at=(e.native.time-c.offset)%p.length();if(at<0)at+=p.length();
    if(at>=c.length)continue;
    const auto&r=p.routes()[e.route];unsigned index=0;
    for(;index<routes.size();++index){const auto&v=routes[index];if(v.program_key!=r.program_key)continue;
     if(v.pad==r.pad){if(v.source_note!=r.source_note||v.mixer_bus!=r.mixer_bus)throw std::runtime_error("MIDI join has conflicting pad maps");break;}
     if(v.source_note==r.source_note)throw std::runtime_error("MIDI join has conflicting note maps");
    }
    if(index==routes.size()){if(routes.size()>=max_routes)return Result::limit;routes.push_back(r);}
    int masked=entry.link>=0?(int)((entry.source_mutes[r.pad/64]>>(r.pad%64))&1):(entry.mask[r.pad/8]>>(r.pad%8))&1;
    if(mute[r.pad]>=0&&mute[r.pad]!=masked)throw std::runtime_error("Match pad mute states before joining");
    mute[r.pad]=masked;
    for(;at<c.length;){
     if(events.size()>=max_events)return Result::limit;
     auto value=e;value.id=events.size()+1;value.route=index;value.native.time=c.start-a.start+at;events.push_back(value);
     if(p.length()>=c.length-at)break;
     at+=p.length();
    }
   }
   return Result::ok;
  };
  auto result=append_clip(a,left);if(result!=Result::ok)return result;
  result=append_clip(b,right);if(result!=Result::ok)return result;
  std::stable_sort(events.begin(),events.end(),[](const PatternEvent&x,const PatternEvent&y){return x.native.time<y.native.time;});
  for(unsigned i=0;i<events.size();++i)events[i].id=i+1;
  std::size_t total=events.size();for(const auto&e:s.library.entries)total+=e.pattern.events().size();if(total>max_events)return Result::limit;
  need_room(s,1);
  LibraryEntry merged=left;merged.name=left.name+" + "+right.name;if(merged.name.size()>63)merged.name.resize(63);
  merged.link=-1;merged.keep=merged.part=false;merged.source_mutes={};merged.mask={};
  for(unsigned pad=0;pad<128;++pad)if(mute[pad]==1)merged.mask[pad/8]|=(unsigned char)(1u<<(pad%8));
  result=Pattern::restore(s.library.next,a.pattern,1,a.length+b.length,routes,events,getter(),merged.pattern);if(result!=Result::ok)return result;
  const auto pattern=s.library.next++;s.library.entries.push_back(std::move(merged));++s.library.revision;
  for(auto&c:s.song.clips)if(c.id==a.id){c.pattern=pattern;c.length=a.length+b.length;c.offset=0;if(a.source_bpm!=b.source_bpm)c.source_bpm=0;}
  s.song.clips.erase(std::remove_if(s.song.clips.begin(),s.song.clips.end(),[&](const ArrangementClip&c){return c.id==b.id;}),s.song.clips.end());
  s.routing.blocks.erase(b.id);++s.song.revision;s.arr_mode=1;return Result::ok;
}
}
extern "C" int pt_arr_join(uint64_t first,uint64_t second){
 if(!first||first==second||!pt_sequence_mutes_refresh())return 0;
 return edit_state([&](State&s){return join_arrange_pair(s,first,second);});
}
extern "C" int pt_arr_join_many(const uint64_t*ids,unsigned count,uint64_t generation,uint64_t receipt,uint64_t*out){
 if(!ids||count<2||count>arrangement_clip_limit||!out||generation!=pt_epoch()||!pt_sequence_mutes_refresh())return 0;
 uint64_t merged=0;
 int ok=edit_state([&](State&s){
  if(generation!=pt_epoch()||receipt!=pt_serial())return Result::stale;
  std::set<uint64_t>seen;std::vector<ArrangementClip>clips;
  for(unsigned n=0;n<count;++n){auto id=ids[n];if(!seen.insert(id).second)return Result::invalid;bool found=false;for(const auto&c:s.song.clips)if(c.id==id){clips.push_back(c);found=true;break;}if(!found)return Result::stale;}
  std::sort(clips.begin(),clips.end(),[](const ArrangementClip&a,const ArrangementClip&b){return a.start<b.start;});
  for(unsigned i=1;i<clips.size();++i)if(clips[i].track!=clips[0].track||clips[i-1].start+clips[i-1].length!=clips[i].start)throw std::runtime_error("Join: select adjacent blocks on one track");
  merged=clips[0].id;for(unsigned i=1;i<clips.size();++i){auto result=join_arrange_pair(s,merged,clips[i].id);if(result!=Result::ok)return result;}
  return Result::ok;
 });if(ok)*out=merged;return ok;
}
