#define _GNU_SOURCE
/* Song stems use the stock offline timeline and an independent Mixer.
 * Silent buses do not allocate files. Output contains Tracks A–H and
 * Master Direct when audible, alongside the native mixdown WAV. */
#include "mixer_stems.h"
#include "pad_freeze_native.h"
#include "arrange_export_private.h"
#pragma weak am_arrange_export_private_count
#pragma weak am_arrange_export_private_close
#pragma weak am_pad_freeze_native_active
#pragma weak am_pad_freeze_native_close
#ifdef MPC_EARLY_STARTUP
#include "startup_project.h"
#endif

#include "mixer_live.h"
#include "arrange_audio_clock.h"
#include "mixer_archive.h"
#include "fx_native.h"
#ifdef MPC_SYNTH_CHANNELS_TRIAL
#include "pattern_tools.h"
#pragma weak pt_arr_synth_channels
#endif
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define STEM_FILES 9u /* Tracks A-H and Master Direct */
#define OFFLINE_CAPACITY 8192u
struct stem_writer {FILE*file;uint64_t frames;};
struct stems_job {
    struct mixer_live*live;
    struct mixer_project project;
    struct fx_native_context fx;
    unsigned rate;
    uint64_t valid_blocks,missing_blocks,frames;
    struct stem_writer writer[STEM_FILES];
    char folder[1024],native_file[1100];
    void *context,*native_writer;
    int failed,resample,seq;
};
extern _Thread_local const float *mixer_live_out_l,*mixer_live_out_r;
extern _Thread_local unsigned mixer_live_out_frames;
static char resample_mix_file[1100];
#define RESAMPLE_MIX_FILE resample_mix_file
const char*mixer_resample_file(void){return resample_mix_file[0]?resample_mix_file:NULL;}
extern unsigned mixer_route_last_reject(void),mixer_route_last_target(void);
static uintptr_t image;
static _Atomic unsigned armed;
static pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
static struct stems_job*job;            /* under mutex */
static _Thread_local void *song_context;
static void (*native_writer_close)(void*);
static _Atomic unsigned job_open;
static _Atomic unsigned resample_mixed;
static char last_folder[1024];
static _Atomic unsigned finished_count, failed_count;

