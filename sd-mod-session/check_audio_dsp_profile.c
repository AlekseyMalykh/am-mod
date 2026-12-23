#define MIXER_SESSION_PROOF_MAIN unused_shadow_session_main
#include "check_mixer_session_native.c"
#include "src/arrange_frame_shadow.h"
#include "src/pattern_tools.h"
#include "src/mixer_stems.c"

static uint64_t shadow_test_epoch=7;

uint64_t pt_epoch(void){
    return shadow_test_epoch;
}

static struct am_frame_snapshot shadow_snapshot(void){
    struct am_frame_snapshot s;
    assert(am_arrange_shadow_read(&s));
    return s;
}

extern int mixer_live_profile_read(uint64_t out[9]);
extern int mixer_live_synth_profile_read(uint64_t out[8]);
extern int mixer_live_mix_profile_read(uint64_t out[17]);

/* AM_PROFILE_EXTENDED_TEST */
struct extended_profile {
    uint64_t synth[8];
    uint64_t mix[17];
};

static void extended_snapshot(struct extended_profile*out)
{
    const uint64_t guard=UINT64_C(0x123456789abcdef0);

    uint64_t a[10]={0};
    uint64_t b[19]={0};

    a[0]=a[9]=guard;
    b[0]=b[18]=guard;

    assert(mixer_live_synth_profile_read(a+1));
    assert(mixer_live_mix_profile_read(b+1));

    assert(a[0]==guard&&a[9]==guard);
    assert(b[0]==guard&&b[18]==guard);

    memcpy(out->synth,a+1,sizeof out->synth);
    memcpy(out->mix,b+1,sizeof out->mix);

    assert(out->synth[0]==out->mix[0]);

    for(unsigned i=0;i<2;++i)
        assert(out->synth[3+i]<=out->synth[1+i]);

    for(unsigned i=0;i<4;++i)
        assert(out->mix[5+i]<=out->mix[1+i]);
}

static void extended_unchanged(
    const struct extended_profile*before)
{
    struct extended_profile after;

    extended_snapshot(&after);

    assert(!memcmp(before->synth,after.synth,
                   sizeof after.synth));

    assert(!memcmp(before->mix,after.mix,
                   sizeof after.mix));
}


static unsigned prof_live_checks;
static unsigned prof_offline_checks;
static unsigned prof_export_checks;

static void profile_snapshot(uint64_t out[9])
{
    assert(mixer_live_profile_read(out));

    for(unsigned i=0;i<4;++i)
        assert(out[5+i]<=out[1+i]);
}

static void profile_unchanged(const uint64_t before[9])
{
    uint64_t after[9];

    profile_snapshot(after);
    assert(!memcmp(before,after,sizeof after));
}

static void shadow_live_block(void){
    uint64_t before[9],after[9];

    profile_snapshot(before);

    struct extended_profile ext_before,ext_after;
    extended_snapshot(&ext_before);

    live_fixture();
    run_discovery();

    profile_snapshot(after);
    extended_snapshot(&ext_after);

    assert(ext_after.synth[0]==after[0]);
    assert(ext_after.mix[0]==after[0]);

    for(unsigned i=0;i<8;++i)
        assert(ext_after.synth[i]>=ext_before.synth[i]);

    for(unsigned i=0;i<17;++i)
        assert(ext_after.mix[i]>=ext_before.mix[i]);

    assert(after[0]>before[0]);

    uint64_t elapsed=0;

    for(unsigned i=0;i<4;++i){
        assert(after[1+i]>=before[1+i]);
        assert(after[5+i]>=before[5+i]);
        elapsed+=after[1+i]-before[1+i];
    }

    assert(elapsed>0);

    ++prof_live_checks;
}

static void shadow_offline_block(void){
    uint64_t before[9];

    profile_snapshot(before);

    struct extended_profile ext_before;
    extended_snapshot(&ext_before);

    live_fixture();
    run_live();

    profile_unchanged(before);
    extended_unchanged(&ext_before);
    ++prof_offline_checks;
}


static unsigned export_calls;

