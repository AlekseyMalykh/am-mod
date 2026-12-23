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

static void fx_profile_align(uint64_t epoch)
{
    uint64_t stats[9];

    assert(mixer_live_profile_read(stats));

    unsigned count=0;

    while(stats[0]&15u){
        real_block(epoch,123,7,8,0,0,0);
        assert(mixer_live_profile_read(stats));
        assert(++count<=15);
    }
}

static unsigned fx_test_pcm_mode;

static int fx_test_voice_chunk(
    void*voice,unsigned frames,unsigned offset)
{
    int result=voice_chunk(voice,frames,offset);

    if(!fx_test_pcm_mode)return result;

    unsigned p=0;
    while(p<3&&voice!=voices[p])++p;
    assert(p<3);

    void*b=ops.buffer(instruments[p],0);
    float**pcm=F(b,16,float**);

    for(unsigned i=offset;i<offset+frames;++i){
        switch(fx_test_pcm_mode){
        case 1:
            pcm[0][i]=0.f;
            pcm[1][i]=0.f;
            break;
        case 2:
            pcm[0][i]=-0.f;
            pcm[1][i]=-0.f;
            break;
        case 3:
            pcm[0][i]=1e-12f;
            pcm[1][i]=1e-12f;
            break;
        case 4:
            pcm[0][i]=0.f;
            pcm[1][i]=.01f;
            break;
        default:
            assert(0);
        }
    }

    return result;
}

static void fx_test_track_row(uint64_t out[7])
{
    unsigned found=0;

    for(unsigned i=0;i<AM_FX_PROFILE_SLOTS;++i){
        uint64_t row[7];

        if(!am_fx_profile_read(i,row))continue;

        if((row[0]>>40)==1 &&
           ((row[0]>>36)&15)==0 &&
           ((row[0]>>32)&15)==FX_STAGE_NATIVE &&
           (uint32_t)row[0]==0x61465444){

            memcpy(out,row,sizeof row);
            ++found;
        }
    }

    assert(found==1);
}

static void fx_profile_silence_test(uint64_t epoch)
{
    const char*names[]={
        "normal",
        "digital zero",
        "negative zero",
        "very low signal",
        "right channel only"
    };

    service(0x221ee10,fx_test_voice_chunk);

    for(unsigned mode=0;mode<5;++mode){
        fx_test_pcm_mode=mode;

        /* Allow the preceding input state to settle. */
        for(unsigned i=0;i<16;++i)
            real_block(epoch,123,7,8,0,0,0);

        uint64_t before[7],after[7];
        fx_test_track_row(before);

        for(unsigned i=0;i<32;++i)
            real_block(epoch,123,7,8,0,0,0);

        fx_test_track_row(after);

        uint64_t calls=after[1]-before[1];
        uint64_t frames=after[2]-before[2];
        uint64_t silent=after[3]-before[3];

        printf(
            "FX_SILENCE mode=%s calls=%llu "
            "frames=%llu silent=%llu\n",
            names[mode],
            (unsigned long long)calls,
            (unsigned long long)frames,
            (unsigned long long)silent);

        assert(calls==2*((N+255)/256));
        assert(frames==2*N);
        assert(silent==((mode==1||mode==2)?calls:0));
    }

    fx_test_pcm_mode=0;
    service(0x221ee10,voice_chunk);

    assert(am_fx_profile_dropped()==0);

    puts("PASS FX profiler silence classification");
}

static void fx_profile_test(uint64_t epoch)
{
    assert(am_fx_profile_read);
    assert(am_fx_profile_dropped);

    uint64_t invalid[7]={0};
    assert(!am_fx_profile_read(AM_FX_PROFILE_SLOTS,invalid));
    assert(!am_fx_profile_read(0,NULL));

    uint64_t before[7],after[7];
    fx_profile_totals(before);

    unsigned sampled=0;

    for(unsigned i=0;i<32;++i){
        uint64_t a[7],b[7],offline[7];

        fx_profile_totals(a);

        real_block(epoch,123,7,8,0,0,0);

        fx_profile_totals(b);

        if(b[1]>a[1]){
            ++sampled;

            assert(b[1]-a[1]==2*((N+255)/256));
            assert(b[2]-a[2]==2*N);
        }

        live_fixture();
        run_live();

        fx_profile_totals(offline);
        assert(!memcmp(b,offline,sizeof b));
    }

    fx_profile_totals(after);

    assert(sampled==2);
    assert(after[1]-before[1]==4*((N+255)/256));
    assert(after[2]-before[2]==4*N);

    unsigned track=0,master=0;

    for(unsigned i=0;i<AM_FX_PROFILE_SLOTS;++i){
        uint64_t r[7];

        if(!am_fx_profile_read(i,r))continue;

        unsigned bus=(unsigned)(r[0]>>40)-1;
        unsigned slot=(unsigned)((r[0]>>36)&15);
        unsigned kind=(unsigned)((r[0]>>32)&15);
        uint32_t id=(uint32_t)r[0];

        assert(slot==0);
        assert(kind==FX_STAGE_NATIVE);

        if(bus==0&&id==0x61465444)track=1;
        else if(bus==8&&id==0x61464c6d)master=1;
        else assert(0);

        printf("FX_PROFILE_TEST bus=%u slot=%u id=%08x "
               "calls=%llu frames=%llu silent=%llu\n",
               bus,slot,id,
               (unsigned long long)r[1],
               (unsigned long long)r[2],
               (unsigned long long)r[3]);
    }

    assert(track&&master);
    assert(am_fx_profile_dropped()==0);

    printf("PASS FX slot profiler: sampled=%u/32 "
           "Track/Master identity, exact calls/frames, "
           "bounded snapshots, offline isolation\n",sampled);
}

