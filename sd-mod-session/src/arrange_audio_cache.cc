#include "arrange_audio_cache.h"
#include "batch_copy.h"
#include "rear_native.h"
#include "pattern_tools.h"
#include <array>
#include <cstdio>
#include <cstring>
extern "C" int arrange_audio_route_copy(unsigned,unsigned) __attribute__((weak));
extern "C" int arrange_audio_routes_ready(void) __attribute__((weak));
namespace {
struct Cached {unsigned source,pad;uint64_t first,end,frames;uintptr_t source_id,target_id;uint64_t synced;};
std::array<Cached,128>cache{};std::array<Cached,16>pending{};unsigned pending_count=0,missing_audio=0;uint64_t cache_epoch=0,cycle=1;uintptr_t cache_program=0;bool active=false,abandoned=false,completion_error=false;char error[128];
int fail(const char*why){std::snprintf(error,sizeof error,"%s",why);return -1;}
}
extern "C" void arrange_audio_cache_consumed(){if(++cycle==0){cycle=1;for(auto&c:cache)c.synced=0;}}
extern "C" void arrange_audio_cache_abandon(){if(active)abandoned=true;arrange_audio_cache_consumed();}
extern "C" void arrange_audio_cache_tick(){
 if(!active)return;
 batch_copy_progress progress{};batch_copy_poll(&progress);if(progress.phase!=BATCH_JOB_DONE&&progress.phase!=BATCH_JOB_FAILED)return;
 uintptr_t image=0,program=0;void*context=nullptr,*services=nullptr;uint64_t epoch=0,reserved[2]{};
 bool same=rear_native_arrange_context(&image,&context,&services,&program,&epoch,reserved)&&epoch==cache_epoch&&program==cache_program;
 batch_copy_release();active=false;bool success=progress.phase==BATCH_JOB_DONE;
 if(!same){cache={};fail("Project changed during audio preparation");success=false;}
 else if(!success)fail("Native audio preparation failed");
 if(success)for(unsigned i=0;i<pending_count;++i){auto c=pending[i];uint64_t frames=0;uintptr_t target=rear_native_arrange_sample(c.pad,&frames);if(!target||(c.target_id&&target!=c.target_id)||frames!=c.end-c.first){fail("Extracted audio range has wrong length");success=false;break;}c.target_id=target;c.synced=abandoned?0:cycle;cache[c.pad]=c;}
 completion_error=!success&&!abandoned;abandoned=false;pending_count=0;
}
extern "C" unsigned arrange_audio_cache_missing(){return missing_audio;}
extern "C" const char*arrange_audio_cache_error(){return error;}
extern "C" int arrange_audio_cache_prepare(arrange_audio_window*windows,unsigned count,uint64_t receipt){
 arrange_audio_cache_tick();missing_audio=0;
 if(completion_error){completion_error=false;return -1;}
 if(count>ARRANGE_AUDIO_WINDOWS||(!windows&&count)||!receipt||pt_serial()!=receipt)return fail("Arrangement changed during audio preparation");
 uintptr_t image=0,program=0;void*context=nullptr,*services=nullptr;uint64_t epoch=0,reserved[2]{};
 for(unsigned i=0;i<count;++i){const auto&w=windows[i];if(w.source>=128||!w.frames||w.first>=w.end||w.end>w.frames||w.start<0||w.length<=0)return fail("Invalid audio range request");}
 if(!count&&!active)return 1;
 if(!rear_native_arrange_context(&image,&context,&services,&program,&epoch,reserved))return fail("Audio sample services unavailable");
 if(active)return 0;
 if(epoch!=cache_epoch||program!=cache_program){cache={};cache_epoch=epoch;cache_program=program;}
 batch_audio_range requests[16]{};Cached refresh[16]{};unsigned missing=0,refresh_count=0;
 uint64_t used[2]= {reserved[0],reserved[1]};for(unsigned bank=0;bank<8;++bank)used[bank/4]|=(uint64_t)rear_native_bank_occupied(bank)<<((bank%4)*16);
 for(unsigned i=0;i<count;++i){auto&w=windows[i];uint64_t actual=0;uintptr_t source=rear_native_arrange_sample(w.source,&actual);if(w.pad==128||!source||actual!=w.frames){w.pad=128;++missing_audio;continue;}
  if(!w.first&&w.end==w.frames){w.pad=w.source;continue;}
  bool found=false;for(const auto&c:cache)if(c.target_id&&c.source==w.source&&c.source_id==source&&c.first==w.first&&c.end==w.end&&!(reserved[c.pad/64]&(UINT64_C(1)<<(c.pad%64)))){uint64_t frames=0;if(rear_native_arrange_sample(c.pad,&frames)==c.target_id&&frames==w.end-w.first){w.pad=c.pad;found=true;
   if(c.synced!=cycle){bool seen=false;for(unsigned j=0;j<refresh_count;++j)seen|=refresh[j].pad==c.pad;if(!seen&&refresh_count<16)refresh[refresh_count++]=c;}
   break;}}
  if(found)continue;
  for(unsigned j=0;j<missing;++j)if(requests[j].source==w.source&&requests[j].first==w.first&&requests[j].end==w.end){w.pad=requests[j].target;found=true;break;}
  if(found)continue;
  if(missing>=16)return fail("At most 16 new audio ranges per preparation");
  unsigned pad=0;while(pad<128&&(used[pad/64]&(UINT64_C(1)<<(pad%64))))++pad;if(pad==128)return fail("Audio trim/seek needs a free playback pad");used[pad/64]|=UINT64_C(1)<<(pad%64);w.pad=pad;
  requests[missing]={w.source,pad,w.first,w.end,source};pending[missing]={w.source,pad,w.first,w.end,w.frames,source,0,0};++missing;
 }
 if(missing){if(!batch_range_begin(image,context,services,requests,missing))return fail("Audio range preparation refused or another Copy is busy");pending_count=missing;active=true;abandoned=false;error[0]=0;return 0;}
 if(refresh_count){batch_audio_refresh changes[16]{};for(unsigned i=0;i<refresh_count;++i){const auto&c=refresh[i];changes[i]={c.source,c.pad,c.source_id,c.target_id};pending[i]=c;}
  if(!batch_audio_refresh_begin(image,context,changes,refresh_count))return fail("Cannot refresh prepared audio FX or another Copy is busy");
  pending_count=refresh_count;active=true;abandoned=false;error[0]=0;return 0;
 }
 for(unsigned i=0;i<count;++i)if(windows[i].pad!=windows[i].source&&arrange_audio_route_copy&&!arrange_audio_route_copy(windows[i].source,windows[i].pad))return fail("Cannot route prepared audio pad");
 if(arrange_audio_routes_ready&&!arrange_audio_routes_ready())return 0;
 error[0]=0;return 1;
}
