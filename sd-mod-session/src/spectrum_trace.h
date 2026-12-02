#ifndef AM_SPECTRUM_TRACE_H
#define AM_SPECTRUM_TRACE_H
#include <math.h>
#include "resample_view.h"

/* UI-only connected spectrum contour. Keep the existing -72..0 dB scale;
 * gaps below the floor break the contour instead of drawing a noise baseline.
 * One x column connects adjacent samples, never fills down to the graph floor.
 * The caller starts each trace with previous_y = -1. */
static inline void spectrum_trace_column(const struct resample_painter *p,
        int x,int top,int height,float db,int *previous_y,uint32_t ink)
{
    if(!p||!p->rect||height<1||!isfinite(db)||db<=-72.f){*previous_y=-1;return;}
    int h=(int)((fminf(db,0.f)+72.f)*height/72.f);
    if(h<1){*previous_y=-1;return;}
    int y=top+height-h;
    int previous=*previous_y;
    if(previous<top||previous>=top+height)previous=y;
    int start=y<previous?y:previous;
    int end=y>previous?y:previous;
    p->rect(p->user,x,start,1,end-start+1,ink);
    *previous_y=y;
}
#endif