static void key(struct mixer_control *control,enum mixer_action action,uint64_t ticket)
{assert(mixer_control_button(control,action,1,ticket)&&mixer_control_button(control,action,0,ticket));}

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
    fx_profile_active_export(epoch);

    mixer_runtime_ui_tick();
    assert(automatic);

    for(unsigned i=0;i<8;++i){
        if(mixer_session_status(automatic)==1)
            break;

        real_block(epoch,123,7,8,0,0,0);
        mixer_session_ui_tick(automatic);
        mixer_runtime_ui_tick();

        assert(automatic);

        printf("FX_POST_EXPORT_RECOVERY block=%u status=%d\n",
               i+1,mixer_session_status(automatic));
    }

    assert(mixer_session_status(automatic)==1);

    puts("PASS Live Session ready before post-export FX editing");


    struct mixer_control*c=mixer_session_control(automatic);assert(mixer_control_open(c,1,0));uint64_t ticket=mixer_control_ticket(c);
    fx_profile_test(epoch);
    fx_profile_silence_test(epoch);
    mixer_control_set_fx_editing(c,1);
    float dry[N];memcpy(dry,root_pcm[0],sizeof(dry));
    assert(mixer_control_button(c,MIXER_KNOB,1,ticket)&&mixer_control_button(c,MIXER_KNOB,0,ticket));
    key(c,MIXER_SELECT,ticket);
    fx_profile_align(epoch);

    uint64_t cross_before[7],cross_after[7];

    fx_test_track_row(cross_before);

    assert(mixer_control_cc(c,0x10,127,ticket));
    mixer_session_ui_tick(automatic);
    mixer_runtime_ui_tick();

    assert(mixer_archive_snapshot(&saved,&revision,&mode)&&
           saved.track[0].fx.stage[0].parameter[0]==0);

    real_block(epoch,137,6,8,48000,1,2.0);

    fx_test_track_row(cross_after);

    uint64_t cross_calls=cross_after[1]-cross_before[1];
    uint64_t cross_frames=cross_after[2]-cross_before[2];

    printf("FX_CROSSFADE calls=%llu frames=%llu "
           "steady_calls=%u steady_frames=%u\n",
           (unsigned long long)cross_calls,
           (unsigned long long)cross_frames,
           (unsigned)((N+255)/256),
           (unsigned)N);

    assert(cross_calls>(N+255)/256);
    assert(cross_frames==N+960);
    assert(cross_calls==13);
    assert(am_fx_profile_dropped()==0);

    puts("PASS FX profiler crossfade accounts for both processors");

    mixer_runtime_ui_tick();
    mixer_session_ui_tick(automatic);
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
    
    /* Both chains are bypassed and their transition has settled. */
    for(unsigned i=0;i<16;++i)
        real_block(epoch,97,3,4,0,1,0);

    uint64_t bypass_before[7],bypass_after[7];

    fx_profile_totals(bypass_before);

    for(unsigned i=0;i<32;++i){
        real_block(epoch,97,3,4,0,1,0);
        compare_pcm(root_pcm[0],native_dry[0],1);
        compare_pcm(root_pcm[1],native_dry[1],1);
    }

    fx_profile_totals(bypass_after);

    assert(!memcmp(bypass_before,bypass_after,
                   sizeof bypass_before));

    assert(am_fx_profile_dropped()==0);

    puts("PASS FX profiler stable chain bypass and dry PCM");

    assert(!mixer_control_button(c,MIXER_NATIVE_MODE,1,ticket));real_block(epoch,97,3,4,0,1,0);
    mixer_runtime_ui_tick();assert(automatic&&mixer_session_status(automatic)==1);
    mixer_runtime_ui_stop();assert(!automatic);mixer_fx_fixture_end();release_collections();
    mixer_fx_fixture_counts(&created,&destroyed,&processed);
    assert(created&&created==destroyed&&processed>8);
    printf("PASS Mixer native FX: automatic saved Tube Drive, actual factories/DSP/clock, parameter audio->archive ack, live BPM/meter/Stop/loop offsets, closed UI audio, off-audio prepare/destruction; %u instances/%u process calls; native allocation and mutex imports guarded; fixture app services, no hardware\n",created,processed);
    return 0;
}
