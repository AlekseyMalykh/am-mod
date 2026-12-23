#define _GNU_SOURCE
#include "src/music_settings.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
static unsigned light(struct music_sample*s,int pitch){int replace=0;unsigned c=(unsigned)music_pitch_light(music_light_snapshot(s,0),pitch,&replace);assert(replace);return c;}
static void follows(struct music_sample*s){int a=0,b=0;uint64_t v=music_light_snapshot(s,0);
 assert(music_pitch_light(v,0,&a)==music_pitch_light(v,12,&b)&&a&&b);}
int main(void){
 char folder[]="/tmp/am-layout-XXXXXX";assert(mkdtemp(folder));
 assert(music_lighting_preferences_open(folder));
 assert(!music_levels_k1_octave()&&!music_mixer_fader_curve());
 assert(music_set_levels_k1_octave(1)&&music_set_mixer_fader_curve(3));
 assert(music_lighting_preferences_open(folder)&&music_levels_k1_octave()==1&&music_mixer_fader_curve()==3);
 assert(!music_set_levels_k1_octave(2)&&!music_set_mixer_fader_curve(4));
 assert(music_set_levels_k1_octave(0)&&music_set_mixer_fader_curve(0));
 struct music_sample s;music_get_sample("test",&s);s.root=0;s.mode=MUSIC_SCALE;s.tonic=0;s.scale=0;
 assert(!music_layout_colour(8));
 assert(light(&s,0)==light(&s,12)); /* Original C follows tonic, no special colour. */
 assert(light(&s,0)==music_light_colour_rgb(5));
 s.root=2;assert(light(&s,0)==light(&s,12)); /* Original D follows ordinary key note. */
 assert(light(&s,0)==music_light_colour_rgb(1));
 s.root=0;s.mode=MUSIC_DEGREES;
 assert(light(&s,5)==music_light_colour_rgb(MUSIC_DEFAULT_FOURTH_COLOUR));
 assert(light(&s,7)==music_light_colour_rgb(MUSIC_DEFAULT_FIFTH_COLOUR));
 assert(light(&s,0)==light(&s,12));
 /* Off follows both colour AND brightness, including IV/V and Piano. */
 for(int mode=MUSIC_PIANO;mode<=MUSIC_DEGREES;++mode){s.mode=mode;
  for(int root=0;root<12;++root){s.root=root;follows(&s);}
 }
 s.mode=MUSIC_DEGREES;s.root=5;assert(light(&s,0)==music_light_colour_rgb(MUSIC_DEFAULT_FOURTH_COLOUR));
 s.root=7;assert(light(&s,0)==music_light_colour_rgb(MUSIC_DEFAULT_FIFTH_COLOUR));
 s.mode=MUSIC_PIANO;s.root=0;assert(light(&s,0)==0xffffff);s.root=1;assert(light(&s,0)==0x2030ff);
 s.root=0;
 assert(music_set_layout_colour(0,12+6));s.mode=MUSIC_SCALE;
 assert(light(&s,0)==music_light_colour_rgb(18));
 assert(music_set_layout_colour(8,1));assert(light(&s,0)==music_light_colour_rgb(4));
 assert(music_lighting_preferences_open(folder)&&music_layout_colour(0)==18&&music_layout_colour(8)==1);
 assert(!music_set_layout_colour(8,2)&&!music_set_layout_colour(9,0)&&!music_set_layout_colour(0,44));
 assert(music_layout_colours_reset());assert(!music_layout_colour(8)&&music_layout_colour(0)==5);
 assert(music_lighting_preferences_open(folder)&&!music_layout_colour(8));
 char path[256];const char*files[]={".am-mod-layout-colours",".am-mod-levels-k1",".am-mod-fader-curve"};for(unsigned i=0;i<3;++i){snprintf(path,sizeof path,"%s/%s",folder,files[i]);assert(!unlink(path));}assert(!rmdir(folder));
 puts("PASS card-wide Scale/Degrees colours, Original follows degree, IV/V, save/load, reset and input bounds");
}
