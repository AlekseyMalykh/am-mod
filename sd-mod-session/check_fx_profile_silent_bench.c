#define MIXER_SESSION_PROOF_MAIN unused_session_entry
#include "check_mixer_session_native.c"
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

#include <stdatomic.h>

enum {
    RNG_RAND,
    RNG_SRAND,
    RNG_INIT,
    RNG_GETVAL,
    RNG_FINI,
    RNG_COUNT
};

static _Atomic unsigned long rng_calls[RNG_COUNT][2];
static _Atomic unsigned rng_last_seed;

static int (*rng_native_rand)(void);
static void (*rng_native_srand)(unsigned);
static void (*rng_native_init)(void*,const void*);
static unsigned (*rng_native_getval)(void*);
static void (*rng_native_fini)(void*);

static void rng_count(unsigned kind)
{
    atomic_fetch_add_explicit(
        &rng_calls[kind][in_audio?1:0],
        1,memory_order_relaxed);
}

static int rng_checked_rand(void)
{
    rng_count(RNG_RAND);
    return rng_native_rand();
}

static void rng_checked_srand(unsigned seed)
{
    rng_count(RNG_SRAND);

    atomic_store_explicit(
        &rng_last_seed,seed,memory_order_relaxed);

    rng_native_srand(seed);
}

static void rng_checked_init(void*p,const void*token)
{
    rng_count(RNG_INIT);
    rng_native_init(p,token);
}

static unsigned rng_checked_getval(void*p)
{
    rng_count(RNG_GETVAL);

    assert(!in_audio);

    unsigned original=rng_native_getval(p);
    const unsigned fixed=0x13572468u;

    printf("RNG_FIXED original=%08x supplied=%08x\n",
           original,fixed);

    return fixed;
}

static void rng_checked_fini(void*p)
{
    rng_count(RNG_FINI);
    rng_native_fini(p);
}

static void rng_report(unsigned block)
{
    static unsigned long previous[RNG_COUNT][2];

    static const char *names[RNG_COUNT]={
        "rand","srand","init","getval","fini"
    };

    for(unsigned k=0;k<RNG_COUNT;++k){
        unsigned long now[2],delta[2];

        for(unsigned j=0;j<2;++j){
            now[j]=atomic_load_explicit(
                &rng_calls[k][j],
                memory_order_relaxed);

            delta[j]=now[j]-previous[k][j];
            previous[k][j]=now[j];
        }

        if(delta[0]||delta[1]){
            printf(
                "RNG_TRACE block=%u fn=%s "
                "owner=%lu audio=%lu seed=%08x\n",
                block,names[k],delta[0],delta[1],
                atomic_load_explicit(
                    &rng_last_seed,
                    memory_order_relaxed));
        }
    }
}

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

    BIND("rand",rng_native_rand,rng_checked_rand)
    BIND("srand",rng_native_srand,rng_checked_srand)

    BIND("_ZNSt13random_device7_M_initERKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE",
         rng_native_init,rng_checked_init)

    BIND("_ZNSt13random_device9_M_getvalEv",
         rng_native_getval,rng_checked_getval)

    BIND("_ZNSt13random_device7_M_finiEv",
         rng_native_fini,rng_checked_fini)

#undef BIND
    return resolved;
}
static unsigned index_of_fx(uint32_t id)
{for(unsigned i=0;i<fx_catalog_count();++i)if(fx_catalog_at(i)->id==id)return i;assert(0);return 0;}
static FILE *fx_pcm_dump;

static unsigned pcm_block_index;
static uint32_t pcm_fx_id;
static const char *pcm_fx_name="initial";
static int pcm_fx_variant=-1;




#include "src/fx_slot_profile.h"

extern void am_test_profile_set_mode(unsigned);
extern int mixer_live_profile_read(uint64_t[9]);

static unsigned test_profile_mode;
static unsigned bench_effects;

static unsigned bench_silent;

