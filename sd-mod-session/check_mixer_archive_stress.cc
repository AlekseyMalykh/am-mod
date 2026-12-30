#define main mixer_single_pass
#include "check_mixer_archive.cc"
#undef main
#include <malloc.h>
#include <cstdio>
static size_t used(){
 auto m=mallinfo2();return m.uordblks+m.hblkhd;
}
int main(){
 mixer_archive_init(reinterpret_cast<uintptr_t>(writer)-0x1d27d90);
 legacy();roundtrip();
 const auto bytes=written;
 Input project;project.append(bytes);
 Input old;
 size_t initial=0;
 for(unsigned i=0;i<1100;i++){
  read(project);snapshot(MIXER_ARCHIVE_KNOWN);assert(model.track[0].fx.count==4);
  save();assert(written==bytes);
  read(old);snapshot(MIXER_ARCHIVE_LEGACY);assert(!model.track[0].fx.count);
  if(i==99)initial=used();
 }
 auto end=used();
 printf("PASS 1000 mixer archive round trips after warmup, heap delta %lld bytes (allocator stats)\n",(long long)end-(long long)initial);
}
