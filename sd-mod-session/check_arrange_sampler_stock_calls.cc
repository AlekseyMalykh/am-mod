#include "src/arrange_sampler_stock_calls.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

using namespace am_pattern;
static constexpr std::size_t text_bytes=0x6d3aff8;
static constexpr std::size_t map_bytes=0x7165000;
static bool lease=true;
// This fixture directly supplies synthetic prepared triggers, not live routes.
static bool fixture_route(void*,const InstrumentTarget&,const IndependentEvent&,
    std::uint64_t,void**,void**){return false;}
extern "C" int voice_guard_audio_owned(void){return 1;}
extern "C" int voice_guard_strict_enabled(void){return 1;}
static bool lease_valid(void*,std::uint64_t epoch){return lease && epoch==7;}
#if defined(__aarch64__)
template<class T> static void field(void* base,std::size_t off,T v){
    std::memcpy(static_cast<char*>(base)+off,&v,sizeof v);
}
template<class T> static T read_field(void* base,std::size_t off){
    T v;std::memcpy(&v,static_cast<char*>(base)+off,sizeof v);return v;
}
static SamplerVoiceToken create(void* owner,void* voice){
    am_sampler_init_seen(voice);am_sampler_register_seen(owner,voice);
    am_sampler_registry_entry e{};
    assert(am_sampler_native_lookup(reinterpret_cast<std::uintptr_t>(voice),&e));
    SamplerVoiceToken t{};t.voice=e.voice;t.owner=e.owner;t.generation=e.generation;return t;
}
#endif
int main(int argc,char** argv){
    assert(argc==2);
    int fd=open(argv[1],O_RDONLY);assert(fd>=0);
    void* map=mmap(nullptr,map_bytes,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(map!=MAP_FAILED);
    const auto base=reinterpret_cast<std::uintptr_t>(map);
    assert(mmap(map,text_bytes,PROT_READ|PROT_EXEC,MAP_PRIVATE|MAP_FIXED,fd,0)==map);
    close(fd);
    assert(arrange_sampler_stock_image_valid(base,text_bytes));
    assert(!arrange_sampler_stock_image_valid(base,64));
    puts("PASS stock executable signatures and bounds");
    SamplerNativeBackend b{};SamplerStockCalls stock{};SamplerVoiceToken pending[4]{};
    b.image=base;b.epoch=7;b.frames=128;b.lease_valid=lease_valid;b.route_lookup=fixture_route;
    assert(!arrange_sampler_stock_bind(b,stock,text_bytes,pending,4));
#if defined(__aarch64__)
    // Synthetic, deliberately restricted branch fixtures. No actual MPC model.
    assert(mprotect(reinterpret_cast<void*>(base+0x7164000),4096,PROT_READ|PROT_WRITE)==0);
    std::uint64_t canary=0x123456789abcdef0ULL;
    field(map,0x7164398,&canary);
    alignas(16) unsigned char track[0x3000]{},engine[16]{},program[16]{},instrument[16]{};
    alignas(16) unsigned char voice[0x1000]{},other[0x1000]{},config[128]{};
    b.engine=engine;
    am_sampler_registry reg{};am_sampler_registry_entry entries[16]{},captured[16]{};
    assert(am_sampler_registry_init(&reg,entries,16,7));
    const unsigned old=am_sampler_render_enter(1);
    assert(am_sampler_ownership_arm());assert(am_sampler_native_bind_registry(&reg));
    lease=false;assert(!arrange_sampler_stock_bind(b,stock,text_bytes,pending,4));
    lease=true;assert(arrange_sampler_stock_bind(b,stock,text_bytes,pending,4));
    SamplerPreparedTrigger t{};t.binding.engine=engine;t.binding.track=track;
    t.binding.output=track+0x228;t.binding.pad.program=program;
    t.binding.pad.instrument=instrument;t.binding.pad.epoch=7;t.binding.pad.occupied=true;
    t.event.type=3;field(track,0xbb8,static_cast<void*>(program));track[0x4f0]=1;
    std::size_t count=0;
    assert(!b.trigger(b.invoke_context,t,0)); // outside backend dispatch
    b.dispatching=true;
    lease=false;assert(!b.trigger(b.invoke_context,t,0));lease=true;
    assert(!b.trigger(b.invoke_context,t,128));
    assert(arrange_sampler_dispatch_trigger(t,63,128,b.trigger,b.invoke_context,captured,16,count));
    assert(count==0);puts("PASS original ARM64 Track Note On muted branch (synthetic track)");
    auto a=create(instrument,voice);
    assert(arrange_sampler_dispatch_release(a,7,7,128,b.release,b.invoke_context)==SamplerOffResult::Releasing);
    assert(read_field<std::uint32_t>(voice,2344)==6);
    puts("PASS original ARM64 Voice Release state branch (synthetic voice)");
    auto s=create(instrument,other);
    field(other,696,static_cast<void*>(config));field(config,80,48000.0f);
    assert(arrange_sampler_dispatch_release(s,7,1,128,b.kill,b.invoke_context)==SamplerOffResult::Releasing);
    assert(read_field<std::uint32_t>(other,2344)==1);
    assert(read_field<std::uint32_t>(other,2640)==1);
    assert(stock.count==1);
    assert(arrange_sampler_dispatch_release(s,7,2,128,b.kill,b.invoke_context)==SamplerOffResult::Releasing);
    assert(read_field<std::uint32_t>(other,2640)==1); // no repeated fade
    puts("PASS original ARM64 Fade + Release branch; repeat stop does not restart fade");
    lease=false;assert(!b.kill(b.invoke_context,s,1));lease=true;
    am_sampler_retire_seen(instrument,voice);am_sampler_retire_seen(instrument,other);
    assert(arrange_sampler_dispatch_release(s,7,0,128,b.kill,b.invoke_context)==SamplerOffResult::Retired);
    b.dispatching=false;
    assert(am_sampler_native_unbind_registry());am_sampler_ownership_disarm();am_sampler_render_leave(old);
    puts("PASS explicit lease gate and registry retirement (synthetic fixture)");
#else
    puts("PASS host refuses native binding; no ARM code executed");
#endif
    assert(munmap(map,map_bytes)==0);
    return 0;
}
