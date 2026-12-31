#ifdef MPC_PCM_CONTINUITY
#include "audio_continuity.h"
#endif
#ifdef MPC_ARRANGE_NATIVE_SAMPLER_TRIAL
#include "arrange_sampler_native.h"
#endif

#include "mixer_route_native.h"
#include "fx_slot_profile.h"
#include "developer_info.h"
#include "music_settings.h"
#pragma weak mixer_live_native_budget
extern "C" void voice_guard_late_stats(uint64_t out[2]) __attribute__((weak));
extern "C" void voice_guard_audio_wait_stats(uint64_t out[5]) __attribute__((weak));
extern "C" unsigned am_synth_sleep_mask(unsigned) __attribute__((weak));
extern "C" void am_external_audio_diag(uint64_t out[3]) __attribute__((weak));
extern "C" void mixer_live_route_diag_read(uint64_t out[6])
    __attribute__((weak));

extern "C" void usb_audio_diag_read(uint64_t out[9])
    __attribute__((weak));

extern "C" void usb_audio_alsa_diag_read(uint64_t out[11])
    __attribute__((weak));

extern "C" int mixer_live_mix_profile_read(uint64_t out[17])
    __attribute__((weak));

extern "C" int mixer_live_synth_profile_read(uint64_t out[8])
    __attribute__((weak));

extern "C" int mixer_live_profile_read(uint64_t out[9])
    __attribute__((weak));

