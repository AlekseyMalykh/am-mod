#ifndef AM_ARRANGE_TEMPO_RUNTIME_H
#define AM_ARRANGE_TEMPO_RUNTIME_H
#include "arrange_tempo_map.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Control publication, bounded atomic snapshot; no Store/native setters on RT. */
int am_arrange_tempo_publish(const struct am_arrange_tempo_point*,unsigned,int64_t from);
void am_arrange_tempo_position(int64_t local);
float am_arrange_tempo_override(float original);
int am_arrange_tempo_elapsed(double local_from,double local_to,double*seconds);
int am_arrange_tempo_export_position(void*out,const void*native,unsigned rate,uint64_t frames);
void am_arrange_tempo_native(void);
#ifdef __cplusplus
}
#endif
#endif
