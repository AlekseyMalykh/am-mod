/* Current production painter: populated fixture state, not a device capture. */
#include "src/mixer_view.h"
#include "src/fx_catalog.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static FILE *trace;
static void rect(void*u,int x,int y,int w,int h,uint32_t c){
 (void)u;fprintf(trace,"R %d %d %d %d %08x\n",x,y,w,h,c);}
static void text(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t c,int centre){
 (void)u;fprintf(trace,"T %d %d %d %d %u %08x %d %s\n",x,y,w,h,size,c,centre,s);}
static void paint(const char*dir,const char*name,struct mixer_view_state*s){
 char path[1024];snprintf(path,sizeof path,"%s/%s.trace",dir,name);
 trace=fopen(path,"w");assert(trace);struct resample_painter p={NULL,rect,text};
 mixer_view_paint(s,&p);fclose(trace);
}
int main(int argc,char**argv){
 assert(argc==2);struct mixer_project project;mixer_defaults(&project);
 struct mixer_meter_snapshot meter={0};meter.epoch=1;meter.valid_mask=0x3ff;
 for(unsigned i=0;i<10;i++){meter.peak[i][0]=.08f+(float)i*.025f;meter.peak[i][1]=.09f+(float)i*.023f;}
 for(unsigned i=0;i<8;i++){project.output[i]=i+1;project.track[i].mix.level_db=-(float)i*2;}
 strcpy(project.track[2].name,"Bass");project.track[2].fx.count=2;
 assert(fx_mixer_catalog_stage(0,48000,&project.track[2].fx.stage[0]));
 assert(fx_mixer_catalog_stage(1,48000,&project.track[2].fx.stage[1]));
 struct mixer_view_state s={0};s.project=&project;s.meter=&meter;s.now_ms=s.meter_ms=1000;
 s.rate=48000;s.epoch=1;s.primary=2;s.selected=4;s.present[0]=0x01110001015fu;
 s.page=MIXER_OVERVIEW;paint(argv[1],"overview",&s);
 s.master=1;paint(argv[1],"master",&s);s.master=0;
 s.page=MIXER_OVERVIEW;s.fx_editing=0;s.selected=0;s.source_page=1;paint(argv[1],"synth",&s);
 s.source_page=2;paint(argv[1],"rear",&s);
 return 0;
}
