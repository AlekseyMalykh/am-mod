#define MIXER_SESSION_PROOF_MAIN unused_session_entry
#include "check_mixer_session_native.c"
#include "src/mixer_stems.c"
#include "src/fx_slot_profile.h"
#include "check_fx_metadata.h"
#include "src/fx_catalog.h"
extern void mixer_fx_fixture_begin(uintptr_t);
extern void mixer_fx_fixture_end(void);
extern void mixer_fx_fixture_position(uint64_t,double,unsigned,unsigned,int64_t,int,double);
extern void mixer_fx_fixture_counts(unsigned*,unsigned*,unsigned*);
extern void mixer_fx_fixture_factory_ready(int);
extern void mixer_fx_fixture_clock_ready(int);
int mixer_fx_test_audio(void){return (int)in_audio;}
static void*(*native_malloc)(size_t);
static void*(*native_calloc)(size_t,size_t);
static void*(*native_realloc)(void*,size_t);
static void(*native_free)(void*);
static void*(*native_new)(size_t);
static void*(*native_new_array)(size_t);
static void(*native_delete)(void*);
static void(*native_delete_array)(void*);
static int(*native_mutex)(pthread_mutex_t*);
static void*checked_malloc(size_t n){assert(!in_audio);return native_malloc(n);}
static void*checked_calloc(size_t a,size_t b){assert(!in_audio);return native_calloc(a,b);}
static void*checked_realloc(void*p,size_t n){assert(!in_audio);return native_realloc(p,n);}
static void checked_free(void*p){assert(!in_audio);native_free(p);}
static void*checked_new(size_t n){assert(!in_audio);return native_new(n);}
static void*checked_new_array(size_t n){assert(!in_audio);return native_new_array(n);}
static void checked_delete(void*p){assert(!in_audio);native_delete(p);}
static void checked_delete_array(void*p){assert(!in_audio);native_delete_array(p);}
static int checked_mutex(pthread_mutex_t*p){assert(!in_audio);return native_mutex(p);}
static void*(*native_nothrow)(size_t,const void*);
static void*checked_nothrow(size_t n,const void*p){assert(!in_audio);return native_nothrow(n,p);}
static void*(*native_aligned_new)(size_t,size_t);
static void*checked_aligned_new(size_t a,size_t b){assert(!in_audio);return native_aligned_new(a,b);}
static void*(*native_aligned_new_array)(size_t,size_t);
static void*checked_aligned_new_array(size_t a,size_t b){assert(!in_audio);return native_aligned_new_array(a,b);}
static void*(*native_memalign)(size_t,size_t);
static void*checked_memalign(size_t a,size_t b){assert(!in_audio);return native_memalign(a,b);}
static void*(*native_aligned_alloc)(size_t,size_t);
static void*checked_aligned_alloc(size_t a,size_t b){assert(!in_audio);return native_aligned_alloc(a,b);}
static void(*native_sized_delete)(void*,size_t);
static void checked_sized_delete(void*p,size_t n){assert(!in_audio);native_sized_delete(p,n);}
static void(*native_sized_delete_array)(void*,size_t);
static void checked_sized_delete_array(void*p,size_t n){assert(!in_audio);native_sized_delete_array(p,n);}
static void(*native_aligned_delete)(void*,size_t);
static void checked_aligned_delete(void*p,size_t n){assert(!in_audio);native_aligned_delete(p,n);}
static void(*native_aligned_delete_array)(void*,size_t);
static void checked_aligned_delete_array(void*p,size_t n){assert(!in_audio);native_aligned_delete_array(p,n);}
static void(*native_sized_aligned_delete)(void*,size_t,size_t);
static void checked_sized_aligned_delete(void*p,size_t n,size_t a){assert(!in_audio);native_sized_aligned_delete(p,n,a);}
static int(*native_mutex_try)(pthread_mutex_t*);
static int checked_mutex_try(pthread_mutex_t*p){assert(!in_audio);return native_mutex_try(p);}
static int(*native_mutex_unlock)(pthread_mutex_t*);
static int checked_mutex_unlock(pthread_mutex_t*p){assert(!in_audio);return native_mutex_unlock(p);}
static int(*native_mutex_destroy)(pthread_mutex_t*);
static int checked_mutex_destroy(pthread_mutex_t*p){assert(!in_audio);return native_mutex_destroy(p);}
static int(*native_mutex_init)(pthread_mutex_t*,const pthread_mutexattr_t*);
static int checked_mutex_init(pthread_mutex_t*p,const pthread_mutexattr_t*a){assert(!in_audio);return native_mutex_init(p,a);}
void*check_native_symbol(const char*name,void*resolved)
{
#define BIND(symbol,slot,fn) if(!strcmp(name,symbol)){slot=resolved;return fn;}
    BIND("malloc",native_malloc,checked_malloc)
    BIND("calloc",native_calloc,checked_calloc)
    BIND("realloc",native_realloc,checked_realloc)
    BIND("free",native_free,checked_free)
    BIND("_Znwm",native_new,checked_new)
    BIND("_Znam",native_new_array,checked_new_array)
    BIND("_ZdlPv",native_delete,checked_delete)
    BIND("_ZdaPv",native_delete_array,checked_delete_array)
    BIND("pthread_mutex_lock",native_mutex,checked_mutex)
    BIND("_ZnwmRKSt9nothrow_t",native_nothrow,checked_nothrow)
    BIND("_ZnwmSt11align_val_t",native_aligned_new,checked_aligned_new)
    BIND("_ZnamSt11align_val_t",native_aligned_new_array,checked_aligned_new_array)
    BIND("memalign",native_memalign,checked_memalign)
    BIND("aligned_alloc",native_aligned_alloc,checked_aligned_alloc)
    BIND("_ZdlPvm",native_sized_delete,checked_sized_delete)
    BIND("_ZdaPvm",native_sized_delete_array,checked_sized_delete_array)
    BIND("_ZdlPvSt11align_val_t",native_aligned_delete,checked_aligned_delete)
    BIND("_ZdaPvSt11align_val_t",native_aligned_delete_array,checked_aligned_delete_array)
    BIND("_ZdlPvmSt11align_val_t",native_sized_aligned_delete,checked_sized_aligned_delete)
    BIND("pthread_mutex_trylock",native_mutex_try,checked_mutex_try)
    BIND("pthread_mutex_unlock",native_mutex_unlock,checked_mutex_unlock)
    BIND("pthread_mutex_destroy",native_mutex_destroy,checked_mutex_destroy)
    BIND("pthread_mutex_init",native_mutex_init,checked_mutex_init)
#undef BIND
    return resolved;
}
static unsigned index_of_fx(uint32_t id)
{for(unsigned i=0;i<fx_catalog_count();++i)if(fx_catalog_at(i)->id==id)return i;assert(0);return 0;}
static void real_block(uint64_t epoch,double bpm,unsigned num,unsigned den,int64_t frame,int playing,double ppq)
{
    mixer_fx_fixture_position(epoch,bpm,num,den,frame,playing,ppq);live_fixture();run_discovery();
    for(unsigned i=0;i<N;++i)assert(isfinite(root_pcm[0][i])&&isfinite(root_pcm[1][i]));
}

