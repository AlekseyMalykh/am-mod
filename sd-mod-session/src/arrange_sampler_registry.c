#include "arrange_sampler_registry.h"
#include <string.h>

static size_t find_voice(
    const am_sampler_registry* r,
    uintptr_t voice
){
    for(size_t i=0;i<r->count;++i)
        if(r->entries[i].voice==voice)
            return i;

    return r->count;
}

int am_sampler_registry_init(
    am_sampler_registry* r,
    am_sampler_registry_entry* entries,
    size_t capacity,
    uint64_t epoch
){
    if(!r || !entries || !capacity || !epoch ||
       capacity>SIZE_MAX/sizeof(*entries))
        return 0;

    uint64_t generation=r->generation;

    memset(entries,0,capacity*sizeof(*entries));

    r->entries=entries;
    r->capacity=capacity;
    r->count=0;
    r->epoch=epoch;
    r->generation=generation;

    return 1;
}

uint64_t am_sampler_registry_begin(
    am_sampler_registry* r,
    uintptr_t voice
){
    if(!r || !r->entries || !voice)
        return 0;

    size_t i=find_voice(r,voice);

    if(r->generation==UINT64_MAX){
        if(i<r->count)
            am_sampler_registry_retire(r,voice);
        return 0;
    }

    if(i==r->count){
        if(r->count>=r->capacity)
            return 0;

        ++r->count;
    }

    am_sampler_registry_entry entry={
        voice,0,++r->generation,r->epoch
    };

    r->entries[i]=entry;

    return entry.generation;
}

int am_sampler_registry_bind(
    am_sampler_registry* r,
    uintptr_t voice,
    uintptr_t owner
){
    if(!r || !r->entries || !voice || !owner)
        return 0;

    size_t i=find_voice(r,voice);

    if(i==r->count)
        return 0;

    if(r->entries[i].owner &&
       r->entries[i].owner!=owner)
        return 0;

    r->entries[i].owner=owner;

    return 1;
}

int am_sampler_registry_retire(
    am_sampler_registry* r,
    uintptr_t voice
){
    if(!r || !r->entries || !voice)
        return 0;

    size_t i=find_voice(r,voice);

    if(i==r->count)
        return 0;

    --r->count;

    if(i!=r->count)
        r->entries[i]=r->entries[r->count];

    memset(&r->entries[r->count],0,
           sizeof(*r->entries));

    return 1;
}

int am_sampler_registry_valid(
    const am_sampler_registry* r,
    uintptr_t voice,
    uintptr_t owner,
    uint64_t generation,
    uint64_t epoch
){
    if(!r || !r->entries || !voice || !owner ||
       !generation || epoch!=r->epoch)
        return 0;

    size_t i=find_voice(r,voice);

    if(i==r->count)
        return 0;

    const am_sampler_registry_entry* e=
        &r->entries[i];

    return e->owner==owner &&
           e->generation==generation &&
           e->epoch==epoch;
}


int am_sampler_registry_lookup(
    const am_sampler_registry* r,
    uintptr_t voice,
    am_sampler_registry_entry* out
){
    if(!r || !r->entries || !voice || !out)
        return 0;

    size_t i=find_voice(r,voice);

    if(i==r->count)
        return 0;

    const am_sampler_registry_entry* e=
        &r->entries[i];

    if(!e->owner || !e->generation ||
       e->epoch!=r->epoch)
        return 0;

    *out=*e;
    return 1;
}

int am_sampler_registry_retire_exact(
    am_sampler_registry* r,
    const am_sampler_registry_entry* token
){
    if(!r || !token)
        return 0;

    const am_sampler_registry_entry saved=*token;

    if(!am_sampler_registry_valid(
        r,saved.voice,saved.owner,
        saved.generation,saved.epoch))
        return 0;

    return am_sampler_registry_retire(
        r,saved.voice
    );
}
