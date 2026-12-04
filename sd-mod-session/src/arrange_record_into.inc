/* One publication and one history entry. Work only on the private State copy. */
extern "C" int pt_arr_record_into(uint64_t clip,int64_t start,int64_t end,const step_event*notes,unsigned count,
 const char*key,const int source_notes[128],unsigned replace,uint64_t generation,uint64_t receipt){
 if(!clip||replace>1||(!count&&!replace)||count>PR_MAX_EVENTS||(count&&(!notes||!key||!key[0]||::strnlen(key,128)>=128||!source_notes))||generation!=pt_epoch())return 0;
 return edit_state([&](State&s){
  if(generation!=pt_epoch()||receipt!=pt_serial())return Result::stale;
  auto target=std::find_if(s.song.clips.begin(),s.song.clips.end(),[&](const ArrangementClip&c){return c.id==clip;});
  if(target==s.song.clips.end()||!target->audio_asset.empty()||start<target->start||end<=start||end>target->start+target->length)return Result::invalid;
  auto source=std::find_if(s.library.entries.begin(),s.library.entries.end(),[&](const LibraryEntry&e){return e.pattern.id()==target->pattern;});
  if(source==s.library.entries.end())return Result::stale;
  const LibraryEntry original=*source;const Pattern&p=original.pattern;
  bool shared=original.link>=0;for(const auto&c:s.song.clips)if(c.id!=clip&&c.audio_asset.empty()&&c.pattern==p.id())shared=true;
  if(s.song.revision==UINT64_MAX||s.library.revision==UINT64_MAX||p.revision()==UINT64_MAX||
     (shared&&s.library.next==UINT64_MAX))return Result::limit;
  if(shared){need_room(s,1);target=std::find_if(s.song.clips.begin(),s.song.clips.end(),[&](const ArrangementClip&c){return c.id==clip;});if(target==s.song.clips.end())return Result::stale;
   if(s.song.revision==UINT64_MAX||s.library.revision==UINT64_MAX)return Result::limit;}
  const auto begin=start-target->start,finish=end-target->start;
  std::vector<Route>routes;std::vector<PatternEvent>events;
  auto route_for=[&](const Route&r,unsigned&index)->Result{
   for(unsigned i=0;i<routes.size();++i){const auto&v=routes[i];if(v.program_key!=r.program_key)continue;
    if(v.pad==r.pad){index=i;return Result::ok;}
    if(v.source_note==r.source_note)return Result::unsupported;
   }
   if(routes.size()>=max_routes)return Result::limit;
   index=(unsigned)routes.size();routes.push_back(r);return Result::ok;
  };
  auto append=[&](step_event note,const Route&r)->Result{
   if(events.size()>=max_events)return Result::limit;
   unsigned route=0;auto result=route_for(r,route);if(result!=Result::ok)return result;
   note.data[32]=(unsigned char)routes[route].source_note;
   PatternEvent e;e.id=events.size()+1;e.native=note;e.route=route;events.push_back(e);return Result::ok;
  };
  /* Match Arrange playback's onset/offset/repeat semantics. Earlier tails are
   * retained. Replace touches onsets in [begin,finish), never earlier gates. */
  for(const auto&e:p.events()){
   if(e.route>=p.routes().size())return Result::invalid;
   auto first=(e.native.time-target->offset)%p.length();if(first<0)first+=p.length();
   for(auto at=first;at<target->length;){
    if(!replace||at<begin||at>=finish){auto note=e.native;note.time=at;auto result=append(note,p.routes()[e.route]);if(result!=Result::ok)return result;}
    if(p.length()>=target->length-at)break;
    at+=p.length();
   }
  }
  std::array<int,128>pad_for;pad_for.fill(-1);
  if(count)for(unsigned pad=0;pad<128;++pad){int n=source_notes[pad];if(n<0)continue;if(n>=128||pad_for[n]>=0)return Result::invalid;pad_for[n]=(int)pad;}
  for(unsigned i=0;i<count;++i){auto note=notes[i];unsigned n=note.data[32];
   if(note.time<0||note.time>=end-start||n>=128||pad_for[n]<0)return Result::invalid;
   note.time+=begin;std::int64_t gate;std::memcpy(&gate,note.data+24,8);if(gate<0)return Result::invalid;
   if(gate>finish-note.time){gate=finish-note.time;std::memcpy(note.data+24,&gate,8);}
   Route r;r.program_key=key;r.pad=(unsigned)pad_for[n];r.source_note=n;auto result=append(note,r);if(result!=Result::ok)return result;
  }
  std::stable_sort(events.begin(),events.end(),[](const PatternEvent&a,const PatternEvent&b){return a.native.time<b.native.time;});
  for(unsigned i=0;i<events.size();++i)events[i].id=i+1;
  std::size_t total=events.size();for(const auto&e:s.library.entries)if(shared||e.pattern.id()!=p.id())total+=e.pattern.events().size();
  if(total>max_events)return Result::limit;
  LibraryEntry value=original;value.link=-1;value.source_mutes={};
  if(original.link>=0)for(unsigned pad=0;pad<128;++pad)if((original.source_mutes[pad/64]>>(pad%64))&1)value.mask[pad/8]|=(unsigned char)(1u<<(pad%8));
  Id id=shared?s.library.next:p.id();
  auto result=Pattern::restore(id,shared?p.id():p.parent(),shared?1:p.revision()+1,target->length,routes,events,getter(),value.pattern);
  if(result!=Result::ok)return result;
  if(shared){s.library.entries.push_back(std::move(value));++s.library.next;}else *source=std::move(value);
  ++s.library.revision;target->pattern=id;target->offset=0;++s.song.revision;s.arr_mode=1;return Result::ok;
 });
}
