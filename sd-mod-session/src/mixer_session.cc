#include "mixer_route_native.h"
#pragma weak mixer_live_native_budget
#include "mixer_session.h"
#include "mixer_archive.h"
extern "C" int input_fx_monitor(unsigned,struct mixer_fx_monitor*) __attribute__((weak));
#include <cstdint>
extern "C" uintptr_t mixer_live_native_image(void);
#include <atomic>
#include <algorithm>
#include <mutex>
#include <new>
#include <ctime>
#include <cstdio>
struct mixer_session {
    std::mutex mutex;
    mixer_live*live=nullptr;
    mixer_control*control=nullptr;
    mixer_project confirmed{},command{},inflight{};
    uint64_t revision=0,expected=0,target=0,epoch=0,part=0,rejected=0;
    const char *error=nullptr;
    int(*healthy)(void*)=nullptr;void *health_user=nullptr;
    bool queued=false,published=false;
    std::atomic<bool> flush{false};
    std::atomic<int> status{0};
    uint64_t last_complete_ms=0; /* UI tick only */
};
static int submit(void*user,const mixer_project*model,uint64_t expected,uint64_t*revision)
{
    auto*s=static_cast<mixer_session*>(user);std::lock_guard<std::mutex>lock(s->mutex);
    if(s->status.load(std::memory_order_acquire)<0||s->queued||s->published||expected!=s->revision||expected==UINT64_MAX)return 0;
    s->command=*model;s->expected=expected;s->queued=true;*revision=expected+1;return 1;
}
extern "C" mixer_session*mixer_session_create(uint64_t epoch,uint64_t part,double rate,unsigned capacity,
    void*engine,void*program,const mixer_live_ops*ops,const fx_backend*backend)
{
    auto*s=new(std::nothrow)mixer_session;if(!s)return nullptr;
    unsigned mode=0;
    if(!epoch||!mixer_archive_snapshot(&s->confirmed,&s->revision,&mode)||mode==MIXER_ARCHIVE_OPAQUE){delete s;return nullptr;}
    s->epoch=epoch;s->part=part;enum mixer_bus_result error;
    s->live=mixer_live_prepare(&s->confirmed,part,rate,capacity,epoch,engine,program,ops,backend,&error);
    mixer_control_ops control_ops{s,submit};s->control=mixer_control_create(&control_ops,rate);
    if(!s->live||!s->control){mixer_session_destroy(s);return nullptr;}
    mixer_control_confirm(s->control,&s->confirmed,s->revision,epoch);return s;
}
extern "C" mixer_control*mixer_session_control(mixer_session*s){return s?s->control:nullptr;}
extern "C" void mixer_session_health(mixer_session*s,int(*healthy)(void*),void*user)
{if(s){s->healthy=healthy;s->health_user=user;}}
extern "C" void mixer_session_flush_fx(mixer_session*s){if(s)s->flush.store(true,std::memory_order_release);}
extern "C" mixer_live*mixer_session_live(mixer_session*s){return s?s->live:nullptr;}
extern "C" int mixer_session_status(const mixer_session*s){return s?s->status.load(std::memory_order_acquire):-2;}
extern "C" void mixer_session_owner_tick(mixer_session*s)
{
    if(!s||s->status.load(std::memory_order_acquire)<0)return;
    mixer_live_collect(s->live);
    mixer_project current;uint64_t revision;unsigned mode;
    if(!mixer_archive_snapshot(&current,&revision,&mode))return;
    std::lock_guard<std::mutex>lock(s->mutex);
    if(revision!=s->revision||mode==MIXER_ARCHIVE_OPAQUE){s->status.store(-1,std::memory_order_release);return;}
    if(s->published&&mixer_live_applied_revision(s->live)>=s->target){
        if(s->healthy&&!s->healthy(s->health_user)){s->status.store(-2,std::memory_order_release);return;}
        if(mixer_archive_replace(&s->inflight,s->expected)!=MIXER_EDIT_OK){s->status.store(-1,std::memory_order_release);return;}
        s->confirmed=s->inflight;s->revision=s->target;s->published=false;
    }
    if(s->flush.load(std::memory_order_acquire)&&!s->queued&&!s->published){
        /* Double Stop: restart every FX program (feedback loops, tails) from silence. */
        enum mixer_bus_result r=mixer_live_flush_fx(s->live,&s->confirmed,s->part);
        if(r!=MIXER_BUS_STATE)s->flush.store(false,std::memory_order_release);
    }
    if(!s->queued||s->published)return;
    if(s->expected!=s->revision){s->status.store(-1,std::memory_order_release);return;}
    enum mixer_bus_result result=mixer_live_publish(s->live,&s->command,s->part,s->expected+1);
    if(result==MIXER_BUS_STATE)return;
    if(result!=MIXER_BUS_OK){
        s->rejected=s->expected+1;s->queued=false;
        s->error=result==MIXER_BUS_FX_ERROR?"FX unavailable":result==MIXER_BUS_RESOURCE?"FX resources unavailable":"Update rejected";
        return;
    }
    s->inflight=s->command;s->target=s->expected+1;s->published=true;s->queued=false;
}
extern "C" void mixer_session_ui_tick(mixer_session*s)
{
    if(!s)return;
    if(s->status.load(std::memory_order_acquire)<0){mixer_control_close(s->control);return;}
    {   /* Diagnostic: why live taps stay empty (every 3 s while counters move). */
        static uint64_t last_ms,last_calls=~0ull;static unsigned lines;
        timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);uint64_t ms=static_cast<uint64_t>(t.tv_sec)*1000+t.tv_nsec/1000000;
        if(ms-last_ms>=3000&&lines<80){last_ms=ms;uint64_t d[7];mixer_live_diag(d);
            if(d[2]!=last_calls){last_calls=d[2];++lines;
                std::fprintf(stderr,"MIXER_LIVE engine=%llu engine_matched=%llu program=%llu scoped=%llu matched=%llu other_thread=%llu other_program=%llu target=%08x route=%08x reject=%u\n",
                    (unsigned long long)d[0],(unsigned long long)d[1],(unsigned long long)d[2],(unsigned long long)d[3],
                    (unsigned long long)d[4],(unsigned long long)d[5],(unsigned long long)d[6],
                    mixer_route_last_target(),mixer_route_last_native_route(),mixer_route_last_reject());
                static unsigned object_lines;
                if(object_lines<6){++object_lines;uintptr_t o[5];mixer_live_diag_objects(s->live,o);uintptr_t img=mixer_live_native_image();
                    auto vt=[&](uintptr_t p)->unsigned long{return p?static_cast<unsigned long>(*reinterpret_cast<uintptr_t*>(p)-img):0;};
                    std::fprintf(stderr,"MIXER_LIVE_OBJECTS bound=%lx vptr=%lx\n",(unsigned long)o[0],vt(o[0]));
                    for(unsigned i=1;i<5;++i)if(o[i])std::fprintf(stderr,"MIXER_LIVE_OBJECTS seen%u=%lx delta=%lld vptr=%lx\n",i,
                        (unsigned long)o[i],(long long)(o[i]-o[0]),vt(o[i]));}}}
    }
    {   /* Arrange PCM clock lock (off the audio thread; every 3 s while it updates). */
        static uint64_t clock_ms;static double clock_updates=-1;static unsigned clock_lines;
        timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);uint64_t ms=static_cast<uint64_t>(t.tv_sec)*1000+t.tv_nsec/1000000;
        if(ms-clock_ms>=3000&&clock_lines<200){clock_ms=ms;double d[6];mixer_live_arrange_clock_diag(d);
            if(d[1]!=clock_updates&&(d[0]||d[1])){clock_updates=d[1];++clock_lines;
                std::fprintf(stderr,"ARRANGE_PCM_CLOCK anchors=%.0f updates=%.0f native_ratio=%.6f error_samples=%.2f bpm=%.4f rate=%.1f\n",d[0],d[1],d[2],d[3],d[4],d[5]);}}
    }
    {   /* UI-only log. RT publishes numbers, never formats or writes logs. */
        static uint64_t last_ms,last_blocks,last_ns,last_late;static unsigned lines;
        timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);uint64_t ms=(uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;
        if(mixer_live_native_budget&&ms-last_ms>=3000&&lines<200){last_ms=ms;uint64_t d[8];mixer_live_native_budget(d);
            if(d[0]>last_blocks){++lines;double mean=(double)(d[1]-last_ns)/(double)(d[0]-last_blocks)/1000.;
                std::fprintf(stderr,"AUDIO_RENDER_PERF blocks=%llu mean_us=%.2f max_us=%.2f last_budget_us=%.2f late_delta=%llu late_total=%llu worst_load_pct=%.1f frames=%llu invalid=%llu\n",(unsigned long long)d[0],mean,d[2]/1000.,d[4]/1000.,(unsigned long long)(d[3]-last_late),(unsigned long long)d[3],d[5]/10.,(unsigned long long)d[6],(unsigned long long)d[7]);
                last_blocks=d[0];last_ns=d[1];last_late=d[3];}
        }
    }
    mixer_meter_snapshot meter;
    if(mixer_live_take_meter(s->live,&meter)){
        timespec time{};clock_gettime(CLOCK_MONOTONIC,&time);
        uint64_t now=static_cast<uint64_t>(time.tv_sec)*1000+time.tv_nsec/1000000;
        {static uint64_t peak_epoch,peak_ms;static float master_peak;static unsigned clip_mask,lines;
         if(peak_epoch!=meter.epoch){peak_epoch=meter.epoch;peak_ms=now;master_peak=0;clip_mask=0;}
         clip_mask|=meter.clip_mask;master_peak=std::max(master_peak,std::max(meter.peak[MIXER_METER_MASTER][0],meter.peak[MIXER_METER_MASTER][1]));
         if(now-peak_ms>=3000&&lines<200){++lines;std::fprintf(stderr,"AUDIO_OUTPUT_PEAK epoch=%llu master_peak=%.6f clip_buses=0x%03x\n",(unsigned long long)meter.epoch,master_peak,clip_mask);peak_ms=now;master_peak=0;clip_mask=0;}
        }
        mixer_control_meter(s->control,&meter,now);
        bool complete=meter.valid_mask==0x3ff;
        /* Device: during playback some snapshots miss the Track taps (a block
         * stayed native), which closed the open Mixer mid-song. Become ready on
         * one complete snapshot; lose readiness only after 2 s with none. */
        if(complete)s->last_complete_ms=now;
        bool ready=complete||(s->last_complete_ms&&now-s->last_complete_ms<2000);
        {   /* Lab diagnostic: which of the 10 bus meters (A-H, Direct, Master) are valid. */
            static uint32_t last=~0u;static unsigned lines;
            if(meter.valid_mask!=last&&lines<60){++lines;last=meter.valid_mask;
                std::fprintf(stderr,"MIXER_METERS valid=0x%03x fault=0x%03x ready=%d reject=%u recover=%u native_route=%08x\n",meter.valid_mask,meter.fault_mask,ready?1:0,
                    mixer_route_last_reject(),mixer_route_last_recover(),mixer_route_last_native_route());}
        }
        int expected=ready?0:1;
        s->status.compare_exchange_strong(expected,ready?1:0,std::memory_order_acq_rel);
        if(!ready)mixer_control_close(s->control);
    }
    mixer_project model;uint64_t revision,rejected;const char *error;
    {std::lock_guard<std::mutex>lock(s->mutex);model=s->confirmed;revision=s->revision;rejected=s->rejected;error=s->error;s->rejected=0;}
    if(rejected)mixer_control_reject(s->control,rejected,error);
    mixer_control_confirm(s->control,&model,revision,s->epoch);mixer_control_tick(s->control);
    mixer_view_state view{};
    mixer_control_view(s->control,0,&view);
    unsigned channel=mixer_control_active(s->control)&&view.page==MIXER_KNOB_FX&&view.fx_parameters?
        (view.master==2?9:view.master?8:view.primary):9;
#ifdef MPC_MULTI_INPUT_STAGE2
    if(mixer_control_active(s->control)&&view.source_page&&view.source_tab==1&&view.fx_parameters){unsigned id=view.source_page==1?0:view.project->source_split?(view.source_page==3?3:2):1;channel=10+id;}
#endif
    mixer_fx_monitor signal;
    int input_view=view.master==2&&view.page==MIXER_KNOB_FX&&view.fx_parameters;
    int got_input=input_fx_monitor?input_fx_monitor(input_view?view.fx_slot:~0u,&signal):0;
    if(got_input||mixer_live_fx_monitor(s->live,channel,view.fx_slot,&signal)){
        timespec time{};clock_gettime(CLOCK_MONOTONIC,&time);
        mixer_control_fx_monitor(s->control,&signal,static_cast<uint64_t>(time.tv_sec)*1000+time.tv_nsec/1000000);
    }
}
extern "C" void mixer_session_destroy(mixer_session*s)
{
    if(s){mixer_control_destroy(s->control);mixer_live_destroy(s->live);delete s;}
}
