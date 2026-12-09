#include "arrange_sampler_stock_calls.h"
#include "arrange_sampler_dispatch_abi.h"
#include <cstring>
#include <limits>

namespace am_pattern {
namespace {
const std::uint32_t on_words[]=AM_SAMPLER_TRACK_NOTE_ON_WORDS;
const std::uint32_t release_words[]=AM_SAMPLER_RELEASE_WORDS;
const std::uint32_t fade_words[]=AM_SAMPLER_FADE_WORDS;
bool signature(std::uintptr_t image,std::size_t bytes,std::size_t at,
               const void* expected,std::size_t length){
    return image && bytes>=at && length<=bytes-at &&
        bytes<=std::numeric_limits<std::uintptr_t>::max()-image &&
        std::memcmp(reinterpret_cast<const void*>(image+at),expected,length)==0;
}
#if defined(__aarch64__)
bool allowed(const SamplerStockCalls& c,unsigned offset){
    const auto* b=c.backend;
    return b && b->dispatching && b->image==c.image && b->epoch==c.epoch &&
        offset<b->frames && b->lease_valid &&
        b->lease_valid(b->lease_context,c.epoch) &&
        am_sampler_native_epoch_valid(c.epoch);
}
bool token_valid(const SamplerStockCalls& c,const SamplerVoiceToken& t){
    am_sampler_registry_entry e{};
    e.voice=t.voice;e.owner=t.owner;e.generation=t.generation;e.epoch=c.epoch;
    return am_sampler_native_token_valid(&e)!=0;
}
bool same(const SamplerVoiceToken& a,const SamplerVoiceToken& b){
    return a.voice==b.voice && a.owner==b.owner && a.generation==b.generation;
}
void prune(SamplerStockCalls& c){
    for(std::size_t i=0;i<c.count;){
        if(token_valid(c,c.stopping[i])) ++i;
        else { c.stopping[i]=c.stopping[--c.count];c.stopping[c.count]={}; }
    }
}
bool trigger(void* context,const SamplerPreparedTrigger& t,unsigned offset){
    if(!context)return false;
    auto& c=*static_cast<SamplerStockCalls*>(context);
    if(!allowed(c,offset) || c.backend->faulted ||
       t.binding.engine!=c.backend->engine || !t.binding.track ||
       !t.binding.pad.program || !t.binding.pad.instrument ||
       t.binding.pad.epoch!=c.epoch ||
       t.binding.output!=static_cast<char*>(t.binding.track)+AM_SAMPLER_TRACK_OUTPUT_OFFSET)
        return false;
    void* program=nullptr;
    std::memcpy(&program,static_cast<const char*>(t.binding.track)+AM_SAMPLER_TRACK_PROGRAM_OFFSET,sizeof program);
    if(program!=t.binding.pad.program || !allowed(c,offset))return false;
    if(!t.binding.pad.occupied)return true; // empty pad: no voice
    auto fn=reinterpret_cast<am_sampler_track_note_on_fn>(c.image+AM_SAMPLER_TRACK_NOTE_ON);
    fn(t.binding.track,offset,&t.event,t.binding.output);
    return allowed(c,offset); // capture determines surviving voices, not this void ABI
}
bool release(void* context,const SamplerVoiceToken& t,unsigned offset){
    if(!context)return false;
    auto& c=*static_cast<SamplerStockCalls*>(context);
    if(!allowed(c,offset) || !token_valid(c,t))return false;
    auto fn=reinterpret_cast<am_sampler_voice_release_fn>(c.image+AM_SAMPLER_VOICE_RELEASE);
    fn(reinterpret_cast<void*>(t.voice),offset);
    return allowed(c,offset);
}
bool stop(void* context,const SamplerVoiceToken& t,unsigned offset){
    if(!context)return false;
    auto& c=*static_cast<SamplerStockCalls*>(context);
    if(!allowed(c,offset) || !token_valid(c,t))return false;
    prune(c);
    if(!allowed(c,offset) || !token_valid(c,t))return false;
    for(std::size_t i=0;i<c.count;++i)if(same(c.stopping[i],t))return true;
    if(c.count>=c.capacity)return false; // never issue an untracked fade
    c.stopping[c.count++]=t;
    auto fade=reinterpret_cast<am_sampler_voice_fade_fn>(c.image+AM_SAMPLER_VOICE_FADE);
    auto off=reinterpret_cast<am_sampler_voice_release_fn>(c.image+AM_SAMPLER_VOICE_RELEASE);
    // Matches stock 0x286d174..0x286d198. No direct pool retirement.
    fade(reinterpret_cast<void*>(t.voice),offset,0,5.0f);
    if(!allowed(c,offset))return false;
    if(token_valid(c,t))off(reinterpret_cast<void*>(t.voice),offset);
    // Backend reports Retry until registry proves retirement.
    return allowed(c,offset);
}
#endif
}
bool arrange_sampler_stock_image_valid(std::uintptr_t image,std::size_t bytes){
    return signature(image,bytes,AM_SAMPLER_TRACK_NOTE_ON,on_words,sizeof on_words) &&
        signature(image,bytes,AM_SAMPLER_VOICE_RELEASE,release_words,sizeof release_words) &&
        signature(image,bytes,AM_SAMPLER_VOICE_FADE,fade_words,sizeof fade_words);
}
bool arrange_sampler_stock_bind(SamplerNativeBackend& b,SamplerStockCalls& c,
    std::size_t bytes,SamplerVoiceToken* storage,std::size_t capacity){
#if defined(__aarch64__)
    if(c.backend || b.dispatching || b.faulted || b.ownership_uncertain ||
       b.trigger || b.release || b.kill || !b.engine || !b.epoch || !b.lease_valid || !b.route_lookup ||
       !storage || !capacity || !b.lease_valid(b.lease_context,b.epoch) ||
       !am_sampler_native_epoch_valid(b.epoch) || !arrange_sampler_stock_image_valid(b.image,bytes))return false;
    c.backend=&b;c.image=b.image;c.epoch=b.epoch;c.stopping=storage;c.capacity=capacity;c.count=0;
    b.trigger=trigger;b.release=release;b.kill=stop;b.invoke_context=&c;
    return true;
#else
    (void)b;(void)c;(void)bytes;(void)storage;(void)capacity;
    return false;
#endif
}
}
