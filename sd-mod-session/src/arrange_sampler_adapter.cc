#include "arrange_sampler_adapter.h"

namespace am_pattern {

struct SamplerDispatchGuard {
    bool& active;

    explicit SamplerDispatchGuard(bool& value)
        : active(value) {
        active=true;
    }

    ~SamplerDispatchGuard(){
        active=false;
    }

    SamplerDispatchGuard(const SamplerDispatchGuard&)=delete;
    SamplerDispatchGuard& operator=(const SamplerDispatchGuard&)=delete;
};

static bool same_token(
    const SamplerVoiceToken& a,
    const SamplerVoiceToken& b
){
    return a.owner==b.owner &&
           a.voice==b.voice &&
           a.generation==b.generation;
}

static void erase_voice(
    ArrangeSamplerAdapter& a,
    std::size_t index
){
    --a.count;
    if(index!=a.count)
        a.storage[index]=a.storage[a.count];

    a.storage[a.count]={};
}

bool arrange_sampler_configure(
    ArrangeSamplerAdapter& a,
    const IndependentEventPlan& plan,
    SamplerOwnedVoice* storage,
    std::size_t capacity,
    SamplerBackend backend,
    void* context
){
    if(a.dispatching || a.count || !plan.project_epoch ||
       !storage || !capacity ||
       !backend.on || !backend.off)
        return false;

    a.storage=storage;
    a.capacity=capacity;
    a.count=0;
    a.plan=&plan;
    a.backend=backend;
    a.multi_backend=SamplerMultiBackend{};
    a.multi=false;
    a.faulted=false;
    a.context=context;
    a.epoch=plan.project_epoch;
    a.configured=true;

    return true;
}

bool arrange_sampler_configure_multi(
    ArrangeSamplerAdapter& a,
    const IndependentEventPlan& plan,
    SamplerOwnedVoice* storage,
    std::size_t capacity,
    SamplerMultiBackend backend,
    void* context
){
    if(a.dispatching || a.count ||
       !plan.project_epoch || !storage || !capacity ||
       !backend.on || !backend.off || !backend.kill)
        return false;

    a.storage=storage;
    a.capacity=capacity;
    a.count=0;
    a.plan=&plan;
    a.backend=SamplerBackend{};
    a.multi_backend=backend;
    a.context=context;
    a.epoch=plan.project_epoch;
    a.configured=true;
    a.multi=true;
    a.faulted=false;

    return true;
}

struct SamplerCollectContext {
    ArrangeSamplerAdapter* adapter;
    std::uint64_t id;
    bool failed;
    std::uint64_t clip;
};

static bool collect_voice(
    void* context,
    const SamplerVoiceToken& token
){
    auto& c=*static_cast<SamplerCollectContext*>(context);
    auto& a=*c.adapter;

    if(!token.owner || !token.voice ||
       !token.generation){
        c.failed=true;
        return false;
    }

    for(std::size_t i=0;i<a.count;++i){
        if(same_token(a.storage[i].token,token)){
            c.failed=true;
            return false;
        }
    }

    for(std::size_t i=0;i<a.count;){
        if(a.storage[i].token.voice==token.voice){
            erase_voice(a,i);
            continue;
        }
        ++i;
    }

    if(a.count>=a.capacity){
        c.failed=true;
        return false;
    }

    a.storage[a.count++]=SamplerOwnedVoice(
        c.id,a.epoch,token
    );
    a.storage[a.count-1].clip=c.clip;

    return true;
}

static std::size_t find_owned(
    const ArrangeSamplerAdapter& a,
    const SamplerOwnedVoice& owned
){
    for(std::size_t i=0;i<a.count;++i){
        if(a.storage[i].id==owned.id &&
           a.storage[i].epoch==owned.epoch &&
           same_token(a.storage[i].token,owned.token))
            return i;
    }

    return a.count;
}

static bool multi_release(
    ArrangeSamplerAdapter& a,
    std::uint64_t id,
    unsigned offset
){
    if(id>a.last_id)return false;

    for(std::size_t i=0;i<a.count;){
        if(a.storage[i].id!=id ||
           a.storage[i].releasing){
            ++i;
            continue;
        }

        const SamplerOwnedVoice owned=a.storage[i];

        const auto result=a.multi_backend.off(
            a.context,owned.token,offset
        );

        const auto pos=find_owned(a,owned);

        if(pos==a.count){
            i=0;
            continue;
        }

        if(result==SamplerOffResult::Retry)
            return false;

        if(result==SamplerOffResult::Releasing){
            a.storage[pos].releasing=true;
        }else{
            erase_voice(a,pos);
        }

        i=0;
    }

    return true;
}

bool arrange_sampler_gate(ArrangeSamplerAdapter& a){
    if(!a.multi_backend.audible)return true;
    if(a.dispatching)return false;
    SamplerDispatchGuard guard(a.dispatching);
    for(std::size_t i=0;i<a.count;){
        const auto owned=a.storage[i];
        if(a.multi_backend.audible(a.context,owned.clip)){++i;continue;}
        const auto result=a.multi_backend.kill(a.context,owned.token,0);
        const auto pos=find_owned(a,owned);
        if(pos==a.count){i=0;continue;}
        // Queued synth Off is consumed by this block's renderer. Keep its
        // ownership for reconciliation without stopping the transport.
        if(result==SamplerOffResult::Retry||result==SamplerOffResult::Releasing){++i;continue;}
        erase_voice(a,pos);i=0;
    }
    return true;
}

bool arrange_sampler_flush(
    ArrangeSamplerAdapter& a,
    unsigned offset
){
    if(!a.configured || !a.multi || a.dispatching)
        return false;

    SamplerDispatchGuard guard(a.dispatching);

    while(a.count){
        const SamplerOwnedVoice owned=a.storage[0];

        const auto result=a.multi_backend.kill(
            a.context,owned.token,offset
        );

        const auto pos=find_owned(a,owned);

        if(pos==a.count)
            continue;

        if(result==SamplerOffResult::Retry ||
           result==SamplerOffResult::Releasing)
            return false;

        erase_voice(a,pos);
    }

    a.faulted=false;
    return true;
}

bool arrange_sampler_cancel(ArrangeSamplerAdapter&a,std::uint64_t id,unsigned offset){
 if(!a.configured||!a.multi||a.dispatching||!a.multi_backend.kill)return false;
 SamplerDispatchGuard guard(a.dispatching);
 for(std::size_t i=0;i<a.count;){
  if(a.storage[i].id!=id){++i;continue;}
  const auto owned=a.storage[i];
  const auto result=a.multi_backend.kill(a.context,owned.token,offset);
  const auto pos=find_owned(a,owned);
  if(pos==a.count){i=0;continue;}
  if(result==SamplerOffResult::Retry)return false;
  if(result==SamplerOffResult::Releasing){a.storage[pos].releasing=true;++i;}
  else{erase_voice(a,pos);i=0;}
 }
 return true;
}
static bool multi_dispatch(
    ArrangeSamplerAdapter& a,
    const ArrangeVoiceMessage& msg
){
    if(!msg.on)
        return multi_release(
            a,msg.voice.id,msg.offset
        );

    if(a.faulted ||
       msg.voice.id<=a.last_id ||
       a.count>=a.capacity ||
       msg.voice.event_index>=a.plan->events.size())
        return false;

    const auto& event=
        a.plan->events[msg.voice.event_index];

    if(a.multi_backend.audible&&!a.multi_backend.audible(a.context,event.note.clip)){
        a.last_id=msg.voice.id;return true;
    }

    if(event.note.target>=a.plan->targets.size())
        return false;

    const auto& target=
        a.plan->targets[event.note.target];

    SamplerCollectContext collector={
        &a,msg.voice.id,false,event.note.clip
    };

    const bool accepted=a.multi_backend.on(
        a.context,target,event,
        msg.voice.id,msg.offset,
        collect_voice,&collector
    );

    if(!accepted || collector.failed){
        // Preserve any successfully collected voices.
        // Do not retry this logical On and duplicate them.
        a.last_id=msg.voice.id;
        a.faulted=true;
        return false;
    }

    // Zero native voices is a valid accepted event:
    // e.g. a muted instrument or filtered trigger.
    a.last_id=msg.voice.id;
    return true;
}

bool arrange_sampler_sink(
    void* context,
    const ArrangeVoiceMessage& msg
){
    if(!context) return false;

    auto& a=*static_cast<ArrangeSamplerAdapter*>(context);

    if(a.dispatching || !a.configured || !a.plan ||
       !msg.voice.id ||
       a.plan->project_epoch!=a.epoch)
        return false;

    SamplerDispatchGuard guard(a.dispatching);

    if(a.multi)
        return multi_dispatch(a,msg);

    if(!msg.on){
        for(std::size_t i=0;i<a.count;++i){
            if(a.storage[i].id!=msg.voice.id)
                continue;

            if(a.storage[i].epoch!=a.epoch)
                return false;

            const SamplerOwnedVoice owned=a.storage[i];

            const auto result=a.backend.off(
                a.context,
                owned.token,
                msg.offset
            );

            // The native callback may synchronously retire this voice
            // and compact the storage. Never reuse the old index.
            for(std::size_t j=0;j<a.count;++j){
                if(a.storage[j].id!=owned.id ||
                   a.storage[j].epoch!=owned.epoch ||
                   !same_token(a.storage[j].token,owned.token))
                    continue;

                if(result==SamplerOffResult::Retry)
                    return false;

                erase_voice(a,j);
                return true;
            }

            // Already retired during the backend callback.
            return true;
        }

        // Already retired or naturally completed.
        return msg.voice.id<=a.last_id;
    }

    if(msg.voice.id<=a.last_id ||
       a.count>=a.capacity ||
       msg.voice.event_index>=a.plan->events.size())
        return false;

    const auto& event=
        a.plan->events[msg.voice.event_index];

    if(event.note.target>=a.plan->targets.size())
        return false;

    const auto& target=
        a.plan->targets[event.note.target];

    SamplerVoiceToken token{};

    // Backend must be transactional:
    // false means no new owned native voice survives.
    if(!a.backend.on(
        a.context,target,event,
        msg.voice.id,msg.offset,token))
        return false;

    // Backend contract requires a valid token on success.
    if(!token.owner || !token.voice ||
       !token.generation)
        return false;

    // A native pool slot may have been reused.
    // Older logical notes must not release its new owner.
    for(std::size_t i=0;i<a.count;){
        if(a.storage[i].token.voice==token.voice){
            erase_voice(a,i);
            continue;
        }
        ++i;
    }

    a.storage[a.count++]={
        msg.voice.id,a.epoch,token
    };

    a.last_id=msg.voice.id;
    return true;
}

bool arrange_sampler_retire(
    ArrangeSamplerAdapter& a,
    std::uint64_t epoch,
    const SamplerVoiceToken& token
){
    if(!a.configured || epoch!=a.epoch)
        return false;

    for(std::size_t i=0;i<a.count;++i){
        if(same_token(a.storage[i].token,token)){
            erase_voice(a,i);
            return true;
        }
    }

    return false;
}

}
