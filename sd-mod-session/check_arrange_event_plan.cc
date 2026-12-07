#include "src/arrange_event_plan.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace am_pattern;

static ScheduledNote note(
    Id track,Id clip,Id event,
    std::int64_t tick,
    std::int64_t gate,
    unsigned target
){
    ScheduledNote n{};

    n.track=track;
    n.clip=clip;
    n.pattern=20;
    n.event=event;
    n.target=target;

    n.native.time=tick;
    n.native.type=3;

    float velocity=.75f;

    std::memcpy(n.native.data,&velocity,4);
    std::memcpy(n.native.data+24,&gate,8);

    n.native.data[32]=60;
    n.native.data[34]=73;
    n.native.data[36]=3;

    return n;
}

int main(){
    const am_arrange_tempo_point points[]={
        {0,120,AM_TEMPO_STEP},
        {3840,90,AM_TEMPO_STEP},
        {6720,180,AM_TEMPO_STEP}
    };

    am_arrange_tempo_segment storage[3];
    am_arrange_tempo_prepared tempo{};

    assert(am_arrange_tempo_prepare(
        points,3,storage,3,&tempo));

    PreparedArrangement p{};

    p.project_epoch=7;
    p.arrangement_revision=11;
    p.library_revision=13;
    p.length=9600;

    InstrumentTarget pads{};
    pads.program_key="TestProgram";
    pads.pad=4;
    pads.source_note=60;

    InstrumentTarget synth{};
    synth.synth_track=77;
    synth.source_note=60;

    p.targets.push_back(pads);
    p.targets.push_back(synth);

    p.notes.push_back(note(1,10,100,0,480,0));
    p.notes.push_back(note(2,11,101,0,960,1));
    p.notes.push_back(note(1,10,102,3840,960,0));
    p.notes.push_back(note(2,12,103,6720,480,1));
    p.notes.push_back(note(1,13,104,9500,960,0));

    IndependentEventPlan result;

    assert(prepare_independent_events(
        p,tempo,19,result));

    assert(result.events.size()==5);
    assert(result.targets.size()==2);
    assert(result.matches(p,19));
    assert(!result.matches(p,20));

    assert(result.targets[1].synth_track==77);

    assert(result.events[0].note.track==1);
    assert(result.events[1].note.track==2);

    assert(result.events[0].note.native.data[34]==73);
    assert(result.events[0].note.native.data[36]==3);

    assert(std::fabs(
        result.events[2].onset_seconds-2)<1e-8L);

    assert(std::fabs(
        result.events[3].onset_seconds-4)<1e-8L);

    /* Preserve gates crossing the end of the song. */
    assert(result.events[4].end_tick==10460);

    assert(independent_event_lower_bound(result,0)==0);
    assert(independent_event_lower_bound(result,1)==2);
    assert(independent_event_lower_bound(result,3840)==2);
    assert(independent_event_lower_bound(result,3841)==3);
    assert(independent_event_lower_bound(result,9600)==5);

    /* Invalid replacement must preserve published output. */
    p.notes[0].target=999;

    assert(!prepare_independent_events(
        p,tempo,20,result));

    assert(result.events.size()==5);
    assert(result.timeline_revision==19);

    puts("PASS independent event plan");
    return 0;
}
