#define main legacy_painter_checks
#define rear_native_source legacy_rear_native_source
#include "check_mixer_view.c"
#undef rear_native_source
#undef main
#include "src/source_channel.h"
static int selected_input=1;
int rear_native_source(void){return selected_input;}
static unsigned input_spectrum;
static void source_rect(void*u,int x,int y,int w,int h,uint32_t colour){if(colour==0xff386477u)++input_spectrum;r(u,x,y,w,h,colour);}
int main(int argc,char**argv){
 assert(argc==2);struct mixer_project model;mixer_defaults(&model);struct mixer_view_state s={.project=&model,.primary=0,.source_page=1,.rate=48000,.fx_editing=1};
 const struct resample_painter painter={NULL,source_rect,t};
 static struct mixer_fx_monitor signal;signal.stereo=1;
 for(unsigned n=0;n<4096;++n){signal.input_right[n]=.005f*sinf(6.283185307179586f*440*n/48000);signal.input_pcm[n]=signal.input_right[n]*.5f;signal.output_right[n]=signal.input_right[n]*.3f;signal.pcm[n]=signal.output_right[n]*.5f;}
 for(unsigned split=0;split<2;++split){model.source_split=split;
  for(unsigned page=1;page<=3;++page)for(unsigned tab=0;tab<3;++tab){s.source_page=page;s.source_tab=tab;s.page=tab==1?MIXER_KNOB_FX:MIXER_OVERVIEW;s.fx_parameters=0;s.fx_signal=NULL;char name[48];snprintf(name,sizeof name,"source2-%u-%u-%u",split,page,tab);paint_trace(argv[1],name,&s,&painter);}
 }
 model.source_split=1;s.source_page=2;s.source_tab=2;s.page=MIXER_OVERVIEW;s.fx_parameters=0;s.fx_signal=NULL;s.cursor=3;
 selected_input=0;paint_trace(argv[1],"source2-mic-route",&s,&painter);selected_input=5;paint_trace(argv[1],"source2-usb-route",&s,&painter);selected_input=1;
 model.source_split=0;model.source[0].fx.count=1;model.source[0].fx.stage[0].kind=FX_STAGE_EQ;model.source[0].fx.stage[0].eq.count=1;model.source[0].fx.stage[0].eq.band[0]=(struct fx_eq_band){1000,0,1,FX_EQ_BELL,1};
 s.source_page=1;s.source_tab=1;s.page=MIXER_KNOB_FX;s.fx_parameters=1;s.fx_signal=&signal;input_spectrum=0;paint_trace(argv[1],"source2-synth-eq",&s,&painter);assert(input_spectrum&&amber_spectrum);
 /* The original Input FX EQ gets the same visible right-only input spectrum. */
 model.input=model.source[0];s.source_page=0;s.master=2;s.input_tab=1;input_spectrum=0;paint_trace(argv[1],"input-eq-right",&s,&painter);assert(input_spectrum);
 model.input.fx_bypass=1;input_spectrum=0;paint_trace(argv[1],"input-eq-right-bypass",&s,&painter);assert(input_spectrum);
 puts("PASS source MIX/FX/Route and EQ painter fit 320x240; quiet right-only Input FX EQ draws an input spectrum, including bypass");return 0;
}
