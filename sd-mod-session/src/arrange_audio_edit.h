#ifndef AM_ARRANGE_AUDIO_EDIT_H
#define AM_ARRANGE_AUDIO_EDIT_H
#include <stdint.h>
/* File source bounds; fades in 44100 Hz output frames, pitch cents, gain dB*10.
 * span is the full canonical musical extent; clip offset/length are views. */
struct pt_audio_edit {uint64_t first,end;int64_t span;uint32_t fade_in,fade_out;int pitch,gain;unsigned warp,reverse,crossfade,curve,normalize;};
static inline int am_audio_edit_equal(const struct pt_audio_edit*a,const struct pt_audio_edit*b){
 return a->first==b->first&&a->end==b->end&&a->span==b->span&&a->fade_in==b->fade_in&&a->fade_out==b->fade_out&&a->pitch==b->pitch&&a->gain==b->gain&&a->warp==b->warp&&a->reverse==b->reverse&&a->crossfade==b->crossfade&&a->curve==b->curve&&a->normalize==b->normalize;
}
#endif