static void export_caller_fixture(uintptr_t ret){
    uintptr_t start=ret-20;
    uint32_t code[]={
        0xa9bf7bfd,
        0x910003fd,
        0xd503201f,
        0xd503201f,
        0x94000000u |
        (((0x2226fb0u-(ret-4))/4u)&0x03ffffffu),
        0xa8c17bfd,
        0xd65f03c0
    };

    uintptr_t page=(base+start)&~(uintptr_t)4095;
    assert(!mprotect((void*)page,4096,
                     PROT_READ|PROT_WRITE));
    memcpy((void*)(base+start),code,sizeof(code));
    __builtin___clear_cache(
        (char*)(base+start),(char*)(base+ret+8));
    assert(!mprotect((void*)page,4096,
                     PROT_READ|PROT_EXEC));
}

static void export_block(uintptr_t ret){
    uint64_t before[9];

    profile_snapshot(before);

    struct extended_profile ext_before;
    extended_snapshot(&ext_before);

    live_fixture();
    in_audio=1;
    FN(ret-20,void(*)(void*,void*,unsigned))(
        engine_owner,entry_clock,N);
    in_audio=0;

    profile_unchanged(before);
    extended_unchanged(&ext_before);
    ++prof_export_checks;
}


#ifdef AM_SHADOW_ACTIVE_EXPORT_TEST

extern _Thread_local unsigned mixer_live_out_frames;
extern _Thread_local const float *mixer_live_out_l;
extern _Thread_local const float *mixer_live_out_r;


static void *shadow_expected_writer;
static unsigned shadow_writer_closes;

static void shadow_native_close(void *p){
    assert(p==shadow_expected_writer);
    ++shadow_writer_closes;
}

static void shadow_active_export(void){
    static _Alignas(16) unsigned char context[0xb00];
    static _Alignas(16) unsigned char writer[0x200];

    memset(context,0,sizeof(context));
    memset(writer,0,sizeof(writer));

    F(context,8,double)=120.0;
    F(context,16,unsigned)=4;
    F(context,20,unsigned)=4;
    F(context,0x9f8,uint64_t)=N;

    struct am_frame_snapshot before=shadow_snapshot();
    assert(before.running&&before.valid);

    assert(mixer_stems_install(base));

    mixer_resample_sequence_frame(context,writer,48000);

    mixer_live_out_frames=0;
    export_block(0x18b5570);
    assert(mixer_live_out_frames==N);
    assert(mixer_live_out_l&&mixer_live_out_r);
    puts("PASS active offline Mixer produced PCM");

    assert(job);
    assert(job->valid_blocks==1);
    assert(job->missing_blocks==0);
    assert(job->frames==N);
    assert(!job->failed);

    F(context,0x9f8,uint64_t)=0;
    F(writer,0xe0,uint64_t)=N;

    shadow_expected_writer=writer;
    native_writer_close=shadow_native_close;

    writer_close(writer);

    assert(shadow_writer_closes==1);
    assert(mixer_resample_mixed());
    assert(!job);
    assert(!atomic_load(&job_open));

    puts("PASS Sequence Resample completed and released offline Mixer");


    struct am_frame_snapshot after=shadow_snapshot();

    assert(after.position==before.position);
    assert(after.serial==before.serial);
    assert(after.acknowledged==before.acknowledged);
    assert(after.running==before.running);

    puts("PASS Shadow isolation during active Sequence Resample callback");
}

#endif

static void shadow_export_check(void){
    export_caller_fixture(0x18b98c0);
    export_caller_fixture(0x18b5570);

    struct am_frame_snapshot before=shadow_snapshot();
    assert(before.running&&before.valid);

    for(unsigned i=0;i<32;++i){
        export_block(0x18b98c0);
        export_block(0x18b5570);

        struct am_frame_snapshot after=shadow_snapshot();

        assert(after.position==before.position);
        assert(after.serial==before.serial);
        assert(after.acknowledged==before.acknowledged);
        assert(after.epoch==before.epoch);
        assert(after.running==before.running);
        assert(after.valid==before.valid);
        assert(after.fault==before.fault);

        export_calls+=2;
    }

    assert(export_calls==64);
    puts("PASS Shadow isolation at both native export callsites");
}

