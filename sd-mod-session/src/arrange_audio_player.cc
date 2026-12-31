#include "audio_load.h"
#include "arrange_audio_player.h"
#include "arrange_audio_asset.h"
#include "arrange_audio_transform.h"
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
#include <pthread.h>
#include <stdexcept>
extern "C" uint64_t pt_epoch(void) __attribute__((weak));
extern "C" int am_arrange_tempo_elapsed(double,double,double*) __attribute__((weak));
extern "C" int pt_arr_tempo_points(am_arrange_tempo_point*,unsigned,unsigned*) __attribute__((weak));
namespace {
constexpr unsigned capacity=8192;
constexpr size_t budget=256u*1024u*1024u;
struct Audio {std::string name;uint64_t epoch,frames;unsigned rate;std::vector<float>pcm;};
struct Overlap {double lo,mid,hi;unsigned kind,curve;};
struct Clip {arrange_audio_window window;std::shared_ptr<const Audio> audio,rendered;int64_t fade_in_end,fade_out_start;
 double canonical_seconds=0,view_seconds=0;float normalization=1;
 unsigned group=32;std::vector<Overlap>overlaps;bool render_include=true;
 mutable bool natural_valid=false;mutable int64_t natural_frame=0;mutable double natural_source=0,natural_tick=0,natural_step=0;
 Clip(const arrange_audio_window&w,std::shared_ptr<const Audio>a,int64_t in,int64_t out):window(w),audio(std::move(a)),fade_in_end(in),fade_out_start(out){}
}; /* equal-power crossfade of overlapping blocks on a row */
struct Graph {uint64_t epoch,receipt;int64_t length;bool looping;std::string directory;std::vector<Clip>clips;std::vector<std::string>assets;std::vector<am_arrange_tempo_point>tempo;};
struct Job {std::atomic<bool>done{false};std::shared_ptr<Graph>graph;std::shared_ptr<const Graph>previous;char error[128]{};};
/* Never destruct on RT or at static teardown while a detached IO job is running. */
struct Control {Job*job=nullptr;std::shared_ptr<const Graph>owner,ready;std::vector<std::shared_ptr<const Graph>>retired;char error[128]{};};
Control&control(){static Control*c=new Control;return *c;}
std::atomic<const Graph*>active{nullptr};std::atomic<unsigned>readers{0};std::atomic<bool>enabled{false};
static_assert(ATOMIC_POINTER_LOCK_FREE==2,"Audio graph pointer must be lock free");
constexpr unsigned mix_slots=ARRANGE_AUDIO_WINDOWS;
struct MixSlot {std::atomic<uint64_t>track{0};std::atomic<uint32_t>out{255};std::atomic<float>gl{1},gr{1};};
MixSlot mix_table[mix_slots];std::atomic<unsigned>mix_count{0},mix_version{0};
/* Audio owner only: last consistent copy and the gains already applied per row. */
struct MixCopy {uint64_t track;unsigned out;float gl,gr;};
struct MixRamp {uint64_t track;float gl,gr;};
struct RenderScratch {
 // Live and offline renders own separate scratch space. Preserve clip order.
 unsigned short candidates[ARRANGE_AUDIO_WINDOWS]{};
 // Reuse the normalization pass for up to 32 clips at 128 frames.
 // Larger buffers and additional clips fall back to direct calculation.
 float gains[4096]{};
 double exact_ticks[capacity]{},exact_seconds[capacity]{};
 float left[capacity]{},right[capacity]{},row_norm[32][capacity]{};
 unsigned char row_count[32][capacity]{};
 MixCopy mix_copy[mix_slots]{};unsigned mix_copied=0;
 MixRamp mix_ramp[mix_slots]{};unsigned mix_ramps=0;bool private_mix=false;
};
static RenderScratch live_scratch;
void mix_snapshot(RenderScratch&s){auto&mix_copy=s.mix_copy;auto&mix_copied=s.mix_copied;for(unsigned attempt=0;attempt<3;++attempt){unsigned v=mix_version.load(std::memory_order_acquire);if(v&1u){continue;}
  unsigned n=std::min(mix_count.load(std::memory_order_relaxed),mix_slots);MixCopy local[mix_slots];
  for(unsigned i=0;i<n;++i)local[i]={mix_table[i].track.load(std::memory_order_relaxed),mix_table[i].out.load(std::memory_order_relaxed),mix_table[i].gl.load(std::memory_order_relaxed),mix_table[i].gr.load(std::memory_order_relaxed)};
  std::atomic_thread_fence(std::memory_order_acquire);if(mix_version.load(std::memory_order_relaxed)!=v){continue;}
  std::copy(local,local+n,mix_copy);mix_copied=n;return;}}
const MixCopy*mix_find(RenderScratch&s,uint64_t track){auto&mix_copy=s.mix_copy;auto&mix_copied=s.mix_copied;for(unsigned i=0;i<mix_copied;++i)if(mix_copy[i].track==track)return mix_copy+i;return nullptr;}
MixRamp*ramp_find(RenderScratch&s,uint64_t track,float gl,float gr){auto&mix_ramp=s.mix_ramp;auto&mix_ramps=s.mix_ramps;for(unsigned i=0;i<mix_ramps;++i)if(mix_ramp[i].track==track)return mix_ramp+i;
  if(mix_ramps<mix_slots){mix_ramp[mix_ramps]={track,gl,gr};return mix_ramp+mix_ramps++;}mix_ramp[0]={track,gl,gr};return mix_ramp;}
uint32_t le(const unsigned char*p,unsigned n){uint32_t v=0;for(unsigned i=0;i<n;++i)v|=uint32_t(p[i])<<(8*i);return v;}
void read(std::ifstream&f,void*out,size_t size){if(!f.read((char*)out,size))throw std::runtime_error("Truncated Arrange WAV");}
std::shared_ptr<const Audio>load(const std::string&dir,const std::string&name,uint64_t epoch,uint64_t frames,size_t&bytes){
 if(name.empty()||name.size()>127||name[0]=='/'||name.find("..")!=std::string::npos||name.find('\\')!=std::string::npos)throw std::runtime_error("Invalid Arrange WAV name");
 char resolved[4096];std::string path=dir+"/"+name;
 if(am_arrange_audio_resolve){int found=am_arrange_audio_resolve(dir.c_str(),name.c_str(),resolved,sizeof resolved);if(!found)return {};if(found<0)throw std::runtime_error("Cannot resolve Arrange WAV");path=resolved;}
 std::ifstream f(path,std::ios::binary);if(!f){if(arrange_audio_asset_missing(dir.c_str(),name.c_str()))return {};throw std::runtime_error("Cannot open Arrange WAV");}
 unsigned char h[24];read(f,h,12);if(std::memcmp(h,"RIFF",4)||std::memcmp(h+8,"WAVE",4))throw std::runtime_error("Invalid Arrange WAV");
 unsigned format=0,channels=0,bits=0,align=0,rate=0;uint64_t size=0;std::streampos data=0;
 for(unsigned guard=0;guard<128&&f;++guard){read(f,h,8);uint32_t n=le(h+4,4);auto at=f.tellg();
  if(!std::memcmp(h,"fmt ",4)&&n>=16){read(f,h,16);format=le(h,2);channels=le(h+2,2);rate=le(h+4,4);align=le(h+12,2);bits=le(h+14,2);}
  else if(!std::memcmp(h,"data",4)){data=at;size=n;break;}
  f.seekg(at+std::streamoff(n)+std::streamoff(n&1));}
 if(!data||channels<1||channels>2||rate<8000||rate>192000||align!=channels*(bits/8)||!align||size%align||size/align!=frames||
  !((format==1&&(bits==16||bits==24||bits==32))||(format==3&&bits==32)))throw std::runtime_error("Unsupported Arrange WAV format or length");
 if(frames>budget/(2*sizeof(float))||bytes>budget-size_t(frames)*2*sizeof(float))throw std::runtime_error("Arrange audio exceeds 256 MB memory budget");
 bytes+=size_t(frames)*2*sizeof(float);auto a=std::make_shared<Audio>();a->name=name;a->epoch=epoch;a->frames=frames;a->rate=rate;a->pcm.resize(size_t(frames)*2);
 f.seekg(data);unsigned char block[8192];uint64_t at=0;
 while(at<frames){unsigned count=(unsigned)std::min<uint64_t>(frames-at,sizeof block/align);read(f,block,count*align);
  for(unsigned i=0;i<count;++i)for(unsigned ch=0;ch<2;++ch){auto p=block+i*align+(ch<channels?ch:0)*(bits/8);float v=0;
   if(format==3)std::memcpy(&v,p,4);else if(bits==16)v=float(int16_t(le(p,2)))/32768.f;
   else if(bits==24){int32_t x=int32_t(le(p,3));if(x&0x800000)x-=0x1000000;v=float(x)/8388608.f;}
   else v=float(int32_t(le(p,4)))/2147483648.f;
   if(!std::isfinite(v))throw std::runtime_error("Non-finite Arrange WAV audio");
   a->pcm[size_t(at+i)*2+ch]=v;}
  at+=count;}
 return a;
}
#include "arrange_audio_prepare.inc"
void*worker(void*ptr){auto&j=*(Job*)ptr;try{
  if(am_mp_background)am_mp_background();
  size_t bytes=0;
 for(size_t i=0;i<j.graph->clips.size();++i){auto&c=j.graph->clips[i];const auto&name=j.graph->assets[i];
  if(arrange_audio_asset_missing(j.graph->directory.c_str(),name.c_str()))continue;
  for(size_t k=0;k<i;++k)if(j.graph->assets[k]==name&&j.graph->clips[k].window.frames==c.window.frames){c.audio=j.graph->clips[k].audio;break;}
  if(!c.audio&&j.previous&&j.previous->epoch==j.graph->epoch&&j.previous->directory==j.graph->directory)
   for(const auto&old:j.previous->clips)if(old.audio&&old.audio->name==name&&old.audio->frames==c.window.frames){c.audio=old.audio;bytes+=c.audio->pcm.size()*sizeof(float);break;}
  if(!c.audio)c.audio=load(j.graph->directory,name,j.graph->epoch,c.window.frames,bytes);
  if(bytes>budget)throw std::runtime_error("Arrange audio exceeds 256 MB memory budget");
 }
 prepare_edits(j,bytes);
 prepare_crossfades(*j.graph);
 }catch(const std::exception&e){std::snprintf(j.error,sizeof j.error,"%s",e.what());}catch(...){std::snprintf(j.error,sizeof j.error,"Arrange audio loading failed");}
 j.done.store(true,std::memory_order_release);return nullptr;}
bool matches(const Graph&g,const arrange_audio_window*w,const char assets[][128],unsigned n,const char*dir,uint64_t epoch,uint64_t receipt,int64_t length,int looping){
 if(g.epoch!=epoch||g.receipt!=receipt||g.length!=length||g.directory!=dir||g.clips.size()!=n||g.looping!=(looping!=0))return false;
 for(unsigned i=0;i<n;++i){const auto&a=g.clips[i].window;const auto&b=w[i];if(!std::memchr(assets[i],0,128)||g.assets[i]!=assets[i]||a.clip!=b.clip||a.mix!=b.mix||a.track!=b.track||a.source!=b.source||a.frames!=b.frames||a.first!=b.first||a.end!=b.end||a.start!=b.start||a.length!=b.length||a.frozen!=b.frozen||!am_audio_edit_equal(&a.edit,&b.edit)||a.canonical_start!=b.canonical_start||a.view_offset!=b.view_offset)return false;}return true;
}
bool availability_matches(const Graph&g){for(size_t i=0;i<g.clips.size();++i){
 if(arrange_audio_asset_missing(g.directory.c_str(),g.assets[i].c_str())!=!g.clips[i].audio)return false;}
 return true;
}
void reclaim(Control&c){if(!readers.load(std::memory_order_seq_cst))c.retired.clear();}
}
extern "C" void arrange_audio_player_mix_begin(){mix_version.fetch_add(1,std::memory_order_acq_rel);}
extern "C" void arrange_audio_player_mix(unsigned slot,uint64_t track,unsigned out,float db,float pan){
 if(slot>=mix_slots){return;}
 if(!std::isfinite(db)){db=-1000;}
 if(!std::isfinite(pan)){pan=0;}
pan=std::max(-1.f,std::min(1.f,pan));float g=db<=-100?0.f:std::pow(10.f,std::min(db,12.f)/20.f);
 mix_table[slot].track.store(track,std::memory_order_relaxed);mix_table[slot].out.store(out<=8||out==255?out:255,std::memory_order_relaxed);
 mix_table[slot].gl.store(g*(pan>0?1-pan:1),std::memory_order_relaxed);mix_table[slot].gr.store(g*(pan<0?1+pan:1),std::memory_order_relaxed);}
