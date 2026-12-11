/* Guitar pedal pictures: production painter, real DSP monitor; writes rect/text traces. */
#include "src/mixer_view.h"
#include "src/mixer_buses.h"
#include "src/fx_catalog.h"
#include "src/fx_guitar.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
static FILE*trace;
static void rectangle(void*u,int x,int y,int w,int h,uint32_t colour){
 (void)u;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240);fprintf(trace,"R %d %d %d %d %08x\n",x,y,w,h,colour);}
static void label(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre){
 (void)u;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240&&size>=7);fprintf(trace,"T %d %d %d %d %u %08x %d %s\n",x,y,w,h,size,colour,centre,s);}
int main(int argc,char**argv){
 assert(argc==2);struct mixer_project project;mixer_defaults(&project);struct resample_painter painter={NULL,rectangle,label};
 static float samples[4096*2];static struct mixer_fx_monitor monitor;
 for(uint32_t id=FX_OWN_GTR_TIDE;id<=FX_OWN_RADIO;++id)for(unsigned bypass=0;bypass<2;++bypass)for(unsigned mode=0;mode<(id==FX_OWN_RADIO?3u:1u);++mode){
  unsigned index=0;while(fx_mixer_catalog_at(index)->id!=id)++index;
  assert(fx_mixer_catalog_stage(index,48000,project.track[0].fx.stage));project.track[0].fx.count=1;project.track[0].fx.stage[0].bypass=bypass;
  if(id==FX_OWN_RADIO)project.track[0].fx.stage[0].parameter[0]=mode*.5f;
  const struct fx_stage*stage=project.track[0].fx.stage;void*fx=fx_own_create(id,48000,stage->parameter);assert(fx);
  memset(&monitor,0,sizeof monitor);monitor.stereo=1;float lowest;
  for(unsigned i=0;i<4096;++i){float in=.4f*sinf(6.28318530718f*220*i/48000);samples[i*2]=samples[i*2+1]=in;monitor.input_pcm[i]=in;monitor.input_peak=fmaxf(monitor.input_peak,fabsf(in));}
  lowest=fx_own_process(fx,samples,4096);monitor.gain_reduction_db=-20*log10f(lowest);
  for(unsigned i=0;i<4096;++i){monitor.pcm[i]=samples[i*2];monitor.output_peak=fmaxf(monitor.output_peak,fabsf(samples[i*2]));}
  struct mixer_view_state view={0};view.page=MIXER_KNOB_FX;view.selected=1;view.primary=0;view.project=&project;view.fx_slot=0;view.fx_parameters=view.fx_editing=view.fx_illustrated=1;view.fx_signal=&monitor;view.rate=48000;view.now_ms=1000;
  for(unsigned shifted=0;shifted<2;++shifted){char path[1024];snprintf(path,sizeof path,"%s/%08x-%u-%u-%u.trace",argv[1],id,mode,bypass,shifted);
   trace=fopen(path,"w");assert(trace);view.shifted=shifted;mixer_view_paint(&view,&painter);fclose(trace);trace=NULL;}
  fx_own_destroy(fx);
 }
 puts("PASS four pedal and three receiver pictures");return 0;
}
