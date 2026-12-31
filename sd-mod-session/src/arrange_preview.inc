/* Arrange lane previews (5i, device request): audio blocks show the waveform of their take,
 * pattern blocks show their notes as small squares.
 * Audio: the take WAV is read once per asset on a helper thread (a sparse read: 256 buckets of at
 * most 1024 frames each), the UI only draws the cached peaks. Patterns: notes are copied from the
 * pattern library once per pattern revision. */
#include <fcntl.h>
#include <stdlib.h>
#include "arrange_audio_asset.h"
#define ARRANGE_WAVE_BUCKETS 256
#define ARRANGE_WAVE_SLOTS 24
#define ARRANGE_WAVE_DIR AM_ARRANGE_AUDIO_DIRECTORY
struct arrange_wave {char asset[128];_Atomic unsigned state;uint64_t used,epoch;unsigned char peak[ARRANGE_WAVE_BUCKETS];}; /* state 0 free, 1 reading, 2 ready, 3 failed */
static struct arrange_wave arrange_waves[ARRANGE_WAVE_SLOTS];
static _Atomic unsigned arrange_wave_dirty;
static unsigned arrange_le(const unsigned char*p,unsigned n){unsigned v=0;for(unsigned i=0;i<n;++i)v|=(unsigned)p[i]<<(8*i);return v;}
static void*arrange_wave_worker(void*arg){
  if(am_mp_background)am_mp_background();
  
    struct arrange_wave*w=arg;char path[1600];unsigned state=3;
    int found=1;
    if(am_arrange_audio_resolve)found=am_arrange_audio_resolve(ARRANGE_WAVE_DIR,w->asset,path,sizeof path);
    else {int n=snprintf(path,sizeof path,"%s/%s",ARRANGE_WAVE_DIR,w->asset);if(n<0||(unsigned)n>=sizeof path)found=-1;}
    int fd=found==1?open(path,O_RDONLY|O_CLOEXEC):-1;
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
    uint64_t epoch=pt_epoch();static uint64_t tick;struct arrange_wave*free_slot=NULL;++tick;
    for(unsigned i=0;i<ARRANGE_WAVE_SLOTS;++i){struct arrange_wave*w=arrange_waves+i;unsigned s=atomic_load(&w->state);
        if(s&&w->epoch==epoch&&!strcmp(w->asset,asset)){w->used=tick;return s==2?w->peak:NULL;}
        if(s==1)continue;
        if(!free_slot||(!s&&atomic_load(&free_slot->state))||(s&&atomic_load(&free_slot->state)&&w->used<free_slot->used))free_slot=w;}
    if(!free_slot)return NULL;
    snprintf(free_slot->asset,sizeof free_slot->asset,"%s",asset);free_slot->used=tick;free_slot->epoch=epoch;atomic_store(&free_slot->state,1);
    pthread_t thread;pthread_attr_t attr;pthread_attr_init(&attr);pthread_attr_setdetachstate(&attr,PTHREAD_CREATE_DETACHED);
    if(pthread_create(&thread,&attr,arrange_wave_worker,free_slot))atomic_store(&free_slot->state,3);
    pthread_attr_destroy(&attr);return NULL;
}
static float arrange_audio_envelope(const struct pt_audio_edit *edit,double position,double duration){
 double gain=1;
 for(unsigned out=0;out<2;++out){uint32_t frames=out?edit->fade_out:edit->fade_in;if(!frames)continue;double x=(out?duration-position:position)*44100/frames;if(x<0)x=0;if(x>1)x=1;
  gain*=edit->curve==1?sin(x*1.5707963267948966):edit->curve==2?x*x*(3-2*x):x;
 }return (float)gain;
}
static void arrange_draw_wave(void*g,const struct pt_arr_clip*c,int x,int end,int y,int bh,uint32_t rgb,
    const struct pt_audio_edit *draft,double bpm){
    const unsigned char*peak=arrange_wave_for(c->id);if(!peak||c->audio_ticks<=0||bh<6)return;
    int x0=arrange_x(c->start),x1=arrange_x(c->start+c->length);if(x1<=x0)return;
    int mid=y+bh/2,half=bh/2-2;if(half<1)return;
    struct pt_audio_edit edit={0};
    int edited=0;
    if(draft){edit=*draft;edited=edit.end&&edit.span>0;}
    else edited=pt_arr_audio_parameters&&pt_arr_audio_parameters(c->id,&edit)&&edit.end&&edit.span>0;
    const int64_t length=draft&&edited?edit.span:c->audio_ticks;
    const double duration=draft&&edited?(edit.warp?edit.span/(bpm*16.):
        (edit.end-edit.first)/(c->audio_rate*exp2(edit.pitch/1200.))):0.;
    const double gain=draft?pow(10.,edit.gain/200.):1.;
    uint32_t ink=0xff000000u|(((rgb>>16&255)*3/4+64)<<16)|(((rgb>>8&255)*3/4+64)<<8)|((rgb&255)*3/4+64);colour(g,ink);
    for(int px=x;px<end;++px){int64_t t=c->offset+(int64_t)(px-x0)*c->length/(x1-x0);if(t<0||t>=length)continue;
        unsigned b=(unsigned)(t*ARRANGE_WAVE_BUCKETS/length);
        if(edited&&c->audio_frames){uint64_t source=(uint64_t)((__int128)t*(edit.end-edit.first)/edit.span);source=edit.reverse?edit.end-1-source:edit.first+source;b=(unsigned)(source*ARRANGE_WAVE_BUCKETS/c->audio_frames);}
        double amplitude=peak[b<ARRANGE_WAVE_BUCKETS?b:ARRANGE_WAVE_BUCKETS-1]*half/255.;
        if(draft&&edited){
            double phase=(double)t/length;
            if(edit.reverse)phase=1-phase;
            amplitude*=gain*arrange_audio_envelope(&edit,phase*duration,duration);
        }
        int a=(int)amplitude;if(a<1)a=1;if(a>half)a=half;
        rect(g,px,mid-a,1,2*a);}
}
/* Synth thumbnails use decoded pitch/gate; pad parts retain their pad rows.
 * Include project generation and binding mode in cache identity. */