static void put16(FILE*f,unsigned v){fputc((int)(v&255),f);fputc((int)((v>>8)&255),f);}
static void put32(FILE*f,uint32_t v){put16(f,v&0xffff);put16(f,v>>16);}
static void wav_header(FILE*f,unsigned rate,uint64_t frames)
{
    uint32_t data=(uint32_t)(frames*6);
    fwrite("RIFF",1,4,f);put32(f,36+data);fwrite("WAVEfmt ",1,8,f);put32(f,16);put16(f,1);put16(f,2);
    put32(f,rate);put32(f,rate*6);put16(f,6);put16(f,24);fwrite("data",1,4,f);put32(f,data);
}
/* "<song>_track A_<track name>.wav" (name only when the Track was renamed), "<song>_Master.wav". */
static void stem_clean_name(char*out,size_t size,const char*name)
{
    size_t n=0;
    for(;*name&&n+1<size;++name){
        unsigned char c=(unsigned char)*name;
        out[n++]=(c<32||strchr("/\\:*?\"<>|",c))?'_':(char)c;
    }
    while(n&&(out[n-1]==' '||out[n-1]=='.'))--n;
    out[n]=0;
}
static int stem_file_path(char*out,size_t size,const struct stems_job*j,unsigned i)
{
    if(!out||!size||!j||i>=STEM_FILES)return 0;
    const char *base_name=strrchr(j->folder,'/');base_name=base_name?base_name+1:j->folder;
    int n;
    if(i==8)n=snprintf(out,size,"%s/%s_Master.wav",j->folder,base_name);
    else{
        char given[MIXER_NAME_BYTES+1],standard[MIXER_NAME_BYTES+1];
        stem_clean_name(given,sizeof(given),j->project.track[i].name);
        snprintf(standard,sizeof(standard),"Track %c",'A'+(int)i);
        if(given[0]&&strcmp(given,standard))n=snprintf(out,size,"%s/%s_track %c_%s.wav",j->folder,base_name,'A'+(int)i,given);
        else n=snprintf(out,size,"%s/%s_track %c.wav",j->folder,base_name,'A'+(int)i);
    }
    return n>0&&(size_t)n<size;
}
static int write_block(struct stem_writer*w,const float*l,const float*r,unsigned frames)
{
    if(!w->file)return 0;
    if(w->frames + frames > (UINT32_MAX-36u)/6u){
        fprintf(stderr,"STEMS WAV_4GB_LIMIT\n");return 0;
    }
    unsigned char buffer[6*256];unsigned done=0;
    while(done<frames){unsigned n=frames-done;if(n>256)n=256;
        for(unsigned i=0;i<n;++i)for(unsigned c=0;c<2;++c){
            float v=c?(r?r[done+i]:0.f):(l?l[done+i]:0.f);
            v=v==v?(v>1?1:v<-1?-1:v):0;
            int32_t s=(int32_t)lrintf(v*8388607.f);unsigned char*o=buffer+i*6+c*3;
            o[0]=(unsigned char)(s&255);o[1]=(unsigned char)((s>>8)&255);o[2]=(unsigned char)((s>>16)&255);}
        if(fwrite(buffer,6,n,w->file)!=n){
            fprintf(stderr,"STEMS WRITE_ERROR\n");return 0;
        }
        w->frames+=n;done+=n;}
    return 1;
}
static int write_stem(struct stems_job *j,unsigned bus,const struct mixer_pcm_view *view,unsigned count)
{
    struct stem_writer *w=j->writer+bus;
    if(!w->file){
        if(j->frames+count>(UINT32_MAX-36u)/6u)return 0;
        unsigned first=0;
        while(first<count&&fabsf(view->channel[0][first])<0.5f/8388607.f&&
              fabsf(view->channel[1][first])<0.5f/8388607.f)++first;
        if(first==count)return 1;
        char path[1100];
        if(!stem_file_path(path,sizeof(path),j,bus))return 0;
        w->file=fopen(path,"wbx");
        if(!w->file)return 0;
        wav_header(w->file,j->rate,0);
        /* Backfill the common timeline when a bus first becomes audible. */
        static const unsigned char silence[4096*6];
        while(w->frames<j->frames){
            uint64_t left=j->frames-w->frames;
            unsigned n=left>4096?4096:(unsigned)left;
            if(fwrite(silence,6,n,w->file)!=n)return 0;
            w->frames+=n;
        }
    }
    return write_block(w,view->channel[0],view->channel[1],count);
}
static int close_job(struct stems_job*j,int success)
{
    if(!j)return 0;
    unsigned files=0;
    for(unsigned i=0;i<STEM_FILES;++i)if(j->writer[i].file){
        ++files;
        FILE *f=j->writer[i].file;
        if(fseek(f,0,SEEK_SET))success=0;
        else wav_header(f,j->rate,j->writer[i].frames);
        if(fflush(f)||ferror(f)||fsync(fileno(f)))success=0;
        if(fclose(f))success=0;
    }
    if(success&&j->folder[0]&&j->native_file[0]){
        /* The stock mixdown belongs in the song folder as its Master; never leave it in Export (Internal). */
        char target[1100];const char *name=strrchr(j->folder,'/')+1;
        int n=snprintf(target,sizeof(target),"%s/%s_Master.wav",j->folder,name);
        if(n>0&&(size_t)n<sizeof(target)&&access(target,F_OK)==0)n=snprintf(target,sizeof(target),"%s/%s_Mixdown.wav",j->folder,name);
        if(n>0&&(size_t)n<sizeof(target)){
            if(rename(j->native_file,target)==0)fprintf(stderr,"STEMS MIXDOWN_MOVED %s\n",target);
            else{
                FILE*in=fopen(j->native_file,"rb"),*out=in?fopen(target,"wbx"):NULL;int ok=in&&out;
                char buf[65536];size_t got;
                while(ok&&(got=fread(buf,1,sizeof(buf),in))>0)if(fwrite(buf,1,got,out)!=got)ok=0;
                if(in){if(ferror(in))ok=0;if(fclose(in))ok=0;}
                if(out){if(fflush(out)||ferror(out))ok=0;if(fsync(fileno(out)))ok=0;if(fclose(out))ok=0;}
                if(ok){unlink(j->native_file);fprintf(stderr,"STEMS MIXDOWN_COPIED %s\n",target);}
                else{success=0;fprintf(stderr,"STEMS MIXDOWN_MOVE_FAILED errno=%d\n",errno);if(out)unlink(target);}
            }
        }
    }
    if(!success&&j->folder[0]){
        for(unsigned i=0;i<STEM_FILES;++i){
            char path[1100];
            if(stem_file_path(path,sizeof(path),j,i))unlink(path);
        }
        rmdir(j->folder);
    }
    if(success&&!files&&!j->resample){
        rmdir(j->folder);
        fprintf(stderr,"STEMS NO_AUDIBLE_TRACKS\n");
        success=0;
    }
    if(j->resample)atomic_store(&resample_mixed,success&&!j->failed&&j->valid_blocks&&!j->missing_blocks);
    if(j->resample)fprintf(stderr,"RESAMPLE_MIX END success=%d frames=%llu valid=%llu missing=%llu\n",success,(unsigned long long)j->frames,(unsigned long long)j->valid_blocks,(unsigned long long)j->missing_blocks);
    if(j->folder[0])fprintf(stderr,"STEMS %s folder=%s files=%u frames=%llu valid=%llu missing=%llu\n",
        success?"SAVED":"INCOMPLETE",j->folder,files,(unsigned long long)j->frames,
        (unsigned long long)j->valid_blocks,(unsigned long long)j->missing_blocks);
    mixer_live_destroy(j->live);free(j);
    return success;
}
/* Stock 2114c00 fills PositionInfo at context+8 before each Song block. */
static int stem_position(void*user,void*out,uint64_t*block)
{
    const struct stems_job*j=user;
    memcpy(out,(char*)j->context+8,88);
    *block=j->frames;
    return 1;
}
static int auxiliary_native_fx(const struct mixer_project*p){
    (void)p;
    if(am_pad_freeze_native_active&&am_pad_freeze_native_active())return 0;
#ifdef MPC_MULTI_INPUT_STAGE2
    for(unsigned i=0;i<MIXER_SOURCES;++i)if(!p->source[i].fx_bypass)
        for(unsigned n=0;n<p->source[i].fx.count;++n)
            if(p->source[i].fx.stage[n].kind==FX_STAGE_NATIVE)return 1;
#endif
#ifdef MPC_SYNTH_CHANNELS_TRIAL
    if(pt_arr_synth_channels){struct am_synth_channel channels[AM_SYNTH_CHANNELS];uint64_t epoch=0;
        int count=pt_arr_synth_channels(channels,AM_SYNTH_CHANNELS,&epoch);
        for(int i=0;i<count&&i<(int)AM_SYNTH_CHANNELS;++i)if(!channels[i].fx_bypass)
            for(unsigned n=0;n<channels[i].fx.count;++n)
                if(channels[i].fx.stage[n].kind==FX_STAGE_NATIVE)return 1;
    }
#endif
    return 0;
}
static void offline_fail(struct stems_job*j,const char*reason){
    j->failed=1;
    __atomic_store_n((unsigned char*)j->context+0xa18,1,__ATOMIC_RELEASE);
    fprintf(stderr,"SONG_EXPORT FAILED reason=%s frames=%llu\n",reason,(unsigned long long)j->frames);
}
static void begin_resample(void*,void*,unsigned);
#ifdef MPC_ARRANGE_PCM_TRIAL
extern int step_native_arrange_audio_export(void);
#endif
static void begin(void *context,void *writer,const char *path,unsigned rate,int with_fx)
{
    if(!mixer_stems_available()||atomic_load(&job_open))return;
    char full[1024];
    if(!path||path[0]!='/'||strnlen(path,sizeof(full))>=sizeof(full)){
        fprintf(stderr,"STEMS INVALID_EXPORT_PATH\n");return;
    }
    char redirected[1024];
    snprintf(redirected,sizeof(redirected),"%s",path);
#ifdef MPC_EARLY_STARTUP
    static const char export_path[]="/data/UserContent/Samples/User/Export/";
    if(!startup_song_export_target(path,redirected,sizeof(redirected))){
        fprintf(stderr,"STEMS SD_EXPORT_UNAVAILABLE path=%s prefix_ok=%d\n",path,!strncmp(path,export_path,sizeof(export_path)-1));return;
    }
#endif
    snprintf(full,sizeof(full),"%s",redirected);
    char*slash=strrchr(full,'/'),*dot=strrchr(full,'.');
    if(!slash||!slash[1]){fprintf(stderr,"STEMS INVALID_EXPORT_NAME\n");return;}
    if(dot&&dot>slash)*dot=0;
    slash=strrchr(full,'/');
    const char*base_name=slash+1;
    if(!*base_name||strlen(full)>840||strlen(base_name)>100){fprintf(stderr,"STEMS NAME_TOO_LONG\n");return;}
    struct stems_job*j=calloc(1,sizeof(*j));if(!j)return;
    uint64_t revision=0;unsigned mode=0;
    if(!mixer_archive_snapshot(&j->project,&revision,&mode)||!mixer_project_valid(&j->project)){
        fprintf(stderr,"STEMS MIXER_SNAPSHOT_UNAVAILABLE\n");free(j);return;
    }
    struct fx_backend backend,*processors=NULL;
    int needs_native=auxiliary_native_fx(&j->project);
    for(unsigned i=0;i<=MIXER_TRACKS;++i){
        struct mixer_channel*ch=i==MIXER_TRACKS?&j->project.master:j->project.track+i;
        if(!with_fx||ch->fx_bypass)ch->fx.count=0;
        for(unsigned slot=0;slot<ch->fx.count;++slot){
            if(ch->fx.stage[slot].kind==FX_STAGE_NATIVE)needs_native=1;
        }
    }
    if(needs_native){
        if(!fx_native_application_formats(image,&j->fx)){
            fprintf(stderr,"STEMS FX_CONTEXT_UNAVAILABLE\n");free(j);return;
        }
        j->context=context;
        j->fx.position=stem_position;j->fx.position_user=j;
        uint64_t block;
        stem_position(j,j->fx.initial_position,&block);
        memcpy(&j->fx.bpm,j->fx.initial_position,8);
        memcpy(&j->fx.numerator,j->fx.initial_position+8,4);
        memcpy(&j->fx.denominator,j->fx.initial_position+12,4);
        fx_native_backend(&j->fx,&backend);processors=&backend;
    }
    j->rate=rate>=8000&&rate<=192000?rate:44100;
    const struct mixer_live_ops*ops=mixer_live_native_ops();
    enum mixer_bus_result error;
    j->live=ops?mixer_live_prepare(&j->project,0,j->rate,OFFLINE_CAPACITY,1,
                                  (void*)1,(void*)1,ops,processors,&error):NULL;
    if(!j->live){fprintf(stderr,"STEMS OFFLINE_PREPARE_FAILED\n");free(j);return;}
    snprintf(j->folder,sizeof(j->folder),"%s",full);
    /* Never overwrite a prior export. The whole folder must be new. */
    if(mkdir(j->folder,0777)){
        fprintf(stderr,"STEMS FOLDER_EXISTS_OR_UNWRITABLE %s errno=%d\n",j->folder,errno);
        j->folder[0]=0;
        close_job(j,0);return;
    }
    j->native_file[0]=0;
#ifdef MPC_EARLY_STARTUP
    if(!startup_song_export_native_file(path,j->native_file,sizeof(j->native_file)))j->native_file[0]=0;
#endif
    j->context=context;
    j->native_writer=writer;
    fprintf(stderr,"STEMS BEGIN folder=%s rate=%u\n",j->folder,j->rate);
    pthread_mutex_lock(&mutex);
    /* Do not steal an active export or overwrite an unfinished job. */
    if(job){pthread_mutex_unlock(&mutex);close_job(j,0);return;}
    job=j;
    snprintf(last_folder,sizeof(last_folder),"%s",j->folder);
    atomic_store(&job_open,1);
    pthread_mutex_unlock(&mutex);
}
/* The stock render frame hook provides the actual export writer and
 * timeline. Source 0 is Song, with a single primary mixdown file. */
