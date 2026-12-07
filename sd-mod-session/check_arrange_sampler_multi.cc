#include "arrange_sampler_adapter.h"
#include <cassert>
#include <cstdio>

using namespace am_pattern;

struct Fixture {
    ArrangeSamplerAdapter adapter;
    IndependentEventPlan plan;
    SamplerOwnedVoice storage[16];

    unsigned layers=3;
    unsigned ons=0;
    unsigned offs=0;
    unsigned kills=0;
    unsigned rejected=0;

    std::uint64_t generation=0;
    std::uintptr_t retry_voice=0;

    bool fail_on=false;
    bool retry_kill=false;
    bool sync_retire=false;
};

static ArrangeVoiceMessage message(
    std::uint64_t id,bool on
){
    ArrangeVoiceMessage m{};
    m.voice.id=id;
    m.voice.event_index=0;
    m.offset=23;
    m.on=on;
    return m;
}

static bool note_on(
    void* context,
    const InstrumentTarget&,
    const IndependentEvent&,
    std::uint64_t id,
    unsigned offset,
    SamplerVoiceCollector collect,
    void* collector
){
    auto& f=*static_cast<Fixture*>(context);
    ++f.ons;

    assert(offset==23);

    for(unsigned i=0;i<f.layers;++i){
        SamplerVoiceToken token{};
        token.owner=100;
        token.voice=id*100+i+1;
        token.generation=++f.generation;

        if(!collect(collector,token)){
            ++f.rejected;

            // Mock backend discards the uncollected voice.
            return false;
        }
    }

    return !f.fail_on;
}

static SamplerOffResult note_off(
    void* context,
    const SamplerVoiceToken& token,
    unsigned offset
){
    auto& f=*static_cast<Fixture*>(context);
    ++f.offs;

    assert(offset==23);

    if(token.voice==f.retry_voice)
        return SamplerOffResult::Retry;

    if(f.sync_retire){
        assert(arrange_sampler_retire(
            f.adapter,1,token
        ));
    }

    return SamplerOffResult::Releasing;
}

static SamplerOffResult kill_voice(
    void* context,
    const SamplerVoiceToken& token,
    unsigned offset
){
    auto& f=*static_cast<Fixture*>(context);
    ++f.kills;

    assert(offset==0);

    if(f.retry_kill)
        return SamplerOffResult::Retry;

    assert(arrange_sampler_retire(
        f.adapter,1,token
    ));

    return SamplerOffResult::Accepted;
}

static bool send(
    Fixture& f,std::uint64_t id,bool on
){
    return arrange_sampler_sink(
        &f.adapter,message(id,on)
    );
}

static void configure(
    Fixture& f,std::size_t capacity
){
    SamplerMultiBackend backend{};
    backend.on=note_on;
    backend.off=note_off;
    backend.kill=kill_voice;

    assert(arrange_sampler_configure_multi(
        f.adapter,f.plan,f.storage,
        capacity,backend,&f
    ));
}

int main(){
    Fixture f;

    f.plan.project_epoch=1;
    f.plan.targets.resize(1);
    f.plan.events.resize(1);
    f.plan.events[0].note.target=0;

    configure(f,16);

    // One musical note owns three native voices.
    assert(send(f,1,true));
    assert(f.adapter.count==3);

    for(unsigned i=0;i<3;++i)
        assert(f.storage[i].id==1);

    puts("PASS multiple native voices per musical note");

    // Another note overlaps the first.
    assert(send(f,2,true));
    assert(f.adapter.count==6);

    assert(send(f,1,false));
    assert(f.adapter.count==6);
    assert(f.offs==3);

    unsigned releasing=0;

    for(unsigned i=0;i<6;++i){
        if(f.storage[i].releasing){
            assert(f.storage[i].id==1);
            ++releasing;
        }
    }

    assert(releasing==3);

    puts("PASS Release preserves ownership");

    assert(send(f,1,false));
    assert(f.offs==3);

    puts("PASS repeated Off does not restart Release");

    // Natural completion removes only the exact token.
    SamplerVoiceToken retired=f.storage[0].token;

    assert(arrange_sampler_retire(
        f.adapter,1,retired
    ));

    assert(f.adapter.count==5);

    assert(!arrange_sampler_retire(
        f.adapter,1,retired
    ));

    puts("PASS individual natural retirement");

    // Forced Stop must also finish Release tails.
    assert(arrange_sampler_flush(f.adapter,0));
    assert(f.adapter.count==0);
    assert(f.kills==5);

    puts("PASS forced Stop drains active and releasing voices");

    // Accepted event without native voices.
    f.layers=0;
    assert(send(f,3,true));
    assert(f.adapter.count==0);
    assert(send(f,3,false));

    puts("PASS accepted zero-voice event");

    // Partial failure retains already collected voices.
    f.layers=2;
    f.fail_on=true;

    assert(!send(f,4,true));
    assert(f.adapter.faulted);
    assert(f.adapter.count==2);

    unsigned before=f.ons;

    assert(!send(f,5,true));
    assert(f.ons==before);

    assert(arrange_sampler_flush(f.adapter,0));
    assert(!f.adapter.faulted);
    assert(f.adapter.count==0);

    f.fail_on=false;

    puts("PASS partial On failure retains owned voices");

    // Overflow: backend must discard rejected voice.
    configure(f,2);
    f.layers=3;

    assert(!send(f,5,true));
    assert(f.adapter.count==2);
    assert(f.adapter.faulted);
    assert(f.rejected==1);

    assert(arrange_sampler_flush(f.adapter,0));
    assert(f.adapter.count==0);

    puts("PASS capacity overflow and recovery");

    // Partial Note Off must not restart accepted releases.
    configure(f,16);
    f.layers=3;

    assert(send(f,6,true));

    f.retry_voice=602;
    before=f.offs;

    assert(!send(f,6,false));
    assert(f.offs==before+2);
    assert(f.adapter.count==3);
    assert(f.storage[0].releasing);

    f.retry_voice=0;
    before=f.offs;

    assert(send(f,6,false));
    assert(f.offs==before+2);

    for(unsigned i=0;i<3;++i)
        assert(f.storage[i].releasing);

    puts("PASS partial Off retry without duplicate Release");

    // Failed forced Stop preserves ownership for retry.
    f.retry_kill=true;

    assert(!arrange_sampler_flush(f.adapter,0));
    assert(f.adapter.count==3);

    f.retry_kill=false;

    assert(arrange_sampler_flush(f.adapter,0));
    assert(f.adapter.count==0);

    puts("PASS forced Stop retry");

    // Native Off can synchronously retire its own voice.
    f.sync_retire=true;

    assert(send(f,7,true));
    assert(send(f,8,true));
    assert(f.adapter.count==6);

    assert(send(f,7,false));
    assert(f.adapter.count==3);

    for(unsigned i=0;i<3;++i)
        assert(f.storage[i].id==8);

    assert(arrange_sampler_flush(f.adapter,0));
    assert(f.adapter.count==0);

    puts("PASS synchronous retirement preserves other notes");

    puts("PASS Arrange Sampler Multi-Voice Lifecycle");

    return 0;
}
