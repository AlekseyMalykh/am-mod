#ifndef AM_ARRANGE_AUDIO_RENDER_FILE_H
#define AM_ARRANGE_AUDIO_RENDER_FILE_H
#include "arrange_audio_window.h"
#ifdef __cplusplus
#include <atomic>
// Worker only: completely private graph/scratch. Throws on failure, never
// publishes live PCM or reads CurrentThings/native sequencers.
uint64_t am_arrange_audio_render_file(const arrange_audio_window*,const char assets[][128],unsigned,
 const am_arrange_tempo_point*,unsigned,int64_t,int64_t,const char*,const char*,uint64_t,
 const std::atomic<bool>&,std::atomic<unsigned>&,const uint64_t*,unsigned) __attribute__((weak));
#endif
#endif
