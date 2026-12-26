#include "arrange_executor.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace am_pattern {
namespace {
bool retime_frame(const am_arrange_timeline_transport&before,const am_arrange_timeline_transport&after,std::uint64_t old,std::uint64_t&out){
 long double elapsed=before.origin+(long double)old/before.plan.rate,length=before.to_seconds-before.from_seconds;
 long double lap=before.plan.looping?std::floor(elapsed/length):0,seconds=before.from_seconds+elapsed-lap*length,tick=0,mapped=0;
 if(!am_arrange_prepared_tick(&before.plan.tempo,seconds,&tick)||!am_arrange_prepared_seconds(&after.plan.tempo,tick,&mapped))return false;
 long double frame=std::ceil((lap*(after.to_seconds-after.from_seconds)+mapped-after.from_seconds-after.origin)*after.plan.rate-1e-7L);
 if(!std::isfinite(frame)||frame>=0x1p64L)return false;
 out=frame<(long double)after.frames?after.frames:(std::uint64_t)frame;return true;
}
}


bool arrange_executor_replace(ArrangeExecutor&e,const am_arrange_timeline_plan&timeline,
 const IndependentEventPlan&events,const ArrangeExecutorStorage&storage,const std::size_t*mapping,std::size_t count){
 if(e.state!=ArrangeExecutorState::Running||e.faulted||!e.scheduler.plan||!e.sampler.configured||
    events.project_epoch!=e.epoch||timeline.epoch!=e.epoch||timeline.rate!=e.rate||
    timeline.from!=e.timeline.plan.from||timeline.looping!=e.timeline.plan.looping||
    count!=e.scheduler.plan->events.size()||(count&&!mapping)||
    !storage.voices||!storage.pending||!storage.sampler||storage.voice_capacity<e.scheduler.count||
    storage.pending_capacity<e.scheduler.pending_count||storage.sampler_capacity<e.sampler.count)return false;
 for(std::size_t i=0;i<count;++i)if(mapping[i]!=SIZE_MAX&&mapping[i]>=events.events.size())return false;
 auto peek=e.timeline;am_arrange_timeline_span position{};
 if(!am_arrange_timeline_advance(&peek,e.epoch,e.rate,1,&position))return false;
 am_arrange_timeline_transport next{};
 if(!am_arrange_timeline_start(&next,&timeline,timeline.from))return false;
 long double seconds=0;
 if(!am_arrange_prepared_seconds(&timeline.tempo,position.tick,&seconds))return false;
 next.frames=e.timeline.frames;
 next.origin=(long double)position.lap*(next.to_seconds-next.from_seconds)+seconds-next.from_seconds-(long double)next.frames/e.rate;
 if(!std::isfinite(next.origin))return false;
 for(std::size_t i=0;i<e.scheduler.count;++i){const auto&v=e.scheduler.storage[i];
  if(v.event_index>=count)return false;
  if(mapping[v.event_index]==SIZE_MAX&&!arrange_sampler_cancel(e.sampler,v.id,0))return false;
 }
 std::size_t voices=0,pending=0;
 for(std::size_t i=0;i<e.scheduler.count;++i){auto v=e.scheduler.storage[i];
  if(mapping[v.event_index]!=SIZE_MAX){if(!retime_frame(e.timeline,next,v.off_frame,v.off_frame))return false;v.event_index=mapping[v.event_index];storage.voices[voices++]=v;}
 }
 for(std::size_t i=0;i<e.scheduler.pending_count;++i){auto v=e.scheduler.pending[i];
  if(v.event_index>=count)return false;
  if(mapping[v.event_index]!=SIZE_MAX){if(!retime_frame(e.timeline,next,v.frame,v.frame)||!retime_frame(e.timeline,next,v.off_frame,v.off_frame))return false;v.event_index=mapping[v.event_index];storage.pending[pending++]=v;}
 }
 std::copy(e.sampler.storage,e.sampler.storage+e.sampler.count,storage.sampler);
 e.scheduler.storage=storage.voices;e.scheduler.capacity=storage.voice_capacity;e.scheduler.count=voices;
 e.scheduler.pending=storage.pending;e.scheduler.pending_capacity=storage.pending_capacity;e.scheduler.pending_count=pending;
 std::make_heap(e.scheduler.storage,e.scheduler.storage+voices,[](const ArrangeVoice&a,const ArrangeVoice&b){return a.off_frame!=b.off_frame?a.off_frame>b.off_frame:a.id>b.id;});
 std::make_heap(e.scheduler.pending,e.scheduler.pending+pending,[](const ArrangePendingOn&a,const ArrangePendingOn&b){return a.frame!=b.frame?a.frame>b.frame:a.event_index!=b.event_index?a.event_index>b.event_index:a.repeat_index>b.repeat_index;});
 e.scheduler.plan=&events;e.sampler.plan=&events;e.sampler.storage=storage.sampler;e.sampler.capacity=storage.sampler_capacity;
 e.timeline=next;return true;
}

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

    if(!arrange_sampler_gate(e.sampler)){
        e.faulted=true;e.state=ArrangeExecutorState::Draining;
        am_arrange_timeline_stop(&e.timeline);return false;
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