#include "mixer_session.h"
#include "memory_guard.h"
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
    unsigned flush_sample_ticks=0;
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
    if(!epoch||!mixer_archive_snapshot(&s->confirmed,&s->revision,&mode)||mode==MIXER_ARCHIVE_OPAQUE){
        static unsigned reports;if(reports++<4)std::fprintf(stderr,"MIXER_SESSION archive_unavailable mode=%u epoch=%llu\n",mode,(unsigned long long)epoch);
        delete s;return nullptr;}
    s->epoch=epoch;s->part=part;enum mixer_bus_result error;
    s->live=mixer_live_prepare(&s->confirmed,part,rate,capacity,epoch,engine,program,ops,backend,&error);
    mixer_control_ops control_ops{s,submit};s->control=mixer_control_create(&control_ops,rate);
    if(!s->live||!s->control){
        static unsigned reports;if(reports++<4)std::fprintf(stderr,"MIXER_SESSION prepare_failed error=%d rate=%.0f capacity=%u control=%d\n",(int)error,rate,capacity,s->control!=nullptr);
        mixer_session_destroy(s);return nullptr;}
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
    if(s->flush_sample_ticks&&!--s->flush_sample_ticks)am_memory_snapshot("fx-flush-followup");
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
        if(!s->flush_sample_ticks)am_memory_snapshot("fx-flush-before");
        s->flush_sample_ticks=40;
        enum mixer_bus_result r=mixer_live_flush_fx(s->live,&s->confirmed,s->part);
        if(r==MIXER_BUS_OK)am_memory_snapshot("fx-flush-published");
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
        static uint64_t clock_ms;static double clock_updates=-1;
        timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);uint64_t ms=static_cast<uint64_t>(t.tv_sec)*1000+t.tv_nsec/1000000;
        if(music_app_trace_active()&&ms-clock_ms>=3000){clock_ms=ms;double d[6];mixer_live_arrange_clock_diag(d);
            if(d[1]!=clock_updates&&(d[0]||d[1])){clock_updates=d[1];
                std::fprintf(stderr,"ARRANGE_PCM_CLOCK anchors=%.0f updates=%.0f native_ratio=%.6f error_samples=%.2f bpm=%.4f rate=%.1f\n",d[0],d[1],d[2],d[3],d[4],d[5]);}}
    }
    {   /* UI-only log. RT publishes numbers, never formats or writes logs. */
        static uint64_t last_ms,last_blocks,last_ns,last_late;
        timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);uint64_t ms=(uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;
        if(music_app_trace_active()&&mixer_live_native_budget&&ms-last_ms>=3000){last_ms=ms;uint64_t d[8];mixer_live_native_budget(d);
            // UI owner only. Sample alongside audio diagnostics without opening Developer Info.
            static am_dev_info cores{};
            if(FILE*stats=std::fopen("/proc/stat","r")){
                am_dev_parse_cpu(&cores,stats);std::fclose(stats);
                if(cores.cpu[0].valid){
                    char line[512];int pos=std::snprintf(line,sizeof line,"CPU_LOAD mono_ms=%llu total=%.1f",(unsigned long long)ms,cores.cpu[0].percent);
                    for(unsigned i=1;i<cores.count&&pos>0&&pos<(int)sizeof line;++i)if(cores.cpu[i].valid)
                        pos+=std::snprintf(line+pos,sizeof line-pos," cpu%u=%.1f irq%u=%.1f",i-1,cores.cpu[i].percent,i-1,cores.cpu[i].irq_percent);
                    std::fprintf(stderr,"%s\n",line);
                }
            }else cores=am_dev_info{};
            if(d[0]<last_blocks||d[1]<last_ns||d[3]<last_late){last_blocks=last_ns=last_late=0;}
            if(d[0]>last_blocks){double mean=(double)(d[1]-last_ns)/(double)(d[0]-last_blocks)/1000.;
                std::fprintf(stderr,"AUDIO_DIAG_SYNC mono_ms=%llu blocks=%llu\n",(unsigned long long)ms,(unsigned long long)d[0]);
                if(am_synth_sleep_mask)std::fprintf(stderr,"AUDIO_SYNTH_SLEEP idle=0x%x frozen=0x%x\n",
                    am_synth_sleep_mask(1),am_synth_sleep_mask(2));
                if(am_external_audio_diag){uint64_t gaps[3]={0};am_external_audio_diag(gaps);std::fprintf(stderr,"AUDIO_EXTERNAL_GAPS fx_owner=%llu instrument_owner=%llu dsp_errors=%llu\n",(unsigned long long)gaps[0],(unsigned long long)gaps[1],(unsigned long long)gaps[2]);}
                if(voice_guard_late_stats){uint64_t late[2]={};voice_guard_late_stats(late);
                    std::fprintf(stderr,"AUDIO_OUTER_LATE blocks=%llu with_lock_over_100us=%llu\n",(unsigned long long)late[0],(unsigned long long)late[1]);}
                if(voice_guard_audio_wait_stats){uint64_t waits[5]={0};voice_guard_audio_wait_stats(waits);
                    std::fprintf(stderr,"AUDIO_GUARD_WAIT blocks=%llu mean_us=%.2f max_us=%.2f waits_over_100us=%llu priority_inheritance=%llu\n",(unsigned long long)waits[0],waits[0]?(double)waits[1]/waits[0]/1000.:0.,waits[2]/1000.,(unsigned long long)waits[3],(unsigned long long)waits[4]);}
                std::fprintf(stderr,"AUDIO_RENDER_PERF blocks=%llu mean_us=%.2f max_us=%.2f last_budget_us=%.2f late_delta=%llu late_total=%llu worst_load_pct=%.1f frames=%llu invalid=%llu\n",(unsigned long long)d[0],mean,d[2]/1000.,d[4]/1000.,(unsigned long long)(d[3]-last_late),(unsigned long long)d[3],d[5]/10.,(unsigned long long)d[6],(unsigned long long)d[7]);

                if(mixer_live_profile_read){
                    static uint64_t previous[9];
                    uint64_t perf[9];

                    if(mixer_live_profile_read(perf)&&
                       perf[0]>previous[0]){

                        double count=(double)(
                            perf[0]-previous[0]);

                        double mean[4];

                        for(unsigned i=0;i<4;++i)
                            mean[i]=(double)(
                                perf[i+1]-previous[i+1]
                            )/count/1000.;

                        std::fprintf(stderr,
                            "AUDIO_DSP_PROFILE blocks=%llu "
                            "shadow_us=%.2f engine_us=%.2f "
                            "usb_us=%.2f binding_us=%.2f "
                            "shadow_max_us=%.2f engine_max_us=%.2f "
                            "usb_max_us=%.2f binding_max_us=%.2f\n",
                            (unsigned long long)perf[0],
                            mean[0],mean[1],mean[2],mean[3],
                            perf[5]/1000.,perf[6]/1000.,
                            perf[7]/1000.,perf[8]/1000.);

                        for(unsigned i=0;i<9;++i)
                            previous[i]=perf[i];
                    }
                }


                if(mixer_live_synth_profile_read){
                    static uint64_t synth_previous[8];
                    uint64_t sp[8];

                    if(mixer_live_synth_profile_read(sp)&&
                       sp[0]>synth_previous[0]){

                        double count=(double)(
                            sp[0]-synth_previous[0]);

                        std::fprintf(stderr,
                            "AUDIO_SYNTH_PROFILE blocks=%llu "
                            "gen_us=%.2f fx_us=%.2f "
                            "gen_max_us=%.2f fx_max_us=%.2f "
                            "renders_delta=%llu fx_calls_delta=%llu "
                            "failures_delta=%llu failures_total=%llu\n",
                            (unsigned long long)sp[0],
                            (sp[1]-synth_previous[1])/count/1000.,
                            (sp[2]-synth_previous[2])/count/1000.,
                            sp[3]/1000.,sp[4]/1000.,
                            (unsigned long long)(sp[5]-synth_previous[5]),
                            (unsigned long long)(sp[6]-synth_previous[6]),
                            (unsigned long long)(sp[7]-synth_previous[7]),
                            (unsigned long long)sp[7]);

                        for(unsigned i=0;i<8;++i)
                            synth_previous[i]=sp[i];
                    }
                }


                if(mixer_live_mix_profile_read){
                    static uint64_t prev[17];
                    uint64_t mp[17];

                    if(mixer_live_mix_profile_read(mp)&&
                       mp[0]>prev[0]){

                        double count=(double)(mp[0]-prev[0]);
                        double mean[4];

                        for(unsigned i=0;i<4;++i)
                            mean[i]=(mp[1+i]-prev[1+i])
                                /count/1000.;

                        std::fprintf(stderr,
                            "AUDIO_MIX_PROFILE blocks=%llu "
                            "arrange_us=%.2f source_us=%.2f "
                            "track_mix_us=%.2f master_mix_us=%.2f "
                            "arrange_max_us=%.2f source_max_us=%.2f "
                            "track_max_us=%.2f master_max_us=%.2f\n",
                            (unsigned long long)mp[0],
                            mean[0],mean[1],mean[2],mean[3],
                            mp[5]/1000.,mp[6]/1000.,
                            mp[7]/1000.,mp[8]/1000.);

                        std::fprintf(stderr,
                            "AUDIO_MIX_COUNTS blocks=%llu "
                            "arrange_calls=%llu source_calls=%llu "
                            "track_calls=%llu master_calls=%llu "
                            "arrange_fail=%llu source_fail=%llu "
                            "track_fail=%llu master_fail=%llu\n",
                            (unsigned long long)mp[0],
                            (unsigned long long)(mp[9]-prev[9]),
                            (unsigned long long)(mp[10]-prev[10]),
                            (unsigned long long)(mp[11]-prev[11]),
                            (unsigned long long)(mp[12]-prev[12]),
                            (unsigned long long)(mp[13]-prev[13]),
                            (unsigned long long)(mp[14]-prev[14]),
                            (unsigned long long)(mp[15]-prev[15]),
                            (unsigned long long)(mp[16]-prev[16]));

                        for(unsigned i=0;i<17;++i)
                            prev[i]=mp[i];
                    }
                }


#ifdef MPC_AUDIO_DSP_PROFILE
                if(am_fx_profile_read){
                    static uint64_t old_fx[AM_FX_PROFILE_SLOTS][7],old_dropped;
                    for(unsigned i=0;i<AM_FX_PROFILE_SLOTS;++i){
                        uint64_t row[7];if(!am_fx_profile_read(i,row))continue;
                        uint64_t*prev=old_fx[i];
                        uint64_t calls=row[1]-prev[1];if(!calls)continue;
                        uint64_t silent=row[3]-prev[3];
                        std::fprintf(stderr,"AUDIO_FX_PROFILE blocks=%llu bus=%u slot=%u kind=%u bypass=%u id=%08x sample_calls=%llu frames=%llu silent_calls=%llu mean_us=%.2f silent_mean_us=%.2f max_us=%.2f\n",
                            (unsigned long long)d[0],(unsigned)(row[0]>>40)-1,(unsigned)((row[0]>>36)&15),(unsigned)((row[0]>>32)&AM_FX_PROFILE_KIND_MASK),(unsigned)((row[0]>>35)&1),(unsigned)row[0],
                            (unsigned long long)calls,(unsigned long long)(row[2]-prev[2]),(unsigned long long)silent,
                            (row[4]-prev[4])/(double)calls/1000.,silent?(row[5]-prev[5])/(double)silent/1000.:0.,row[6]/1000.);
                        for(unsigned j=0;j<7;++j)prev[j]=row[j];
                    }
                    if(am_fx_profile_dropped){uint64_t dropped=am_fx_profile_dropped();if(dropped!=old_dropped){
                        std::fprintf(stderr,"AUDIO_FX_PROFILE_DROPPED total=%llu\n",(unsigned long long)dropped);old_dropped=dropped;}}
                }
#endif

#ifdef MPC_ARRANGE_NATIVE_SAMPLER_TRIAL
                {
                    am_sampler_native_stats ns{};
                    am_sampler_native_read(&ns);

                    std::fprintf(stderr,
                        "ARRANGE_NATIVE_SAMPLER blocks=%llu "
                        "init=%llu register=%llu retire=%llu "
                        "invalid=%llu threads=%llu "
                        "live_thread=%llu thread_changes=%llu "
                        "live_init=%llu live_register=%llu live_retire=%llu "
                        "offline_init=%llu offline_register=%llu offline_retire=%llu "
                        "other_init=%llu other_register=%llu other_retire=%llu\n",
                        (unsigned long long)ns.live_blocks,
                        (unsigned long long)ns.initialized,
                        (unsigned long long)ns.registered,
                        (unsigned long long)ns.retired,
                        (unsigned long long)ns.invalid,
                        (unsigned long long)ns.threads_seen,
                        (unsigned long long)ns.live_thread,
                        (unsigned long long)ns.live_thread_changes,
                        (unsigned long long)ns.live_init,
                        (unsigned long long)ns.live_register,
                        (unsigned long long)ns.live_retire,
                        (unsigned long long)ns.offline_init,
                        (unsigned long long)ns.offline_register,
                        (unsigned long long)ns.offline_retire,
                        (unsigned long long)ns.other_init,
                        (unsigned long long)ns.other_register,
                        (unsigned long long)ns.other_retire);
                }
#endif

#ifdef MPC_PCM_CONTINUITY
                {
                    static uint64_t previous[AM_PCM_POINTS][AM_PCM_STATS];
                    for(unsigned point=0;point<AM_PCM_POINTS;++point){
                        uint64_t row[AM_PCM_STATS];if(!am_pcm_continuity_read(point,row))continue;
                        auto*p=previous[point];
                        std::fprintf(stderr,"AUDIO_PCM_CONTINUITY mono_ms=%llu point=%u blocks=%llu frames=%llu zero_frames=%llu zero_blocks=%llu max_zero_run=%llu current_zero_run=%llu nonfinite=%llu invalid=%llu quiet24_frames=%llu quiet24_blocks=%llu max_quiet24_run=%llu current_quiet24_run=%llu\n",
                            (unsigned long long)ms,point,(unsigned long long)(row[0]-p[0]),(unsigned long long)(row[1]-p[1]),
                            (unsigned long long)(row[2]-p[2]),(unsigned long long)(row[3]-p[3]),(unsigned long long)row[4],
                            (unsigned long long)row[5],(unsigned long long)(row[6]-p[6]),(unsigned long long)(row[7]-p[7]),(unsigned long long)(row[8]-p[8]),(unsigned long long)(row[9]-p[9]),(unsigned long long)row[10],(unsigned long long)row[11]);
                        for(unsigned i=0;i<AM_PCM_STATS;++i)p[i]=row[i];
                    }
                    uint64_t phase[AM_PCM_PHASES*3];am_pcm_continuity_phase_read(phase);
                    static uint64_t prior_phase[AM_PCM_PHASES*3];
                    for(unsigned k=0;k<AM_PCM_PHASES;++k){auto*p=phase+k*3;auto*old=prior_phase+k*3;uint64_t calls=p[0]-old[0];
                        std::fprintf(stderr,"AUDIO_OUTER_PHASE mono_ms=%llu phase=%u calls=%llu mean_us=%.2f max_us=%.2f\n",(unsigned long long)ms,k,(unsigned long long)calls,calls?(p[1]-old[1])/(double)calls/1000.:0.,p[2]/1000.);
                        for(unsigned i=0;i<3;++i)old[i]=p[i];
                    }
                    uint64_t c[6];am_pcm_continuity_cadence_read(c);
                    std::fprintf(stderr,"AUDIO_OUTER_CADENCE mono_ms=%llu calls=%llu max_render_us=%.2f render_over_budget=%llu max_interval_us=%.2f intervals_over_2periods=%llu period_us=%.2f\n",
                        (unsigned long long)ms,(unsigned long long)c[0],c[1]/1000.,(unsigned long long)c[2],c[3]/1000.,(unsigned long long)c[4],c[5]/1000.);
                }
#endif
                if(usb_audio_diag_read&&usb_audio_alsa_diag_read){
                    static uint64_t old_ring[9],old_alsa[11];
                    uint64_t ring[9],alsa[11];
                    uint64_t rd[9],ad[11];

                    usb_audio_diag_read(ring);
                    usb_audio_alsa_diag_read(alsa);

                    bool changed=false;

                    for(unsigned i=0;i<9;++i){
                        rd[i]=ring[i]-old_ring[i];
                        old_ring[i]=ring[i];
                        changed|=rd[i]!=0;
                    }

                    for(unsigned i=0;i<11;++i){
                        ad[i]=alsa[i]-old_alsa[i];
                        old_alsa[i]=alsa[i];
                        changed|=ad[i]!=0;
                    }

                    if(changed){
                        std::fprintf(stderr,
                            "AUDIO_USB_RING blocks=%llu "
                            "resets=%llu gen_drops=%llu "
                            "gen_frames=%llu invalid=%llu "
                            "overflow=%llu overflow_frames=%llu "
                            "published=%llu consumer_resets=%llu "
                            "consumed=%llu\n",
                            (unsigned long long)d[0],
                            (unsigned long long)rd[0],
                            (unsigned long long)rd[1],
                            (unsigned long long)rd[2],
                            (unsigned long long)rd[3],
                            (unsigned long long)rd[4],
                            (unsigned long long)rd[5],
                            (unsigned long long)rd[6],
                            (unsigned long long)rd[7],
                            (unsigned long long)rd[8]);

                        std::fprintf(stderr,
                            "AUDIO_USB_ALSA blocks=%llu "
                            "invalid=%llu writes=%llu requested=%llu "
                            "underruns=%llu missing=%llu accepted=%llu "
                            "partial=%llu epipe=%llu eagain=%llu "
                            "other_errors=%llu fallback_frames=%llu\n",
                            (unsigned long long)d[0],
                            (unsigned long long)ad[0],
                            (unsigned long long)ad[1],
                            (unsigned long long)ad[2],
                            (unsigned long long)ad[3],
                            (unsigned long long)ad[4],
                            (unsigned long long)ad[5],
                            (unsigned long long)ad[6],
                            (unsigned long long)ad[7],
                            (unsigned long long)ad[8],
                            (unsigned long long)ad[9],
                            (unsigned long long)ad[10]);
                    }
                }


                if(mixer_live_route_diag_read){
                    static uint64_t previous_route[6];
                    uint64_t route[6],delta[6];

                    mixer_live_route_diag_read(route);

                    for(unsigned i=0;i<6;++i){
                        delta[i]=route[i]-previous_route[i];
                        previous_route[i]=route[i];
                    }

                    std::fprintf(stderr,
                        "AUDIO_ROUTE_DIAG blocks=%llu "
                        "applied=%llu passthrough=%llu "
                        "recovered=%llu invalid=%llu "
                        "program_missing=%llu master_failed=%llu "
                        "last_reject=%u last_recover=%u\n",
                        (unsigned long long)d[0],
                        (unsigned long long)delta[0],
                        (unsigned long long)delta[1],
                        (unsigned long long)delta[2],
                        (unsigned long long)delta[3],
                        (unsigned long long)delta[4],
                        (unsigned long long)delta[5],
                        mixer_route_last_reject(),
                        mixer_route_last_recover());
                }

                last_blocks=d[0];last_ns=d[1];last_late=d[3];




}
        }
    }
    mixer_meter_snapshot meter;
    if(mixer_live_take_meter(s->live,&meter)){
        timespec time{};clock_gettime(CLOCK_MONOTONIC,&time);
        uint64_t now=static_cast<uint64_t>(time.tv_sec)*1000+time.tv_nsec/1000000;
        {static uint64_t peak_epoch,peak_ms;static float master_peak;static unsigned clip_mask;
         if(peak_epoch!=meter.epoch){peak_epoch=meter.epoch;peak_ms=now;master_peak=0;clip_mask=0;}
         clip_mask|=meter.clip_mask;master_peak=std::max(master_peak,std::max(meter.peak[MIXER_METER_MASTER][0],meter.peak[MIXER_METER_MASTER][1]));
         if(now-peak_ms>=3000){if(music_app_trace_active())std::fprintf(stderr,"AUDIO_OUTPUT_PEAK mono_ms=%llu epoch=%llu master_peak=%.6f clip_buses=0x%03x\n",(unsigned long long)now,(unsigned long long)meter.epoch,master_peak,clip_mask);peak_ms=now;master_peak=0;clip_mask=0;}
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
    int got_synth=0;
#if defined(MPC_MULTI_INPUT_STAGE2) && defined(MPC_SYNTH_CHANNELS_TRIAL)
    if(view.synth_fx_channel&&channel<9)channel=14;
    got_synth=mixer_live_synth_monitor(s->live,channel==14?view.synth_fx_id:0,view.synth_fx_epoch,view.fx_slot,&signal);
#endif
    if(got_input||got_synth||mixer_live_fx_monitor(s->live,channel,view.fx_slot,&signal)){
        timespec time{};clock_gettime(CLOCK_MONOTONIC,&time);
        mixer_control_fx_monitor(s->control,&signal,static_cast<uint64_t>(time.tv_sec)*1000+time.tv_nsec/1000000);
    }
}
extern "C" void mixer_session_destroy(mixer_session*s)
{
    if(s){mixer_control_destroy(s->control);mixer_live_destroy(s->live);delete s;}
}