static void shadow_integration_test(void){
    uint64_t initial[9];

    assert(!mixer_live_profile_read(NULL));
    profile_snapshot(initial);

    for(unsigned i=0;i<9;++i)
        assert(initial[i]==0);

    live_caller_fixture();

    shadow_live_block();
    shadow_live_block();

    struct am_frame_snapshot idle=shadow_snapshot();
    assert(!idle.running);

    float reference[2][N];
    memcpy(reference,root_pcm,sizeof(reference));

    am_arrange_shadow_ui(
        shadow_test_epoch,
        600000,608640,
        600960,600960,
        120,1,1000
    );

    assert(!shadow_snapshot().running);

    shadow_offline_block();
    assert(!shadow_snapshot().running);

    shadow_live_block();

    struct am_frame_snapshot s=shadow_snapshot();

    assert(s.running&&s.valid&&s.accepted);
    assert(fabs(s.position-(600960+N*.04))<1e-7);

    assert(!memcmp(reference,root_pcm,sizeof(reference)));

    for(unsigned i=0;i<32;++i){
        shadow_offline_block();

        struct am_frame_snapshot a=shadow_snapshot();
        assert(a.position==s.position);
        assert(a.serial==s.serial);
        assert(a.acknowledged==s.acknowledged);

        shadow_live_block();

        struct am_frame_snapshot b=shadow_snapshot();
        assert(fabs(b.position-(s.position+N*.04))<1e-7);
        s=b;
    }

    shadow_export_check();
#ifdef AM_SHADOW_ACTIVE_EXPORT_TEST
    shadow_active_export();
#endif
    am_arrange_shadow_stop();
    shadow_offline_block();
    assert(shadow_snapshot().running);

    shadow_live_block();
    assert(!shadow_snapshot().running);

    struct extended_profile final;
    extended_snapshot(&final);


    printf("PROFILE FINAL blocks=%llu\n",
        (unsigned long long)final.mix[0]);

    const char*names[4]={
        "Arrange PCM",
        "Source DSP",
        "Track Mixer",
        "Master Mixer"
    };

    for(unsigned i=0;i<4;++i){
        printf(
            "PROFILE FINAL %s: sum_ns=%llu max_ns=%llu "
            "calls=%llu failures=%llu\n",
            names[i],
            (unsigned long long)final.mix[1+i],
            (unsigned long long)final.mix[5+i],
            (unsigned long long)final.mix[9+i],
            (unsigned long long)final.mix[13+i]
        );
    }

    printf(
        "PROFILE FINAL Synth: blocks=%llu gen_calls=%llu "
        "fx_calls=%llu failures=%llu\n",
        (unsigned long long)final.synth[0],
        (unsigned long long)final.synth[5],
        (unsigned long long)final.synth[6],
        (unsigned long long)final.synth[7]
    );

    fflush(stdout);

    assert(final.mix[11]==0);
    assert(final.mix[12]==0);
    assert(final.mix[15]==0);
    assert(final.mix[16]==0);

    puts("PASS detached profiler: bounded APIs and offline isolation");

    assert(prof_live_checks==36);
    assert(prof_offline_checks==34);
    assert(prof_export_checks==65);

    printf(
        "PASS DSP profiler: live=%u offline=%u export=%u\n",
        prof_live_checks,
        prof_offline_checks,
        prof_export_checks
    );

    puts("PASS Shadow native Engine integration: live frame clock, offline isolation, PCM unchanged, Stop acknowledgement");
}

/* AM_ROUTE_DIAG_TEST */
extern void mixer_live_route_diag_read(uint64_t out[6]);