#include "synth_archive.h"
#pragma weak am_synth_archive_snapshot
#define ARRANGE_NOTE_SLOTS 24
#define ARRANGE_NOTE_MAX 384
struct arrange_notes {uint64_t pattern,revision,epoch,serial,used;unsigned melodic;int64_t length;unsigned count;unsigned char low,high;int64_t time[ARRANGE_NOTE_MAX],duration[ARRANGE_NOTE_MAX];unsigned char pad[ARRANGE_NOTE_MAX],source_pad[ARRANGE_NOTE_MAX];};
static struct arrange_notes arrange_note_cache[ARRANGE_NOTE_SLOTS];
static const struct arrange_notes*arrange_notes_for_binding(uint64_t pattern,int synth){
    int p=pt_pattern_index(pattern);struct pt_entry e;if(p<0||!pt_info((unsigned)p,&e)||e.length<=0)return NULL;
    struct am_synth_binding binding;uint64_t binding_revision=0;unsigned mode=0,melodic=0;
    if(am_synth_archive_snapshot&&am_synth_archive_snapshot(&binding,&binding_revision,&mode)&&mode==AM_SYNTH_ARCHIVE_KNOWN)
        melodic=pt_pattern_synth_pad((unsigned)p,binding.program_key,binding.carrier)>=0;
    if(synth>=0)melodic=(unsigned)synth;
    uint64_t epoch=pt_epoch(),serial=pt_serial();
    static uint64_t tick;++tick;struct arrange_notes*slot=arrange_note_cache;
    for(unsigned i=0;i<ARRANGE_NOTE_SLOTS;++i){struct arrange_notes*n=arrange_note_cache+i;
        if(n->pattern==pattern&&n->revision==e.revision&&n->epoch==epoch&&n->serial==serial&&n->melodic==melodic){n->used=tick;return n;}
        if(n->used<slot->used)slot=n;}
    static struct pr_note buffer[ARRANGE_NOTE_MAX];
    unsigned have=e.count<ARRANGE_NOTE_MAX?e.count:ARRANGE_NOTE_MAX;int got=e.count<=ARRANGE_NOTE_MAX?pt_notes((unsigned)p,have?buffer:NULL,have,NULL):-1;
    slot->pattern=pattern;slot->revision=e.revision;slot->epoch=epoch;slot->serial=serial;slot->melodic=melodic;slot->used=tick;slot->length=e.length;slot->count=0;slot->low=127;slot->high=0;
    if(got>0)for(int i=0;i<got;++i){
        int row=melodic?60+buffer[i].tune:buffer[i].sound;
        if(row<0)row=0;
        if(row>127)row=127;
        unsigned at=slot->count++;slot->time[at]=buffer[i].event.time;slot->pad[at]=(unsigned char)row;
        slot->source_pad[at]=(unsigned char)buffer[i].sound;
        int64_t duration;memcpy(&duration,buffer[i].event.data+24,8);
        slot->duration[at]=duration>0?(duration<e.length?duration:e.length):1;
        if(row<slot->low)slot->low=(unsigned char)row;
        if(row>slot->high)slot->high=(unsigned char)row;
    }
    return slot;
}
static const struct arrange_notes*arrange_notes_for(uint64_t pattern){return arrange_notes_for_binding(pattern,-1);}
static void arrange_draw_notes(void*g,const struct pt_arr_clip*c,int x,int end,int y,int bh,uint32_t rgb){
    struct pt_track_instrument instrument;int synth=pt_arr_clip_instrument(c->id,&instrument)&&instrument.synth?1:-1;
    const struct arrange_notes*n=synth<0?arrange_notes_for(c->pattern):arrange_notes_for_binding(c->pattern,synth);if(!n||!n->count||bh<8)return;
    int top=y+2,height=y+bh-2-top;if(height<3)return;
    unsigned span=n->high>n->low?(unsigned)(n->high-n->low):1;
    uint64_t muted[2]={0,0};int pattern=pt_pattern_index(c->pattern);if(pattern>=0)pt_pattern_mutes_get((unsigned)pattern,muted);
    for(int64_t loop=(c->offset/n->length)*n->length;loop<c->offset+c->length;loop+=n->length)
        for(unsigned i=0;i<n->count;++i){int64_t t=loop+((n->time[i]%n->length)+n->length)%n->length-c->offset;
            if(t>=c->length)continue;
            int64_t tail=t+(n->melodic?n->duration[i]:1);
            if((n->melodic?tail<=0:t<0))continue;
            int px=arrange_x(c->start+(t>0?t:0));
            int ne=n->melodic?arrange_x(c->start+(tail<c->length?tail:c->length)):px+2;
            if(px<x){if(!n->melodic)continue;px=x;}
            if(ne>end)ne=end;
            if(px>=end-1||ne<=x)continue;
            if(ne<=px)ne=px+1;
            int py=n->high>n->low?top+(int)((unsigned)(n->high-n->pad[i])*(unsigned)(height-2)/span):top+height/2-1;
            unsigned pad=n->source_pad[i];int off=pad<128&&((muted[pad/64]>>(pad%64))&1u);
            colour(g,off?0xff777777u:0xff000000u|rgb);
            rect(g,px,py,n->melodic?ne-px:2,n->melodic?1:2);}
}
