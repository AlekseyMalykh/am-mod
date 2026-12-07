#ifndef AM_ARRANGE_VOICE_SCHEDULER_H
#define AM_ARRANGE_VOICE_SCHEDULER_H

#include "arrange_event_scheduler.h"

namespace am_pattern {

struct ArrangeVoice {
    std::uint64_t id;
    std::uint64_t off_frame;
    std::uint64_t lap;
    std::size_t event_index;
};

struct ArrangePendingOn {
    std::uint64_t frame;
    std::uint64_t off_frame;
    std::uint64_t lap;
    std::size_t event_index;
    unsigned repeat_index;
};

struct ArrangeVoiceMessage {
    ArrangeVoice voice;
    unsigned offset;
    bool on;
};

using ArrangeVoiceSink=bool(*)(
    void*,const ArrangeVoiceMessage&
);

struct ArrangeVoiceScheduler {
    ArrangeVoice* storage=nullptr;
    std::size_t capacity=0;
    std::size_t count=0;

    ArrangePendingOn* pending=nullptr;
    std::size_t pending_capacity=0;
    std::size_t pending_count=0;

    std::uint64_t last_id=0;
    std::uint64_t probability_seed=0;
    std::uint64_t next_frame=0;

    const IndependentEventPlan* plan=nullptr;

    unsigned fault=0;
    bool started=false;
};

/*
 * Single audio owner. Caller supplies preallocated storage.
 * Sink returning false means the command was NOT accepted.
 * Accepted releases are removed, failed releases remain owned.
 * Stop and drain before Start, Seek or plan replacement.
 */

bool arrange_voice_start(
    ArrangeVoiceScheduler&,
    const IndependentEventPlan&,
    ArrangeVoice* storage,
    std::size_t capacity,
    std::uint64_t probability_seed=0,
    ArrangePendingOn* pending=nullptr,
    std::size_t pending_capacity=0
);

bool arrange_voice_process(
    ArrangeVoiceScheduler&,
    const am_arrange_timeline_transport&,
    const am_arrange_timeline_span&,
    ArrangeVoiceSink,
    void*
);

bool arrange_voice_stop(
    ArrangeVoiceScheduler&,
    ArrangeVoiceSink,
    void*,
    unsigned offset
);

}

#endif