static int bench_voice_chunk(
    void*voice,unsigned frames,unsigned offset)
{
    int result=voice_chunk(voice,frames,offset);

    if(!bench_silent)return result;

    unsigned p=0;

    while(p<3&&voice!=voices[p])++p;

    assert(p<3);
    assert(offset+frames<=N);

    void*b=ops.buffer(instruments[p],0);
    float **pcm=F(b,16,float**);

    for(unsigned i=offset;i<offset+frames;++i){
        pcm[0][i]=0.f;
        pcm[1][i]=0.f;
    }

    return result;
}



static void verify_profile_activity(void)
{
    uint64_t general[9]={0};
    uint64_t fx_calls=0;
    uint64_t fx_frames=0;
    uint64_t fx_silent_calls=0;
    unsigned fx_count=0;

    assert(mixer_live_profile_read(general));

    assert(am_fx_profile_read);
    assert(am_fx_profile_dropped);

    for(unsigned i=0;i<AM_FX_PROFILE_SLOTS;++i){
        uint64_t row[7]={0};

        if(am_fx_profile_read(i,row)){
            ++fx_count;
            fx_calls+=row[1];
            fx_frames+=row[2];
            fx_silent_calls+=row[3];
        }
    }

    assert(am_fx_profile_dropped()==0);

    if(test_profile_mode==0){
        assert(general[0]==0);
        assert(fx_count==0&&fx_calls==0&&fx_frames==0);
    }else{
        assert(general[0]>0);

        if(test_profile_mode==1){
            assert(fx_count==0&&fx_calls==0&&fx_frames==0);
        }else{
            if(bench_effects)
                assert(fx_count==bench_effects&&
                       fx_calls>0&&fx_frames>0);
            else
                assert(fx_count==0&&fx_calls==0&&fx_frames==0);
        }
    }

    printf(
        "PROFILE_ACTIVITY mode=%u blocks=%llu "
        "fx_rows=%u fx_calls=%llu fx_frames=%llu\n",
        test_profile_mode,
        (unsigned long long)general[0],
        fx_count,
        (unsigned long long)fx_calls,
        (unsigned long long)fx_frames
    );


    assert(fx_silent_calls<=fx_calls);

    printf(
        "BENCH_SILENCE calls=%llu silent=%llu\n",
        (unsigned long long)fx_calls,
        (unsigned long long)fx_silent_calls
    );

    if(bench_silent&&test_profile_mode==2&&bench_effects)
        assert(fx_silent_calls>0);

    puts("PASS runtime profile activity verified");
}


#include <time.h>

extern _Thread_local unsigned mixer_live_out_frames;

#define FX_BENCH_WARMUP 32
#define FX_BENCH_BLOCKS 256

static uint64_t fx_bench_now(void)
{
    struct timespec t;
    assert(!clock_gettime(CLOCK_MONOTONIC,&t));

    return (uint64_t)t.tv_sec*UINT64_C(1000000000)
        +(uint64_t)t.tv_nsec;
}

static int fx_bench_compare(const void*a,const void*b)
{
    uint64_t x=*(const uint64_t*)a;
    uint64_t y=*(const uint64_t*)b;

    return (x>y)-(x<y);
}

