#include "src/arrange_sampler_backend.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <sys/mman.h>
using namespace am_pattern;
static unsigned calls=0;
static void* chosen=nullptr;
static void* prog=nullptr;
static bool lease=true;
static bool route(void*,const InstrumentTarget&,const IndependentEvent&,std::uint64_t,void** t,void** p){++calls;*t=chosen;*p=prog;return true;}
extern "C" int voice_guard_audio_owned(void){return 1;}
extern "C" int voice_guard_strict_enabled(void){return 1;}
static bool valid(void*,std::uint64_t e){return lease&&e==7;}
static bool collect(void*,const SamplerVoiceToken&){return true;}
static bool invoke(void*,const SamplerPreparedTrigger&,unsigned){assert(false);return false;}
template<class T> static void field(void* p,size_t off,T v){std::memcpy(static_cast<char*>(p)+off,&v,sizeof v);}
int main(){
    alignas(16) char track[0x3000]{}, program[0x3000]{}, engine[0x400]{}, other[0x3000]{};
    InstrumentTarget target{};target.program_key="expected";
    field(track,0xbb8,static_cast<void*>(program));
    field(program,0xdc8,static_cast<const char*>("foreign"));
    SamplerResolvedTrack out{};out.track=track;
    assert(!arrange_sampler_resolve_explicit_track(1,engine,track,program,target,7,out));assert(!out.track);
    assert(!arrange_sampler_resolve_explicit_track(1,engine,other,program,target,7,out));
    assert(!arrange_sampler_resolve_explicit_track(1,engine,track,program,target,0,out));
    puts("PASS explicit resolver rejects foreign program, mismatched Track and stale epoch");
    am_sampler_registry reg{};am_sampler_registry_entry entries[8]{}, captured[8]{};
    assert(am_sampler_registry_init(&reg,entries,8,7));
    unsigned old=am_sampler_render_enter(1);assert(am_sampler_ownership_arm());assert(am_sampler_native_bind_registry(&reg));
    SamplerNativeBackend b{};b.image=1;b.engine=engine;b.epoch=7;b.frames=128;b.lease_valid=valid;b.trigger=invoke;b.captured=captured;b.capture_capacity=8;
    IndependentEvent event{};auto api=arrange_sampler_native_backend();
    assert(!api.on(&b,target,event,1,0,collect,nullptr));assert(!calls);
    b.route_lookup=route;chosen=track;prog=program;
    lease=false;assert(!api.on(&b,target,event,1,0,collect,nullptr));assert(!calls);
    lease=true;assert(!api.on(&b,target,event,1,0,collect,nullptr));assert(calls==1&&b.faulted);
    assert(am_sampler_native_unbind_registry());am_sampler_ownership_disarm();am_sampler_render_leave(old);
    puts("PASS backend requires explicit route and lease, rejects invalid route without native dispatch");
}
