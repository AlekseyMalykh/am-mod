#include "src/mixer_buses.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
static struct mixer_project project;
static float l[8192],r[8192];
int main(void){
 mixer_defaults(&project);
 for(unsigned i=0;i<8;i++)project.output[i]=i+1;
 enum mixer_bus_result error;
 struct mixer_buses *b=mixer_buses_prepare(&project,0,44100,8192,NULL,&error);
 struct mixer_meters *m=mixer_meters_create(44100);
 assert(b&&m);
 const unsigned sizes[]={1,2,3,4,5,7,17,31,64,127,128,255,256,511,512,1024,8191,8192};
 unsigned seed=723;
 for(unsigned block=0;block<90;++block){
  unsigned n=sizes[block%18];
  assert(mixer_buses_begin(b,n)==MIXER_BUS_OK);
  for(unsigned bus=0;bus<9;++bus){
   for(unsigned i=0;i<n;++i){
    seed=1664525u*seed+1013904223u;l[i]=(int)seed*0x1p-32f;
    seed=1664525u*seed+1013904223u;r[i]=(int)seed*0x1p-32f;
   }
   if(block%5==1)l[n/2]=-1;
   assert(mixer_buses_accumulate(b,bus,l,r,bus%2+1,0)==MIXER_BUS_OK);
   assert(mixer_buses_accumulate_destination(b,bus,l,r)==MIXER_BUS_OK);
  }
  assert(mixer_buses_finish(b,m,1)==MIXER_BUS_OK);
  struct mixer_meter_snapshot snap={0};
  assert(mixer_meters_take(m,1,&snap));fwrite(&snap,sizeof snap,1,stdout);
  for(unsigned bus=0;bus<10;++bus){
   struct mixer_pcm_view v;assert(mixer_buses_view(b,bus,&v));
   for(unsigned c=0;c<2;++c)fwrite(v.channel[c],sizeof(float),n,stdout);
  }
 }
 for(unsigned i=0;i<9;++i){
  l[i]=i%2?INFINITY:NAN;
  assert(mixer_buses_begin(b,9)==MIXER_BUS_OK);
  assert(mixer_buses_accumulate(b,1,l,r,2,0)==MIXER_BUS_AUDIO_ERROR);
  assert(mixer_buses_finish(b,m,1)==MIXER_BUS_AUDIO_ERROR);l[i]=0;
 }
 mixer_meters_destroy(m);mixer_buses_destroy(b);
}
