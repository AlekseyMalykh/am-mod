#include "arrange_event_plan.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace am_pattern {

bool IndependentEventPlan::matches(
    const PreparedArrangement& p,
    std::uint64_t timeline
) const {
    return project_epoch==p.project_epoch
        && arrangement_revision==p.arrangement_revision
        && library_revision==p.library_revision
        && timeline_revision==timeline
        && length==p.length;
}

bool prepare_independent_events(
    const PreparedArrangement& p,
    const am_arrange_tempo_prepared& tempo,
    std::uint64_t timeline_revision,
    IndependentEventPlan& out
){
    if(!p.project_epoch ||
       !p.arrangement_revision ||
       !p.library_revision ||
       !timeline_revision ||
       p.length<=0 ||
       p.notes.size()>max_events ||
       p.targets.size()>max_routes)
        return false;

    long double duration;

    if(!am_arrange_prepared_seconds(
        &tempo,p.length,&duration))
        return false;

    IndependentEventPlan value;

    value.project_epoch=p.project_epoch;
    value.arrangement_revision=p.arrangement_revision;
    value.library_revision=p.library_revision;
    value.timeline_revision=timeline_revision;
    value.length=p.length;
    value.targets=p.targets;

    value.events.reserve(p.notes.size());

    std::int64_t previous=-1;

    for(const auto& n:p.notes){
        if(!n.track || !n.clip ||
           !n.pattern || !n.event ||
           n.target>=p.targets.size() ||
           n.native.time<0 ||
           n.native.time>=p.length ||
           n.native.time<previous ||
           (n.native.type&255u)!=3)
            return false;

        std::int64_t gate;
        float velocity;

        std::memcpy(&gate,n.native.data+24,8);
        std::memcpy(&velocity,n.native.data,4);

        if(gate<0 ||
           gate>INT64_MAX-n.native.time ||
           !std::isfinite(velocity) ||
           velocity<0 || velocity>1 ||
           n.native.data[32]>127 ||
           n.native.data[34]>100)
            return false;

        IndependentEvent e;

        e.note=n;
        e.end_tick=n.native.time+gate;

        if(!am_arrange_prepared_seconds(
            &tempo,n.native.time,
            &e.onset_seconds))
            return false;

        value.events.push_back(e);
        previous=n.native.time;
    }

    out=std::move(value);

    return true;
}

std::size_t independent_event_lower_bound(
    const IndependentEventPlan& p,
    long double tick
){
    auto it=std::lower_bound(
        p.events.begin(),p.events.end(),tick,
        [](const IndependentEvent& e,long double at){
            return e.note.native.time<at;
        });

    return std::size_t(it-p.events.begin());
}

}