static void fx_bench_active(uint64_t epoch)
{
    uint64_t elapsed[FX_BENCH_BLOCKS];
    uint64_t sum=0;

    unsigned c0,d0,p0,c1,d1,p1;

    for(unsigned i=0;i<FX_BENCH_WARMUP;++i){
        mixer_fx_fixture_position(
            epoch,120,4,4,(int64_t)i*N,1,
            (double)i*N/24000.);

        live_fixture();
        run_discovery();

        assert(mixer_live_out_frames==N);
    }

    mixer_fx_fixture_counts(&c0,&d0,&p0);

    for(unsigned i=0;i<FX_BENCH_BLOCKS;++i){
        uint64_t frame=
            (uint64_t)(i+FX_BENCH_WARMUP)*N;

        mixer_fx_fixture_position(
            epoch,120,4,4,(int64_t)frame,1,
            (double)frame/24000.);

        live_fixture();

        uint64_t start=fx_bench_now();
        run_discovery();
        uint64_t end=fx_bench_now();

        assert(end>=start);

        elapsed[i]=end-start;
        sum+=elapsed[i];

        assert(mixer_live_out_frames==N);

        for(unsigned j=0;j<N;++j){
            assert(isfinite(root_pcm[0][j]));
            assert(isfinite(root_pcm[1][j]));
        }

        assert(fwrite(
            root_pcm[0],sizeof(float),N,
            fx_pcm_dump)==N);

        assert(fwrite(
            root_pcm[1],sizeof(float),N,
            fx_pcm_dump)==N);
    }

    mixer_fx_fixture_counts(&c1,&d1,&p1);

    assert(c0==c1&&d0==d1);

    assert(p1-p0==
        FX_BENCH_BLOCKS*bench_effects*((N+255)/256));

    qsort(elapsed,FX_BENCH_BLOCKS,
          sizeof elapsed[0],fx_bench_compare);

    printf(
        "ACTIVE_FX_BENCH mode=%u frames=%u "
        "rate=48000 effects=%u blocks=%u "
        "mean_us=%.3f median_us=%.3f "
        "p95_us=%.3f p99_us=%.3f "
        "max_us=%.3f process_calls=%u\n",

        test_profile_mode,
        (unsigned)N,
        bench_effects,
        (unsigned)FX_BENCH_BLOCKS,

        (double)sum/FX_BENCH_BLOCKS/1000.,

        elapsed[FX_BENCH_BLOCKS/2]/1000.,

        elapsed[
            (FX_BENCH_BLOCKS*95+99)/100-1
        ]/1000.,

        elapsed[
            (FX_BENCH_BLOCKS*99+99)/100-1
        ]/1000.,

        elapsed[FX_BENCH_BLOCKS-1]/1000.,

        p1-p0
    );
}

static void real_block(uint64_t epoch,double bpm,unsigned num,unsigned den,int64_t frame,int playing,double ppq)
{
    mixer_fx_fixture_position(epoch,bpm,num,den,frame,playing,ppq);live_fixture();run_discovery();

    rng_report(pcm_block_index);
    assert(fx_pcm_dump);

    printf("PCM_MAP block=%u id=%08x variant=%d fx=%s\n",
           pcm_block_index++,
           pcm_fx_id,
           pcm_fx_variant,
           pcm_fx_name);



    assert(fwrite(
        root_pcm[0],sizeof(float),N,fx_pcm_dump)==N);

    assert(fwrite(
        root_pcm[1],sizeof(float),N,fx_pcm_dump)==N);

    for(unsigned i=0;i<N;++i)assert(isfinite(root_pcm[0][i])&&isfinite(root_pcm[1][i]));
}

static void bench_chain(
    struct fx_chain_config *chain,
    unsigned count,
    unsigned master)
{
    static const uint32_t track_ids[4]={
        0x61465444u,
        0x41435658u,
        0x61465276u,
        0x61464d43u
    };

    static const uint32_t master_ids[4]={
        0x61464c6du,
        0x61465444u,
        0x61465276u,
        0x61464d43u
    };

    assert(count<=4);

    memset(chain,0,sizeof *chain);

    for(unsigned i=0;i<count;++i){
        uint32_t id=master?
            master_ids[i]:track_ids[i];

        struct fx_stage stage;

        assert(fx_catalog_stage(
            index_of_fx(id),48000,&stage));

        assert(fx_chain_add(
            chain,&stage,48000)==FX_OK);
    }

    assert(chain->count==count);
}

