#include "arrange_audio_render_file.h"
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
namespace {
struct FileSum {float l[512]{},r[512]{};};
int file_sum(void*p,unsigned,unsigned,const float*l,const float*r,unsigned n){auto&s=*(FileSum*)p;for(unsigned i=0;i<n;++i){s.l[i]+=l[i];s.r[i]+=r[i];}return 1;}
void render_write(int fd,const void*data,size_t bytes){const char*p=(const char*)data;while(bytes){ssize_t n=write(fd,p,bytes);if(n<0&&errno==EINTR)continue;if(n<=0)throw std::runtime_error("Cannot write rendered sample");p+=n;bytes-=size_t(n);}}
void render_u32(unsigned char*p,uint32_t v){for(unsigned n=0;n<4;++n)p[n]=(unsigned char)(v>>(n*8));}
}
uint64_t am_arrange_audio_render_file(const arrange_audio_window*w,const char assets[][128],unsigned count,
 const am_arrange_tempo_point*tempo,unsigned tempo_count,int64_t from,int64_t to,const char*directory,const char*path,uint64_t epoch,
 const std::atomic<bool>&cancel,std::atomic<unsigned>&progress,const uint64_t*selected,unsigned selected_count){
 if(!w||!assets||!count||count>ARRANGE_AUDIO_WINDOWS||from<0||to<=from||!directory||!path||!epoch)throw std::runtime_error("Invalid audio selection");
 Job j;j.graph=std::make_shared<Graph>();auto&g=*j.graph;g.epoch=epoch;g.receipt=1;g.length=to;g.looping=false;g.directory=directory;
 g.tempo.assign(tempo,tempo+tempo_count);size_t bytes=0;
 for(unsigned i=0;i<count;++i){if(cancel.load())throw std::runtime_error("Audio render cancelled");
  std::shared_ptr<const Audio>audio;for(unsigned k=0;k<i;++k)if(g.assets[k]==assets[i]&&g.clips[k].window.frames==w[i].frames){audio=g.clips[k].audio;break;}
  if(!audio)audio=load(directory,assets[i],epoch,w[i].frames,bytes);
  if(!audio)throw std::runtime_error("Selected audio is missing");
  g.assets.push_back(assets[i]);g.clips.emplace_back(w[i],audio,0,0);
  g.clips.back().render_include=!selected_count||std::find(selected,selected+selected_count,w[i].clip)!=selected+selected_count;
 }
 prepare_edits(j,bytes);prepare_crossfades(g);
 am_arrange_tempo_segment segments[128];am_arrange_tempo_prepared prepared{};
 if(!am_arrange_tempo_prepare(tempo,tempo_count,segments,128,&prepared))throw std::runtime_error("Audio render tempo unavailable");
 long double begin=0,end=0;if(!am_arrange_prepared_seconds(&prepared,from,&begin)||!am_arrange_prepared_seconds(&prepared,to,&end)||end<=begin||end-begin>3600)throw std::runtime_error("Audio render length exceeds one hour");
 uint64_t frames=(uint64_t)std::ceil((end-begin)*44100);if(!frames||frames>(UINT32_MAX-36u)/8u)throw std::runtime_error("Rendered WAV too large");
 int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0644);if(fd<0)throw std::runtime_error("Cannot reserve rendered sample");
 try{
  unsigned char header[44]{};memcpy(header,"RIFF",4);render_u32(header+4,36+(uint32_t)frames*8);memcpy(header+8,"WAVEfmt ",8);render_u32(header+16,16);header[20]=3;header[22]=2;render_u32(header+24,44100);render_u32(header+28,44100*8);header[32]=8;header[34]=32;memcpy(header+36,"data",4);render_u32(header+40,(uint32_t)frames*8);render_write(fd,header,44);
  std::unique_ptr<RenderScratch>scratch(new RenderScratch);scratch->private_mix=true;
  am_arrange_timeline_plan plan{epoch,from,to,44100,0,prepared};
  for(uint64_t at=0;at<frames;at+=512){if(cancel.load())throw std::runtime_error("Audio render cancelled");
   unsigned n=(unsigned)std::min<uint64_t>(512,frames-at);am_arrange_timeline_span span{};span.epoch=epoch;span.frames=n;span.elapsed=(long double)at/44100;
   FileSum sum;if(render_graph(&g,*scratch,0,1,n,0,-1,file_sum,&sum,&plan,&span,1)<0)throw std::runtime_error("Audio render failed");
   float pcm[1024];for(unsigned i=0;i<n;++i){pcm[i*2]=sum.l[i];pcm[i*2+1]=sum.r[i];if(!std::isfinite(pcm[i*2])||!std::isfinite(pcm[i*2+1]))throw std::runtime_error("Non-finite rendered audio");}
   render_write(fd,pcm,n*8);progress.store((unsigned)((at+n)*100/frames));
  }
  if(fsync(fd))throw std::runtime_error("Cannot flush rendered sample");
  close(fd);fd=-1;
 }catch(...){if(fd>=0)close(fd);unlink(path);throw;}
 return frames;
}
