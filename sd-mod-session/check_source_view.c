#define main legacy_painter_checks
#define rear_setting legacy_rear_setting
#include "check_mixer_view.c"
#undef rear_setting
#undef main
#include "src/source_channel.h"
static unsigned rear_mode;
unsigned rear_setting(unsigned channel,unsigned field){(void)channel;return field==4?rear_mode:0;}
int main(int argc,char**argv){
 assert(argc==2);struct mixer_project model;mixer_defaults(&model);
 struct mixer_view_state s={.project=&model,.primary=0,.source_page=1};
 const struct resample_painter painter={NULL,r,t};
 source_channel_reset();
 for(unsigned split=0;split<2;++split){rear_mode=split?3:0;
  for(unsigned page=1;page<=3;++page){s.source_page=page;char name[32];snprintf(name,sizeof name,"source-%u-%s",page,split?"split":"stereo");paint_trace(argv[1],name,&s,&painter);}
 }
 puts("PASS real source painter: Synth/Stereo/L/R fit 320x240");return 0;
}