void mixer_stems_song_frame(void *context,void *writer,const char *path,unsigned rate)
{
    song_context=context;
    if(!writer)return;
    unsigned request=atomic_exchange(&armed,0);
    if(!request){
#ifdef MPC_ARRANGE_PCM_TRIAL
        if(step_native_arrange_audio_export()&&!atomic_load(&job_open)){
            begin_resample(context,writer,rate);pthread_mutex_lock(&mutex);
            if(job&&job->context==context){job->seq=1;fprintf(stderr,"ARRANGE_AUDIO_EXPORT primary Mixer path\n");}
            else {__atomic_store_n((unsigned char*)context+0xa18,1,__ATOMIC_RELEASE);atomic_fetch_add(&failed_count,1);fprintf(stderr,"ARRANGE_AUDIO_EXPORT preparation failed\n");}
            pthread_mutex_unlock(&mutex);
        }
#endif
        return;
    }
    begin(context,writer,path,rate,request==2);
    if(!atomic_load(&job_open)){__atomic_store_n((unsigned char*)context+0xa18,1,__ATOMIC_RELEASE);atomic_fetch_add(&failed_count,1);}
}

/* Am MOD resample: the stock exporter renders the offline Program; the Mixer processes it
 * exactly as in a Song export (Tracks, Sends, Track FX, Master FX; FX Select ignored) and the
 * processed Master is what the stock writer receives. No stem files are written. */
