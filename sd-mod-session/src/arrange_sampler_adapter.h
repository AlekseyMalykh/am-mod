#ifndef AM_ARRANGE_SAMPLER_ADAPTER_H
#define AM_ARRANGE_SAMPLER_ADAPTER_H

#include "arrange_voice_scheduler.h"

namespace am_pattern {

struct SamplerVoiceToken {
    std::uintptr_t owner=0;
    std::uintptr_t voice=0;
    std::uint64_t generation=0;
};

struct SamplerOwnedVoice {
    std::uint64_t id=0;
    std::uint64_t epoch=0;
    SamplerVoiceToken token{};
    bool releasing=false;
    std::uint64_t clip=0;

    SamplerOwnedVoice() = default;

    SamplerOwnedVoice(
        std::uint64_t voice_id,
        std::uint64_t project_epoch,
        const SamplerVoiceToken& voice_token
    ) : id(voice_id),
        epoch(project_epoch),
        token(voice_token) {}
};

enum class SamplerOffResult {
    Accepted,
    Retired,
    Retry,
    Releasing
};

using SamplerVoiceCollector=bool(*)(
    void*,const SamplerVoiceToken&
);

struct SamplerBackend {
    bool (*on)(
        void*,
        const InstrumentTarget&,
        const IndependentEvent&,
        std::uint64_t,
        unsigned,
        SamplerVoiceToken&
    )=nullptr;

    SamplerOffResult (*off)(
        void*,
        const SamplerVoiceToken&,
        unsigned
    )=nullptr;
};

struct ArrangeSamplerAdapter;

struct SamplerMultiBackend {
    bool (*on)(
        void*,
        const InstrumentTarget&,
        const IndependentEvent&,
        std::uint64_t,
        unsigned,
        SamplerVoiceCollector,
        void*
    )=nullptr;

    SamplerOffResult (*off)(
        void*,
        const SamplerVoiceToken&,
        unsigned
    )=nullptr;

    SamplerOffResult (*kill)(
        void*,
        const SamplerVoiceToken&,
        unsigned
    )=nullptr;

    bool (*reconcile)(
        void*,ArrangeSamplerAdapter&
    )=nullptr;

    bool (*drained)(void*)=nullptr;
    bool (*audible)(void*,std::uint64_t clip)=nullptr;
};

struct ArrangeSamplerAdapter {
    SamplerOwnedVoice* storage=nullptr;
    std::size_t capacity=0;
    std::size_t count=0;

    const IndependentEventPlan* plan=nullptr;

    SamplerBackend backend{};
    SamplerMultiBackend multi_backend{};
    bool multi=false;
    bool faulted=false;
    void* context=nullptr;

    std::uint64_t epoch=0;
    std::uint64_t last_id=0;
    bool configured=false;
    bool dispatching=false;
};

bool arrange_sampler_configure(
    ArrangeSamplerAdapter&,
    const IndependentEventPlan&,
    SamplerOwnedVoice*,
    std::size_t,
    SamplerBackend,
    void*
);

bool arrange_sampler_configure_multi(
    ArrangeSamplerAdapter&,
    const IndependentEventPlan&,
    SamplerOwnedVoice*,
    std::size_t,
    SamplerMultiBackend,
    void*
);

bool arrange_sampler_flush(
    ArrangeSamplerAdapter&,
    unsigned offset
);
/* Music owner: retire one logical note (including its release tail) for a
 * content replacement. Retry keeps ownership; Releasing stays reconciled. */
bool arrange_sampler_cancel(ArrangeSamplerAdapter&,std::uint64_t id,unsigned offset);
bool arrange_sampler_gate(ArrangeSamplerAdapter&);

bool arrange_sampler_sink(
    void*,
    const ArrangeVoiceMessage&
);

bool arrange_sampler_retire(
    ArrangeSamplerAdapter&,
    std::uint64_t epoch,
    const SamplerVoiceToken&
);

}

#endif
