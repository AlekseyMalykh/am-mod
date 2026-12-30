set -eu
src=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
cd "$work"
sed '/^static int pcm/,$d' "$src/check_arrange_audio_store.cc" > crash.cc
cat >>crash.cc <<'CPP'
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" ssize_t __wrap_write(int fd,const void*p,size_t n){
 static int calls=0;
 if((n==644||n==544) && ++calls==atoi(getenv("BREAK_AT"))){assert(__real_write(fd,p,100)==100);fsync(fd);_exit(77);}
 return __real_write(fd,p,n);
}
int main(int argc,char**argv){
 assert(argc==3);std::string root=argv[1],mode=argv[2],a=root+"/Projects/A.xpj",b=root+"/Projects/B.xpj",bb=root+"/Projects/B_[ProjectData]/"+asset;
 char path[4096];std::string global=root+"/Samples/ArrangeAudio_[ProjectData]/"+asset;
 if(mode=="setup"){mkdir_ok(root+"/Samples");mkdir_ok(root+"/Projects");put("storage-meta",root+"\n");assert(am_arrange_freeze_directory(path,sizeof path));put(global,wav());return 0;}
 if(mode=="reopen"){am_arrange_audio_loaded(b.c_str());assert(am_arrange_audio_resolve("absent",asset.c_str(),path,sizeof path)==1&&path==bb&&get(bb)==wav());return 0;}
 if(mode=="second"){
  am_arrange_audio_loaded(a.c_str());am_arrange_audio_save(a.c_str());return 2;
 }
 if(mode=="break"){am_arrange_audio_save(a.c_str());return 2;}
 assert(get(global)==wav());am_arrange_audio_loaded(a.c_str());
 assert(am_arrange_audio_resolve("absent",asset.c_str(),path,sizeof path)==1&&get(path)==wav());
 const auto dst=root+"/Projects/A_[ProjectData]/"+asset;
 if(mode=="fallback"){
  auto prefix=wav().substr(0,200);assert(get(dst)==prefix);
  // No complete independent source: keep both the damaged destination and
  // staging file intact, even though a previous writer left evidence.
  assert(!rename(global.c_str(),(global+".hidden").c_str()));
  assert(!am_arrange_audio_save(a.c_str())&&get(dst)==prefix);
  assert(!rename((global+".hidden").c_str(),global.c_str()));
  auto wrong=prefix;wrong.back()^=1;put(dst,wrong);
  assert(!am_arrange_audio_save(a.c_str())&&get(dst)==wrong);
  put(dst,prefix);
  const auto other=root+"/Projects/B_[ProjectData]";
  mkdir_ok(other);mkdir_ok(other+"/Freeze3");put(bb,prefix);
  assert(!am_arrange_audio_save(b.c_str())&&get(bb)==prefix);assert(!unlink(bb.c_str()));
  assert(!link(dst.c_str(),bb.c_str()));assert(!am_arrange_audio_save(a.c_str())&&get(bb)==prefix);
  assert(!unlink(bb.c_str()));
 }
 bool result=am_arrange_audio_save(a.c_str());
 assert(result&&get(root+"/Projects/A_[ProjectData]/"+asset)==wav());
 assert(am_arrange_audio_save(b.c_str())&&get(bb)==wav());assert(!unlink(global.c_str()));
}
CPP
for arch in host arm;do
 c=g++; runner=""
 if test "$arch" = arm;then c=aarch64-linux-gnu-g++;runner="qemu-aarch64 -L /home/user/fw14/rootfs";fi
 for mode in atomic fallback;do
 flags="";at=1
 if test "$mode" = fallback;then flags=-DAM_FREEZE_COPY_FALLBACK;at=2;fi
 $c -Wall -Wextra -Werror -O1 -std=c++17 -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--wrap=write -I"$src" -DAM_FREEZE_TEST_ROOT '-DAM_FREEZE_STORAGE_META="storage-meta"' '-DAM_FREEZE_INTERNAL_CACHE="empty"' '-DAM_ARRANGE_AUDIO_DIRECTORY="absent"' $flags crash.cc "$src/src/arrange_audio_store.cc" -pthread -o crash-$arch-$mode
 exe=$PWD/crash-$arch-$mode
 (tmp=$(mktemp -d);cd "$tmp";export BREAK_AT=0
 $runner "$exe" "$tmp" setup
 result=0; BREAK_AT=$at $runner "$exe" "$tmp" break || result=$?
 test "$result" = 77
 if test "$mode" = fallback;then
  result=0; BREAK_AT=1 $runner "$exe" "$tmp" second || result=$?
  test "$result" = 77
 fi
 $runner "$exe" "$tmp" "$mode"
 $runner "$exe" "$tmp" reopen
 echo PASS "$arch" "$mode" "$tmp")
 done
done
