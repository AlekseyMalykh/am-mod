#include "src/arrange_executor.h"
#include <cassert>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>
#include <vector>

using namespace am_pattern;

struct Hit {
    std::uint64_t frame,id;
    bool on;

    bool operator==(const Hit& b)const{
        return frame==b.frame &&
               id==b.id && on==b.on;
    }
};

struct Capture {
    std::uint64_t base=0;
    std::vector<Hit> hits;
    std::set<std::uint64_t> active;
    std::size_t peak=0;
    bool reject_off=false;
};


static bool backend_on(
    void* user,
    const InstrumentTarget&,
    const IndependentEvent&,
    std::uint64_t id,
    unsigned offset,
    SamplerVoiceCollector collect,
    void* collector
){
    auto& c=*static_cast<Capture*>(user);

    SamplerVoiceToken token{};
    token.owner=1;
    token.voice=id;
    token.generation=id;

    if(!collect(collector,token))
        return false;

    assert(c.active.insert(id).second);

    if(c.active.size()>c.peak)
        c.peak=c.active.size();

    c.hits.push_back({
        c.base+offset,id,true
    });

    return true;
}

static SamplerOffResult backend_off(
    void* user,
    const SamplerVoiceToken& token,
    unsigned offset
){
    auto& c=*static_cast<Capture*>(user);

    if(c.reject_off)
        return SamplerOffResult::Retry;

    assert(c.active.erase(token.generation)==1);

    c.hits.push_back({
        c.base+offset,token.generation,false
    });

    return SamplerOffResult::Retired;
}

static std::vector<Hit> play(
    const IndependentEventPlan& plan,
    const am_arrange_timeline_plan& timeline,
    unsigned block,
    std::uint64_t seed=0,
    bool full=true
){
    ArrangeExecutor executor;
    ArrangeVoice voices[64];
    ArrangePendingOn pending[256];
    SamplerOwnedVoice sampler[64];

    ArrangeExecutorStorage storage;
    storage.voices=voices;
    storage.voice_capacity=64;
    storage.pending=pending;
    storage.pending_capacity=256;
    storage.sampler=sampler;
    storage.sampler_capacity=64;

    Capture capture;

    SamplerMultiBackend backend{};
    backend.on=backend_on;
    backend.off=backend_off;
    backend.kill=backend_off;

    assert(arrange_executor_start(
        executor,timeline,plan,storage,
        backend,&capture,0,seed
    ));

    assert(executor.state==
           ArrangeExecutorState::Running);

    const std::uint64_t total=8192;

    while(executor.timeline.frames<total){
        auto remaining=
            total-executor.timeline.frames;

        unsigned n=remaining<block
            ? unsigned(remaining):block;

        capture.base=executor.timeline.frames;

        am_arrange_timeline_span span{};

        assert(arrange_executor_process(
            executor,timeline.epoch,
            timeline.rate,n,span
        ));

        assert(span.frame==capture.base);
        assert(span.frames==n);
    }

    if(full)assert(capture.peak>=4);

    assert(executor.scheduler.count==
           capture.active.size());

    assert(executor.sampler.count==
           capture.active.size());

    capture.base=total;

    // Forced Stop must retain ownership on Retry.
    capture.reject_off=true;

    if(!capture.active.empty()){
        assert(!arrange_executor_stop(executor));
        assert(executor.state==
               ArrangeExecutorState::Draining);
        assert(!capture.active.empty());
    }

    capture.reject_off=false;

    assert(arrange_executor_stop(executor));

    assert(executor.state==
           ArrangeExecutorState::Idle);

    assert(executor.scheduler.count==0);
    assert(executor.scheduler.pending_count==0);
    assert(executor.sampler.count==0);
    assert(capture.active.empty());

    for(std::size_t i=1;i<capture.hits.size();++i)
        assert(capture.hits[i].frame>=
               capture.hits[i-1].frame);

    // Independent ordering of simultaneous Stop events
    // must not affect comparison across block sizes.
    std::sort(
        capture.hits.begin(),
        capture.hits.end(),
        [](const Hit& a,const Hit& b){
            if(a.frame!=b.frame)
                return a.frame<b.frame;
            if(a.id!=b.id)
                return a.id<b.id;
            return a.on<b.on;
        }
    );

    return capture.hits;
}


