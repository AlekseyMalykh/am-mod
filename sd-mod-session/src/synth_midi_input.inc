/* MIDI callbacks and the UI own these handles. The render path never takes
 * this mutex. Existing Synth commands carry the corresponding voice epoch. */
#include "synth_midi_input.h"
#include "synth_tracks.h"
#include "synth_archive.h"
#include <time.h>
#pragma weak am_synth_archive_generation
#pragma weak am_synth_track_slot
#pragma weak am_synth_track_slot_id
#pragma weak am_synth_instance_preview_on
#pragma weak am_synth_instance_owned_off

#define SYNTH_MIDI_NOTES 96u
struct synth_midi_note {
    const void*source;
    unsigned channel,note,slot,releasing;
    struct am_synth_handle handle;
    uint64_t record_id,record_session;
};
static pthread_mutex_t synth_midi_mutex=PTHREAD_MUTEX_INITIALIZER;
static struct synth_midi_note synth_midi_held[SYNTH_MIDI_NOTES];
static struct mixer_synth_shortcut synth_midi_routes[MIXER_SYNTH_SHORTCUTS];
static uint8_t synth_midi_channels[MIXER_SYNTH_SHORTCUTS];
static uint64_t synth_midi_generation,synth_midi_epoch;
static struct {
    uint64_t session,next_id,generation,epoch,instrument;
    unsigned active,read,write,fault;
    struct am_synth_midi_record_event events[256];
} synth_midi_record;

static void synth_midi_record_push(uint64_t id,unsigned note,unsigned velocity,unsigned down){
    if(synth_midi_record.fault)return;
    if(synth_midi_record.write-synth_midi_record.read>=256){synth_midi_record.fault=1;return;}
    struct timespec now;clock_gettime(CLOCK_MONOTONIC,&now);
    synth_midi_record.events[synth_midi_record.write++%256]=(struct am_synth_midi_record_event){
        id,(uint64_t)now.tv_sec*1000+(unsigned long)now.tv_nsec/1000000,note,velocity,down};
}
uint64_t am_synth_midi_record_begin_owned(uint64_t generation,uint64_t epoch,uint64_t instrument){
    pthread_mutex_lock(&synth_midi_mutex);
    ++synth_midi_record.session;
    if(!synth_midi_record.session)++synth_midi_record.session;
    synth_midi_record.generation=generation;synth_midi_record.epoch=epoch;
    synth_midi_record.instrument=instrument;
    synth_midi_record.read=synth_midi_record.write=synth_midi_record.fault=0;
    synth_midi_record.active=generation!=0&&epoch!=0;
    uint64_t session=synth_midi_record.active?synth_midi_record.session:0;
    pthread_mutex_unlock(&synth_midi_mutex);return session;
}
void am_synth_midi_record_begin(uint64_t g,uint64_t e,uint64_t i){(void)am_synth_midi_record_begin_owned(g,e,i);}
void am_synth_midi_record_end_owned(uint64_t session){
    pthread_mutex_lock(&synth_midi_mutex);
    if(session&&session==synth_midi_record.session){synth_midi_record.active=0;synth_midi_record.read=synth_midi_record.write;}
    pthread_mutex_unlock(&synth_midi_mutex);
}
void am_synth_midi_record_end(void){
    pthread_mutex_lock(&synth_midi_mutex);
    synth_midi_record.active=0;synth_midi_record.read=synth_midi_record.write;
    pthread_mutex_unlock(&synth_midi_mutex);
}
int am_synth_midi_record_pop_owned(uint64_t session,struct am_synth_midi_record_event*out){
    if(!out)return 0;
    pthread_mutex_lock(&synth_midi_mutex);
    if(session&&(session!=synth_midi_record.session||!synth_midi_record.active)){pthread_mutex_unlock(&synth_midi_mutex);return -2;}
    int result=0;
    if(synth_midi_record.active){
        if(synth_midi_record.fault){result=-1;synth_midi_record.active=0;}
        else if(synth_midi_record.read!=synth_midi_record.write){
            *out=synth_midi_record.events[synth_midi_record.read++%256];result=1;
        }
    }
    pthread_mutex_unlock(&synth_midi_mutex);
    return result;
}
int am_synth_midi_record_pop(struct am_synth_midi_record_event*out){return am_synth_midi_record_pop_owned(0,out);}

static int synth_midi_release(struct synth_midi_note*n){
    if(!am_synth_instance_owned_off||!am_synth_instance_owned_off(n->slot,n->handle)){
        n->releasing=1;
        return 0;
    }
    if(n->record_id&&synth_midi_record.active&&n->record_session==synth_midi_record.session)
        synth_midi_record_push(n->record_id,n->note,0,0);
    *n=(struct synth_midi_note){0};
    return 1;
}