static void profile_attached_mixer_test(void)
{
    struct mixer_native_binding binding;

    live_fixture();
    run_discovery();

    assert(mixer_live_native_binding(&binding)==1);
    assert(binding.program==program);
    assert(binding.engine==engine_owner);
    assert(binding.rate==48000);
    assert(binding.capacity>=N);

    struct mixer_project model;
    mixer_defaults(&model);
    model.output[0]=1;

    enum mixer_bus_result error;

    struct mixer_live*live=mixer_live_prepare(
        &model,0,binding.rate,binding.capacity,
        binding.epoch,binding.engine,binding.program,
        mixer_live_native_ops(),NULL,&error);

    assert(live&&error==MIXER_BUS_OK);

    assert(mixer_live_native_attach_binding(
        live,&binding));

    struct extended_profile initial;
    extended_snapshot(&initial);

    uint64_t route_initial[6];
    mixer_live_route_diag_read(route_initial);

    for(unsigned i=0;i<32;++i){
        uint64_t route_before[6],route_after[6],route_offline[6];

        mixer_live_route_diag_read(route_before);

        struct extended_profile before,after;

        extended_snapshot(&before);

        live_fixture();
        run_discovery();

        extended_snapshot(&after);

        assert(after.mix[0]==before.mix[0]+1);

        /* Real Track and Master processing must have run. */
        assert(after.mix[11]>before.mix[11]);
        assert(after.mix[12]>before.mix[12]);

        mixer_live_route_diag_read(route_after);

        assert(route_after[0]==route_before[0]+1);

        for(unsigned j=1;j<6;++j)
            assert(route_after[j]==route_before[j]);

        assert(after.mix[3]>=before.mix[3]);
        assert(after.mix[4]>=before.mix[4]);

        assert(after.mix[15]==before.mix[15]);
        assert(after.mix[16]==before.mix[16]);

        /* Verify valid actual Mixer output. */
        assert(mixer_live_out_frames==N);

        struct mixer_pcm_view bus;
        assert(mixer_live_bus_view(live,0,&bus));
        assert(bus.frames==N);

        /* Direct native/offline call must not change counters. */
        live_fixture();
        run_live();

        extended_unchanged(&after);

        mixer_live_route_diag_read(route_offline);

        assert(!memcmp(
            route_after,route_offline,sizeof route_after));
    }

    struct extended_profile final;
    extended_snapshot(&final);

    assert(final.mix[3]>initial.mix[3]);
    assert(final.mix[4]>initial.mix[4]);

    uint64_t route_final[6];
    mixer_live_route_diag_read(route_final);

    assert(route_final[0]==route_initial[0]+32);

    for(unsigned j=1;j<6;++j)
        assert(route_final[j]==route_initial[j]);

    printf(
        "PROFILE ROUTING applied=%llu "
        "passthrough=%llu recovered=%llu "
        "invalid=%llu missing=%llu master_failed=%llu\n",
        (unsigned long long)(route_final[0]-route_initial[0]),
        (unsigned long long)(route_final[1]-route_initial[1]),
        (unsigned long long)(route_final[2]-route_initial[2]),
        (unsigned long long)(route_final[3]-route_initial[3]),
        (unsigned long long)(route_final[4]-route_initial[4]),
        (unsigned long long)(route_final[5]-route_initial[5]));

    puts("PASS routing diagnostics: applied blocks and offline isolation");

    printf(
        "PROFILE ATTACHED blocks=%llu "
        "track_calls=%llu master_calls=%llu "
        "track_ns=%llu master_ns=%llu\n",
        (unsigned long long)(final.mix[0]-initial.mix[0]),
        (unsigned long long)(final.mix[11]-initial.mix[11]),
        (unsigned long long)(final.mix[12]-initial.mix[12]),
        (unsigned long long)(final.mix[3]-initial.mix[3]),
        (unsigned long long)(final.mix[4]-initial.mix[4]));

    assert(mixer_live_native_attach(NULL));
    assert(mixer_live_native_take_retired()==live);

    mixer_live_destroy(live);

    puts("PASS extended profiler: bounded APIs, Track/Master counters and offline isolation");
}

#ifndef AM_DSP_PROFILE_PROOF_MAIN
#define AM_DSP_PROFILE_PROOF_MAIN main
#endif

int AM_DSP_PROFILE_PROOF_MAIN(int argc,char**argv){
    assert(argc==2);
    setbuf(stdout,NULL);

    struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};
    sigaction(SIGSEGV,&sa,NULL);
    sigaction(SIGILL,&sa,NULL);
    sigaction(SIGABRT,&sa,NULL);

    load(argv[1]);
    phase="Shadow native Engine integration";

    assert(mixer_live_native_install(base));
    ops=mixer_live_native_ops()->route;

    collection_checks();
    session_test();
    shadow_integration_test();
    profile_attached_mixer_test();
    release_collections();

    return 0;
}
