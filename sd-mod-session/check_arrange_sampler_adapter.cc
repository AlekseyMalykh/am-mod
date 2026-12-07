#include "arrange_sampler_adapter.h"
#include <cassert>
#include <cstdio>

using namespace am_pattern;

struct Fixture {
    SamplerVoiceToken next{};
    SamplerVoiceToken released{};
    unsigned ons=0;
    unsigned offs=0;
    unsigned offset=0;
    bool reject_on=false;
    bool retry_off=false;
};

static bool note_on(
    void* ctx,
    const InstrumentTarget&,
    const IndependentEvent&,
    std::uint64_t,
    unsigned offset,
    SamplerVoiceToken& token
){
    auto& f=*static_cast<Fixture*>(ctx);

    if(f.reject_on)
        return false;

    ++f.ons;
    f.offset=offset;
    token=f.next;
    return true;
}

static SamplerOffResult note_off(
    void* ctx,
    const SamplerVoiceToken& token,
    unsigned offset
){
    auto& f=*static_cast<Fixture*>(ctx);

    ++f.offs;
    f.offset=offset;
    f.released=token;

    return f.retry_off
        ? SamplerOffResult::Retry
        : SamplerOffResult::Accepted;
}

static bool send(
    ArrangeSamplerAdapter& a,
    std::uint64_t id,
    bool on,
    unsigned offset=0
){
    ArrangeVoiceMessage m{};
    m.voice.id=id;
    m.voice.event_index=0;
    m.offset=offset;
    m.on=on;

    return arrange_sampler_sink(&a,m);
}

int main(){
    IndependentEventPlan plan{};
    plan.project_epoch=1;
    plan.targets.resize(1);
    plan.events.resize(1);
    plan.events[0].note.target=0;

    Fixture f{};
    ArrangeSamplerAdapter a{};
    SamplerOwnedVoice storage[4]{};

    SamplerBackend backend{note_on,note_off};

    assert(arrange_sampler_configure(
        a,plan,storage,4,backend,&f));

    // Independent overlapping voices.
    f.next={10,100,1};
    assert(send(a,1,true,17));
    assert(f.offset==17);

    f.next={10,200,1};
    assert(send(a,2,true,63));
    assert(a.count==2);

    assert(send(a,1,false,91));
    assert(f.released.voice==100);
    assert(f.offset==91);
    assert(a.count==1);
    assert(a.storage[0].id==2);

    // Failed release remains owned.
    f.retry_off=true;
    assert(!send(a,2,false,12));
    assert(a.count==1);

    f.retry_off=false;
    assert(send(a,2,false,12));
    assert(a.count==0);

    // Natural One Shot completion.
    f.next={10,300,1};
    assert(send(a,3,true));
    assert(arrange_sampler_retire(a,1,f.next));
    assert(a.count==0);

    unsigned before=f.offs;
    assert(send(a,3,false));
    assert(f.offs==before);

    // Native pointer reuse.
    f.next={10,400,1};
    assert(send(a,4,true));

    auto old=f.next;

    f.next={10,400,2};
    assert(send(a,5,true));
    assert(a.count==1);
    assert(a.storage[0].id==5);

    assert(!arrange_sampler_retire(a,1,old));

    before=f.offs;
    assert(send(a,4,false));
    assert(f.offs==before);
    assert(a.count==1);

    assert(send(a,5,false));
    assert(f.released.generation==2);
    assert(a.count==0);

    // Backend rejection.
    f.reject_on=true;
    assert(!send(a,6,true));
    assert(a.count==0);

    f.reject_on=false;
    f.next={10,500,1};
    assert(send(a,6,true));

    // Duplicate On and unsafe reconfiguration.
    assert(!send(a,6,true));
    assert(!arrange_sampler_configure(
        a,plan,storage,4,backend,&f));

    // Stale epoch cannot retire current voice.
    assert(!arrange_sampler_retire(a,2,f.next));
    assert(a.count==1);

    assert(send(a,6,false));

    // New project after complete drain.
    IndependentEventPlan next=plan;
    next.project_epoch=2;

    assert(arrange_sampler_configure(
        a,next,storage,4,backend,&f));

    f.next={10,500,2};
    assert(send(a,7,true));
    assert(!arrange_sampler_retire(a,1,f.next));
    assert(send(a,7,false));

    assert(a.count==0);
    assert(!send(a,999,false));

    std::puts(
        "PASS Arrange Sampler Adapter: "
        "polyphony, offsets, retirement, "
        "pointer reuse, stale Off, retry, "
        "backend rejection and project epoch"
    );

    return 0;
}
