#include "src/synth_tracks.h"
#include <assert.h>
#include <stdio.h>
static int frozen,muted,pending;
uint64_t pt_epoch(void){return 9;}
int pt_arr_synth_frozen(uint64_t id,uint64_t epoch){return id==17&&epoch==9&&frozen;}
int pt_arr_synth_muted(uint64_t id,uint64_t epoch){return id==17&&epoch==9&&muted;}
int am_external_instrument_active(unsigned slot){return slot==1;}
int am_external_instrument_pending(unsigned slot){return slot==1&&pending;}
int main(void){
 struct am_track_synth row={.id=17,.carrier=121};
 assert(am_synth_tracks_publish("track",9,1,&row,1));
 float l[128]={0},r[128]={0};
 am_synth_instance_render(1,l,r,128);
 struct am_synth_handle first;
 assert(am_synth_instance_owned_on(1,63,100,&first));
 am_synth_instance_render(1,l,r,128);
 assert(am_synth_instance_owned_off(1,first));
 for(int i=0;i<1000&&am_synth_instance_has_notes(1);++i)am_synth_instance_render(1,l,r,128);
 assert(!am_synth_instance_has_notes(1)&&!am_synth_instance_unplayed(1));
 am_synth_track_quiet(9,17,44100*8,1);
 assert(!am_synth_track_sleeping(9,17));
 muted=1;assert(!am_synth_track_sleeping(9,17));
 frozen=1;assert(am_synth_track_sleeping(9,17));
 pending=1;assert(!am_synth_track_sleeping(9,17));pending=0;
 am_synth_track_quiet(9,17,44100*7,1);
 assert(!am_synth_track_sleeping(9,17));
 am_synth_track_quiet(9,17,128,0);
 am_synth_track_quiet(9,17,44100*8-1,1);
 assert(!am_synth_track_sleeping(9,17));
 am_synth_track_quiet(9,17,1,1);assert(am_synth_track_sleeping(9,17));
 frozen=0;assert(!am_synth_track_sleeping(9,17));
 frozen=1;struct am_synth_handle h;
 assert(am_synth_instance_owned_on(1,60,100,&h));
 assert(!am_synth_track_sleeping(9,17));
 puts("PASS frozen vs mute, tail reset, pending edit, unfreeze, live note");
}