static void fx_profile_totals(uint64_t out[7])
{
    memset(out,0,7*sizeof(uint64_t));

    for(unsigned i=0;i<AM_FX_PROFILE_SLOTS;++i){
        uint64_t row[9]={0};

        row[0]=row[8]=UINT64_C(0x123456789abcdef0);

        int valid=am_fx_profile_read(i,row+1);

        assert(row[0]==UINT64_C(0x123456789abcdef0));
        assert(row[8]==UINT64_C(0x123456789abcdef0));

        if(!valid)continue;

        assert(row[4]<=row[2]);
        assert(row[6]<=row[5]);
        assert(row[7]<=row[5]);

        for(unsigned j=1;j<7;++j)
            out[j]+=row[j+1];
    }
}



extern int mixer_live_profile_read(uint64_t out[9]);















extern void mixer_fx_fixture_export_clock(
    int,const void*,uint64_t);

extern _Thread_local unsigned mixer_live_out_frames;
extern _Thread_local const float *mixer_live_out_l;
extern _Thread_local const float *mixer_live_out_r;

static unsigned fx_export_closes;
static void *fx_export_expected_writer;

static void fx_export_native_close(void *writer)
{
    assert(writer==fx_export_expected_writer);
    ++fx_export_closes;
}

static void fx_export_install_caller(void)
{
    uintptr_t ret=0x18b5570;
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

    assert(!mprotect(
        (void*)page,4096,PROT_READ|PROT_WRITE));

    memcpy((void*)(base+start),code,sizeof code);

    __builtin___clear_cache(
        (char*)(base+start),(char*)(base+ret+8));

    assert(!mprotect(
        (void*)page,4096,PROT_READ|PROT_EXEC));
}

static void fx_export_profile_snapshot(
    uint64_t out[AM_FX_PROFILE_SLOTS][7])
{
    memset(out,0,
           AM_FX_PROFILE_SLOTS*7*sizeof(uint64_t));

    for(unsigned i=0;i<AM_FX_PROFILE_SLOTS;++i){
        uint64_t row[7]={0};

        if(am_fx_profile_read(i,row))
            memcpy(out[i],row,sizeof row);
    }
}

