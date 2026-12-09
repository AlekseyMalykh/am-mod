#define AM_DSP_PROFILE_PROOF_MAIN unused_dsp_profile_main
#include "check_audio_dsp_profile.c"
#undef AM_DSP_PROFILE_PROOF_MAIN

#include <time.h>

#define BENCH_WARMUP 32
#define BENCH_BLOCKS 256

static uint64_t bench_now(void)
{
    struct timespec t;
    assert(!clock_gettime(CLOCK_MONOTONIC,&t));

    return (uint64_t)t.tv_sec*UINT64_C(1000000000)
        +(uint64_t)t.tv_nsec;
}

static int bench_compare(const void*a,const void*b)
{
    uint64_t x=*(const uint64_t*)a;
    uint64_t y=*(const uint64_t*)b;

    return (x>y)-(x<y);
}

int main(int argc,char**argv)
{
    assert(argc==2);
    setbuf(stdout,NULL);

    load(argv[1]);
    phase="DSP profiler overhead";

    assert(mixer_live_native_install(base));
    ops=mixer_live_native_ops()->route;

    collection_checks();
    session_test();

    live_caller_fixture();
    live_fixture();
    run_discovery();

    struct mixer_native_binding binding;

    assert(mixer_live_native_binding(&binding));
    assert(binding.program==program);
    assert(binding.engine==engine_owner);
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
    assert(mixer_live_native_attach_binding(live,&binding));

    for(unsigned i=0;i<BENCH_WARMUP;++i){
        live_fixture();
        run_discovery();
        assert(mixer_live_out_frames==N);
    }

    uint64_t elapsed[BENCH_BLOCKS];
    uint64_t sum=0;
    uint64_t checksum=UINT64_C(14695981039346656037);

    for(unsigned i=0;i<BENCH_BLOCKS;++i){
        live_fixture();

        uint64_t start=bench_now();

        run_discovery();

        uint64_t end=bench_now();

        assert(end>=start);
        elapsed[i]=end-start;
        sum+=elapsed[i];

        assert(mixer_live_out_frames==N);

        const unsigned char*p=
            (const unsigned char*)root_pcm;

        for(size_t j=0;j<sizeof root_pcm;++j){
            checksum^=p[j];
            checksum*=UINT64_C(1099511628211);
        }
    }

    qsort(elapsed,BENCH_BLOCKS,
        sizeof elapsed[0],bench_compare);

    printf(
        "PROFILE_BENCH frames=%u rate=%.0f blocks=%u "
        "mean_us=%.3f median_us=%.3f p99_us=%.3f "
        "max_us=%.3f checksum=%016llx\n",
        (unsigned)N,(double)binding.rate,
        (unsigned)BENCH_BLOCKS,
        (double)sum/BENCH_BLOCKS/1000.,
        elapsed[BENCH_BLOCKS/2]/1000.,
        elapsed[(BENCH_BLOCKS*99+99)/100-1]/1000.,
        elapsed[BENCH_BLOCKS-1]/1000.,
        (unsigned long long)checksum);

    assert(mixer_live_native_attach(NULL));
    assert(mixer_live_native_take_retired()==live);

    mixer_live_destroy(live);
    release_collections();

    return 0;
}
