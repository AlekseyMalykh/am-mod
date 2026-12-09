#define MIXER_SESSION_PROOF_MAIN unused_shadow_session_main
#include "check_mixer_session_native.c"
#include "src/arrange_frame_shadow.h"
#include "src/pattern_tools.h"

static uint64_t shadow_test_epoch=7;

uint64_t pt_epoch(void){
    return shadow_test_epoch;
}

static struct am_frame_snapshot shadow_snapshot(void){
    struct am_frame_snapshot s;
    assert(am_arrange_shadow_read(&s));
    return s;
}

static void shadow_live_block(void){
    live_fixture();
    run_discovery();
}

static void shadow_offline_block(void){
    live_fixture();
    run_live();
}

static void shadow_integration_test(void){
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

    am_arrange_shadow_stop();
    shadow_offline_block();
    assert(shadow_snapshot().running);

    shadow_live_block();
    assert(!shadow_snapshot().running);

    puts("PASS Shadow native Engine integration: live frame clock, offline isolation, PCM unchanged, Stop acknowledgement");
}

int main(int argc,char**argv){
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
    release_collections();

    return 0;
}
