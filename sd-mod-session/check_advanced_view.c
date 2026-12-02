/* Real DSP PCM + actual production C painter; font rasterization is external. */
#include "src/mixer_view.h"
#include "src/mixer_buses.h"
#include "src/fx_catalog.h"
#include "src/fx_advanced.h"
#include <assert.h>
#include <stdlib.h>
static FILE*trace;static unsigned columns,gr_bars,active_frame,threshold_line;static int threshold_y[3];static unsigned threshold_labels;
static void rectangle(void*u,int x,int y,int w,int h,uint32_t colour){
 (void)u;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240);
 if(colour==0xff386477u||colour==0xff5a4419u){assert(w<=2);++columns;}
 if(colour==0xffffc247u&&y==89&&h==1&&w>5)++active_frame;
 if((colour==0xffffc247u||colour==0xffffffffu)&&y>=91&&y<141&&h==1&&w>5){assert(threshold_line<3);threshold_y[threshold_line++]=y;}
 if(colour==0xffff4040u&&y>=147&&w==7)++gr_bars;
 fprintf(trace,"R %d %d %d %d %08x\n",x,y,w,h,colour);
}
static void label(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre){
 (void)u;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240&&size>=7);
 if(y==75&&strstr(s," TH "))++threshold_labels;
 fprintf(trace,"T %d %d %d %d %u %08x %d %s\n",x,y,w,h,size,colour,centre,s);
}
int main(int argc,char**argv){
 assert(argc==2);struct mixer_project project;mixer_defaults(&project);struct resample_painter painter={NULL,rectangle,label};
 static float samples[4096*2];static struct mixer_fx_monitor monitor;
 for(uint32_t id=FX_OWN_DYNAMIC_EQ;id<=FX_OWN_DEESSER;++id){
  unsigned index=0;while(fx_mixer_catalog_at(index)->id!=id)++index;
  assert(fx_mixer_catalog_stage(index,48000,project.track[0].fx.stage));project.track[0].fx.count=1;
  if(id==FX_OWN_MULTIBAND){project.track[0].fx.stage[0].parameter[0]=0;project.track[0].fx.stage[0].parameter[6]=.5f;project.track[0].fx.stage[0].parameter[12]=1;}
  const struct fx_stage*stage=project.track[0].fx.stage;const struct fx_catalog_entry*e=fx_mixer_catalog_at(index);void*fx=fx_own_create(id,48000,stage->parameter);assert(fx);
  memset(&monitor,0,sizeof monitor);monitor.stereo=1;
  for(unsigned warm=0;warm<8;++warm){
   for(unsigned i=0;i<4096;++i){unsigned at=warm*4096+i;float in=.35f*sinf(6.28318530718f*1800*at/48000)+.2f*sinf(6.28318530718f*6500*at/48000)+.1f*sinf(6.28318530718f*100*at/48000);
    samples[i*2]=in;samples[i*2+1]=-in;monitor.input_pcm[i]=0;monitor.input_right[i]=-in;monitor.input_peak=fmaxf(monitor.input_peak,fabsf(in));}
   fx_own_process(fx,samples,4096);
  }
  monitor.processor_id=fx_own_meter(monitor.band_reduction_db);assert(monitor.processor_id==id);
  for(unsigned i=0;i<4096;++i){monitor.pcm[i]=(samples[i*2]+samples[i*2+1])*.5f;monitor.output_right[i]=samples[i*2+1];monitor.output_peak=fmaxf(monitor.output_peak,fabsf(samples[i*2]));}
  struct mixer_view_state view={0};view.page=MIXER_KNOB_FX;view.selected=1;view.primary=0;view.project=&project;view.fx_slot=0;view.fx_parameters=view.fx_editing=view.fx_illustrated=1;view.fx_signal=&monitor;view.rate=48000;view.now_ms=1000;
  for(unsigned page=0;page<fx_catalog_page_count(e);++page)for(unsigned shifted=0;shifted<2;++shifted){
   char path[1024];snprintf(path,sizeof path,"%s/%08x-%u-%u.trace",argv[1],id,page,shifted);trace=fopen(path,"w");assert(trace);columns=gr_bars=active_frame=threshold_line=threshold_labels=0;view.parameter_page=page;view.shifted=shifted;
   mixer_view_paint(&view,&painter);fclose(trace);trace=NULL;
   if(id!=FX_OWN_SPACE_VERB)assert(columns>20&&gr_bars>0);
   if(id==FX_OWN_MULTIBAND){
    assert(active_frame==(page<3?1u:0u)&&threshold_line==3&&threshold_labels==3);
    for(unsigned band=0;band<3;++band){
     float db=fx_advanced_value(id,band*6,stage->parameter[band*6]);assert(threshold_y[band]==91+(int)lroundf(-db*50/72));
    }
   }
  }
  fx_own_destroy(fx);
 }
 puts("PASS four production FX editors: real opposite-phase DSP PCM, real band-GR columns, all DATA/Shift pages and bounded painter geometry");return 0;
}
