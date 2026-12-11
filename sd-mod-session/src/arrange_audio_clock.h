#ifndef AM_ARRANGE_AUDIO_CLOCK_H
#define AM_ARRANGE_AUDIO_CLOCK_H
#include <stdint.h>
#include <math.h>
#include <string.h>
extern int am_arrange_tempo_export_position(void*,const void*,unsigned,uint64_t) __attribute__((weak));
/* Native PPQ may rewind for its post-song FX tail. Arrange's fixed-tempo
 * PCM timeline follows the written frame clock through that tail. */
static inline int am_arrange_audio_export_position(void*out,const void*native,unsigned rate,uint64_t frames){
 if(!out||!native||!rate)return 0;
 if(am_arrange_tempo_export_position&&am_arrange_tempo_export_position(out,native,rate,frames))return 1;
 double bpm;memcpy(&bpm,native,8);if(!isfinite(bpm)||bpm<=0)return 0;
 memcpy(out,native,88);double ppq=(double)frames*bpm/(60.*rate);memcpy((char*)out+40,&ppq,8);return 1;
}
#endif