extern unsigned music_fx_mode_active(void) __attribute__((weak));
int mixer_resample_enabled(void){return image!=0&&music_fx_mode_active&&music_fx_mode_active()==1;}
static void begin_resample(void *context,void *writer,unsigned rate)
{
    struct stems_job*j=calloc(1,sizeof(*j));if(!j)return;
    uint64_t revision=0;unsigned mode=0;
    if(!mixer_archive_snapshot(&j->project,&revision,&mode)||!mixer_project_valid(&j->project)){
        fprintf(stderr,"RESAMPLE_MIX SNAPSHOT_UNAVAILABLE\n");free(j);return;
    }
    if(am_pad_freeze_native_active&&am_pad_freeze_native_active()){
        /* Freeze bakes Pads + Tracks, then the audio block enters Master once. */
        j->project.master.fx.count=0;j->project.master.mix.level_db=0;j->project.master.mix.pan=0;j->project.master.mix.mute=j->project.master.mix.solo=0;
        for(unsigned i=0;i<MIXER_SOURCES;++i)j->project.source[i].fx.count=0;
    }
    struct fx_backend backend,*processors=NULL;int needs_native=auxiliary_native_fx(&j->project);
    for(unsigned i=0;i<=MIXER_TRACKS;++i){
        struct mixer_channel*ch=i==MIXER_TRACKS?&j->project.master:j->project.track+i;
        if(ch->fx_bypass)ch->fx.count=0;
        for(unsigned slot=0;slot<ch->fx.count;++slot)if(ch->fx.stage[slot].kind==FX_STAGE_NATIVE)needs_native=1;
    }
    if(needs_native){
        if(!fx_native_application_formats(image,&j->fx)){fprintf(stderr,"RESAMPLE_MIX FX_CONTEXT_UNAVAILABLE\n");free(j);return;}
        j->context=context;
        j->fx.position=stem_position;j->fx.position_user=j;
        uint64_t block;stem_position(j,j->fx.initial_position,&block);
        memcpy(&j->fx.bpm,j->fx.initial_position,8);
        memcpy(&j->fx.numerator,j->fx.initial_position+8,4);
        memcpy(&j->fx.denominator,j->fx.initial_position+12,4);
        fx_native_backend(&j->fx,&backend);processors=&backend;
    }
    j->rate=rate>=8000&&rate<=192000?rate:44100;
    const struct mixer_live_ops*ops=mixer_live_native_ops();enum mixer_bus_result error;
    j->live=ops?mixer_live_prepare(&j->project,0,j->rate,OFFLINE_CAPACITY,1,(void*)1,(void*)1,ops,processors,&error):NULL;
    if(!j->live){fprintf(stderr,"RESAMPLE_MIX OFFLINE_PREPARE_FAILED\n");free(j);return;}
    {const char*want=NULL;memcpy(&want,(char*)writer+0xd8,sizeof(want));
     size_t n=want?strnlen(want,1000):0;resample_mix_file[0]=0;
     if(want&&n>4&&n<1000&&!strcmp(want+n-4,".wav"))snprintf(resample_mix_file,sizeof(resample_mix_file),"%.*s-Track-AmMix.wav",(int)(n-4),want);}
    j->resample=1;j->context=context;j->native_writer=writer;atomic_store(&resample_mixed,0);
    fprintf(stderr,"RESAMPLE_MIX BEGIN rate=%u fx_native=%d\n",j->rate,needs_native);
    pthread_mutex_lock(&mutex);
    if(job){pthread_mutex_unlock(&mutex);close_job(j,0);return;}
    job=j;atomic_store(&job_open,1);
    pthread_mutex_unlock(&mutex);
}
/* Native sequence resample: same offline loop as Song, so Tracks, Sends, FX and Master apply.
 * The stock writer receives the processed Master; no sibling file is produced. */
