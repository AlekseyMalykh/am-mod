#define MIXER_SESSION_PROOF_MAIN unused_shadow_session_main
#include "check_mixer_session_native.c"
#include "src/arrange_frame_shadow.h"
#include "src/pattern_tools.h"
#include "src/mixer_stems.h"


static unsigned executor_calls;
static uint64_t executor_frames;
static unsigned executor_guarded=1;

static uint64_t executor_epoch;
static uint64_t executor_binding;
static unsigned executor_rate;

/* Test fixture: simulate the outer Voice Guard.
 * The actual guard implementation is not linked here.
 */
int voice_guard_audio_owned(void){
    return executor_guarded!=0;
}

/* Observe entry into Executor without issuing native notes. */
void am_arrange_executor_before_render(
    void* engine,
    unsigned frames,
    uint64_t project_epoch,
    uint64_t binding,
    unsigned rate
){
    assert(engine);
    assert(frames==N);
    assert(project_epoch==7);
    assert(binding);
    assert(rate==48000);
    assert(executor_guarded);

    ++executor_calls;
    executor_frames+=frames;

    executor_epoch=project_epoch;
    executor_binding=binding;
    executor_rate=rate;
}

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
    unsigned before=executor_calls;
    uint64_t frames=executor_frames;

    live_fixture();
    run_live();

    assert(executor_calls==before);
    assert(executor_frames==frames);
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
    unsigned before=executor_calls;
    uint64_t frames=executor_frames;

    live_fixture();
    in_audio=1;
    FN(ret-20,void(*)(void*,void*,unsigned))(
        engine_owner,entry_clock,N);
    in_audio=0;

    assert(executor_calls==before);
    assert(executor_frames==frames);
}


#ifdef AM_SHADOW_ACTIVE_EXPORT_TEST

extern _Thread_local unsigned mixer_live_out_frames;
extern _Thread_local const float *mixer_live_out_l;
extern _Thread_local const float *mixer_live_out_r;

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
    live_caller_fixture();

    shadow_live_block();
    shadow_live_block();

    assert(executor_calls==0);

    // Discover and attach an actual Mixer session.
    struct mixer_native_binding binding;

    assert(mixer_live_native_binding(&binding)==1);
    assert(binding.program==program);
    assert(binding.rate==48000);
    assert(binding.epoch);

    struct mixer_session* executor_session=
        mixer_session_create(
            30,0,binding.rate,N,
            binding.engine,binding.program,
            mixer_live_native_ops(),NULL
        );

    assert(executor_session);

    assert(mixer_live_native_attach_binding(
        mixer_session_live(executor_session),
        &binding
    ));

    shadow_live_block();
    mixer_session_ui_tick(executor_session);

    assert(mixer_session_status(executor_session)==1);
    assert(executor_calls>0);
    assert(executor_binding==binding.epoch);

    puts("PASS Executor attached to observed Mixer binding");

    struct am_frame_snapshot idle=shadow_snapshot();
    assert(!idle.running);

    shadow_live_block();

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

    assert(executor_calls>0);
    assert(executor_frames==
           (uint64_t)executor_calls*N);

    assert(executor_epoch==7);
    assert(executor_binding);
    assert(executor_rate==48000);

    unsigned before=executor_calls;

    executor_guarded=0;
    shadow_live_block();
    assert(executor_calls==before);

    executor_guarded=1;
    shadow_live_block();
    assert(executor_calls==before+1);

    puts("PASS Executor requires guarded live context");

    shadow_export_check();
#ifdef AM_SHADOW_ACTIVE_EXPORT_TEST
    shadow_active_export();
#endif
    am_arrange_shadow_stop();
    shadow_offline_block();
    assert(shadow_snapshot().running);

    shadow_live_block();
    assert(!shadow_snapshot().running);


    unsigned attached_calls=executor_calls;

    assert(mixer_live_native_attach(NULL));

    assert(mixer_live_native_take_retired()==
           mixer_session_live(executor_session));

    mixer_session_destroy(executor_session);

    shadow_live_block();
    assert(executor_calls==attached_calls);

    puts("PASS Executor excluded after Mixer detach");

    printf(
        "Executor calls=%u frames=%llu\n",
        executor_calls,
        (unsigned long long)executor_frames
    );

    puts("PASS Executor live/offline callsite isolation");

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
