/* Worker only: create one canonical transformed region, shared by Chop views.
 * Source PCM, files and native pad processing remain immutable. */
double edit_seconds(const Graph&g,int64_t tick){
 if(tick<0)return double(tick)/(g.tempo.front().bpm*16.);
 long double seconds=0;
 if(!am_arrange_tick_to_seconds(g.tempo.data(),(unsigned)g.tempo.size(),tick,&seconds))throw std::runtime_error("Audio edit tempo unavailable");
 return double(seconds);
}
void prepare_edits(Job&j,size_t&bytes){
 auto&cs=j.graph->clips;
 for(size_t i=0;i<cs.size();++i){auto&c=cs[i];const auto&w=c.window;const auto&e=w.edit;
  if(!c.audio||!e.end)continue;
  if(e.first>=e.end||e.end>c.audio->frames||e.span<=0||w.view_offset<0||w.view_offset>=e.span||e.pitch<-2400||e.pitch>2400||e.gain<-600||e.gain>120||e.warp>1||e.reverse>1||e.crossfade>3||e.curve>2||e.normalize>1||e.fade_in>44100u*3600||e.fade_out>44100u*3600)throw std::runtime_error("Invalid audio block parameters");
  if(!e.warp){
   c.canonical_seconds=double(e.end-e.first)/(c.audio->rate*std::exp2(e.pitch/1200.));
   c.view_seconds=double(w.view_offset)/e.span*c.canonical_seconds;
   if(!std::isfinite(c.canonical_seconds)||c.canonical_seconds<=0||c.canonical_seconds>3600)throw std::runtime_error("Audio edit duration exceeds limits");
   continue;
  }
  double origin=edit_seconds(*j.graph,w.canonical_start);
  c.view_seconds=edit_seconds(*j.graph,w.canonical_start+w.view_offset)-origin;
  c.canonical_seconds=edit_seconds(*j.graph,w.canonical_start+e.span)-origin;
  if(!std::isfinite(c.canonical_seconds)||c.canonical_seconds<=0||c.canonical_seconds>3600)throw std::runtime_error("Audio edit duration exceeds limits");
  for(size_t k=0;k<i;++k){const auto&old=cs[k];const auto&b=old.window.edit;
   if(old.rendered&&old.audio==c.audio&&b.first==e.first&&b.end==e.end&&b.span==e.span&&b.pitch==e.pitch&&b.reverse==e.reverse&&b.warp==e.warp&&old.window.canonical_start==w.canonical_start){c.rendered=old.rendered;break;}}
  if(c.rendered)continue;
  if(j.previous&&j.previous->tempo.size()==j.graph->tempo.size()){
   bool tempo_same=true;for(size_t k=0;k<j.graph->tempo.size();++k){const auto&a=j.previous->tempo[k],&b=j.graph->tempo[k];tempo_same&=a.tick==b.tick&&a.bpm==b.bpm&&a.curve==b.curve;}
   if(tempo_same)for(const auto&old:j.previous->clips){const auto&b=old.window.edit;
    if(old.rendered&&old.audio==c.audio&&b.first==e.first&&b.end==e.end&&b.span==e.span&&b.pitch==e.pitch&&b.reverse==e.reverse&&b.warp==e.warp&&old.window.canonical_start==w.canonical_start){c.rendered=old.rendered;break;}}
   if(c.rendered){if(c.rendered->pcm.size()>budget/sizeof(float)||bytes>budget-c.rendered->pcm.size()*sizeof(float))throw std::runtime_error("Arrange audio exceeds 256 MB memory budget");bytes+=c.rendered->pcm.size()*sizeof(float);continue;}
  }
  am_pattern::AudioTransform edit;edit.first=e.first;edit.end=e.end;edit.rate=c.audio->rate;edit.pitch=e.pitch;edit.reverse=e.reverse!=0;
  edit.frames=(uint64_t)std::llround(c.canonical_seconds*c.audio->rate);
  if(!edit.frames||edit.frames>budget/8||bytes>budget-size_t(edit.frames)*8)throw std::runtime_error("Arrange audio exceeds 256 MB memory budget");
  /* Tempo points make musical source positions follow step changes. Linear
   * curves are subdivided so stretch changes smoothly across the ramp. */
  uint64_t previous=0;
  for(int64_t local=std::min<int64_t>(e.span,120);;local=std::min(e.span,local+120)){
   uint64_t frame=local==e.span?edit.frames:(uint64_t)std::llround((edit_seconds(*j.graph,w.canonical_start+local)-origin)*c.audio->rate);
   if(frame>previous){edit.map.push_back({frame,(uint64_t)((__uint128_t)local*(e.end-e.first)/e.span)});previous=frame;}
   if(local==e.span)break;
   if(edit.map.size()>131072)throw std::runtime_error("Warp map exceeds limits");
  }
  auto audio=std::make_shared<Audio>();audio->name=c.audio->name;audio->epoch=c.audio->epoch;audio->frames=edit.frames;audio->rate=c.audio->rate;
  am_pattern::arrange_audio_transform(c.audio->pcm,edit,audio->pcm,budget-bytes);
  bytes+=audio->pcm.size()*sizeof(float);c.rendered=audio;
 }
 // Analyze the canonical processed region once on the worker, never on RT.
 // Chop views share this reference peak; fades and row/clip gain remain independent.
 for(auto&c:cs)if(c.audio&&c.window.edit.normalize){
  const auto&e=c.window.edit;const auto&a=c.rendered?*c.rendered:*c.audio;
  uint64_t first=c.rendered?0:e.first,end=c.rendered?a.frames:e.end;float peak=0;
  for(uint64_t f=first;f<end;++f)for(unsigned ch=0;ch<2;++ch)peak=std::max(peak,std::fabs(a.pcm[size_t(f)*2+ch]));
  c.normalization=peak>1e-12f?float(std::pow(10.,-.1/20.)/peak):1.f;
 }
}
bool automatic_crossfade(const Clip&c){return c.audio&&c.window.track&&c.window.edit.crossfade!=3&&(!c.window.frozen||c.window.edit.crossfade);}
void prepare_crossfades(Graph&g){
 uint64_t rows[32]={};unsigned count=0;
 for(auto&c:g.clips){if(!automatic_crossfade(c))continue;unsigned i=0;while(i<count&&rows[i]!=c.window.track)++i;
  if(i==count){if(count==32)throw std::runtime_error("Too many audio rows");rows[count++]=c.window.track;}c.group=i;
 }
 for(size_t x=0;x<g.clips.size();++x)for(size_t y=x+1;y<g.clips.size();++y){
  Clip*a=&g.clips[x],*b=&g.clips[y];if(!automatic_crossfade(*a)||!automatic_crossfade(*b)||a->window.track!=b->window.track)continue;
  if(b->window.start<a->window.start||(b->window.start==a->window.start&&b->window.clip<a->window.clip))std::swap(a,b);
  double lo=b->window.start,hi=double(std::min(a->window.start+a->window.length,b->window.start+b->window.length));if(hi<=lo)continue;
  if(a->overlaps.size()>=64||b->overlaps.size()>=64)throw std::runtime_error("Too many overlapping audio blocks");
  bool contained=b->window.start+b->window.length<a->window.start+a->window.length;
  unsigned curve=a->window.edit.crossfade==1||b->window.edit.crossfade==1?0u:1u;
  a->overlaps.push_back({lo,(lo+hi)/2,hi,contained?2u:1u,curve});b->overlaps.push_back({lo,(lo+hi)/2,hi,contained?3u:0u,curve});
 }
}
