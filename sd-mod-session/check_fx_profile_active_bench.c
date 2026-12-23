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

static void verify_profile_activity(void)
{
    uint64_t general[9]={0};
    uint64_t fx_calls=0;
    uint64_t fx_frames=0;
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
            assert(fx_count>0&&fx_calls>0&&fx_frames>0);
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
        FX_BENCH_BLOCKS*2*((N+255)/256));

    qsort(elapsed,FX_BENCH_BLOCKS,
          sizeof elapsed[0],fx_bench_compare);

    printf(
        "ACTIVE_FX_BENCH mode=%u frames=%u "
        "rate=48000 effects=2 blocks=%u "
        "mean_us=%.3f median_us=%.3f "
        "p95_us=%.3f p99_us=%.3f "
        "max_us=%.3f process_calls=%u\n",

        test_profile_mode,
        (unsigned)N,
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
static void key(struct mixer_control *control,enum mixer_action action,uint64_t ticket)
{assert(mixer_control_button(control,action,1,ticket)&&mixer_control_button(control,action,0,ticket));}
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
    service(0x220a4a0,reset_engine);service(0x2226d10,events);service(0x18c6990,render_list);service(0x221ee10,voice_chunk);
    service(0x2760ae0,native_source);assert(pad_eq_native_install(base));use_voice_pcm=1;live_caller_fixture();
    mixer_archive_init(base);struct mixer_project model,saved;uint64_t revision;unsigned mode;
    assert(mixer_archive_snapshot(&model,&revision,&mode));model.output[0]=1;
    model.track[0].fx.count=1;assert(fx_catalog_stage(index_of_fx(0x61465444),48000,model.track[0].fx.stage));
    model.master.fx.count=1;assert(fx_catalog_stage(index_of_fx(0x61464c6d),48000,model.master.fx.stage));
    assert(mixer_archive_replace(&model,revision)==MIXER_EDIT_OK);mixer_runtime_ui_tick();
    real_block(1,123,7,8,0,0,0);struct mixer_native_binding binding;
    assert(mixer_live_native_binding(&binding)&&binding.clock_valid);uint64_t epoch=binding.epoch;
    float native_dry[2][N];memcpy(native_dry,root_pcm,sizeof(native_dry));
    mixer_fx_fixture_position(epoch,123,7,8,0,0,0);mixer_runtime_ui_tick();assert(automatic);
    real_block(epoch,123,7,8,0,0,0);mixer_session_ui_tick(automatic);assert(mixer_session_status(automatic)==1);
    fx_bench_active(epoch);
    struct mixer_control*c=mixer_session_control(automatic);assert(mixer_control_open(c,1,0));uint64_t ticket=mixer_control_ticket(c);
    mixer_control_set_fx_editing(c,1);
    float dry[N];memcpy(dry,root_pcm[0],sizeof(dry));
    assert(mixer_control_button(c,MIXER_KNOB,1,ticket)&&mixer_control_button(c,MIXER_KNOB,0,ticket));
    key(c,MIXER_SELECT,ticket);
    assert(mixer_control_cc(c,0x10,127,ticket));mixer_session_ui_tick(automatic);mixer_runtime_ui_tick();
    assert(mixer_archive_snapshot(&saved,&revision,&mode)&&saved.track[0].fx.stage[0].parameter[0]==0);
    real_block(epoch,137,6,8,48000,1,2.0);mixer_runtime_ui_tick();mixer_session_ui_tick(automatic);
    assert(mixer_archive_snapshot(&saved,&revision,&mode)&&saved.track[0].fx.stage[0].parameter[0]==1);
    double difference=0;for(unsigned i=240;i<N;++i)difference+=fabs(root_pcm[0][i]-dry[i]);assert(difference>1e-4);
    /* Stop holds position, loops may repeat exactly the same native frame;
     * each real callback still starts at offset zero in every native FX. */
    for(unsigned i=0;i<4;++i)real_block(epoch,97,3,4,1234,1,7.25);
    for(unsigned i=0;i<3;++i)real_block(epoch,97,3,4,1234,0,7.25);
    struct mixer_fx_monitor signal;
    assert(mixer_live_fx_monitor(mixer_session_live(automatic),0,0,&signal));
    assert(signal.input_peak>0&&signal.output_peak>0);
    /* Every supported native catalog entry runs through the same live graph,
     * Track and Master together. Factories/delete/imports are guarded on RT. */
    for(unsigned i=1;i<fx_catalog_count();++i){
      const struct fx_catalog_entry *entry=fx_catalog_at(i);
      for(unsigned variant=0;variant<3;++variant){

        pcm_fx_id=entry->id;
        pcm_fx_name=entry->name;
        pcm_fx_variant=(int)variant;


        key(c,MIXER_B1,ticket);
        key(c,MIXER_ERASE,ticket);key(c,MIXER_B3,ticket);
        key(c,MIXER_SELECT,ticket);
        assert(mixer_control_cc(c,0x64,i,ticket));key(c,MIXER_SELECT,ticket);
        key(c,MIXER_SELECT,ticket);
        /* Exercise both normalized boundaries through the actual paged UI,
         * then factory defaults. This includes first process after prepare. */
        if(variant<2){
            for(unsigned page=0;page<fx_catalog_page_count(entry);++page){
                if(page)assert(mixer_control_cc(c,0x64,1,ticket));
                for(unsigned layer=0;layer<2;++layer){
                    if(layer&&!fx_catalog_shift_layer(entry,page))continue;
                    mixer_control_button(c,MIXER_SHIFT,layer,ticket);
                    for(unsigned knob=0;knob<3;++knob)
                        if(fx_catalog_parameter_index(entry,page*6+layer*3+knob)>=0&&
                           fx_catalog_parameter_index(entry,page*6+layer*3+knob)<(int)entry->count)
                            assert(mixer_control_cc(c,0x10+knob,variant?127:0,ticket));
                }
                mixer_control_button(c,MIXER_SHIFT,0,ticket);
            }
            mixer_control_button(c,MIXER_SHIFT,0,ticket);
        }
        mixer_session_ui_tick(automatic);mixer_runtime_ui_tick();
        for(unsigned j=0;j<4;++j)real_block(epoch,137,6,8,(int64_t)j*N,1,j*N/48000.*137/60.);
        mixer_runtime_ui_tick();mixer_session_ui_tick(automatic);
        assert(mixer_archive_snapshot(&saved,&revision,&mode)&&saved.track[0].fx.count==1&&saved.track[0].fx.stage[0].native_id==fx_catalog_at(i)->id);
        struct mixer_view_state state;mixer_control_view(c,0,&state);
        assert(mixer_session_status(automatic)==1&&mixer_control_active(c)&&!state.pending);
        for(unsigned p=0;p<entry->count;++p)if(entry->parameter[p]&&*entry->parameter[p])
            assert(saved.track[0].fx.stage[0].parameter[p]==(variant<2?(float)variant:entry->defaults[p]));
      }
        printf("PASS live Mixer native FX defaults/min/max %08x %s\n",entry->id,entry->name);
    }
    pcm_fx_name="post-catalog";
    pcm_fx_variant=-1;
    mixer_fx_fixture_factory_ready(0);
    assert(mixer_control_cc(c,0x10,127,ticket));mixer_session_ui_tick(automatic);mixer_runtime_ui_tick();mixer_session_ui_tick(automatic);
    struct mixer_view_state view;mixer_control_view(c,0,&view);
    assert(!view.pending&&mixer_control_active(c)&&!strcmp(mixer_control_message(c),"FX unavailable"));
    assert(mixer_archive_snapshot(&saved,&revision,&mode)&&saved.track[0].fx.stage[0].parameter[0]==0);
    unsigned before_create,before_delete,before_process;
    mixer_fx_fixture_counts(&before_create,&before_delete,&before_process);
    key(c,MIXER_B1,ticket);assert(mixer_control_cc(c,0x12,127,ticket));
    mixer_session_ui_tick(automatic);mixer_runtime_ui_tick();real_block(epoch,97,3,4,0,1,0);
    mixer_runtime_ui_tick();mixer_session_ui_tick(automatic);
    assert(mixer_archive_snapshot(&saved,&revision,&mode));
    unsigned palette_count=mixer_colour_count();
    assert(palette_count>0&&palette_count<=128);
    printf("PALETTE_CHECK count=%u actual=%06x expected=%06x\n",
           palette_count,saved.track[0].colour,
           mixer_colour_at(palette_count-1));
    fflush(stdout);
    assert(saved.track[0].colour==mixer_colour_at(palette_count-1));
    assert(mixer_control_cc(c,0x14,103,ticket)&&mixer_control_cc(c,0x14,107,ticket));
    mixer_session_ui_tick(automatic);mixer_runtime_ui_tick();real_block(epoch,97,3,4,0,1,0);
    mixer_runtime_ui_tick();mixer_session_ui_tick(automatic);
    assert(mixer_archive_snapshot(&saved,&revision,&mode)&&saved.track[0].mix.level_db==1);
    assert(mixer_control_cc(c,0x14,103,ticket));mixer_session_ui_tick(automatic);mixer_runtime_ui_tick();real_block(epoch,97,3,4,0,1,0);
    mixer_runtime_ui_tick();mixer_session_ui_tick(automatic);
    unsigned after_create,after_delete,after_process;mixer_fx_fixture_counts(&after_create,&after_delete,&after_process);
    assert(after_create==before_create&&after_process>before_process);
    key(c,MIXER_KNOB,ticket);key(c,MIXER_SELECT,ticket);
    mixer_fx_fixture_factory_ready(1);real_block(epoch,97,3,4,0,1,0);
    assert(mixer_control_cc(c,0x10,127,ticket));mixer_session_ui_tick(automatic);mixer_runtime_ui_tick();
    real_block(epoch,97,3,4,N,1,N/48000.*97/60.);mixer_runtime_ui_tick();mixer_session_ui_tick(automatic);
    assert(mixer_archive_snapshot(&saved,&revision,&mode)&&saved.track[0].fx.stage[0].parameter[0]==1);
    unsigned created,destroyed,processed,before;
    mixer_fx_fixture_counts(&created,&destroyed,&before);live_fixture();run_live();mixer_fx_fixture_counts(&created,&destroyed,&processed);assert(processed==before);
    /* A revoked clock must not invent120 BPM or commit an unprocessed edit.
     * After a fresh native observation the saved FX can be prepared again. */
    assert(mixer_control_cc(c,0x10,0,ticket));mixer_session_ui_tick(automatic);mixer_runtime_ui_tick();
    mixer_fx_fixture_clock_ready(0);real_block(epoch,97,3,4,0,1,0);
    mixer_session_owner_tick(automatic);assert(mixer_session_status(automatic)<0);
    assert(mixer_archive_snapshot(&saved,&revision,&mode)&&saved.track[0].fx.stage[0].parameter[0]==1);
    mixer_runtime_ui_tick();assert(!automatic);
    mixer_fx_fixture_clock_ready(1);real_block(epoch,97,3,4,0,1,0);mixer_runtime_ui_tick();assert(automatic);
    real_block(epoch,97,3,4,0,1,0);mixer_session_ui_tick(automatic);c=mixer_session_control(automatic);assert(mixer_control_open(c,1,0));ticket=mixer_control_ticket(c);
    mixer_control_set_fx_editing(c,1);key(c,MIXER_KNOB,ticket);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);key(c,MIXER_B3,ticket);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    assert(mixer_control_pad(c,15,1,ticket)&&mixer_control_pad(c,15,0,ticket));
    mixer_control_button(c,MIXER_SHIFT,1,ticket);key(c,MIXER_B3,ticket);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    mixer_session_ui_tick(automatic);mixer_runtime_ui_tick();real_block(epoch,97,3,4,0,1,0);
    mixer_runtime_ui_tick();mixer_session_ui_tick(automatic);real_block(epoch,97,3,4,0,1,0);
    compare_pcm(root_pcm[0],native_dry[0],1);compare_pcm(root_pcm[1],native_dry[1],1);
    assert(!mixer_control_button(c,MIXER_NATIVE_MODE,1,ticket));real_block(epoch,97,3,4,0,1,0);
    mixer_runtime_ui_tick();assert(automatic&&mixer_session_status(automatic)==1);
    mixer_runtime_ui_stop();assert(!automatic);mixer_fx_fixture_end();release_collections();
    mixer_fx_fixture_counts(&created,&destroyed,&processed);
    assert(created&&created==destroyed&&processed>8);
    printf("PASS Mixer native FX: automatic saved Tube Drive, actual factories/DSP/clock, parameter audio->archive ack, live BPM/meter/Stop/loop offsets, closed UI audio, off-audio prepare/destruction; %u instances/%u process calls; native allocation and mutex imports guarded; fixture app services, no hardware\n",created,processed);

    assert(atomic_load_explicit(
        &rng_calls[RNG_GETVAL][0],
        memory_order_relaxed)==1);

    assert(atomic_load_explicit(
        &rng_calls[RNG_GETVAL][1],
        memory_order_relaxed)==0);

    puts("PASS controlled native random seed");

    verify_profile_activity();
    assert(!fclose(fx_pcm_dump));
    puts("PASS native FX PCM capture");
    return 0;
}