static void fx_export_run(
    int wet,float pcm[2][2*N])
{
    static _Alignas(16) unsigned char context[0xb00];
    static _Alignas(16) unsigned char writer[0x200];

    memset(context,0,sizeof context);
    memset(writer,0,sizeof writer);

    uint64_t before[AM_FX_PROFILE_SLOTS][7];
    uint64_t after[AM_FX_PROFILE_SLOTS][7];

    fx_export_profile_snapshot(before);

    uint64_t dropped=am_fx_profile_dropped();

    unsigned created0,destroyed0,processed0;
    unsigned created1,destroyed1,processed1;

    mixer_fx_fixture_counts(
        &created0,&destroyed0,&processed0);

    unsigned char *position=context+8;

    F(position,0,double)=120.;
    F(position,8,unsigned)=4;
    F(position,12,unsigned)=4;

    position[60]=1;

    F(context,0x9f8,uint64_t)=2*N;

    mixer_resample_sequence_frame(
        context,writer,48000);

    assert(job);
    assert(job->seq);
    assert(job->resample);
    assert(job->frames==0);

    for(unsigned block=0;block<2;++block){
        uint64_t frame=(uint64_t)block*N;

        F(position,16,int64_t)=(int64_t)frame;
        F(position,24,double)=frame/48000.;
        F(position,40,double)=frame/24000.;
        F(position,48,double)=0.;

        F(context,0x9f8,uint64_t)=2*N-frame;

        mixer_fx_fixture_export_clock(
            1,position,frame);

        live_fixture();

        mixer_live_out_frames=0;

        in_audio=1;

        FN(0x18b5570-20,
           void(*)(void*,void*,unsigned))(
            engine_owner,entry_clock,N);

        in_audio=0;

        mixer_fx_fixture_export_clock(
            0,NULL,0);

        assert(mixer_live_out_frames==N);
        assert(mixer_live_out_l);
        assert(mixer_live_out_r);

        memcpy(pcm[0]+block*N,
               mixer_live_out_l,N*sizeof(float));

        memcpy(pcm[1]+block*N,
               mixer_live_out_r,N*sizeof(float));

        for(unsigned i=0;i<N;++i){
            assert(isfinite(pcm[0][block*N+i]));
            assert(isfinite(pcm[1][block*N+i]));
        }

        assert(job->valid_blocks==block+1);
        assert(job->missing_blocks==0);
        assert(job->frames==(uint64_t)(block+1)*N);
        assert(!job->failed);

        fx_export_profile_snapshot(after);

        assert(!memcmp(before,after,sizeof before));
        assert(am_fx_profile_dropped()==dropped);
    }

    F(context,0x9f8,uint64_t)=0;
    F(writer,0xe0,uint64_t)=2*N;

    fx_export_expected_writer=writer;

    unsigned closes=fx_export_closes;

    native_writer_close=fx_export_native_close;

    writer_close(writer);

    assert(fx_export_closes==closes+1);
    assert(mixer_resample_mixed());
    assert(!job);
    assert(!atomic_load(&job_open));

    mixer_fx_fixture_counts(
        &created1,&destroyed1,&processed1);

    unsigned created=created1-created0;
    unsigned destroyed=destroyed1-destroyed0;
    unsigned processed=processed1-processed0;

    printf("FX_EXPORT mode=%s created=%u "
           "destroyed=%u processed=%u frames=%u\n",
           wet?"wet":"dry",
           created,destroyed,processed,2*N);

    if(wet){
        assert(created==2);
        assert(destroyed==2);
        assert(processed==4*((N+255)/256));
    }else{
        assert(created==0);
        assert(destroyed==0);
        assert(processed==0);
    }

    fx_export_profile_snapshot(after);

    assert(!memcmp(before,after,sizeof before));
    assert(am_fx_profile_dropped()==dropped);
}

