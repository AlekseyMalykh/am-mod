#include "src/arrange_audio_store.h"
#include "src/arrange_audio_player.h"
#include "src/pattern_tools.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
static std::string asset="Freeze3/Freeze-Proof.wav";static uint64_t serial=1;static bool change;
extern "C" uint64_t pt_epoch(){return 7;}
extern "C" uint64_t pt_serial(){return serial;}
extern "C" int pt_arr_info(pt_arrangement*out){*out={};out->clips=1;return 1;}
extern "C" int pt_arr_clip_at(unsigned n,pt_arr_clip*out){if(n)return 0;*out={};out->id=1;out->audio=1;out->audio_frames=100;return 1;}
extern "C" int pt_arr_clip_asset(uint64_t,char*out,size_t n){if(asset.size()>=n)return 0;std::strcpy(out,asset.c_str());if(change)++serial;return 1;}
static void mkdir_ok(const std::string&p){assert(!mkdir(p.c_str(),0755)||errno==EEXIST);}
static void put(const std::string&p,const std::string&data){std::ofstream f(p,std::ios::binary);assert(f);f.write(data.data(),data.size());f.close();assert(f);}
static std::string get(const std::string&p){std::ifstream f(p,std::ios::binary);assert(f);return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};}
static std::string wav(){std::string b(44+600,0);auto number=[&](unsigned at,uint32_t n,unsigned bytes){for(unsigned i=0;i<bytes;++i)b[at+i]=char(n>>(8*i));};std::memcpy(&b[0],"RIFF",4);number(4,b.size()-8,4);std::memcpy(&b[8],"WAVEfmt ",8);number(16,16,4);number(20,1,2);number(22,2,2);number(24,44100,4);number(28,264600,4);number(32,6,2);number(34,24,2);std::memcpy(&b[36],"data",4);number(40,600,4);for(unsigned i=0;i<100;++i){b[44+6*i+2]=0x40;b[44+6*i+5]=0x20;}return b;}
static int pcm(void*,unsigned source,unsigned out,const float*l,const float*r,unsigned frames){assert(source==0&&out==255&&frames==64);for(unsigned i=0;i<frames;++i)assert(std::fabs(l[i]-.5f)<1e-6&&std::fabs(r[i]-.25f)<1e-6);return 1;}
int main(int argc,char**argv){assert(argc==2||argc==3);const std::string root=argv[1],a=root+"/Projects/A.xpj",b=root+"/Projects/B.xpj",aa=root+"/Projects/A_[ProjectData]/"+asset,bb=root+"/Projects/B_[ProjectData]/"+asset;char resolved[4096];
 if(argc==3){
  am_arrange_audio_loaded(b.c_str());assert(am_arrange_audio_resolve("Temp-Project_[ProjectData]",asset.c_str(),resolved,sizeof resolved)==1&&std::string(resolved)==bb&&get(bb)==wav());
  arrange_audio_window w{};w.clip=1;w.frames=w.end=100;w.length=100;w.track=1;char names[1][128];std::strcpy(names[0],asset.c_str());int ready=0;
  for(unsigned i=0;i<2000&&ready==0;++i){ready=arrange_audio_player_prepare(&w,names,1,"Temp-Project_[ProjectData]",7,1,100,0);if(!ready)usleep(1000);}assert(ready==1&&arrange_audio_player_commit(7,1));arrange_audio_player_enable(1);assert(arrange_audio_player_render(0,1,64,pcm,nullptr)==1);arrange_audio_player_enable(0);arrange_audio_player_collect(0,0);
  puts("PASS fresh-process Freeze reopen: project-owned WAV resolves without Temp or shared cache and the real PCM player renders its original stereo samples");return 0;
 }
 assert(geteuid()!=0); // Permission fixture must really enforce the read-only parent.
 mkdir_ok(root+"/Samples");mkdir_ok(root+"/Projects");put("storage-meta",root+"\n");
 assert(!chmod(root.c_str(),0555));errno=0;
 assert(mkdir((root+"/ReadOnlyProof").c_str(),0755)==-1&&(errno==EACCES||errno==EROFS));
 char directory[4096];if(!am_arrange_freeze_directory(directory,sizeof directory)){std::fprintf(stderr,"store error: %s\n",am_arrange_audio_error());return 2;}
 assert(std::string(directory)==root+"/Samples/ArrangeAudio_[ProjectData]");const std::string global=std::string(directory)+"/"+asset;put(global,wav());
 if(!am_arrange_audio_save(a.c_str())){std::fprintf(stderr,"store error: %s\n",am_arrange_audio_error());return 2;}assert(get(aa)==wav());assert(!unlink(aa.c_str()));assert(am_arrange_audio_save(a.c_str())&&get(aa)==wav());
 am_arrange_audio_loaded(a.c_str());assert(am_arrange_audio_resolve("Temp-Project_[ProjectData]",asset.c_str(),resolved,sizeof resolved)==1&&std::string(resolved)==aa);assert(!unlink(global.c_str()));
 assert(am_arrange_audio_save(b.c_str())&&get(bb)==wav()&&get(global)==wav());am_arrange_audio_loaded(b.c_str());assert(!unlink(global.c_str())&&!unlink(aa.c_str()));
 // Saving in place first retains a separate source, then survives native cleanup.
 assert(am_arrange_audio_save(b.c_str())&&get(global)==wav());assert(!unlink(bb.c_str()));assert(am_arrange_audio_save(b.c_str())&&get(bb)==wav());
 auto collision=root+"/Projects/C_[ProjectData]";mkdir_ok(collision);mkdir_ok(collision+"/Freeze3");put(collision+"/"+asset,"other data");assert(!am_arrange_audio_save((root+"/Projects/C.xpj").c_str())&&get(collision+"/"+asset)=="other data");
 asset="Freeze3/Freeze-Absent.wav";assert(!am_arrange_audio_save((root+"/Projects/D.xpj").c_str()));asset="Freeze-Legacy-Lost.wav";assert(am_arrange_audio_save((root+"/Projects/D.xpj").c_str()));
 asset="Freeze3/Freeze-../bad.wav";assert(!am_arrange_audio_save((root+"/Projects/D.xpj").c_str()));asset="Freeze3/Freeze-Proof.wav";change=true;assert(!am_arrange_audio_save((root+"/Projects/D.xpj").c_str()));change=false;
 assert(!unlink(global.c_str()));put(b,"fixture project metadata; audio reference Freeze3/Freeze-Proof.wav");
 puts("PASS Freeze storage: read-only save root with writable Samples/Projects, durable SD namespace, Save/Save-in-place/native cleanup/Save As, no Temp dependency, exclusive publication, collision/missing/stale refusal and legacy missing metadata preserved");
}