extern void phone_seq_resample_started(void) __attribute__((weak));
void mixer_resample_sequence_frame(void *context,void *writer,unsigned rate)
{
    if(phone_seq_resample_started&&!(am_pad_freeze_native_active&&am_pad_freeze_native_active()))phone_seq_resample_started();
    song_context=context;
    if(!writer||atomic_load(&job_open))return;
    begin_resample(context,writer,rate);
    pthread_mutex_lock(&mutex);
    if(job&&job->context==context){job->seq=1;fprintf(stderr,"RESAMPLE_MIX SEQUENCE rate=%u\n",rate);}
    else if(!job){__atomic_store_n((unsigned char*)context+0xa18,1,__ATOMIC_RELEASE);atomic_fetch_add(&failed_count,1);fprintf(stderr,"RESAMPLE_MIX preparation failed\n");}
    pthread_mutex_unlock(&mutex);
}
int mixer_resample_mixed(void){return atomic_load(&resample_mixed)!=0;}
void mixer_resample_frame(void *context,void *writer,unsigned rate)
{
    song_context=context;
    if(!writer||atomic_load(&job_open))return;
    begin_resample(context,writer,rate);
}
extern unsigned music_fx_mode_active(void) __attribute__((weak));
int mixer_stems_available(void){return image!=0&&(!music_fx_mode_active||music_fx_mode_active());}
void mixer_stems_disarm(void){
    unsigned was_armed=atomic_exchange_explicit(&armed,0u,memory_order_acq_rel);
    if(was_armed)fprintf(stderr,"STEMS DISARM previous=1\n");
}
void mixer_stems_arm(int with_fx){if(mixer_stems_available())atomic_store(&armed,with_fx?2u:1u);fprintf(stderr,"STEMS ARMED available=%d\n",mixer_stems_available());}
int mixer_stems_armed(void){return atomic_load(&armed)!=0;}
const char*mixer_stems_last_folder(void){return last_folder;}
unsigned mixer_stems_finished(void){return atomic_load(&finished_count);}
unsigned mixer_stems_failed(void){return atomic_load(&failed_count);}
int mixer_stems_offline_block(void*engine,void*clock,unsigned frames,uintptr_t program_vptr)
{
    if(!song_context||!atomic_load(&job_open))return 0;
    pthread_mutex_lock(&mutex);
    struct stems_job*j=job;
    if(!j||j->context!=song_context){
        pthread_mutex_unlock(&mutex);return 0;
    }
    if(!frames||frames>OFFLINE_CAPACITY){offline_fail(j,"invalid buffer size");pthread_mutex_unlock(&mutex);return 1;}
    /* Native writes only the remaining frames from the last render block. */
    uint64_t remaining;
    memcpy(&remaining,(char*)song_context+0x9f8,sizeof(remaining));
    unsigned count=remaining<frames?(unsigned)remaining:frames;
    mixer_live_rebind(j->live,engine,NULL);
    int applied;
#ifdef MPC_ARRANGE_PCM_TRIAL
    if(step_native_arrange_audio_export()){
        _Alignas(8) unsigned char position[88];
        applied=am_arrange_audio_export_position(position,(char*)j->context+8,j->rate,j->frames)?mixer_live_render_offline_at(j->live,engine,clock,frames,program_vptr,position):0;
    }
    else
#endif
    applied=mixer_live_render_offline(j->live,engine,clock,frames,program_vptr);
    int valid=applied&&mixer_live_out_frames==frames;
    if(am_arrange_export_private_count)count=am_arrange_export_private_count(count);
    if(!valid)offline_fail(j,"offline Mixer did not produce the full block");
    if(j->resample&&!j->seq&&applied&&mixer_live_out_frames==frames){
        struct stem_writer*w=j->writer+8;
        if(!w->file&&!j->failed){w->file=fopen(RESAMPLE_MIX_FILE,"wb");if(w->file)wav_header(w->file,j->rate,0);else j->failed=1;}
        if(w->file&&!j->failed&&!write_block(w,mixer_live_out_l,mixer_live_out_r,count))j->failed=1;
    }
    for(unsigned bus=0;!j->resample&&bus<STEM_FILES;++bus){
        struct mixer_pcm_view view;
        if(!applied||!mixer_live_bus_view(j->live,bus,&view)||view.frames!=frames){
            valid=0;
            continue;
        }
        if(!j->failed)j->failed=!write_stem(j,bus,&view,count);
    }
    if(j->failed&&!__atomic_load_n((unsigned char*)j->context+0xa18,__ATOMIC_ACQUIRE))offline_fail(j,"WAV write failed");
    j->frames+=count;
    if(valid)++j->valid_blocks;
    else ++j->missing_blocks;
    pthread_mutex_unlock(&mutex);
    return 1;
}
static void writer_close(void *writer)
{
    if(am_arrange_export_private_close)am_arrange_export_private_close(writer);
    if(am_pad_freeze_native_close)am_pad_freeze_native_close(writer);
    if(!song_context||!atomic_load(&job_open)){
        native_writer_close(writer);
        return;
    }
    pthread_mutex_lock(&mutex);
    struct stems_job *j=job;
    if(!j||j->native_writer!=writer||j->context!=song_context){
        pthread_mutex_unlock(&mutex);
        native_writer_close(writer);
        return;
    }
    uint64_t remaining,position;
    memcpy(&remaining,(char*)song_context+0x9f8,sizeof(remaining));
    memcpy(&position,(char*)writer+0xe0,sizeof(position));
    unsigned cancelled=__atomic_load_n((unsigned char*)song_context+0xa18,__ATOMIC_ACQUIRE);
    /* Read progress before native close resets the writer. Cancellation,
     * missing PCM and short writes invalidate Mixdown just as they do Stems. */
    int complete=!cancelled&&!remaining&&position==j->frames&&
                 !j->failed&&j->valid_blocks&&!j->missing_blocks;
    int resample=j->resample;
    native_writer_close(writer);
    int success=close_job(j,complete);
    if(!success)atomic_fetch_add(&failed_count,1);
    else if(!resample)atomic_fetch_add(&finished_count,1);
    job=NULL;
    song_context=NULL;
    atomic_store(&job_open,0);
    pthread_mutex_unlock(&mutex);
}