static void fx_profile_active_export(uint64_t epoch)
{
    struct mixer_project original,dry_model;
    uint64_t revision;
    unsigned mode;

    assert(mixer_archive_snapshot(
        &original,&revision,&mode));

    assert(original.track[0].fx.count==1);
    assert(original.master.fx.count==1);

    assert(original.track[0].fx.stage[0].native_id
           ==UINT32_C(0x61465444));

    assert(original.master.fx.stage[0].native_id
           ==UINT32_C(0x61464c6d));

    assert(!original.track[0].fx_bypass);
    assert(!original.master.fx_bypass);

    assert(mixer_stems_install(base));

    fx_export_install_caller();

    dry_model=original;
    dry_model.track[0].fx_bypass=1;
    dry_model.master.fx_bypass=1;

    assert(mixer_archive_replace(
        &dry_model,revision)==MIXER_EDIT_OK);

    static float dry_pcm[2][2*N];
    static float wet_pcm[2][2*N];

    fx_export_run(0,dry_pcm);

    assert(mixer_archive_snapshot(
        &dry_model,&revision,&mode));

    assert(mixer_archive_replace(
        &original,revision)==MIXER_EDIT_OK);

    fx_export_run(1,wet_pcm);

    double difference=0.;
    double energy=0.;

    for(unsigned c=0;c<2;++c){
        for(unsigned i=0;i<2*N;++i){
            difference+=fabs(
                wet_pcm[c][i]-dry_pcm[c][i]);

            energy+=fabs(dry_pcm[c][i]);
        }
    }

    assert(energy>1e-4);
    assert(difference>1e-4);

    printf("FX_EXPORT_PCM dry_energy=%.9f "
           "wet_dry_difference=%.9f\n",
           energy,difference);

    puts("PASS active native Offline FX export "
         "PCM and Live profiler isolation");

    uint64_t before[7],after[7];

    fx_profile_totals(before);

    for(unsigned i=0;i<32;++i)
        real_block(epoch,123,7,8,0,0,0);

    fx_profile_totals(after);

    assert(after[1]>before[1]);
    assert(after[2]>before[2]);
    assert(am_fx_profile_dropped()==0);

    puts("PASS Live FX profiling resumes after export");
}

int main(int argc,char**argv)
{
    assert(argc==2);setbuf(stdout,NULL);struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};
    sigaction(SIGSEGV,&sa,NULL);sigaction(SIGILL,&sa,NULL);sigaction(SIGABRT,&sa,NULL);
    load(argv[1]);phase="Mixer real native FX";check_fx_metadata(base);mixer_fx_fixture_begin(base);
    assert(mixer_live_native_install(base));ops=mixer_live_native_ops()->route;collection_checks();
    service(0x220a4a0,reset_engine);service(0x2226d10,events);service(0x18c6990,render_list);service(0x221ee10,voice_chunk);
    service(0x2760ae0,native_source);assert(pad_eq_native_install(base));use_voice_pcm=1;live_caller_fixture();
    mixer_archive_init(base);struct mixer_project model;uint64_t revision;unsigned mode;
    assert(mixer_archive_snapshot(&model,&revision,&mode));model.output[0]=1;
    model.track[0].fx.count=1;assert(fx_catalog_stage(index_of_fx(0x61465444),48000,model.track[0].fx.stage));
    model.master.fx.count=1;assert(fx_catalog_stage(index_of_fx(0x61464c6d),48000,model.master.fx.stage));
    assert(mixer_archive_replace(&model,revision)==MIXER_EDIT_OK);mixer_runtime_ui_tick();
    real_block(1,123,7,8,0,0,0);struct mixer_native_binding binding;
    assert(mixer_live_native_binding(&binding)&&binding.clock_valid);uint64_t epoch=binding.epoch;
    float native_dry[2][N];memcpy(native_dry,root_pcm,sizeof(native_dry));
    mixer_fx_fixture_position(epoch,123,7,8,0,0,0);mixer_runtime_ui_tick();assert(automatic);
    real_block(epoch,123,7,8,0,0,0);mixer_session_ui_tick(automatic);assert(mixer_session_status(automatic)==1);
    fx_profile_active_export(epoch);

    assert(automatic);

    printf("FX_EXPORT_RECOVERY before_tick status=%d\n",
           mixer_session_status(automatic));

    mixer_runtime_ui_tick();
    assert(automatic);

    printf("FX_EXPORT_RECOVERY after_tick status=%d\n",
           mixer_session_status(automatic));

    for(unsigned i=0;i<8;++i){
        if(mixer_session_status(automatic)==1)
            break;

        real_block(epoch,123,7,8,0,0,0);
        mixer_session_ui_tick(automatic);
        mixer_runtime_ui_tick();

        assert(automatic);

        printf("FX_EXPORT_RECOVERY block=%u status=%d\n",
               i+1,mixer_session_status(automatic));
    }

    assert(mixer_session_status(automatic)==1);

    puts("PASS Live Session ready after export");

    mixer_runtime_ui_stop();
    assert(!automatic);

    mixer_fx_fixture_end();
    release_collections();

    unsigned created,destroyed,processed;

    mixer_fx_fixture_counts(
        &created,&destroyed,&processed);

    assert(created>0);
    assert(created==destroyed);
    assert(processed>32);

    printf("FX_EXPORT_CLEANUP created=%u "
           "destroyed=%u processed=%u\n",
           created,destroyed,processed);

    puts("PASS active native FX export session cleanup");

    return 0;
}
