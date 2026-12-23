#ifndef AM_ARRANGE_EXECUTOR_H
#define AM_ARRANGE_EXECUTOR_H

#include "arrange_sampler_adapter.h"

namespace am_pattern {

enum class ArrangeExecutorState {
    Idle,
    Running,
    Draining,
    Fault
};

struct ArrangeExecutor {
    am_arrange_timeline_transport timeline{};
    ArrangeVoiceScheduler scheduler{};
    ArrangeSamplerAdapter sampler{};

    ArrangeExecutorState state=
        ArrangeExecutorState::Idle;

    std::uint64_t epoch=0;
    unsigned rate=0;
    bool faulted=false;
};

struct ArrangeExecutorStorage {
    ArrangeVoice* voices=nullptr;
    std::size_t voice_capacity=0;

    ArrangePendingOn* pending=nullptr;
    std::size_t pending_capacity=0;

    SamplerOwnedVoice* sampler=nullptr;
    std::size_t sampler_capacity=0;
};

/*
 * Single serialized audio owner.
 * Plan, tempo and storage must remain alive until
 * stop completes, including all pending native voices.
 *
 * Backend must guarantee native object lifetime.
 * This module does not provide that guarantee.
 */

bool arrange_executor_start(
    ArrangeExecutor&,
    const am_arrange_timeline_plan&,
    const IndependentEventPlan&,
    const ArrangeExecutorStorage&,
    SamplerMultiBackend,
    void* context,
    std::int64_t at,
    std::uint64_t probability_seed=0
);

bool arrange_executor_process(
    ArrangeExecutor&,
    std::uint64_t epoch,
    unsigned rate,
    unsigned frames,
    am_arrange_timeline_span&
);

bool arrange_executor_stop(
    ArrangeExecutor&
);
/* Content replacement at a PCM boundary. mapping is prepared off RT and maps
 * old event indices to unchanged events, SIZE_MAX for edited/deleted notes.
 * Tempo segments/from/loop mode must match; song end may grow/shrink.
 * Keeps sample frame, current position, unchanged gates and probability IDs.
 * Failed cancellations retain the old executor and may be retried. */
bool arrange_executor_replace(ArrangeExecutor&,const am_arrange_timeline_plan&,
 const IndependentEventPlan&,const ArrangeExecutorStorage&,const std::size_t*mapping,std::size_t count);

}

#endif