int main(){
    const am_arrange_tempo_point points[]={
        {0,120,AM_TEMPO_STEP}
    };

    am_arrange_tempo_segment storage[1];
    am_arrange_tempo_prepared tempo{};

    assert(am_arrange_tempo_prepare(
        points,1,storage,1,&tempo));

    PreparedArrangement p{};

    p.project_epoch=7;
    p.arrangement_revision=1;
    p.library_revision=1;
    p.length=9600;

    InstrumentTarget target{};
    target.program_key="TestProgram";
    target.pad=4;
    target.source_note=60;

    p.targets.push_back(target);

    /* Two simultaneous blocks using the same pad. */
    for(unsigned i=0;i<2;++i){
        ScheduledNote n{};

        n.track=i+1;
        n.clip=i+10;
        n.pattern=20;
        n.event=100+i;
        n.target=0;

        n.native.time=0;
        n.native.type=3;

        float velocity=.8f;
        int64_t duration=2;

        std::memcpy(n.native.data,&velocity,4);
        std::memcpy(n.native.data+24,&duration,8);

        n.native.data[32]=60;
        n.native.data[34]=100;

        p.notes.push_back(n);
    }

    IndependentEventPlan plan;

    assert(prepare_independent_events(
        p,tempo,1,plan));

    am_arrange_timeline_plan timeline{};

    timeline.epoch=7;
    timeline.from=0;
    timeline.to=1;
    timeline.rate=44100;
    timeline.looping=1;
    timeline.tempo=tempo;

    auto a=play(plan,timeline,128);
    auto b=play(plan,timeline,63);
    auto c=play(plan,timeline,256);

    assert(a==b);
    assert(a==c);
    assert(a.size()==1428);

    for(const auto& hit:a){
        const auto lap=(hit.id-1)/2;

        std::uint64_t expected;

        if(hit.on)
            expected=(lap*735+31)/32;
        else{
            expected=((lap+2)*735+31)/32;
            if(expected>=8192)expected=8192;
        }

        assert(hit.frame==expected);
    }

    printf(
        "PASS integrated executor: %zu balanced commands\n",
        a.size());

    puts("PASS executor gates and forced Stop retry");


    /* Probability 50%, identical seed and
     * different audio callback sizes.
     */
    for(auto& n:p.notes)
        n.native.data[34]=50;

    assert(prepare_independent_events(
        p,tempo,2,plan));

    auto prob_a=play(plan,timeline,128,123456,false);
    auto prob_b=play(plan,timeline,63,123456,false);
    auto prob_c=play(plan,timeline,256,123456,false);
    auto prob_d=play(plan,timeline,128,987654,false);

    assert(prob_a==prob_b);
    assert(prob_a==prob_c);
    assert(prob_a!=prob_d);

    assert(prob_a.size()>400);
    assert(prob_a.size()<1000);

    printf(
        "PASS integrated probability: %zu balanced commands\n",
        prob_a.size());

    /* Probability zero must produce no voices. */
    for(auto& n:p.notes)
        n.native.data[34]=0;

    assert(prepare_independent_events(
        p,tempo,3,plan));

    auto silent=play(plan,timeline,128,123456,false);

    assert(silent.empty());

    puts("PASS probability zero and buffer invariance");


    /* Four ratchets, gate longer than loop. */
    for(auto& n:p.notes){
        int64_t duration=4;

        std::memcpy(
            n.native.data+24,&duration,8);

        n.native.data[34]=100;
        n.native.data[36]=3;
    }

    assert(prepare_independent_events(
        p,tempo,4,plan));

    auto r1=play(plan,timeline,128,0,false);
    auto r2=play(plan,timeline,63,0,false);
    auto r3=play(plan,timeline,256,0,false);

    assert(!r1.empty());
    assert(r1==r2);
    assert(r1==r3);

    const std::uint64_t laps=
        ((8192-1)*32)/735+1;

    const std::uint64_t expected_on=
        2*(laps*4-6);

    std::uint64_t ons=0,offs=0;

    for(const auto& hit:r1){
        if(hit.on)++ons;
        else ++offs;
    }

    assert(ons==expected_on);
    assert(offs==ons);

    printf(
        "PASS Ratchet loop scheduling: "
        "%llu on, %llu off\n",
        (unsigned long long)ons,
        (unsigned long long)offs);

    /* Probability applies to the complete group. */
    for(auto& n:p.notes)
        n.native.data[34]=0;

    assert(prepare_independent_events(
        p,tempo,5,plan));

    assert(play(
        plan,timeline,128,0,false).empty());

    puts("PASS Ratchet probability and Stop cancellation");

    return 0;
}
