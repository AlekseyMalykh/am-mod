#include "src/arrange_event_scheduler.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace am_pattern;

struct Hit {
    std::uint64_t frame;
    std::uint64_t lap;
    std::size_t event;

    bool operator==(const Hit& b)const{
        return frame==b.frame &&
               lap==b.lap &&
               event==b.event;
    }
};

struct Capture {
    std::uint64_t base=0;
    std::vector<Hit> hits;
};

static bool receive(
    void* user,const ScheduledOn& event
){
    auto& c=*static_cast<Capture*>(user);

    c.hits.push_back({
        c.base+event.offset,
        event.lap,
        event.event_index
    });

    return true;
}

static std::vector<Hit> play(
    const IndependentEventPlan& plan,
    const am_arrange_timeline_plan& timeline,
    int64_t start,
    unsigned block,
    std::uint64_t total
){
    am_arrange_timeline_transport t{};
    am_arrange_timeline_span span{};

    assert(am_arrange_timeline_start(
        &t,&timeline,start));

    Capture capture;

    while(t.frames<total){
        auto remaining=total-t.frames;
        unsigned n=remaining<block
            ? unsigned(remaining):block;

        assert(am_arrange_timeline_advance(
            &t,timeline.epoch,
            timeline.rate,n,&span));

        capture.base=span.frame;

        assert(schedule_arrange_onsets(
            plan,t,span,receive,&capture));
    }

    return capture.hits;
}

int main(){
    const am_arrange_tempo_point points[]={
        {0,120,AM_TEMPO_STEP},
        {1920,90,AM_TEMPO_LINEAR},
        {3840,180,AM_TEMPO_STEP},
        {7680,100,AM_TEMPO_STEP}
    };

    am_arrange_tempo_segment storage[4];
    am_arrange_tempo_prepared tempo{};

    assert(am_arrange_tempo_prepare(
        points,4,storage,4,&tempo));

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

    /*
     * Two simultaneous independent notes at tick zero.
     * Additional events cover fractional sample positions,
     * tempo boundaries and the end of a five-beat loop.
     */
    const int64_t ticks[]={
        0,0,1,479,960,1920,3839,3840,4799,
        4800,8639,8640,9599
    };

    for(unsigned i=0;
        i<sizeof(ticks)/sizeof(ticks[0]);++i){

        ScheduledNote n{};

        n.track=i==1?2:1;
        n.clip=i==1?11:10;
        n.pattern=20;
        n.event=100+i;
        n.target=0;

        n.native.time=ticks[i];
        n.native.type=3;

        float velocity=.8f;
        int64_t duration=480;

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
    timeline.to=4800;
    timeline.rate=44100;
    timeline.looping=1;
    timeline.tempo=tempo;

    auto a=play(plan,timeline,0,128,1000000);
    auto b=play(plan,timeline,0,63,1000000);
    auto c=play(plan,timeline,0,256,1000000);

    assert(!a.empty());
    assert(a==b);
    assert(a==c);

    assert(a[0].frame==0);
    assert(a[1].frame==0);
    assert(a[0].event!=a[1].event);

    for(std::size_t i=0;i<a.size();++i){
        assert(a[i].event<9);

        if(i){
            assert(a[i].frame>=a[i-1].frame);
            assert(!(a[i]==a[i-1]));
        }
    }

    /*
     * Nine-beat loop, Continue from inside.
     */
    timeline.to=8640;

    auto d=play(plan,timeline,1920,128,500000);
    auto e=play(plan,timeline,1920,129,500000);

    assert(!d.empty());
    assert(d==e);

    assert(d.front().frame==0);
    assert(d.front().event==5);

    for(const auto& hit:d)
        assert(hit.event<11);

    /*
     * Multiple wraps within one audio callback.
     */
    timeline.to=1;

    auto f=play(plan,timeline,0,128,8192);
    auto g=play(plan,timeline,0,63,8192);


    if(f!=g){
        std::fprintf(stderr,
            "SHORT_LOOP_MISMATCH size128=%zu size63=%zu\n",
            f.size(),g.size());

        std::size_t common=
            f.size()<g.size()?f.size():g.size();

        std::size_t first=0;

        while(first<common && f[first]==g[first])
            ++first;

        std::fprintf(stderr,
            "FIRST_MISMATCH index=%zu\n",first);

        std::size_t begin=first>4?first-4:0;

        for(std::size_t i=begin;i<first+8;++i){
            if(i<f.size())
                std::fprintf(stderr,
                    "BLOCK128 index=%zu frame=%llu lap=%llu event=%zu\n",
                    i,
                    (unsigned long long)f[i].frame,
                    (unsigned long long)f[i].lap,
                    f[i].event);

            if(i<g.size())
                std::fprintf(stderr,
                    "BLOCK63  index=%zu frame=%llu lap=%llu event=%zu\n",
                    i,
                    (unsigned long long)g[i].frame,
                    (unsigned long long)g[i].lap,
                    g[i].event);
        }
    }

    assert(f==g);

    assert(f.size()>100);

    /* Independent integer timing oracle:
     * one tick at 120 BPM / 44100 Hz = 735/32 frames.
     */
    for(const auto& hit:f){
        const std::uint64_t expected=
            (hit.lap*735+31)/32;

        assert(hit.frame==expected);
    }

    /* Both simultaneous events must survive every lap. */
    const std::uint64_t expected_laps=
        ((8192-1)*32)/735+1;

    assert(f.size()==expected_laps*2);

    for(std::size_t i=0;i<f.size();++i){
        assert(f[i].lap==i/2);
        assert(f[i].event==i%2);
    }

    puts("PASS short-loop absolute frame oracle");

    printf(
        "PASS scheduler: 5-beat=%zu, "
        "9-beat=%zu, short-loop=%zu onsets\n",
        a.size(),d.size(),f.size());

    return 0;
}
