#include "arrange_event_scheduler.h"
#include "arrange_event_clock.h"
#include <algorithm>
#include <cmath>
#include <cfloat>

namespace am_pattern {

bool schedule_arrange_onsets(
    const IndependentEventPlan& plan,
    const am_arrange_timeline_transport& transport,
    const am_arrange_timeline_span& span,
    ScheduledOnSink sink,
    void* user
){
    if(!sink ||
       !span.epoch ||
       span.epoch!=plan.project_epoch ||
       span.epoch!=transport.plan.epoch ||
       !span.frames ||
       span.frames>8192 ||
       !transport.plan.rate ||
       transport.plan.from<0 ||
       transport.plan.to>plan.length ||
       transport.plan.to<=transport.plan.from)
        return false;

    const long double step=
        1.0L/transport.plan.rate;

    const long double length=
        transport.to_seconds-
        transport.from_seconds;

    if(!std::isfinite(length) || length<=0)
        return false;

    /*
     * Include the preceding sample interval:
     * an onset between two samples belongs to the later sample.
     * Fresh Start/Seek must not chase earlier onsets.
     */
    long double lower=span.elapsed-step;

    if(span.frame==0)
        lower=span.elapsed;

    long double upper=span.next_elapsed;

    std::uint64_t first=span.lap;
    std::uint64_t last=span.next_lap;

    if(transport.plan.looping){
        if(first &&
           lower<first*length)
            --first;
    }else{
        first=last=0;
    }

    if(last<first)return false;

    const auto range_begin=
        independent_event_lower_bound(
            plan,transport.plan.from);

    const auto range_end=
        independent_event_lower_bound(
            plan,transport.plan.to);

    if(range_begin==range_end)return true;

    for(std::uint64_t lap=first;;++lap){
        const long double base=
            transport.plan.looping
                ? lap*length : 0;

        const long double search_seconds=
            transport.from_seconds+lower-base;

        auto begin=plan.events.begin()+range_begin;
        auto end=plan.events.begin()+range_end;

        auto it=std::lower_bound(
            begin,end,search_seconds,
            [](const IndependentEvent& e,
               long double seconds){
                return e.onset_seconds<seconds;
            });

        /*
         * Include one preceding candidate to avoid
         * a rounded binary-search boundary losing an onset.
         */
        if(it!=begin)--it;

        for(;it!=end;++it){
            long double at=base+
                (it->onset_seconds-
                 transport.from_seconds);

            if(at>=upper)break;

            if(span.frame==0 &&
               at<span.elapsed)
                continue;

            /*
             * Quantize against the transport origin, not
             * the current callback's floating-point position.
             */
            long double absolute=
                (at-transport.origin)*transport.plan.rate;

            if(!std::isfinite(absolute))
                return false;

            const long double tolerance=
                16.0L*LDBL_EPSILON*
                std::max(1.0L,std::fabs(absolute));

            long double rounded=
                std::ceil(absolute-tolerance);

            if(rounded<0)
                continue;

            if(rounded>=0x1p64L)
                return false;

            const std::uint64_t frame=
                static_cast<std::uint64_t>(rounded);

            if(frame<span.frame)
                continue;

            const std::uint64_t relative=
                frame-span.frame;

            if(relative>=span.frames)
                continue;

            const unsigned offset=
                static_cast<unsigned>(relative);

            {
                ScheduledOn event;

                event.event_index=
                    std::size_t(it-plan.events.begin());

                event.lap=lap;
                event.offset=offset;
                event.elapsed=at;

                if(!sink(user,event))
                    return false;
            }
        }

        if(lap==last)break;
    }

    return true;
}

}
