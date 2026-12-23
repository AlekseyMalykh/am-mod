#ifndef AM_ARRANGE_VOICE_KEY_H
#define AM_ARRANGE_VOICE_KEY_H
#include "midi_event.h"
#include <string.h>
/* Canonical copied values. Padding is zeroed before sorting/comparison. */
struct am_arrange_voice_key {struct am_midi_event event;uint16_t mask;unsigned char choices[16];};
static inline void am_arrange_voice_key_make(struct am_arrange_voice_key*out,const struct am_midi_event*e,uint16_t mask,const unsigned char choices[16]){
 memset(out,0,sizeof *out);out->event.tick=e->tick;out->event.duration=e->duration;out->event.tune=e->tune;out->event.slice=e->slice;
 out->event.source_note=e->source_note;out->event.velocity=e->velocity;out->event.probability=e->probability;out->event.repeats=e->repeats;
 out->mask=mask;memcpy(out->choices,choices,16);
}
#endif
