#define _GNU_SOURCE 1
#include "audio_load.h"
#include "arrange_audio_asset.h"
#include "pattern_tools.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <dirent.h>
#include <sys/file.h>
#include <limits.h>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <vector>
#include <memory>
#include <thread>
#include <atomic>
#include "resample_file_probe.h"
#include "arrange_tempo_map.h"
#pragma weak pt_arr_info
#pragma weak pt_arr_clip_at
#pragma weak pt_arr_clip_asset
#pragma weak pt_serial
#ifndef AM_FREEZE_STORAGE_META
#define AM_FREEZE_STORAGE_META "/run/mpc-trial-app/storage-meta/save-path"
#endif
#ifndef AM_FREEZE_INTERNAL_CACHE
#define AM_FREEZE_INTERNAL_CACHE "/data/TempProjects/ArrangeAudio_[ProjectData]"
#endif
namespace {
std::mutex project_mutex;
std::string project_data;
thread_local std::string error;
struct FD {int value;explicit FD(int n):value(n){}~FD(){if(value>=0)close(value);}FD(const FD&)=delete;};
bool owned(const char*n){return n&&(!std::strncmp(n,"Freeze3/Freeze-",15)||!std::strncmp(n,"Freeze3/Import-",15));}
bool legacy(const char*n){return n&&!std::strncmp(n,"Freeze-",7)&&!std::strchr(n,'/');}
bool valid(const char*n){return n&&*n&&std::strlen(n)<128&&n[0]!='/'&&!std::strstr(n,"..")&&!std::strchr(n,'\\');}
std::string data_path(const char*xpj){
 size_t n=xpj?std::strlen(xpj):0;if(n<5||n>=1200||std::strcmp(xpj+n-4,".xpj"))throw std::runtime_error("Invalid Freeze project destination");
 return std::string(xpj,n-4)+"_[ProjectData]";
}
void directory(const std::string&p){
 if(mkdir(p.c_str(),0755)&&errno!=EEXIST){const int reason=errno;std::fprintf(stderr,"ARRANGE_AUDIO mkdir path=%s errno=%d error=%s\n",p.c_str(),reason,std::strerror(reason));throw std::runtime_error(std::string("Freeze directory: ")+std::strerror(reason));}
 struct stat s{};if(lstat(p.c_str(),&s)||!S_ISDIR(s.st_mode))throw std::runtime_error("Freeze audio directory is unavailable");
}
std::string store(bool create,bool old_location=false){
 FD fd(open(AM_FREEZE_STORAGE_META,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK));struct stat metadata{};if(fd.value<0||fstat(fd.value,&metadata)||!S_ISREG(metadata.st_mode))throw std::runtime_error("Freeze requires persistent storage");
 char root[PATH_MAX];ssize_t n=read(fd.value,root,sizeof root-1);if(n<=0)throw std::runtime_error("Freeze storage location unavailable");
 while(n&&(root[n-1]=='\n'||root[n-1]=='\r'))--n;
 root[n]=0;
 char canonical[PATH_MAX];
#ifndef AM_FREEZE_TEST_ROOT
 if(std::strncmp(root,"/media/",7))throw std::runtime_error("Freeze storage is not on SD");
#endif
 if(std::strlen(root)!=(size_t)n||!realpath(root,canonical)||std::strcmp(root,canonical))throw std::runtime_error("Freeze storage location changed");
 // The launcher grants write access only to Samples and Projects beneath
 // save-path. The save-path directory itself is read-only in the app.
 std::string p=std::string(root)+(old_location?"/ArrangeAudio_[ProjectData]":"/Samples/ArrangeAudio_[ProjectData]");
 if(create){directory(p);directory(p+"/Freeze3");}
 return p;
}
int regular(const std::string&p){struct stat s{};if(!lstat(p.c_str(),&s))return S_ISREG(s.st_mode)?1:-1;return errno==ENOENT||errno==ENOTDIR?0:-1;}
int complete_wav(const std::string&p){FD fd(open(p.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));if(fd.value<0)return -1;struct stat s{};unsigned char h[12];if(fstat(fd.value,&s))return -1;if(s.st_size<12)return 0;if(read(fd.value,h,sizeof h)!=sizeof h)return -1;if(std::memcmp(h,"RIFF",4)||std::memcmp(h+8,"WAVE",4))return -1;uint64_t bytes=uint64_t(h[4])|(uint64_t(h[5])<<8)|(uint64_t(h[6])<<16)|(uint64_t(h[7])<<24);return bytes+8==uint64_t(s.st_size);}
int complete_import_wav(const std::string&p){
 FD fd(open(p.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));struct stat st{};unsigned char h[24];
 if(fd.value<0||fstat(fd.value,&st))return -1;
 if(st.st_size<12||pread(fd.value,h,12,0)!=12||memcmp(h,"RIFF",4)||memcmp(h+8,"WAVE",4))return 0;
 uint64_t at=12;unsigned format=0,channels=0,bits=0,align=0,rate=0;
 for(unsigned n=0;n<128&&at+8<=(uint64_t)st.st_size;++n){
  if(pread(fd.value,h,8,(off_t)at)!=8)return -1;
  uint64_t size=resample_le(h+4,4),start=at+8;if(size>(uint64_t)st.st_size-start)return 0;
  if(!memcmp(h,"fmt ",4)&&size>=16){
   if(pread(fd.value,h,16,(off_t)start)!=16)return -1;
   format=resample_le(h,2);channels=resample_le(h+2,2);rate=resample_le(h+4,4);align=resample_le(h+12,2);bits=resample_le(h+14,2);
  }else if(!memcmp(h,"data",4))return size&&channels>=1&&channels<=2&&rate>=8000&&rate<=192000&&align==channels*(bits/8)&&align&&size%align==0&&((format==1&&(bits==16||bits==24||bits==32))||(format==3&&bits==32));
  at=start+size+(size&1u);
 }return 0;
}
std::string resolve(const char*dir,const char*name){
 if(!valid(name)||!dir)throw std::runtime_error("Invalid Arrange audio reference");
 std::vector<std::string>paths;
 if(owned(name)||legacy(name)){
  std::lock_guard<std::mutex>lock(project_mutex);if(!project_data.empty())paths.push_back(project_data+"/"+name);
 }
 paths.push_back(std::string(dir)+"/"+name);
 if(owned(name)||legacy(name)){try{paths.push_back(store(false)+"/"+name);paths.push_back(store(false,true)+"/"+name);}catch(const std::exception&){}paths.push_back(std::string(AM_FREEZE_INTERNAL_CACHE)+"/"+name);}
 for(const auto&p:paths){int status=regular(p);if(status>0&&(owned(name)||legacy(name))){
   if(!std::strncmp(name,"Freeze3/Import-",15)){
    // Native MPC samples may underreport RIFF size after adding metadata.
    // Imported copies are published only after fsync; validate each chunk
    // against the actual file size, not the stale RIFF length. Freeze keeps
    // its strict whole-file guard for the non-atomic FAT writer fallback.
    status=complete_import_wav(p);
   }else status=complete_wav(p);
  }if(status>0)return p;if(status<0)throw std::runtime_error("Cannot read Arrange audio reference");}
 return {};
}
void write_all(int fd,const char*p,size_t n){while(n){ssize_t w=write(fd,p,n);if(w<0&&errno==EINTR)continue;if(w<=0)throw std::runtime_error("Cannot write Freeze project audio");p+=w;n-=size_t(w);}}
bool same(int a,int b){
 char x[65536],y[65536];for(;;){ssize_t n=read(a,x,sizeof x);if(n<0&&errno==EINTR)continue;if(n<0)throw std::runtime_error("Cannot compare Freeze audio");
  size_t used=0;while(used<(size_t)n){ssize_t m=read(b,y+used,size_t(n)-used);if(m<0&&errno==EINTR)continue;if(m<=0)return false;used+=size_t(m);}if(n&&std::memcmp(x,y,size_t(n)))return false;if(!n){char last;return read(b,&last,1)==0;}}
}
// A killed legacy FAT writer leaves both its flushed mkstemp file and a
// shorter copy. Require both witnesses. Never truncate or replace a file.
bool resume_freeze(int source,int prior,const std::string&dest){
 const auto slash=dest.rfind('/');
 if(slash==std::string::npos||dest.compare(slash+1,7,"Freeze-")||complete_wav(dest)!=0)return false;
 struct stat full{},old{};
 if(fstat(source,&full)||fstat(prior,&old)||!S_ISREG(old.st_mode)||old.st_nlink!=1||
    old.st_size>=full.st_size||full.st_size<44)return false;
 const auto parent=dest.substr(0,slash),prefix=dest.substr(slash+1)+".partial-";
 struct CloseDir{void operator()(DIR*d)const{closedir(d);}};
 std::unique_ptr<DIR,CloseDir> dir(opendir(parent.c_str()));
 if(!dir)return false;
 while(auto *entry=readdir(dir.get())){
  std::string name=entry->d_name;
  if(name.size()!=prefix.size()+6||name.compare(0,prefix.size(),prefix))continue;
  FD stage(openat(dirfd(dir.get()),name.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC));
  struct stat st{};
  if(stage.value<0||fstat(stage.value,&st)||!S_ISREG(st.st_mode)||st.st_size!=full.st_size||
     lseek(source,0,SEEK_SET)<0||!same(source,stage.value))continue;
  FD out(open(dest.c_str(),O_WRONLY|O_APPEND|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC));
  struct stat now{};
  if(out.value<0||flock(out.value,LOCK_EX|LOCK_NB)||fstat(out.value,&now)||
     now.st_dev!=old.st_dev||now.st_ino!=old.st_ino||now.st_size!=old.st_size||now.st_nlink!=1)return false;
  char buf[16384],check[16384];
  for(off_t pos=0;pos<full.st_size;){
   const auto end=pos<old.st_size?old.st_size:full.st_size;
   ssize_t n=std::min<off_t>(sizeof buf,end-pos);
   if(pread(stage.value,buf,n,pos)!=n)return false;
   if(pos<old.st_size){
    if(pread(prior,check,n,pos)!=n||memcmp(check,buf,n))return false;
   }else write_all(out.value,buf,size_t(n));
   pos+=n;
  }
  if(fsync(out.value)||fsync(dirfd(dir.get())))throw std::runtime_error("Cannot flush resumed Freeze audio");
  return lseek(source,0,SEEK_SET)==0&&lseek(prior,0,SEEK_SET)==0&&same(source,prior);
 }
 return false;
}
void copy(const std::string&source,const std::string&dest){
 static std::mutex writer;
 std::lock_guard<std::mutex> guard(writer);
 if(source==dest)return;
 FD in(open(source.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));if(in.value<0)throw std::runtime_error("Cannot reopen Freeze audio");
 int status=regular(dest);if(status<0)throw std::runtime_error("Unsafe Freeze project audio destination");
 if(status){FD prior(open(dest.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));if(prior.value<0||(!same(in.value,prior.value)&&!resume_freeze(in.value,prior.value,dest)))throw std::runtime_error("Freeze audio name collision");return;}
 std::string temporary=dest+".partial-XXXXXX";std::vector<char>path(temporary.begin(),temporary.end());path.push_back(0);
 FD out(mkstemp(path.data()));if(out.value<0)throw std::runtime_error("Cannot stage Freeze project audio");
 try{char buffer[65536];for(;;){ssize_t n=read(in.value,buffer,sizeof buffer);if(n<0&&errno==EINTR)continue;if(n<0)throw std::runtime_error("Cannot read Freeze audio");if(!n)break;write_all(out.value,buffer,size_t(n));}
  if(fsync(out.value))throw std::runtime_error("Cannot flush Freeze project audio");
  // The staged copy has been flushed. On memory-constrained systems
  // allow eviction of these duplicate pages without touching live PCM.
  // Advise after publication below, since the FAT fallback reads it again.
  // renameat2 is atomic on FAT/exFAT too; never expose a partial WAV or
  // overwrite a destination belonging to another project.
  int moved;
#ifdef AM_FREEZE_COPY_FALLBACK
  moved=-1;errno=EOPNOTSUPP;
#else
  moved=(int)syscall(SYS_renameat2,AT_FDCWD,path.data(),AT_FDCWD,dest.c_str(),1u);
#endif
  if(moved){
   if(errno!=ENOSYS&&errno!=EINVAL&&errno!=EOPNOTSUPP)throw std::runtime_error(std::string("Cannot publish Freeze project audio: ")+std::strerror(errno));
   int linked;
#ifdef AM_FREEZE_COPY_FALLBACK
   linked=-1;errno=EOPNOTSUPP;
#else
   linked=link(path.data(),dest.c_str());
#endif
   if(linked){
    // Older FAT/exFAT drivers provide neither operation. Readers ignore a
    // growing WAV until its declared RIFF length is complete; the native
    // XPJ is written only after this exclusive, flushed copy succeeds.
    if(errno!=ENOSYS&&errno!=EINVAL&&errno!=EOPNOTSUPP&&errno!=EPERM)throw std::runtime_error("Cannot retain Freeze project audio");
    FD final(open(dest.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0644));if(final.value<0)throw std::runtime_error("Cannot reserve Freeze project audio");
    try{if(lseek(out.value,0,SEEK_SET)<0)throw std::runtime_error("Cannot seek Freeze staging file");for(;;){ssize_t n=read(out.value,buffer,sizeof buffer);if(n<0&&errno==EINTR)continue;if(n<0)throw std::runtime_error("Cannot read Freeze staging file");if(!n)break;write_all(final.value,buffer,size_t(n));}if(fsync(final.value))throw std::runtime_error("Cannot flush Freeze project audio");}catch(...){unlink(dest.c_str());throw;}
   }
  }
  (void)posix_fadvise(out.value,0,0,POSIX_FADV_DONTNEED);
  unlink(path.data());auto slash=dest.find_last_of('/');FD parent(open(dest.substr(0,slash).c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));if(parent.value<0||fsync(parent.value))throw std::runtime_error("Cannot flush Freeze audio directory");
 }catch(...){unlink(path.data());throw;}
}
}
extern "C" const char*am_arrange_audio_error(){return error.c_str();}
extern "C" int am_arrange_freeze_directory(char*out,unsigned size){try{auto p=store(true);if(!out||p.size()>=size)throw std::runtime_error("Freeze storage path too long");std::memcpy(out,p.c_str(),p.size()+1);error.clear();return 1;}catch(const std::exception&e){error=e.what();return 0;}}
extern "C" int am_arrange_audio_resolve(const char*dir,const char*name,char*out,unsigned size){try{auto p=resolve(dir,name);if(p.empty())return 0;if(!out||p.size()>=size)throw std::runtime_error("Arrange audio path too long");std::memcpy(out,p.c_str(),p.size()+1);return 1;}catch(const std::exception&e){error=e.what();return -1;}}
extern "C" void am_arrange_audio_loaded(const char*xpj){try{auto p=data_path(xpj);std::lock_guard<std::mutex>lock(project_mutex);project_data=p;}catch(...){std::lock_guard<std::mutex>lock(project_mutex);project_data.clear();}}
extern "C" int am_arrange_audio_save(const char*xpj){try{
 if(!pt_arr_info||!pt_arr_clip_at||!pt_arr_clip_asset)return 1;
 const auto receipt=pt_serial?pt_serial():0;pt_arrangement a{};if(!pt_arr_info(&a))throw std::runtime_error("Arrange project unavailable during Save");
 std::map<std::string,bool>assets;for(unsigned i=0;i<a.clips;++i){pt_arr_clip c{};char name[128];if(!pt_arr_clip_at(i,&c))throw std::runtime_error("Arrange project changed during Save");if(c.audio){if(!pt_arr_clip_asset(c.id,name,sizeof name))throw std::runtime_error("Arrange audio changed during Save");if(owned(name)||legacy(name))assets.emplace(name,owned(name));}}
 if(assets.empty())return 1;
 auto target=data_path(xpj);
 std::vector<std::pair<std::string,std::string>>files;
 for(const auto&a:assets){auto source=resolve(AM_ARRANGE_AUDIO_DIRECTORY,a.first.c_str());if(source.empty()){if(a.second)throw std::runtime_error("Freeze audio missing: project Save stopped");std::fprintf(stderr,"ARRANGE_AUDIO legacy_missing asset=%s\n",a.first.c_str());continue;}files.emplace_back(source,target+"/"+a.first);}
 if(pt_serial&&pt_serial()!=receipt)throw std::runtime_error("Arrange project changed during Save");
 if(!files.empty()){
  // A native Save may recreate its destination ProjectData. Keep an
  // independent durable source before entering it, including Save-in-place
  // of a portable project imported without our SD cache.
  std::string cache;try{cache=store(true);}catch(const std::exception&){cache=AM_FREEZE_INTERNAL_CACHE;directory(cache);directory(cache+"/Freeze3");}
  directory(target);directory(target+"/Freeze3");
  for(const auto&f:files){std::string asset=f.second.substr(target.size()+1);auto backup=cache+"/"+asset;copy(f.first,backup);copy(backup,f.second);}
 }
 error.clear();return 1;
 }catch(const std::exception&e){error=e.what();return 0;}}

#pragma weak pt_epoch
#pragma weak pt_expect_epoch
#pragma weak pt_arr_tempo_points
#pragma weak pt_arr_import_audio
#include "arrange_audio_import.inc"

#include "arrange_audio_render_job.inc"
