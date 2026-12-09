#include "arrange_executor.h"

namespace am_pattern {

bool arrange_executor_stop(
    ArrangeExecutor& e
){
    am_arrange_timeline_stop(&e.timeline);

    e.state=ArrangeExecutorState::Draining;

    if(e.sampler.configured &&
       e.sampler.multi_backend.reconcile &&
       !e.sampler.multi_backend.reconcile(
           e.sampler.context,e.sampler))
        return false;

    // First drain actual backend ownership, including
    // partial On failures and existing Release tails.
    if(e.sampler.configured &&
       !arrange_sampler_flush(e.sampler,0))
        return false;

    // Backend ownership is now empty. Remaining logical
    // Off messages must resolve as already retired.
    if((e.scheduler.started ||
        e.scheduler.count ||
        e.scheduler.pending_count) &&
       !arrange_voice_stop(
           e.scheduler,
           arrange_sampler_sink,
           &e.sampler,
           0))
        return false;

    if(e.sampler.count ||
       e.scheduler.count ||
       e.scheduler.pending_count)
        return false;

    if(e.sampler.configured &&
       e.sampler.multi_backend.drained &&
       !e.sampler.multi_backend.drained(
           e.sampler.context)){
        e.faulted=true;
        return false;
    }

    if(e.scheduler.last_id<e.sampler.last_id)
        e.scheduler.last_id=e.sampler.last_id;

    e.sampler.plan=nullptr;
    e.sampler.configured=false;
    e.scheduler.plan=nullptr;
    e.scheduler.started=false;

    e.state=e.faulted
        ? ArrangeExecutorState::Fault
        : ArrangeExecutorState::Idle;

    return true;
}

bool arrange_executor_start(
    ArrangeExecutor& e,
    const am_arrange_timeline_plan& timeline,
    const IndependentEventPlan& events,
    const ArrangeExecutorStorage& storage,
    SamplerMultiBackend backend,
    void* context,
    std::int64_t at,
    std::uint64_t seed
){
    if(e.state!=ArrangeExecutorState::Idle ||
       e.sampler.count ||
       e.scheduler.count ||
       e.scheduler.pending_count ||
       e.faulted)
        return false;

    if(!timeline.epoch ||
       timeline.epoch!=events.project_epoch ||
       timeline.from<0 ||
       timeline.to>events.length ||
       !storage.voices ||
       !storage.voice_capacity ||
       !storage.pending ||
       !storage.pending_capacity ||
       !storage.sampler ||
       !storage.sampler_capacity)
        return false;

    am_arrange_timeline_transport candidate{};

    if(!am_arrange_timeline_start(
        &candidate,&timeline,at))
        return false;

    if(!arrange_sampler_configure_multi(
        e.sampler,events,
        storage.sampler,
        storage.sampler_capacity,
        backend,context))
        return false;

    if(!arrange_voice_start(
        e.scheduler,events,
        storage.voices,
        storage.voice_capacity,
        seed,
        storage.pending,
        storage.pending_capacity)){
        e.sampler.configured=false;
        e.sampler.plan=nullptr;
        return false;
    }

    e.timeline=candidate;
    e.epoch=timeline.epoch;
    e.rate=timeline.rate;

    e.state=ArrangeExecutorState::Running;

    return true;
}

bool arrange_executor_process(
    ArrangeExecutor& e,
    std::uint64_t epoch,
    unsigned rate,
    unsigned frames,
    am_arrange_timeline_span& out
){
    out=am_arrange_timeline_span{};

    if(e.state==ArrangeExecutorState::Draining){
        if(!e.faulted &&
           epoch==e.epoch &&
           rate==e.rate)
            arrange_executor_stop(e);

        return false;
    }

    if(e.state!=ArrangeExecutorState::Running)
        return false;

    if(epoch!=e.epoch ||
       rate!=e.rate ||
       !frames){
        e.faulted=true;

        // A stale native backend must not be called
        // without a valid lifetime lease.
        e.state=ArrangeExecutorState::Draining;
        am_arrange_timeline_stop(&e.timeline);

        return false;
    }

    if(e.sampler.multi_backend.reconcile &&
       !e.sampler.multi_backend.reconcile(
           e.sampler.context,e.sampler)){
        e.faulted=true;
        e.state=ArrangeExecutorState::Draining;
        am_arrange_timeline_stop(&e.timeline);
        return false;
    }

    am_arrange_timeline_span span{};

    if(!am_arrange_timeline_advance(
        &e.timeline,epoch,rate,frames,&span)){
        e.faulted=e.timeline.fault!=0;
        e.state=ArrangeExecutorState::Draining;
        return false;
    }

    if(!arrange_voice_process(
        e.scheduler,e.timeline,span,
        arrange_sampler_sink,&e.sampler)){
        e.faulted=true;
        e.state=ArrangeExecutorState::Draining;
        am_arrange_timeline_stop(&e.timeline);
        return false;
    }

    out=span;

    // Do not kill voices before the final playable
    // buffer has actually been rendered.
    if(span.ended)
        e.state=ArrangeExecutorState::Draining;

    return true;
}

}
