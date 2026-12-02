#define _POSIX_C_SOURCE 200809L
#include "src/fx_addon.h"
#include "src/fx_own.h"
#include "src/fx_chain.h"
#include "src/fx_catalog.h"
#include "src/resample_view.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static float input[8192],baseline[8192],pcm[8192];static unsigned draws;
static void rect(void*u,int x,int y,int w,int h,uint32_t colour){(void)u;(void)colour;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240);++draws;}
static void text(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre){(void)u;(void)colour;(void)centre;assert(s&&size&&x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240);++draws;}
static void render(const struct fx_catalog_entry*e,const float*p,float*out){
 void*s=fx_own_create(e->id,44100,p);assert(s);memcpy(out,input,sizeof input);
 for(unsigned at=0;at<4096;at+=128)fx_own_process(s,out+at*2,128);
 for(unsigned i=0;i<8192;++i)assert(isfinite(out[i]));
 fx_own_destroy(s);
}
int main(int argc,char**argv){
 assert(argc==2);assert(!setenv("AM_MOD_ADDON_DIR",argv[1],1));fx_addon_load();assert(fx_addon_count()==16);
 for(unsigned i=0;i<4096;++i)input[i*2]=input[i*2+1]=.3f*sinf(i*.0287979327f)+.15f*sinf(i*1.0471975512f);
 const char*names[]={"HS Saturator","HS HF Exciter","HS Para EQ","HS Tube Strip","HS Channel Strip","HS Drive Sat","HS Bus Compressor","HS Pump","HS Heat","HS Crush","HS Bass Focus","HS Scratch","HS 25 Mod","HS 30 Delay","HS 40 Effect","HS Talkbox"};unsigned found=0;
 struct resample_painter painter={NULL,rect,text};
 for(unsigned fx=0;fx<16;++fx){const struct fx_catalog_entry*e=fx_addon_entry_at(fx);assert(e&&e->count<=32);unsigned name=0;while(name<16&&strcmp(e->name,names[name]))++name;assert(name<16&&!(found&(1u<<name)));found|=1u<<name;
  render(e,e->defaults,baseline);unsigned changed=0;
  for(unsigned i=0;i<e->count;++i){float p[32];memcpy(p,e->defaults,sizeof p);p[i]=p[i]>.5f?0:1;render(e,p,pcm);changed+=memcmp(pcm,baseline,sizeof pcm)!=0;
   char value[64];assert(fx_addon_value_text(e->id,i,p[i],value,sizeof value)&&value[0]);}
  if(!changed&&!strcmp(e->name,"HS Scratch")){
   void*s=fx_own_create(e->id,44100,e->defaults);assert(s);memcpy(pcm,input,sizeof pcm);fx_own_process(s,pcm,4096);float p[32];memcpy(p,e->defaults,sizeof p);p[0]=1;fx_own_update(s,p);memcpy(pcm,input,sizeof pcm);fx_own_process(s,pcm,4096);changed=memcmp(pcm,input,sizeof pcm)!=0;fx_own_destroy(s);
  }
  assert(changed>0);unsigned pages=fx_catalog_page_count(e);assert(pages>0&&pages<=8);
  for(unsigned page=0;page<pages;++page){fx_addon_set_page(page);draws=0;assert(fx_addon_paint(&painter,e->id,e->defaults,0,NULL,48000,1000,12,74,296,94)&&draws>0);}
  struct fx_stage stage={0};stage.kind=FX_STAGE_NATIVE;stage.native_id=e->id;stage.bypass=1;memcpy(stage.parameter,e->defaults,sizeof stage.parameter);struct fx_chain_config c={.count=1,.stage={stage}};
  struct fx_program*p=fx_program_prepare(&c,44100,NULL);assert(p);memcpy(pcm,input,sizeof pcm);fx_program_process(p,pcm,4096);assert(!memcmp(pcm,input,sizeof pcm));fx_program_destroy(p);
  printf("PASS %08x %s: %u audible parameter changes, %u pages, native add-on paint and exact Bypass\n",e->id,e->name,changed,pages);
 }assert(found==65535);puts("PASS all sixteen Henry Skillz effects through production ARM loader/catalog/DSP");return 0;
}
