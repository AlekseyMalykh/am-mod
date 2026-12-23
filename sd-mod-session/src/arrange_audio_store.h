#ifndef AM_ARRANGE_AUDIO_STORE_H
#define AM_ARRANGE_AUDIO_STORE_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
int am_arrange_audio_import_begin(const char*,unsigned,int64_t,uint64_t,uint64_t,double) __attribute__((weak));
int am_arrange_audio_import_poll(uint64_t*) __attribute__((weak));
void am_arrange_audio_import_cancel(void) __attribute__((weak));
/* Control/IO owner only. Never call from the audio callback. Optional in
 * isolated legacy fixtures; production links the implementation. */
int am_arrange_freeze_directory(char*,unsigned) __attribute__((weak));
int am_arrange_audio_resolve(const char*,const char*,char*,unsigned) __attribute__((weak));
int am_arrange_audio_save(const char*) __attribute__((weak));
void am_arrange_audio_loaded(const char*) __attribute__((weak));
const char*am_arrange_audio_error(void) __attribute__((weak));
#ifdef __cplusplus
}
#endif
#endif