int mixer_stems_install(uintptr_t base)
{
    if(image)return image==base;
    const uintptr_t entry=base+0x18b4500;
    const uint32_t expected[6]={0xd503233f,0xd101c3ff,0xa9017bfd,0x910043fd,0xa90463f7,0xaa0003f7};
    if(sysconf(_SC_PAGESIZE)!=4096||memcmp((void*)entry,expected,sizeof(expected)))return 0;
    unsigned char *memory=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(memory==MAP_FAILED)return 0;
    /* BTI, six PC-independent instructions, absolute continuation. */
    uint32_t code[10]={0xd503245f};
    memcpy(code+1,expected,sizeof(expected));
    code[7]=0x58000070;
    code[8]=0xd61f0200;
    uintptr_t next=entry+24;
    memcpy(memory,code,sizeof(code));
    memcpy(memory+40,&next,8);
    __builtin___clear_cache((char*)memory,(char*)memory+48);
    if(mprotect(memory,4096,PROT_READ|PROT_EXEC)){munmap(memory,4096);return 0;}
    native_writer_close=(void*)memory;
    void *page=(void*)(entry&~(uintptr_t)4095);
    if(mprotect(page,4096,PROT_READ|PROT_WRITE)){munmap(memory,4096);return 0;}
    uint32_t jump[4]={0xd503245f,0x58000070,0xd61f0200,0xd503201f};
    void *target=writer_close;
    memcpy((void*)entry,jump,sizeof(jump));
    memcpy((void*)(entry+16),&target,sizeof(target));
    __builtin___clear_cache((char*)entry,(char*)entry+24);
    if(mprotect(page,4096,PROT_READ|PROT_EXEC))_exit(121);
    image=base;
    fprintf(stderr,"MIXER_STEMS INSTALLED\n");
    return 1;
}
