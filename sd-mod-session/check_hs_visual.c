#define _POSIX_C_SOURCE 200809L
#include "src/mixer_view.h"
#include "src/fx_addon.h"
#include "src/fx_catalog.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
unsigned rear_setting(unsigned ch,unsigned field){(void)ch;(void)field;return 0;}
int rear_native_source(void){return 1;}
static FILE*trace;static unsigned arcs,labels,titles,input_columns,output_columns;
static void rect(void*u,int x,int y,int w,int h,uint32_t c){(void)u;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240);
 if(y>=198&&w==2&&h==2&&(c==0xffffa31au||c==0xff77bcb0u||c==0xffe50b48u))++arcs;
 if(w==1&&y>=53&&y+h<=68){if(c==0xff5b9da7u)++input_columns;if(c==0xffffbe60u)++output_columns;}
 if(trace)fprintf(trace,"R %d %d %d %d %08x\n",x,y,w,h,c);}
static void text(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t c,int centre){(void)u;assert(s&&x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240&&size);
 if(y==200&&*s)++labels;
 if(y==50&&size>=17&&c==0xffffffffu)++titles;
 if(trace)fprintf(trace,"T %d %d %d %d %08x %u %d %s\n",x,y,w,h,c,size,centre,s);}
int main(int argc,char**argv){
 assert(argc==3&&!setenv("AM_MOD_ADDON_DIR",argv[1],1));fx_addon_load();assert(fx_addon_count()==16);
 struct mixer_project project;mixer_defaults(&project);struct mixer_fx_monitor monitor={0};
 struct mixer_view_state s={.selected=1,.primary=0,.project=&project,.page=MIXER_KNOB_FX,.fx_parameters=1,.fx_illustrated=1,.rate=44100,.fx_signal=&monitor};
 struct resample_painter painter={NULL,rect,text};unsigned count=0;
 for(unsigned f=0;f<16;++f){const struct fx_catalog_entry*e=fx_addon_entry_at(f);struct fx_stage*stage=&project.track[0].fx.stage[0];project.track[0].fx.count=1;
  memset(stage,0,sizeof *stage);stage->kind=FX_STAGE_NATIVE;stage->native_id=e->id;memcpy(stage->parameter,e->defaults,sizeof stage->parameter);
  for(unsigned pg=0;pg<fx_catalog_page_count(e);++pg)for(unsigned shift=0;shift<2;++shift){s.parameter_page=pg;s.shifted=shift;arcs=labels=titles=input_columns=output_columns=0;mixer_view_paint(&s,&painter);
   assert(labels&&arcs&&!titles&&input_columns==84&&output_columns==84);++count;}
  s.parameter_page=s.shifted=0;
  for(unsigned frame=0;frame<16;++frame){s.now_ms=5000+frame*80;monitor.input_peak=.65f+.25f*sinf(frame*.5f);monitor.output_peak=monitor.input_peak*.8f;
   for(unsigned i=0;i<MIXER_FX_MONITOR_FRAMES;++i){monitor.input_pcm[i]=monitor.input_peak*sinf(i*.08f+frame*.3f);monitor.pcm[i]=monitor.output_peak*tanhf(2*sinf(i*.08f+frame*.3f));}
   char path[1024];snprintf(path,sizeof path,"%s/%08x-%02u.trace",argv[2],e->id,frame);trace=fopen(path,"w");assert(trace);mixer_view_paint(&s,&painter);fclose(trace);trace=NULL;
  }
  s.fx_illustrated=0;titles=0;mixer_view_paint(&s,&painter);assert(titles==1);s.fx_illustrated=1;
  monitor.input_pcm[0]=NAN;monitor.pcm[0]=INFINITY;mixer_view_paint(&s,&painter);
  monitor.input_pcm[0]=monitor.pcm[0]=0;
 }
 printf("PASS HS production visuals: %u page/layer layouts, all sixteen illustrations, matching HS knob arcs and labels, separate input/output signals without duplicate headings, Classic titles retained, nonfinite PCM bounded\n",count);return 0;
}
