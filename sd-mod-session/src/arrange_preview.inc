/* Arrange lane previews (5i, device request): audio blocks show the waveform of their take,
 * pattern blocks show their notes as small squares.
 * Audio: the take WAV is read once per asset on a helper thread (a sparse read: 256 buckets of at
 * most 1024 frames each), the UI only draws the cached peaks. Patterns: notes are copied from the
 * pattern library once per pattern revision. */
#include <fcntl.h>
#include <stdlib.h>
#define ARRANGE_WAVE_BUCKETS 256
#define ARRANGE_WAVE_SLOTS 24
#define ARRANGE_WAVE_DIR "/data/TempProjects/Temp-Project_[ProjectData]"
struct arrange_wave {char asset[128];_Atomic unsigned state;uint64_t used;unsigned char peak[ARRANGE_WAVE_BUCKETS];}; /* state 0 free, 1 reading, 2 ready, 3 failed */
static struct arrange_wave arrange_waves[ARRANGE_WAVE_SLOTS];
static _Atomic unsigned arrange_wave_dirty;
static unsigned arrange_le(const unsigned char*p,unsigned n){unsigned v=0;for(unsigned i=0;i<n;++i)v|=(unsigned)p[i]<<(8*i);return v;}
static void*arrange_wave_worker(void*arg){
    struct arrange_wave*w=arg;char path[300];unsigned state=3;
    snprintf(path,sizeof path,"%s/%s",ARRANGE_WAVE_DIR,w->asset);
    int fd=open(path,O_RDONLY|O_CLOEXEC);
    if(fd>=0){unsigned char h[12];unsigned format=0,channels=0,bits=0;off_t data=0;uint64_t bytes=0;
        if(pread(fd,h,12,0)==12&&!memcmp(h,"RIFF",4)&&!memcmp(h+8,"WAVE",4)){off_t at=12;
            for(int guard=0;guard<32;++guard){unsigned char c[24];if(pread(fd,c,8,at)!=8)break;unsigned size=arrange_le(c+4,4);
                if(!memcmp(c,"fmt ",4)&&size>=16&&pread(fd,c,16,at+8)==16){format=arrange_le(c,2);channels=arrange_le(c+2,2);bits=arrange_le(c+14,2);}
                else if(!memcmp(c,"data",4)){data=at+8;bytes=size;break;}
                at+=8+size+(size&1);}}
        unsigned width=bits/8,frame=width*channels;
        if(data&&frame&&channels<=8&&((format==1&&(bits==16||bits==24||bits==32))||(format==3&&bits==32))){
            uint64_t frames=bytes/frame;unsigned char*buf=malloc((size_t)frame*1024);
            if(buf&&frames){float top=0;float raw[ARRANGE_WAVE_BUCKETS];
                for(unsigned b=0;b<ARRANGE_WAVE_BUCKETS;++b){uint64_t f0=frames*b/ARRANGE_WAVE_BUCKETS,f1=frames*(b+1)/ARRANGE_WAVE_BUCKETS;uint64_t n=f1>f0?f1-f0:1;if(n>1024)n=1024;
                    float peak=0;ssize_t got=pread(fd,buf,(size_t)(n*frame),data+(off_t)(f0*frame));unsigned have=got>0?(unsigned)((size_t)got/frame):0;
                    for(unsigned i=0;i<have*channels;++i){const unsigned char*s=buf+(size_t)i*width;float v;
                        if(format==3){float f;memcpy(&f,s,4);v=f;}
                        else if(bits==16)v=(float)(int16_t)arrange_le(s,2)/32768.f;
                        else if(bits==24){int32_t x=(int32_t)(arrange_le(s,3)<<8)>>8;v=(float)x/8388608.f;}
                        else v=(float)(int32_t)arrange_le(s,4)/2147483648.f;
                        if(v<0)v=-v;
                        if(v>peak&&v<=4)peak=v;}
                    raw[b]=peak;if(peak>top)top=peak;}
                float scale=top>0.0001f?1.f/top:0; /* normalised so quiet takes are still visible */
                for(unsigned b=0;b<ARRANGE_WAVE_BUCKETS;++b){float v=raw[b]*scale;w->peak[b]=(unsigned char)(v>1?255:v*255);}
                state=2;}
            free(buf);}
        close(fd);}
    atomic_store(&w->state,state);atomic_store(&arrange_wave_dirty,1);return NULL;
}
extern int pt_arr_clip_asset(uint64_t id,char*out,size_t size) __attribute__((weak));
/* NULL until the peaks are ready (a read starts the first time a clip is drawn). */
static const unsigned char*arrange_wave_for(uint64_t clip){
    char asset[128];if(!pt_arr_clip_asset||!pt_arr_clip_asset(clip,asset,sizeof asset)||!asset[0])return NULL;
    static uint64_t tick;struct arrange_wave*free_slot=NULL;++tick;
    for(unsigned i=0;i<ARRANGE_WAVE_SLOTS;++i){struct arrange_wave*w=arrange_waves+i;unsigned s=atomic_load(&w->state);
        if(s&&!strcmp(w->asset,asset)){w->used=tick;return s==2?w->peak:NULL;}
        if(s==1)continue;
        if(!free_slot||(!s&&atomic_load(&free_slot->state))||(s&&atomic_load(&free_slot->state)&&w->used<free_slot->used))free_slot=w;}
    if(!free_slot)return NULL;
    snprintf(free_slot->asset,sizeof free_slot->asset,"%s",asset);free_slot->used=tick;atomic_store(&free_slot->state,1);
    pthread_t thread;pthread_attr_t attr;pthread_attr_init(&attr);pthread_attr_setdetachstate(&attr,PTHREAD_CREATE_DETACHED);
    if(pthread_create(&thread,&attr,arrange_wave_worker,free_slot))atomic_store(&free_slot->state,3);
    pthread_attr_destroy(&attr);return NULL;
}
static void arrange_draw_wave(void*g,const struct pt_arr_clip*c,int x,int end,int y,int bh,uint32_t rgb){
    const unsigned char*peak=arrange_wave_for(c->id);if(!peak||c->audio_ticks<=0||bh<6)return;
    int x0=arrange_x(c->start),x1=arrange_x(c->start+c->length);if(x1<=x0)return;
    int mid=y+bh/2,half=bh/2-2;if(half<1)return;
    uint32_t ink=0xff000000u|(((rgb>>16&255)*3/4+64)<<16)|(((rgb>>8&255)*3/4+64)<<8)|((rgb&255)*3/4+64);colour(g,ink);
    for(int px=x;px<end;++px){int64_t t=c->offset+(int64_t)(px-x0)*c->length/(x1-x0);if(t<0||t>=c->audio_ticks)continue;
        unsigned b=(unsigned)(t*ARRANGE_WAVE_BUCKETS/c->audio_ticks);int a=peak[b<ARRANGE_WAVE_BUCKETS?b:ARRANGE_WAVE_BUCKETS-1]*half/255;if(a<1)a=1;rect(g,px,mid-a,1,2*a);}
}
/* Pattern notes: (time, pad) pairs per pattern revision. */
#define ARRANGE_NOTE_SLOTS 24
#define ARRANGE_NOTE_MAX 384
struct arrange_notes {uint64_t pattern,revision,used;int64_t length;unsigned count;unsigned char low,high;int64_t time[ARRANGE_NOTE_MAX];unsigned char pad[ARRANGE_NOTE_MAX];};
static struct arrange_notes arrange_note_cache[ARRANGE_NOTE_SLOTS];
static const struct arrange_notes*arrange_notes_for(uint64_t pattern){
    int p=pt_pattern_index(pattern);struct pt_entry e;if(p<0||!pt_info((unsigned)p,&e)||e.length<=0)return NULL;
    static uint64_t tick;++tick;struct arrange_notes*slot=arrange_note_cache;
    for(unsigned i=0;i<ARRANGE_NOTE_SLOTS;++i){struct arrange_notes*n=arrange_note_cache+i;
        if(n->pattern==pattern&&n->revision==e.revision){n->used=tick;return n;}
        if(n->used<slot->used)slot=n;}
    static struct pr_note buffer[ARRANGE_NOTE_MAX];
    unsigned have=e.count<ARRANGE_NOTE_MAX?e.count:ARRANGE_NOTE_MAX;int got=e.count<=ARRANGE_NOTE_MAX?pt_notes((unsigned)p,have?buffer:NULL,have,NULL):-1;
    slot->pattern=pattern;slot->revision=e.revision;slot->used=tick;slot->length=e.length;slot->count=0;slot->low=127;slot->high=0;
    if(got>0)for(int i=0;i<got;++i){unsigned pad=(unsigned)buffer[i].sound&127u;slot->time[slot->count]=buffer[i].event.time;slot->pad[slot->count++]=(unsigned char)pad;if(pad<slot->low)slot->low=(unsigned char)pad;if(pad>slot->high)slot->high=(unsigned char)pad;}
    return slot;
}
static void arrange_draw_notes(void*g,const struct pt_arr_clip*c,int x,int end,int y,int bh,uint32_t rgb){
    const struct arrange_notes*n=arrange_notes_for(c->pattern);if(!n||!n->count||bh<8)return;
    int top=y+(bh>20?11:2),height=y+bh-2-top;if(height<3)return;
    unsigned span=n->high>n->low?(unsigned)(n->high-n->low):1;
    colour(g,0xff000000u|rgb);
    for(int64_t loop=(c->offset/n->length)*n->length;loop<c->offset+c->length;loop+=n->length)
        for(unsigned i=0;i<n->count;++i){int64_t t=loop+((n->time[i]%n->length)+n->length)%n->length-c->offset;if(t<0||t>=c->length)continue;
            int px=arrange_x(c->start+t);if(px<x||px>=end-1)continue;
            int py=n->high>n->low?top+(int)((unsigned)(n->high-n->pad[i])*(unsigned)(height-2)/span):top+height/2-1;
            rect(g,px,py,2,2);}
}
