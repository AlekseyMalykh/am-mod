/* Value-only block-local Piano Roll view. Opening a clip never changes Store. */
static Result clip_window_pattern(const State&s,Id id,Pattern&out){
 const ArrangementClip*c=nullptr;for(const auto&v:s.song.clips)if(v.id==id)c=&v;
 if(!c||!c->audio_asset.empty())return Result::invalid;
 const Pattern*p=nullptr;for(const auto&e:s.library.entries)if(e.pattern.id()==c->pattern)p=&e.pattern;
 if(!p)return Result::stale;
 if(!c->offset&&c->length==p->length()){out=*p;return Result::ok;}
 std::vector<PatternEvent>events;
 for(const auto&e:p->events()){
  int64_t at=(e.native.time-c->offset)%p->length();if(at<0)at+=p->length();
  for(;at<c->length;){
   if(events.size()>=max_events)return Result::limit;
   auto note=e;note.native.time=at;events.push_back(note);
   if(p->length()>=c->length-at)break;
   at+=p->length();
  }
 }
 std::stable_sort(events.begin(),events.end(),[](const PatternEvent&a,const PatternEvent&b){return a.native.time<b.native.time;});
 for(unsigned i=0;i<events.size();++i)events[i].id=i+1;
 return Pattern::restore(p->id(),p->parent(),p->revision(),c->length,p->routes(),events,getter(),out);
}
static Result materialize_clip_window(State&s,Id id,unsigned&index,bool bind=true){
 auto c=std::find_if(s.song.clips.begin(),s.song.clips.end(),[&](const ArrangementClip&v){return v.id==id;});
 if(c==s.song.clips.end()||index>=s.library.entries.size()||c->pattern!=s.library.entries[index].pattern.id())return Result::stale;
 const LibraryEntry source=s.library.entries[index];
 if(!c->offset&&c->length==source.pattern.length())return Result::ok;
 if(s.song.revision==UINT64_MAX||s.library.revision==UINT64_MAX||s.library.next==UINT64_MAX)return Result::limit;
 Pattern window;auto result=clip_window_pattern(s,id,window);if(result!=Result::ok)return result;
 std::size_t total=window.events().size();for(const auto&e:s.library.entries)total+=e.pattern.events().size();if(total>max_events)return Result::limit;
 need_room(s,1);
 if(s.library.next==UINT64_MAX||s.library.revision==UINT64_MAX)return Result::limit;
 LibraryEntry value=source;value.link=-1;value.keep=value.part=false;value.source_mutes={};
 if(source.link>=0)for(unsigned pad=0;pad<128;++pad)if((source.source_mutes[pad/64]>>(pad%64))&1)value.mask[pad/8]|=(unsigned char)(1u<<(pad%8));
 result=Pattern::restore(s.library.next,source.pattern.id(),source.pattern.revision(),window.length(),window.routes(),window.events(),getter(),value.pattern);
 if(result!=Result::ok)return result;
 const Id pattern=s.library.next++;s.library.entries.push_back(std::move(value));++s.library.revision;
 if(bind){for(auto&v:s.song.clips)if(v.id==id){v.pattern=pattern;v.offset=0;}++s.song.revision;s.arr_mode=1;}
 index=(unsigned)s.library.entries.size()-1;return Result::ok;
}
extern "C" int pt_clip_notes(uint64_t clip,pr_note*out,unsigned capacity,unsigned char loaded[128]){try{
 auto s=snapshot();Pattern window;if(clip_window_pattern(*s,clip,window)!=Result::ok)return -1;
 return pattern_notes(window,out,capacity,loaded);
}catch(...){return -1;}}