extern "C" void arrange_audio_player_mix_end(unsigned count){mix_count.store(std::min(count,mix_slots),std::memory_order_relaxed);mix_version.fetch_add(1,std::memory_order_acq_rel);}
extern "C" unsigned arrange_audio_player_mix_revision(){return mix_version.load(std::memory_order_acquire);}
extern "C" int arrange_audio_player_clip_gain(uint64_t clip,float*l,float*r){
 if(!l||!r)return 0;
 unsigned version=mix_version.load(std::memory_order_acquire);if(version&1)return 0;
 unsigned count=mix_count.load(std::memory_order_relaxed);
 for(unsigned i=0;i<count;++i)if(mix_table[i].track.load(std::memory_order_relaxed)==clip){
  float a=mix_table[i].gl.load(std::memory_order_relaxed),b=mix_table[i].gr.load(std::memory_order_relaxed);
  if(version!=mix_version.load(std::memory_order_acquire))return 0;
  *l=a;*r=b;return 1;
 }return 0;
}
extern "C" const char*arrange_audio_player_error(){return control().error;}
static std::atomic<bool>export_only{false};
static std::atomic_flag render_busy=ATOMIC_FLAG_INIT;
extern "C" void arrange_audio_player_export(int on){export_only.store(on!=0,std::memory_order_release);}
extern "C" void arrange_audio_player_enable(int on){enabled.store(on!=0,std::memory_order_release);}
extern "C" void arrange_audio_player_collect(uint64_t epoch,int retain){
 auto&c=control();
 if(c.job&&(!retain||c.job->graph->epoch!=epoch)&&c.job->done.load(std::memory_order_acquire)){delete c.job;c.job=nullptr;}
 // A prepared graph has not been published to audio readers. Drop stale PCM
 // even if playback never started or another graph still has readers.
 if(c.ready&&(!retain||c.ready->epoch!=epoch))c.ready.reset();
 if(!retain||(c.owner&&c.owner->epoch!=epoch)){
  active.store(nullptr,std::memory_order_seq_cst);
  if(!readers.load(std::memory_order_seq_cst)){c.owner.reset();c.retired.clear();}
 }else reclaim(c);
}
extern "C" int arrange_audio_player_prepare(const arrange_audio_window*w,const char assets[][128],unsigned n,const char*dir,uint64_t epoch,uint64_t receipt,int64_t length,int looping){
 auto&c=control();reclaim(c);
 if(c.retired.size()>=2)return 0; /* defer publication until an audio quiescent point */
 if(!dir||!epoch||!receipt||length<=0||n>ARRANGE_AUDIO_WINDOWS||(n&&(!w||!assets)))return -1;
 if(c.job){auto*j=c.job;if(!j->done.load(std::memory_order_acquire))return 0;
  bool same=matches(*j->graph,w,assets,n,dir,epoch,receipt,length,looping);
  if(same&&j->error[0]){std::snprintf(c.error,sizeof c.error,"%s",j->error);delete j;c.job=nullptr;return -1;}
  if(same){c.ready=j->graph;c.error[0]=0;}
  delete j;c.job=nullptr;if(same)return 1;
 }
 if(c.ready&&matches(*c.ready,w,assets,n,dir,epoch,receipt,length,looping)&&availability_matches(*c.ready))return 1;
 if(c.owner&&matches(*c.owner,w,assets,n,dir,epoch,receipt,length,looping)&&availability_matches(*c.owner)){c.ready.reset();return 1;}
 try{std::unique_ptr<Job>j(new Job);j->graph=std::make_shared<Graph>();j->graph->epoch=epoch;j->graph->receipt=receipt;j->graph->length=length;j->graph->looping=looping!=0;j->graph->directory=dir;j->previous=c.owner;
  am_arrange_tempo_point tempo[128];unsigned tempo_count=0;
  if(pt_arr_tempo_points&&!pt_arr_tempo_points(tempo,128,&tempo_count))throw std::runtime_error("Arrange tempo snapshot unavailable");
  if(!tempo_count){double bpm=120,seconds=0;if(am_arrange_tempo_elapsed&&am_arrange_tempo_elapsed(0,960,&seconds)&&seconds>0){double candidate=60/seconds;if(candidate>=20&&candidate<=999)bpm=candidate;}tempo[0]={0,bpm,AM_TEMPO_STEP};tempo_count=1;}
  j->graph->tempo.assign(tempo,tempo+tempo_count);
  for(unsigned i=0;i<n;++i){const auto&v=w[i];if(v.source>=128||!v.frames||v.first>=v.end||v.end>v.frames||v.start<0||v.length<=0||v.start>length-v.length||!std::memchr(assets[i],0,128))throw std::runtime_error("Invalid Arrange audio window");
   j->graph->clips.push_back({v,{},v.start,v.start+v.length});j->graph->assets.emplace_back(assets[i]);}
  pthread_t t;if(pthread_create(&t,nullptr,worker,j.get()))throw std::runtime_error("Cannot start Arrange audio loader");pthread_detach(t);c.job=j.release();return 0;
 }catch(const std::exception&e){std::snprintf(c.error,sizeof c.error,"%s",e.what());return -1;}
}
extern "C" int arrange_audio_player_commit(uint64_t epoch,uint64_t receipt){
 auto&c=control();if(!c.ready||c.ready->epoch!=epoch||c.ready->receipt!=receipt)return c.owner&&c.owner->epoch==epoch&&c.owner->receipt==receipt;
 if(c.retired.size()>=2)return 0;
 try{if(c.owner)c.retired.push_back(c.owner);}catch(...){return 0;}
 c.owner=std::move(c.ready);active.store(c.owner.get(),std::memory_order_seq_cst);reclaim(c);return 1;
}
/* PCM needs one inverse position per output sample. Use binary64 libm here:
 * ARM long-double expm1 is software quad math. The control/timeline origin
 * and loop arithmetic remain long double; no per-clip tempo inversion. */
