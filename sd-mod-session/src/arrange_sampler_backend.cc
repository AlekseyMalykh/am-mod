
#include "arrange_sampler_backend.h"

namespace am_pattern {
namespace {

bool permitted(const SamplerNativeBackend& b){
    return b.epoch &&
           b.frames &&
           b.lease_valid &&
           b.lease_valid(b.lease_context,b.epoch) &&
           am_sampler_native_epoch_valid(b.epoch);
}

struct DispatchScope {
    SamplerNativeBackend& backend;

    explicit DispatchScope(SamplerNativeBackend& b)
        : backend(b){
        backend.dispatching=true;
    }

    ~DispatchScope(){
        backend.dispatching=false;
    }
};

bool note_on(
    void* context,
    const InstrumentTarget& target,
    const IndependentEvent& event,
    std::uint64_t id,
    unsigned offset,
    SamplerVoiceCollector collect,
    void* collector_context
){
    if(!context)
        return false;

    auto& b=*static_cast<SamplerNativeBackend*>(context);

    if(b.faulted || b.dispatching ||
       !id || !collect || !b.trigger || !b.route_lookup ||
       !b.captured || !b.capture_capacity ||
       offset>=b.frames || !permitted(b))
        return false;

    DispatchScope scope(b);

    SamplerPreparedTrigger trigger{};

    void* track=nullptr;
    void* program=nullptr;
    bool routed=false;
    try {
        routed=b.route_lookup(b.route_context,target,event,b.epoch,&track,&program);
    } catch(...) { routed=false; }
    if(!routed || !permitted(b) ||
       !arrange_sampler_resolve_explicit_track(b.image,b.engine,track,program,
           target,b.epoch,trigger.binding) ||
       !permitted(b) ||
       !arrange_sampler_track_event(event,target,trigger.binding.pad,b.get,trigger.event)){
        b.faulted=true;
        return false;
    }

    if(!permitted(b)){
        b.faulted=true;
        return false;
    }

    std::uint64_t before=0, after=0;
    if(!am_sampler_native_generation(b.epoch,&before)){
        b.faulted=true;
        return false;
    }
    std::size_t count=0;

    bool complete=arrange_sampler_dispatch_trigger(
        trigger,offset,b.frames,
        b.trigger,b.invoke_context,
        b.captured,b.capture_capacity,count
    );

    const bool window_valid=permitted(b) &&
        am_sampler_native_generation(b.epoch,&after) && after>=before;
    bool collected=true;

    // Preserve known ownership even if dispatch
    // reported a partial failure.
    for(std::size_t i=0;i<count;++i){
        const auto& entry=b.captured[i];

        SamplerVoiceToken token{};

        token.owner=entry.owner;
        token.voice=entry.voice;
        token.generation=entry.generation;

        if(!collect(collector_context,token))
            collected=false;
    }

    if(!complete || !collected || !permitted(b)){
        b.ownership_uncertain=true;
        b.recovery_pending=window_valid && permitted(b);
        b.recovery_after=before;
        b.recovery_through=after;
        b.faulted=true;
        return false;
    }

    return true;
}

SamplerOffResult finish_voice(
    void* context,
    const SamplerVoiceToken& token,
    unsigned offset,
    bool force
){
    if(!context)
        return SamplerOffResult::Retry;

    auto& b=*static_cast<SamplerNativeBackend*>(context);

    if(b.dispatching ||
       offset>=b.frames || !permitted(b))
        return SamplerOffResult::Retry;

    auto invoke=force?b.kill:b.release;

    if(!invoke)
        return SamplerOffResult::Retry;

    DispatchScope scope(b);

    auto result=arrange_sampler_dispatch_release(
        token,b.epoch,offset,b.frames,
        invoke,b.invoke_context
    );

    if(!permitted(b)){
        b.faulted=true;
        return SamplerOffResult::Retry;
    }

    // Force-stop is complete only after retirement.
    if(force && result!=SamplerOffResult::Retired)
        return SamplerOffResult::Retry;

    return result;
}

bool reconcile(
    void* context,
    ArrangeSamplerAdapter& adapter
){
    if(!context)
        return false;

    auto& b=*static_cast<SamplerNativeBackend*>(context);

    if(b.dispatching ||
       adapter.epoch!=b.epoch ||
       !permitted(b))
        return false;

    for(std::size_t i=0;i<adapter.count;){
        const auto owned=adapter.storage[i];

        am_sampler_registry_entry entry{};

        entry.voice=owned.token.voice;
        entry.owner=owned.token.owner;
        entry.generation=owned.token.generation;
        entry.epoch=owned.epoch;

        if(am_sampler_native_token_valid(&entry)){
            ++i;
            continue;
        }

        // Never interpret loss of registry authority
        // as proof of native retirement.
        if(!permitted(b))
            return false;

        if(!arrange_sampler_retire(
            adapter,owned.epoch,owned.token
        ))
            return false;
    }

    return permitted(b);
}

bool drained(void* context){
    if(!context)
        return false;

    auto& b=*static_cast<SamplerNativeBackend*>(context);
    if(b.dispatching || !permitted(b)) return false;
    if(!b.ownership_uncertain) return true;
    if(!b.recovery_pending || !b.kill) return false;

    // Called after the adapter has drained. Only recover survivors
    // from the failed exclusive trigger, never the whole registry.
    // At most one native kill per call; retry on later audio blocks.
    am_sampler_registry_entry entry{};
    const int status=am_sampler_native_window_next(
        b.epoch,b.recovery_after,b.recovery_through,&entry);
    if(status<0) return false;
    if(!status){
        b.recovery_pending=false;
        b.ownership_uncertain=false;
        return true;
    }
    SamplerVoiceToken token{};
    token.owner=entry.owner;
    token.voice=entry.voice;
    token.generation=entry.generation;
    if(finish_voice(context,token,0,true)!=SamplerOffResult::Retired)
        return false;
    b.recovery_after=entry.generation;
    if(!permitted(b)) return false;
    const int remaining=am_sampler_native_window_next(
        b.epoch,b.recovery_after,b.recovery_through,&entry);
    if(remaining!=0) return false;
    b.recovery_pending=false;
    b.ownership_uncertain=false;
    return true;
}

SamplerOffResult note_off(
    void* context,
    const SamplerVoiceToken& token,
    unsigned offset
){
    return finish_voice(context,token,offset,false);
}

SamplerOffResult note_kill(
    void* context,
    const SamplerVoiceToken& token,
    unsigned offset
){
    return finish_voice(context,token,offset,true);
}

}

SamplerMultiBackend arrange_sampler_native_backend(){
    SamplerMultiBackend backend{};

    backend.on=note_on;
    backend.off=note_off;
    backend.kill=note_kill;
    backend.reconcile=reconcile;
    backend.drained=drained;

    return backend;
}

}