void am_synth_midi_configure(uint64_t generation,uint64_t epoch,
                           const struct mixer_synth_shortcut*routes,const uint8_t*channels){
    pthread_mutex_lock(&synth_midi_mutex);
    int replaced=synth_midi_generation!=generation||synth_midi_epoch!=epoch||!routes||!channels;
    if(replaced&&synth_midi_record.active)synth_midi_record.fault=1;
    for(unsigned i=0;i<SYNTH_MIDI_NOTES;++i)
        if(synth_midi_held[i].source&&(replaced||synth_midi_held[i].releasing))synth_midi_release(synth_midi_held+i);
    synth_midi_generation=generation;
    synth_midi_epoch=epoch;
    if(generation&&routes&&channels){
        memcpy(synth_midi_routes,routes,sizeof synth_midi_routes);
        memcpy(synth_midi_channels,channels,sizeof synth_midi_channels);
    }else memset(synth_midi_channels,0,sizeof synth_midi_channels);
    pthread_mutex_unlock(&synth_midi_mutex);
}

static void synth_midi_disconnect(const void*source){
    pthread_mutex_lock(&synth_midi_mutex);
    for(unsigned i=0;i<SYNTH_MIDI_NOTES;++i)
        if(synth_midi_held[i].source==source)synth_midi_release(synth_midi_held+i);
    pthread_mutex_unlock(&synth_midi_mutex);
}

static int synth_midi_note_start(const void*source,unsigned channel,unsigned note,unsigned velocity,
                                struct synth_midi_note*free_note){
    if(!free_note||!am_synth_archive_generation||!am_synth_instance_preview_on||!am_synth_instance_owned_off||
       !synth_midi_generation||synth_midi_generation!=am_synth_archive_generation())return 0;
    for(unsigned i=0;i<MIXER_SYNTH_SHORTCUTS;++i){
        if(synth_midi_channels[i]!=channel)continue;
        const struct mixer_synth_shortcut*route=synth_midi_routes+i;
        unsigned slot=0;
        if(route->kind==MIXER_SYNTH_EMPTY)return 0;
        if(route->kind==MIXER_SYNTH_INSTRUMENT&&
           (!am_synth_track_slot||!am_synth_track_slot_id||
            !am_synth_track_slot(route->instrument,synth_midi_epoch,&slot)||
            !slot||am_synth_track_slot_id(slot)!=route->instrument))return 0;
        struct am_synth_handle handle;
        if(!am_synth_instance_preview_on(slot,note,velocity,&handle))return 0;
        *free_note=(struct synth_midi_note){.source=source,.channel=channel,.note=note,.slot=slot,.handle=handle};
        uint64_t instrument=route->kind==MIXER_SYNTH_INSTRUMENT?route->instrument:0;
        if(synth_midi_record.active&&synth_midi_record.generation==synth_midi_generation&&
           synth_midi_record.epoch==synth_midi_epoch&&synth_midi_record.instrument==instrument){
            if(!++synth_midi_record.next_id)++synth_midi_record.next_id;
            free_note->record_id=synth_midi_record.next_id;free_note->record_session=synth_midi_record.session;
            synth_midi_record_push(free_note->record_id,note,velocity,1);
        }
        if(synth_midi_generation!=am_synth_archive_generation()||
           (slot&&am_synth_track_slot_id(slot)!=route->instrument))synth_midi_release(free_note);
        return 1;
    }
    return 0;
}

static int synth_midi_receive(const void*source,unsigned port,const struct am_midi_message*m){
    if((port!=AM_MIDI_USB&&port!=AM_MIDI_EXTERNAL)||m->size!=3||m->data[1]>127||m->data[2]>127)return 0;
    unsigned kind=m->data[0]&0xf0,channel=(m->data[0]&15)+1,note=m->data[1];
    unsigned all_off=kind==0xb0&&(note==120||note==123);
    unsigned on=kind==0x90&&m->data[2];
    if(kind!=0x90&&kind!=0x80&&!all_off)return 0;
    pthread_mutex_lock(&synth_midi_mutex);
    struct synth_midi_note*free_note=NULL;
    int handled=0;
    for(unsigned i=0;i<SYNTH_MIDI_NOTES;++i){
        struct synth_midi_note*n=synth_midi_held+i;
        if(n->source==source&&n->channel==channel&&(all_off||n->note==note)){
            handled=1;
            synth_midi_release(n);
        }
        if(!n->source&&!free_note)free_note=n;
    }
    if(on)handled=synth_midi_note_start(source,channel,note,m->data[2],free_note)||handled;
    pthread_mutex_unlock(&synth_midi_mutex);
    /* CC120/123 must also reach native destinations. Unowned notes are stock. */
    return handled&&!all_off;
}