static bool pcm_tick(const am_arrange_tempo_prepared&m,double seconds,double&tick){
 if(!m.segments||!m.count)return false;
 unsigned lo=0,hi=m.count;
 while(hi-lo>1){unsigned mid=lo+(hi-lo)/2;if(double(m.segments[mid].seconds)<=seconds)lo=mid;else hi=mid;}
 const auto&s=m.segments[lo];double delta=seconds-double(s.seconds),bpm=double(s.bpm),slope=double(s.slope);
 double distance=slope==0?delta*bpm*16.:bpm*std::expm1(delta*slope*16.)/slope;
 tick=double(s.tick)+distance;return std::isfinite(tick)&&tick>=0;
}
extern "C" int am_arrange_playback_clip_audible(uint64_t) __attribute__((weak));
static float fade_curve(double x,unsigned curve){
 if(x<=0.)return 0.f;
 if(!(x<1.))return 1.f;
 return float(curve==1?std::sin(x*1.5707963267948966):curve==2?x*x*(3-2*x):x);
}
static float automatic_gain(const Clip&c,double tick){
 double gain=1;
 for(const auto&o:c.overlaps){double x;
  if(o.kind<2){x=(tick-o.lo)/(o.hi-o.lo);if(o.kind==1)x=1-x;}
  else {if(tick<o.lo||tick>=o.hi)continue;x=tick<o.mid?(tick-o.lo)/(o.mid-o.lo):(o.hi-tick)/(o.hi-o.mid);if(o.kind==2)x=1-x;}
  gain*=fade_curve(x,o.curve);
 }
 return float(gain);
}
static int render_graph(const Graph*g,RenderScratch&scratch,double tick,double step,unsigned frames,unsigned rate,int64_t clock_frame,arrange_audio_emit emit,void*user,const am_arrange_timeline_plan*plan,const am_arrange_timeline_span*span,uint64_t receipt){
 auto&exact_ticks=scratch.exact_ticks;auto&exact_seconds=scratch.exact_seconds;
 auto&left=scratch.left;auto&right=scratch.right;auto&row_norm=scratch.row_norm;auto&row_count=scratch.row_count;
 // Include every sample, even when the block wraps or spans multiple laps.
 double min_tick=DBL_MAX,max_tick=-DBL_MAX;
 double tail_min=DBL_MAX,tail_max=-DBL_MAX;
 int result=0;
 if(plan){
  if(!span||!g||g->epoch!=plan->epoch||g->receipt!=receipt||span->epoch!=plan->epoch||!plan->rate||span->frames>frames){return -1;}
  long double from=0,to=0;
  if(!am_arrange_prepared_seconds(&plan->tempo,plan->from,&from)||!am_arrange_prepared_seconds(&plan->tempo,plan->to,&to)||to<=from){return -1;}
  /* Keep precise timeline anchors, but do not run software binary128 math
   * tens of thousands of times per second on ARM. */
  const double begin=double(from),length=double(to-from),origin=double(span->elapsed),inverse_rate=1./plan->rate;
  for(unsigned i=0;i<span->frames;++i){
   double elapsed=origin+i*inverse_rate;
   if(plan->looping){double eps=16*DBL_EPSILON*std::fmax(1.,std::fabs(elapsed));elapsed-=std::floor((elapsed+eps)/length)*length;if(elapsed<0)elapsed=0;}
   exact_seconds[i]=begin+elapsed;
   if(!pcm_tick(plan->tempo,exact_seconds[i],exact_ticks[i])){return -1;}
   double rounded=std::round(exact_ticks[i]);if(std::fabs(exact_ticks[i]-rounded)<1e-9)exact_ticks[i]=rounded;
   // A wrap touches two short ranges, not the whole song between them.
   // Split once. Further laps use conservative bounds for the second range.
   if(i&&tail_min==DBL_MAX&&exact_ticks[i]<exact_ticks[i-1]){
    tail_min=min_tick;tail_max=max_tick;min_tick=DBL_MAX;max_tick=-DBL_MAX;
   }
   min_tick=std::min(min_tick,exact_ticks[i]);
   max_tick=std::max(max_tick,exact_ticks[i]);
  }
 }
 if(g){result=1;if(!scratch.private_mix)mix_snapshot(scratch);uint64_t touched[mix_slots];float target_l[mix_slots],target_r[mix_slots];unsigned touched_count=0;
  auto outside=[&](const arrange_audio_window&w){
   if(!plan)return false;
   double lo=double(w.start),hi=double(w.start+w.length);
   return (max_tick<lo||min_tick>=hi)&&(tail_max<lo||tail_min>=hi);
  };
  // At most two simultaneous clips use their own crossfade gains directly.
  // Count candidates per row first, then build normalization only where a
  // third clip is possible. Include unselected neighbours for offline mix.
  unsigned rows[32]={},count=0;
  if(g->clips.size()>ARRANGE_AUDIO_WINDOWS)return -1;
  for(unsigned k=0;k<g->clips.size();++k){
   const auto&c=g->clips[k];
   if(!c.audio||outside(c.window))continue;
   if(plan&&!scratch.private_mix&&am_arrange_playback_clip_audible&&!am_arrange_playback_clip_audible(c.window.clip))continue;
   scratch.candidates[count++]=k;
   if(c.group<32)++rows[c.group];
  }
  for(unsigned row=0;row<32;++row)if(rows[row]>2){
   std::memset(row_norm[row],0,frames*sizeof(float));
   std::memset(row_count[row],0,frames*sizeof(unsigned char));
  }
  const unsigned cache_count=frames?std::min(count,4096u/frames):0;
  for(unsigned k=0;k<count;++k){
   const auto&c=g->clips[scratch.candidates[k]];
   if(c.group>=32||rows[c.group]<=2)continue;
   for(unsigned i=0;i<frames;++i){if(plan&&i>=span->frames)break;double t=plan?exact_ticks[i]:tick+i*step;if(!plan&&g->looping)t=std::fmod(t,double(g->length));
    if(t<c.window.start||t>=c.window.start+c.window.length)continue;
    float gain=automatic_gain(c,t);if(k<cache_count)scratch.gains[k*frames+i]=gain;row_norm[c.group][i]+=gain*gain;if(row_count[c.group][i]<255)++row_count[c.group][i];
   }
  }
  for(unsigned k=0;k<count;++k){
  const auto&c=g->clips[scratch.candidates[k]];
  if(scratch.private_mix&&!c.render_include)continue;
  const auto&w=c.window;bool sound=false;
  double begin=g->looping?std::fmod(tick,double(g->length)):tick,end=begin+double(frames)*step;
  if(!plan&&end<=double(g->length)&&(double(w.start)>=end||double(w.start+w.length)<=begin))continue;
  long double precise_clip_seconds=0;if(plan&&!am_arrange_prepared_seconds(&plan->tempo,w.start,&precise_clip_seconds)){result=-1;break;}const double clip_seconds=double(precise_clip_seconds);
  double natural_source=0,natural_step=rate?double(c.audio->rate)/rate:0;bool natural=false;
  if(!plan&&rate&&clock_frame>=0&&am_arrange_tempo_elapsed){double elapsed;
   if(c.natural_valid&&begin>=c.natural_tick&&clock_frame>=c.natural_frame&&fabs(begin-(c.natural_tick+(clock_frame-c.natural_frame)*c.natural_step))<=fmax(8.,step*frames)){
    natural_source=c.natural_source+(clock_frame-c.natural_frame)*natural_step;natural=true;
   }else if(am_arrange_tempo_elapsed(double(w.start),begin,&elapsed)){natural_source=double(w.first)+elapsed*c.audio->rate;natural=true;}
   if(natural){c.natural_valid=true;c.natural_frame=clock_frame;c.natural_source=natural_source;c.natural_tick=begin;c.natural_step=step;}
  }
  // Edits are immutable for this graph. Only position and fades vary per sample.
  const auto&e=w.edit;
  const double ratio=e.end&&!e.warp?std::exp2(e.pitch/1200.):1.;
  const double duration=e.end&&!e.warp?double(e.end-e.first)/(c.audio->rate*ratio):c.canonical_seconds;
  const float base_gain=!e.end?1.f:e.gain<=-600?0.f:c.normalization*float(std::pow(10.,e.gain/200.));
  for(unsigned i=0;i<frames;++i){left[i]=right[i]=0;if(plan&&i>=span->frames)continue;double t=plan?double(exact_ticks[i]):tick+double(i)*step;if(!plan&&g->looping)t=std::fmod(t,double(g->length));if(t<w.start||t>=w.start+w.length)continue;
   double frame=plan?double(w.first)+(exact_seconds[i]-clip_seconds)*c.audio->rate:natural?natural_source+i*natural_step:double(w.first)+(t-double(w.start))*double(w.end-w.first)/double(w.length);
   if(natural&&t<begin){double elapsed;if(!am_arrange_tempo_elapsed(double(w.start),t,&elapsed))continue;frame=double(w.first)+elapsed*c.audio->rate;}
   const Audio*audio=c.audio.get();uint64_t source_first=w.first,source_end=w.end;float edit_gain=1;
   if(e.end){double elapsed;
    if(plan)elapsed=exact_seconds[i]-clip_seconds;
    else if(rate&&clock_frame>=0&&am_arrange_tempo_elapsed){if(!am_arrange_tempo_elapsed(double(w.start),t,&elapsed))continue;}
    else elapsed=(t-double(w.start))*c.canonical_seconds/e.span;
    double position=c.view_seconds+elapsed;
    if(position<0||position>=duration)continue;
    if(e.warp){audio=c.rendered.get();if(!audio)continue;source_first=0;source_end=audio->frames;frame=position*audio->rate;}
    else {source_first=e.first;source_end=e.end;double distance=position*c.audio->rate*ratio;frame=e.reverse?double(e.end-1)-distance:double(e.first)+distance;}
    edit_gain=base_gain;
    if(e.fade_in)edit_gain*=fade_curve(position*44100/e.fade_in,e.curve);
    if(e.fade_out)edit_gain*=fade_curve((duration-position)*44100/e.fade_out,e.curve);
   }
   if(frame<double(source_first)||frame>=double(source_end))continue;
   uint64_t a=(uint64_t)frame,b=std::min(a+1,source_end-1);if(a>=source_end)continue;
   float f=float(frame-double(a));left[i]=(audio->pcm[a*2]*(1-f)+audio->pcm[b*2]*f)*edit_gain;right[i]=(audio->pcm[a*2+1]*(1-f)+audio->pcm[b*2+1]*f)*edit_gain;sound=true;
   if(c.group<32){
    float gain=rows[c.group]>2&&k<cache_count?scratch.gains[k*frames+i]:automatic_gain(c,t);
    if(rows[c.group]>2&&row_count[c.group][i]>2){
     const float norm=row_norm[c.group][i];gain=norm>1e-12f?gain/std::sqrt(norm):0.f;
    }
    left[i]*=gain;right[i]*=gain;
   }
  }
  if(!sound)continue;
  /* Row level/pan, ramped over the block from the gain applied last time; Out of the row. */
  uint64_t mix=w.mix?w.mix:w.track;const MixCopy*m=mix?mix_find(scratch,mix):nullptr;unsigned out=m?m->out:255u;float gl=m?m->gl:1.f,gr=m?m->gr:1.f;
  MixRamp*ramp=ramp_find(scratch,mix,gl,gr);float sl=ramp->gl,sr=ramp->gr;
  if(sl!=gl||sr!=gr||gl!=1.f||gr!=1.f)for(unsigned i=0;i<frames;++i){float k=float(i+1)/float(frames);left[i]*=sl+(gl-sl)*k;right[i]*=sr+(gr-sr)*k;}
  bool seen=false;for(unsigned j=0;j<touched_count;++j)seen|=touched[j]==mix;if(!seen&&touched_count<mix_slots){touched[touched_count]=mix;target_l[touched_count]=gl;target_r[touched_count]=gr;++touched_count;}
  if(!emit(user,w.source,out,left,right,frames)){result=-1;break;}
 }
  for(unsigned j=0;j<touched_count;++j){MixRamp*ramp=ramp_find(scratch,touched[j],target_l[j],target_r[j]);ramp->gl=target_l[j];ramp->gr=target_r[j];}
 }
 return result;
}
static int render(double tick,double step,unsigned frames,unsigned rate,int64_t clock_frame,arrange_audio_emit emit,void*user,const am_arrange_timeline_plan*plan=nullptr,const am_arrange_timeline_span*span=nullptr,uint64_t receipt=0,bool offline=false){
 if(!offline&&export_only.load(std::memory_order_acquire))return 0;
 if((!plan&&!enabled.load(std::memory_order_acquire))||!frames||frames>capacity||!emit||!std::isfinite(tick)||tick<0||!std::isfinite(step)||step<=0)return 0;
 if(render_busy.test_and_set(std::memory_order_acquire))return -1;
 struct RenderGuard{~RenderGuard(){render_busy.clear(std::memory_order_release);}}guard;
 readers.fetch_add(1,std::memory_order_seq_cst);const Graph*g=active.load(std::memory_order_seq_cst);
 if(g&&pt_epoch&&pt_epoch()!=g->epoch)g=nullptr;
 int result=render_graph(g,live_scratch,tick,step,frames,rate,clock_frame,emit,user,plan,span,receipt);
 readers.fetch_sub(1,std::memory_order_seq_cst);return result;
}
extern "C" int arrange_audio_player_render(double tick,double step,unsigned frames,arrange_audio_emit emit,void*user){return render(tick,step,frames,0,-1,emit,user);}
extern "C" int arrange_audio_player_render_offline_at(double tick,double step,unsigned frames,unsigned rate,int64_t frame,arrange_audio_emit emit,void*user){return render(tick,step,frames,rate,frame,emit,user,nullptr,nullptr,0,true);}
extern "C" int arrange_audio_player_render_at(double tick,double step,unsigned frames,unsigned rate,int64_t frame,arrange_audio_emit emit,void*user){return render(tick,step,frames,rate,frame,emit,user);}

extern "C" int arrange_audio_player_render_timeline(const am_arrange_timeline_plan*p,const am_arrange_timeline_span*s,uint64_t receipt,unsigned frames,arrange_audio_emit emit,void*user){
 if(!p||!s)return -1;
 return render(0,1,frames,0,-1,emit,user,p,s,receipt);
}

#include "arrange_audio_render_file.inc"
