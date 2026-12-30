#ifndef AM_MIXER_SURFACE_H
#define AM_MIXER_SURFACE_H
#include "mixer_view.h"
/* Physical pads 9..12: Synth, L, R, Master; 13..16: FX 1..4.
 * Logical indices retain the existing Track/FX command implementation.
 * Never apply this map to sound assignment or the synth keyboard. */
static inline int mixer_surface_track_mask(const struct mixer_view_state*s){
 if(s->master||s->synth_page||s->source_page)return 0;
#ifdef MPC_MULTI_INPUT_STAGE2
 if(s->synth_shortcuts||s->synth_fx_channel||s->synth_fx_shared)return 0;
#endif
 return (int)(s->selected&255u);
}
static inline unsigned mixer_surface_pad(unsigned physical){
#ifdef MPC_MULTI_INPUT_STAGE2
 static const unsigned char logical[16]={0,1,2,3,4,5,6,7,12,13,14,15,8,9,10,11};
 return physical<16?logical[physical]:physical;
#else
 return physical;
#endif
}
static inline unsigned mixer_surface_light_pad(const struct mixer_view_state*s,unsigned physical){
 return s->synth_audition||(s->synth_page&&(s->synth_keys||s->synth_pick))?physical:mixer_surface_pad(physical);
}
static inline int mixer_surface_stock_pads(const struct mixer_view_state*s){
 return !s->synth_page&&!s->source_page&&s->master==2&&s->page==MIXER_KNOB_FX&&s->input_tab==2;
}
static inline const struct mixer_channel*mixer_surface_fx_channel(const struct mixer_view_state*s){
#ifdef MPC_MULTI_INPUT_STAGE2
 if(s->synth_fx_channel)return s->synth_fx_channel;
 if(s->source_page)return mixer_view_selected(s);
 if(s->synth_page)return &s->project->source[0];
#endif
 return s->master==2?&s->project->input:s->master?&s->project->master:s->selected&&!(s->selected&(s->selected-1))?s->project->track+s->primary:0;
}
#endif
