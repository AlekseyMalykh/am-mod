#include "arrange_voice_scheduler.h"
#include "arrange_event_gate.h"
#include "arrange_probability.h"
#include "arrange_ratchet.h"
#include <algorithm>
#include <cmath>
#include <cfloat>

namespace am_pattern {

namespace {

struct Later {
    bool operator()(
        const ArrangeVoice& a,
        const ArrangeVoice& b
    )const{
        if(a.off_frame!=b.off_frame)
            return a.off_frame>b.off_frame;

        return a.id>b.id;
    }
};

bool fail(ArrangeVoiceScheduler& s){
    s.fault=1;
    return false;
}

bool release_due(
    ArrangeVoiceScheduler& s,
    std::uint64_t base,
    unsigned through,
    ArrangeVoiceSink sink,
    void* user
){
    while(s.count){
        const ArrangeVoice v=s.storage[0];

        if(v.off_frame>base &&
           v.off_frame-base>through)
            break;

        unsigned offset=v.off_frame<=base
            ? 0
            : unsigned(v.off_frame-base);

        ArrangeVoiceMessage message={
            v,offset,false
        };

        if(!sink(user,message))
            return fail(s);

        std::pop_heap(
            s.storage,s.storage+s.count,Later{});

        --s.count;
    }

    return true;
}


struct PendingLater {
    bool operator()(
        const ArrangePendingOn& a,
        const ArrangePendingOn& b
    )const{
        if(a.frame!=b.frame)
            return a.frame>b.frame;

        if(a.lap!=b.lap)
            return a.lap>b.lap;

        if(a.event_index!=b.event_index)
            return a.event_index>b.event_index;

        return a.repeat_index>b.repeat_index;
    }
};

bool quantize(
    const am_arrange_timeline_transport& t,
    long double elapsed,
    std::uint64_t& frame
){
    long double absolute=
        (elapsed-t.origin)*t.plan.rate;

    if(!std::isfinite(absolute))
        return false;

    const long double tolerance=
        16.0L*LDBL_EPSILON*
        std::max(1.0L,std::fabs(absolute));

    const long double rounded=
        std::ceil(absolute-tolerance);

    if(rounded<0 || rounded>=0x1p64L)
        return false;

    frame=static_cast<std::uint64_t>(rounded);
    return true;
}

bool launch(
    ArrangeVoiceScheduler& s,
    const ArrangePendingOn& note,
    std::uint64_t base,
    ArrangeVoiceSink sink,
    void* user
){
    if(note.frame<base ||
       note.frame-base>=8192 ||
       s.last_id==UINT64_MAX)
        return fail(s);

    const unsigned offset=
        unsigned(note.frame-base);

    if(!release_due(
        s,base,offset,sink,user))
        return false;

    if(s.count>=s.capacity)
        return fail(s);

    ArrangeVoice v={
        s.last_id+1,
        note.off_frame,
        note.lap,
        note.event_index
    };

    ArrangeVoiceMessage message={
        v,offset,true
    };

    if(!sink(user,message))
        return fail(s);

    s.last_id=v.id;
    s.storage[s.count++]=v;

    std::push_heap(
        s.storage,s.storage+s.count,Later{});

    return true;
}

bool drain_pending(
    ArrangeVoiceScheduler& s,
    std::uint64_t base,
    unsigned through,
    ArrangeVoiceSink sink,
    void* user
){
    while(s.pending_count){
        const auto note=s.pending[0];

        if(note.frame<base)
            return fail(s);

        if(note.frame-base>through)
            break;

        if(!launch(s,note,base,sink,user))
            return false;

        std::pop_heap(
            s.pending,
            s.pending+s.pending_count,
            PendingLater{});

        --s.pending_count;
    }

    return release_due(
        s,base,through,sink,user);
}

struct Process {
    ArrangeVoiceScheduler* state;
    const am_arrange_timeline_transport* transport;
    const am_arrange_timeline_span* span;
    ArrangeVoiceSink sink;
    void* user;
};

bool receive_on(
    void* opaque,
    const ScheduledOn& on
){
    auto& p=*static_cast<Process*>(opaque);
    auto& s=*p.state;
    const auto& span=*p.span;
    const auto& t=*p.transport;

    if(on.event_index>=s.plan->events.size() ||
       on.offset>=span.frames)
        return fail(s);

    if(!drain_pending(
        s,span.frame,on.offset,p.sink,p.user))
        return false;

    const auto& e=s.plan->events[on.event_index];

    float velocity;

    __builtin_memcpy(
        &velocity,e.note.native.data,4);

    if((e.note.native.type&0x200u) ||
       velocity<=0)
        return true;

    const am_arrange_probability_key probability={
        s.probability_seed,
        e.note.track,
        e.note.clip,
        e.note.pattern,
        e.note.event,
        e.note.cycle,
        on.lap
    };

    if(!am_arrange_probability_accept(
        &probability,e.note.native.data[34]))
        return true;

    const auto tick=e.note.native.time;
    const auto duration=e.end_tick-tick;

    const unsigned repeats=
        (e.note.native.data[36]&7u)+1u;

    if(repeats-1>
       s.pending_capacity-s.pending_count)
        return fail(s);

    ArrangePendingOn parts[8];

    /* Validate the complete group before publishing it. */
    for(unsigned i=0;i<repeats;++i){
        am_arrange_ratchet_part part;

        if(!am_arrange_ratchet_part_get(
            tick,duration,repeats,i,&part))
            return fail(s);

        long double begin,end;

        if(!am_arrange_event_gate_end(
            &t,tick,part.onset-tick,
            on.lap,&begin))
            return fail(s);

        if(!am_arrange_event_gate_end(
            &t,tick,
            part.onset-tick+part.duration,
            on.lap,&end))
            return fail(s);

        auto& note=parts[i];

        if(!quantize(t,begin,note.frame) ||
           !quantize(t,end,note.off_frame))
            return fail(s);

        if(i==0)
            note.frame=span.frame+on.offset;

        if(note.frame==UINT64_MAX ||
           note.frame<span.frame+on.offset)
            return fail(s);

        if(note.off_frame<=note.frame)
            note.off_frame=note.frame+1;

        note.lap=on.lap;
        note.event_index=on.event_index;
        note.repeat_index=i;
    }

    if(!launch(
        s,parts[0],span.frame,p.sink,p.user))
        return false;

    for(unsigned i=1;i<repeats;++i){
        s.pending[s.pending_count++]=parts[i];

        std::push_heap(
            s.pending,
            s.pending+s.pending_count,
            PendingLater{});
    }

    return true;
}

}

bool arrange_voice_start(
    ArrangeVoiceScheduler& s,
    const IndependentEventPlan& plan,
    ArrangeVoice* storage,
    std::size_t capacity,
    std::uint64_t probability_seed,
    ArrangePendingOn* pending,
    std::size_t pending_capacity
){
    if(s.started || s.count || s.pending_count ||
       (pending_capacity && !pending) ||
       !storage || !capacity ||
       !plan.project_epoch)
        return false;

    s.storage=storage;
    s.capacity=capacity;
    s.pending=pending;
    s.pending_capacity=pending_capacity;
    s.pending_count=0;
    s.probability_seed=probability_seed;
    s.plan=&plan;
    s.next_frame=0;
    s.fault=0;
    s.started=true;

    /* Preserve last_id across transport restarts. */

    return true;
}

bool arrange_voice_process(
    ArrangeVoiceScheduler& s,
    const am_arrange_timeline_transport& t,
    const am_arrange_timeline_span& span,
    ArrangeVoiceSink sink,
    void* user
){
    if(!s.started || s.fault ||
       !s.plan || !sink ||
       !span.frames || span.frames>8192 ||
       span.epoch!=s.plan->project_epoch ||
       span.epoch!=t.plan.epoch ||
       span.frame!=s.next_frame ||
       span.frame>UINT64_MAX-span.frames ||
       t.frames!=span.frame+span.frames)
        return fail(s);

    Process p={&s,&t,&span,sink,user};

    if(!schedule_arrange_onsets(
        *s.plan,t,span,receive_on,&p))
        return fail(s);

    if(!drain_pending(
        s,span.frame,span.frames-1,sink,user))
        return false;

    s.next_frame=span.frame+span.frames;

    return true;
}

bool arrange_voice_stop(
    ArrangeVoiceScheduler& s,
    ArrangeVoiceSink sink,
    void* user,
    unsigned offset
){
    if(!sink || offset>=8192)
        return false;

    s.started=false;
    s.pending_count=0;

    while(s.count){
        const ArrangeVoice v=s.storage[0];

        ArrangeVoiceMessage message={
            v,offset,false
        };

        if(!sink(user,message))
            return fail(s);

        std::pop_heap(
            s.storage,s.storage+s.count,Later{});

        --s.count;
    }

    s.plan=nullptr;
    s.fault=0;

    return true;
}

}
