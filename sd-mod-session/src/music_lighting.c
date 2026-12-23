#define _GNU_SOURCE
#include "music_lighting.h"
#include "music_settings.h"
#include "pad_palette.h"
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

/* Request through the exact native lighting queue used by the layer's own
 * constructor at 0x153ad90..0x153adf4. UI never calls RefreshAll or the final
 * MIDI sender directly. The native +0x48 reference counter keeps the object
 * alive until callback 0x1538cd0 executes and releases that reference.
 * The destructor at 0x1547d44 waits for the same queued references. */
static uintptr_t base;
static pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
#define MAX_LAYERS 8
static struct { void *layer; uint64_t previous,created,native_state,generation; } layers[MAX_LAYERS];
static uint64_t created;
static unsigned records;
#define FIELD(p,off,type) (*(type *)((char *)(p)+(off)))
#define FN(off,type) ((type)(base+(off)))
void music_lighting_init(uintptr_t b) { base=b; }
void music_lighting_created(void *p)
{
    pthread_mutex_lock(&mutex);
    for (unsigned i=0;i<MAX_LAYERS;++i) if (!layers[i].layer || layers[i].layer==p) {
        layers[i].layer=p; layers[i].previous=UINT64_MAX; layers[i].native_state=UINT64_MAX; layers[i].generation=UINT64_MAX; layers[i].created=++created;
        if(records<32)fprintf(stderr,"MUSIC_LIGHTING LAYER_CREATED slot=%u vptr_ok=%d\n",i,FIELD(p,0,uintptr_t)==base+0x6e10a60);
        break;
    }
    pthread_mutex_unlock(&mutex);
}
int music_lighting_levels_state(unsigned *enabled,unsigned *mode,unsigned *origin)
{
    *enabled=*mode=*origin=0;
    int found=0;uint64_t newest=0;unsigned best=0;
    pthread_mutex_lock(&mutex);
    /* Several layer instances can exist (one per screen that built pad
     * lighting). r27q-fix4 device log: in Chop the newest instance stayed
     * 0/1/3 (off) while the pads showed native Chop focus 0xff7700. Prefer
     * the newest ENABLED instance; fall back to the newest one. */
    for(unsigned i=0;i<MAX_LAYERS;++i){
        void *p=layers[i].layer;
        if(!p||FIELD(p,0,uintptr_t)!=base+0x6e10a60)continue;
        void *properties=FIELD(p,0xe8,void*);if(!properties)continue;
        unsigned active=__atomic_load_n((unsigned char*)properties+0x2f8,__ATOMIC_ACQUIRE)&1;
        int type=__atomic_load_n((int*)((char*)properties+0x88),__ATOMIC_ACQUIRE);
        int reference=__atomic_load_n((int*)((char*)properties+0x228),__ATOMIC_ACQUIRE);
        /* Off may reset reference to -1. Never retain a prior enabled mode
         * on that transition, or on an invalid/destroyed native source. */
        unsigned on=active&&type>=0&&type<=9&&reference>=0&&reference<16;
        if(found&&(on<best||(on==best&&layers[i].created<=newest)))continue;
        newest=layers[i].created;best=on;found=1;
        *enabled=on;
        *mode=type>=0&&type<=9?(unsigned)type:0;
        *origin=reference>=0&&reference<16?(unsigned)reference:0;
    }
    pthread_mutex_unlock(&mutex);
    return found;
}
unsigned music_lighting_sample_palette(unsigned source,unsigned bank,unsigned slices,uint64_t lights[16]){
 unsigned on=0,mode=0,origin=0;if(!lights||!music_lighting_levels_state(&on,&mode,&origin)||!on||(mode!=1&&mode!=8))return 0;
 uint64_t snapshot=music_published();
 for(unsigned i=0;i<16;++i){uint64_t light=pad_light(0,0);
  if(source<128){
   if(mode==8){if(bank<8&&bank*16+i<slices)light=pad_light(music_pad_rgb(source),PAD_BRIGHT_CONTENT);}
   else{int replace=0;light=music_pad_light(snapshot,i,(int)origin,&replace);
    if(!replace){uint32_t rgb=base?FN(0x1a4c9d0,uint32_t(*)(uint32_t,float))(0xa000ffu,(float)i/16.f):0;light=pad_light(rgb,1.f);}
   }
  }
  lights[i]=light;
 }
 return mode;
}
static void *layout_properties(void){
    void *properties=NULL;unsigned best=0;uint64_t newest=0;
    pthread_mutex_lock(&mutex);
    for(unsigned i=0;i<MAX_LAYERS;++i){void*p=layers[i].layer;if(!p||FIELD(p,0,uintptr_t)!=base+0x6e10a60)continue;
        void*q=FIELD(p,0xe8,void*);if(!q)continue;
        int mode=FIELD(q,0x88,int),origin=FIELD(q,0x228,int);
        unsigned on=(FIELD(q,0x2f8,unsigned char)&1)&&mode>=0&&mode<=9&&origin>=0&&origin<16;
        if(properties&&(on<best||(on==best&&layers[i].created<=newest)))continue;
        properties=q;best=on;newest=layers[i].created;
    }
    pthread_mutex_unlock(&mutex);
    return properties;
}
int music_lighting_source_select(unsigned source){
    if(source>=128||!base)return 0;
    void *properties=layout_properties();if(!properties)return 0;
    /* SixteenLevelProperties source Property<int>+108/value+158. Updating
     * only the mod's chosen-pad variable leaves the native keyboard sounding
     * its previously selected Sample source. Notify the original listeners. */
    FN(0x15636c0,void(*)(void*,int))((char*)properties+0x108,(int)source);
    music_lighting_request_refresh();
    return FIELD(properties,0x158,int)==(int)source;
}
static int layout_toggle(unsigned mode){
    void *properties=layout_properties();
    if(!properties||!base)return 0;
    int current=FIELD(properties,0x88,int),origin=FIELD(properties,0x228,int);
    unsigned best=(FIELD(properties,0x2f8,unsigned char)&1)&&current>=0&&current<=9&&origin>=0&&origin<16;
    unsigned on=!(best&&FIELD(properties,0x88,int)==(int)mode);
    /* Native observable Property<int>/Property<bool> setters, not raw writes.
     * +0x50 holds the value in each property. Both notify native listeners. */
    if(on){int origin=FIELD(properties,0x228,int);if(origin<0||origin>15)origin=3;
        FN(0x15636c0,void(*)(void*,int))((char*)properties+0x38,(int)mode);
        FN(0x15636c0,void(*)(void*,int))((char*)properties+0x1d8,origin);
    }
    FN(0x13904f0,void(*)(void*,unsigned))((char*)properties+0x2a8,on);
    music_lighting_request_refresh();
    return ((FIELD(properties,0x2f8,unsigned char)&1)==on)&&(!on||FIELD(properties,0x88,int)==(int)mode);
}
int music_lighting_levels_tune_toggle(void){return layout_toggle(1);}
int music_lighting_chop_toggle(void){return layout_toggle(8);}
void music_lighting_destroyed(void *p)
{
    /* Acquire before native destruction changes its vtable or frees fields.
     * Scheduling takes the native lifetime reference while holding this lock. */
    pthread_mutex_lock(&mutex);
    for (unsigned i=0;i<MAX_LAYERS;++i) if (layers[i].layer==p) {
        layers[i].layer=NULL; layers[i].previous=UINT64_MAX;
    }
    pthread_mutex_unlock(&mutex);
}
static _Atomic unsigned refresh_requested;
static uint64_t settle_at;
static uint64_t lighting_now_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_nsec/1000000u;}
void music_lighting_request_refresh(void){__atomic_store_n(&refresh_requested,1,__ATOMIC_RELEASE);}
void music_lighting_tick(void)
{
    /* A native mode transition (Sample -> Chop while a voice still plays)
     * can paint before its new layer has settled. One follow-up RefreshAll
     * 300 ms after any queued transition re-emits the settled state. */
    uint64_t now_tick=lighting_now_ms();
    if(settle_at&&now_tick>=settle_at){settle_at=0;__atomic_store_n(&refresh_requested,1,__ATOMIC_RELEASE);}
    if(__atomic_exchange_n(&refresh_requested,0,__ATOMIC_ACQ_REL)){
        pthread_mutex_lock(&mutex);
        for(unsigned i=0;i<MAX_LAYERS;++i)if(layers[i].layer)layers[i].native_state=UINT64_MAX-1;
        pthread_mutex_unlock(&mutex);
        if (records<32) fprintf(stderr,"MUSIC_LIGHTING REFRESH_REQUESTED\n");
    }
    uint64_t current=music_published()^((uint64_t)!!music_pad_lighting_mode()<<63)^music_mod_settings_snapshot();
    uint64_t generation=music_generation();
    for (unsigned i=0;i<MAX_LAYERS;++i) {
        pthread_mutex_lock(&mutex);
        void *p=layers[i].layer;
        if (!p || FIELD(p,0,uintptr_t)!=base+0x6e10a60) {
            pthread_mutex_unlock(&mutex); continue;
        }
        void *properties=FIELD(p,0xe8,void*);
        if(!properties){pthread_mutex_unlock(&mutex);continue;}
        unsigned enabled=__atomic_load_n((unsigned char*)properties+0x2f8,__ATOMIC_ACQUIRE)&1;
        int mode=__atomic_load_n((int*)((char*)properties+0x88),__ATOMIC_ACQUIRE);
        int origin=__atomic_load_n((int*)((char*)properties+0x228),__ATOMIC_ACQUIRE);
        uint64_t state=enabled|((uint64_t)(unsigned)(mode+1)<<1)|((uint64_t)(unsigned)(origin+1)<<33);
        /* r27q-fix5 device log: every RefreshAll queued while Chop (mode 8)
         * is on is answered with all 16 pads = 000000 (lines 261-263, 272-274,
         * 283-287), and the pads stay dark until a pad press. The native
         * Chop entry already emits focus ff7700 and slices 000033 itself.
         * Never refresh inside Chop; leaving Chop still refreshes. */
        if(enabled&&mode==8){layers[i].native_state=state;layers[i].previous=current;layers[i].generation=generation;
            pthread_mutex_unlock(&mutex);continue;}
        /* A Chop/16 Levels transition needs native RefreshAll, not a resend
         * of original_lights cached under the previous lighting layer. */
        if(state==layers[i].native_state&&current==layers[i].previous&&generation==layers[i].generation){
            pthread_mutex_unlock(&mutex);continue;
        }
        void *queue_owner=FIELD(p,0x40,void*);
        if (!queue_owner) { pthread_mutex_unlock(&mutex); continue; }
        void *token=(char*)p+0x40;
        struct {
            uintptr_t invoke,manage;
            void *reference,*object;
        } action={base+0x1538cd0,base+0x1538b10,token,p};
        _Static_assert(sizeof(action)==32,"Pinned native function payload");
        unsigned *references=(unsigned*)((char*)p+0x48);
        __atomic_fetch_add(references,1,__ATOMIC_ACQUIRE);
        if(layers[i].native_state!=UINT64_MAX-1&&state!=layers[i].native_state)settle_at=now_tick+300;
        layers[i].previous=current;layers[i].native_state=state;layers[i].generation=generation;
        /* The native reference now protects the object. Do not hold our
         * registry mutex while acquiring a native queue mutex. */
        pthread_mutex_unlock(&mutex);
        void *queue_mutex=(char*)queue_owner+0x220;
        FN(0xf40e50,void(*)(void*))(queue_mutex);
        int accepted=FN(0x2b59300,int(*)(void*,const void*,uintptr_t))
            ((char*)queue_owner+0x1d8,&action,(uintptr_t)token&~(uintptr_t)3)&255;
        FN(0xf40e90,void(*)(void*))(queue_mutex);
        if (!accepted) {
            pthread_mutex_lock(&mutex);
            if (layers[i].layer==p){layers[i].previous=UINT64_MAX;layers[i].native_state=UINT64_MAX;}
            pthread_mutex_unlock(&mutex);
            __atomic_fetch_sub(references,1,__ATOMIC_RELEASE);
        }
        if (records++<32) fprintf(stderr,"MUSIC_LIGHTING %s\n",accepted ? "REFRESH_ALL_QUEUED" : "QUEUE_FULL_RETRY");
    }
}