static void bench_configure(struct mixer_project *model)
{
    
    const char *silent=getenv("AM_TEST_SILENT");

    assert(silent&&strlen(silent)==1);
    assert(silent[0]=='0'||silent[0]=='1');

    bench_silent=(unsigned)(silent[0]-'0');

    printf("BENCH_SILENT %u\n",bench_silent);

const char *value=getenv("AM_TEST_FX_COUNT");

    assert(value);

    bench_effects=(unsigned)strtoul(value,NULL,10);

    assert(bench_effects==0||
           bench_effects==2||
           bench_effects==4||
           bench_effects==8||
           bench_effects==16);

    model->output[0]=1;
    model->output[1]=2;
    model->output[127]=3;

    unsigned track_count=bench_effects>=4?
        bench_effects/4:0;

    unsigned master_count=track_count;

    for(unsigned i=0;i<MIXER_TRACKS;++i){
        unsigned count=i<3?track_count:0;

        if(bench_effects==2&&i==0)
            count=1;

        bench_chain(&model->track[i].fx,count,0);
        model->track[i].fx_bypass=0;
    }

    if(bench_effects==2)
        master_count=1;

    bench_chain(&model->master.fx,master_count,1);
    model->master.fx_bypass=0;

    assert(mixer_project_valid(model));

    printf("BENCH_CONFIG effects=%u\n",bench_effects);
}

int main(int argc,char**argv)
{
    assert(argc==2);setbuf(stdout,NULL);struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};
    sigaction(SIGSEGV,&sa,NULL);sigaction(SIGILL,&sa,NULL);sigaction(SIGABRT,&sa,NULL);
    
    const char *pcm_path=getenv("AM_FX_PCM_DUMP");

    assert(pcm_path&&*pcm_path);

    fx_pcm_dump=fopen(pcm_path,"wb");

    assert(fx_pcm_dump);


    const char *profile_mode=getenv("AM_TEST_PROFILE_MODE");

    assert(profile_mode);
    assert(strlen(profile_mode)==1);
    assert(profile_mode[0]>='0'&&profile_mode[0]<='2');

    test_profile_mode=(unsigned)(profile_mode[0]-'0');

    am_test_profile_set_mode(test_profile_mode);

    printf("SAME_BINARY_MODE %u\n",test_profile_mode);

load(argv[1]);

    assert(rng_native_rand);
    assert(rng_native_srand);
    assert(rng_native_init);
    assert(rng_native_getval);
    assert(rng_native_fini);

    puts("PASS all five native RNG imports bound");



    srand(0x13572468u);

    puts("PCM_TEST fixed srand seed=13572468");

phase="Mixer real native FX";check_fx_metadata(base);mixer_fx_fixture_begin(base);
    assert(mixer_live_native_install(base));ops=mixer_live_native_ops()->route;collection_checks();
    service(0x220a4a0,reset_engine);service(0x2226d10,events);service(0x18c6990,render_list);service(0x221ee10,bench_voice_chunk);
    service(0x2760ae0,native_source);assert(pad_eq_native_install(base));use_voice_pcm=1;live_caller_fixture();
    mixer_archive_init(base);struct mixer_project model;uint64_t revision;unsigned mode;
    assert(mixer_archive_snapshot(&model,&revision,&mode));model.output[0]=1;
    bench_configure(&model);
    assert(mixer_archive_replace(&model,revision)==MIXER_EDIT_OK);mixer_runtime_ui_tick();
    real_block(1,123,7,8,0,0,0);struct mixer_native_binding binding;
    assert(mixer_live_native_binding(&binding)&&binding.clock_valid);uint64_t epoch=binding.epoch;
    mixer_fx_fixture_position(epoch,123,7,8,0,0,0);mixer_runtime_ui_tick();assert(automatic);
    real_block(epoch,123,7,8,0,0,0);mixer_session_ui_tick(automatic);assert(mixer_session_status(automatic)==1);
    fx_bench_active(epoch);

    verify_profile_activity();

    assert(!fclose(fx_pcm_dump));

    mixer_runtime_ui_stop();

    assert(!automatic);

    mixer_fx_fixture_end();

    release_collections();

    unsigned created,destroyed,processed;

    mixer_fx_fixture_counts(
        &created,&destroyed,&processed);

    assert(created==destroyed);

    if(bench_effects)
        assert(created>0&&processed>0);
    else
        assert(created==0&&processed==0);

    printf(
        "BENCH_LIFECYCLE created=%u destroyed=%u "
        "processed=%u\n",
        created,destroyed,processed
    );

    puts("PASS scalable native FX benchmark");
    return 0;
}
