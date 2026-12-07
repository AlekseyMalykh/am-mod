#include "arrange_sampler_adapter.h"
#include <cassert>
#include <cstdio>

using namespace am_pattern;

struct Fixture {
    ArrangeSamplerAdapter adapter;
    SamplerOwnedVoice storage[8];
    IndependentEventPlan plan;

    SamplerVoiceToken next;
    unsigned ons=0;
    unsigned offs=0;
    bool synchronous_retire=true;
    bool retry=false;
};

static ArrangeVoiceMessage message(
    std::uint64_t id,bool on
){
    ArrangeVoiceMessage m{};
    m.voice.id=id;
    m.voice.event_index=0;
    m.offset=17;
    m.on=on;
    return m;
}

static bool note_on(
    void* context,
    const InstrumentTarget&,
    const IndependentEvent&,
    std::uint64_t,
    unsigned,
    SamplerVoiceToken& out
){
    auto& f=*static_cast<Fixture*>(context);
    ++f.ons;
    out=f.next;
    return true;
}

static SamplerOffResult note_off(
    void* context,
    const SamplerVoiceToken& token,
    unsigned offset
){
    auto& f=*static_cast<Fixture*>(context);
    ++f.offs;

    assert(offset==17);

    const SamplerVoiceToken saved=token;

    // Recursive dispatch must not enter the backend.
    assert(!arrange_sampler_sink(
        &f.adapter,message(999,true)
    ));

    if(f.synchronous_retire){
        assert(arrange_sampler_retire(
            f.adapter,1,saved
        ));

        // The borrowed token must remain valid even
        // after adapter storage has been compacted.
        assert(token.owner==saved.owner);
        assert(token.voice==saved.voice);
        assert(token.generation==saved.generation);
    }

    return f.retry
        ? SamplerOffResult::Retry
        : SamplerOffResult::Accepted;
}

static void start(
    Fixture& f,
    std::uint64_t id,
    std::uintptr_t voice,
    std::uint64_t generation
){
    f.next.owner=100;
    f.next.voice=voice;
    f.next.generation=generation;

    assert(arrange_sampler_sink(
        &f.adapter,message(id,true)
    ));
}

static bool stop(Fixture& f,std::uint64_t id){
    return arrange_sampler_sink(
        &f.adapter,message(id,false)
    );
}

int main(){
    Fixture f;

    f.plan.project_epoch=1;
    f.plan.targets.resize(1);
    f.plan.events.resize(1);
    f.plan.events[0].note.target=0;

    SamplerBackend backend{};
    backend.on=note_on;
    backend.off=note_off;

    assert(arrange_sampler_configure(
        f.adapter,f.plan,f.storage,8,backend,&f
    ));

    start(f,1,1000,1);
    start(f,2,2000,2);

    assert(f.adapter.count==2);

    assert(stop(f,1));
    assert(f.adapter.count==1);
    assert(f.adapter.storage[0].id==2);

    puts("PASS synchronous Retire preserves adjacent voice");

    assert(f.ons==2);
    puts("PASS nested dispatch rejected");

    assert(stop(f,1));
    assert(f.offs==1);
    assert(f.adapter.count==1);

    puts("PASS repeated stale Off is harmless");

    assert(stop(f,2));
    assert(f.adapter.count==0);

    // Retry without retirement must preserve ownership.
    f.synchronous_retire=false;
    f.retry=true;

    start(f,3,3000,3);

    assert(!stop(f,3));
    assert(f.adapter.count==1);
    assert(f.adapter.storage[0].id==3);

    puts("PASS Retry preserves ownership");

    // Retirement wins over Retry when the voice is gone.
    f.synchronous_retire=true;

    assert(stop(f,3));
    assert(f.adapter.count==0);

    puts("PASS synchronous Retire resolves Retry");

    // Reuse the same native address with a new generation.
    f.retry=false;
    start(f,4,3000,4);

    unsigned before=f.offs;

    assert(stop(f,3));
    assert(f.offs==before);
    assert(f.adapter.count==1);
    assert(f.adapter.storage[0].token.generation==4);

    assert(stop(f,4));
    assert(f.adapter.count==0);

    puts("PASS reused voice protected from stale Off");
    puts("PASS Sampler Adapter reentrancy");

    return 0;
}
