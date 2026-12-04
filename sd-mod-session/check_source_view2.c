#define main legacy_painter_checks
#define rear_native_source legacy_rear_native_source
#define rear_setting legacy_view_rear_setting
#include "check_mixer_view.c"
#undef rear_native_source
#undef rear_setting
#undef main
#include "src/source_channel.h"
#include "src/rear_audio.h"
static unsigned fixture_input_mode;
unsigned rear_setting(unsigned ch,unsigned field){return field==REAR_MODE?fixture_input_mode:legacy_view_rear_setting(ch,field);}
static unsigned mix_labels,choice_probe,choice_left,choice_right;
static int selected_input=1;
int rear_native_source(void){return selected_input;}
static unsigned compare_strip;
static uint64_t strip_hash;
static void hash_number(uint64_t value){strip_hash=(strip_hash^value)*UINT64_C(1099511628211);}
static void hash_geometry(int x,int y,int w,int h,uint32_t colour){hash_number((unsigned)x);hash_number((unsigned)y);hash_number((unsigned)w);hash_number((unsigned)h);hash_number(colour);}
static unsigned input_spectrum,source_layout_probe,left_rail,right_meter,pan_knob,output_knob;
static void source_rect(void*u,int x,int y,int w,int h,uint32_t colour){if(choice_probe&&colour==0xffffc247u&&w==1&&h==1&&y==112){if(x==160)++choice_left;if(x==298)++choice_right;}if(compare_strip&&x<80&&y>=36&&y<198){hash_number(1);hash_geometry(x,y,w,h,colour);}if(colour==0xff386477u)++input_spectrum;if(source_layout_probe){if(x==20&&y==106&&w==5&&h==86)++left_rail;if(x==111&&w==156&&h==12)++right_meter;}r(u,x,y,w,h,colour);}
static void source_text(void*u,const char*text,int x,int y,int w,int h,unsigned size,uint32_t ink,int centre){
 if(!strcmp(text,"L+R Mix"))++mix_labels;
 if(compare_strip&&x<80&&y>=36&&y<198){hash_number(2);hash_geometry(x,y,w,h,ink);hash_number(size);hash_number((unsigned)centre);for(const char*q=text;*q;++q)hash_number((unsigned char)*q);hash_number(0);}
 if(source_layout_probe&&y==200){if(x<106&&(!strcmp(text,"Balance")||!strcmp(text,"Pan")))++pan_knob;if(x>=106&&x<213&&!strcmp(text,"Output"))++output_knob;}
 t(u,text,x,y,w,h,size,ink,centre);
}
int main(int argc,char**argv){
 assert(argc==2);struct mixer_project model;mixer_defaults(&model);struct mixer_view_state s={.project=&model,.primary=0,.source_page=1,.rate=48000,.fx_editing=1};
 const struct resample_painter painter={NULL,source_rect,source_text};
 static struct mixer_fx_monitor signal;signal.stereo=1;
 for(unsigned n=0;n<4096;++n){signal.input_right[n]=.005f*sinf(6.283185307179586f*440*n/48000);signal.input_pcm[n]=signal.input_right[n]*.5f;signal.output_right[n]=signal.input_right[n]*.3f;signal.pcm[n]=signal.output_right[n]*.5f;}
 for(unsigned split=0;split<2;++split){model.source_split=split;
  for(unsigned page=1;page<=3;++page)for(unsigned tab=0;tab<3;++tab){s.source_page=page;s.source_tab=tab;s.page=tab==1?MIXER_KNOB_FX:MIXER_OVERVIEW;s.fx_parameters=0;s.fx_signal=NULL;char name[48];snprintf(name,sizeof name,"source2-%u-%u-%u",split,page,tab);compare_strip=tab==0;strip_hash=0;paint_trace(argv[1],name,&s,&painter);if(compare_strip){uint64_t actual=strip_hash;strip_hash=0;mixer_view_channel_strip(&s,0,0,80,&painter);assert(actual==strip_hash);}compare_strip=0;}
 }
 model.source_split=1;s.source_page=2;s.source_tab=2;s.page=MIXER_OVERVIEW;s.fx_parameters=0;s.fx_signal=NULL;s.cursor=3;
 fixture_input_mode=REAR_MIX;s.cursor=1;mix_labels=0;paint_trace(argv[1],"source2-lr-mix-route",&s,&painter);assert(mix_labels);
 fixture_input_mode=REAR_STEREO;model.source_split=0;s.input_edit=1;s.input_value=2;mix_labels=0;paint_trace(argv[1],"source2-mode-draft",&s,&painter);assert(mix_labels);s.input_edit=0;model.source_split=1;s.cursor=3;
 selected_input=0;paint_trace(argv[1],"source2-mic-route",&s,&painter);selected_input=5;paint_trace(argv[1],"source2-usb-route",&s,&painter);selected_input=1;
 source_layout_probe=1;s.source_page=1;s.source_tab=0;s.page=MIXER_OVERVIEW;paint_trace(argv[1],"source2-new-source-layout",&s,&painter);source_layout_probe=0;assert(left_rail&&right_meter==2&&pan_knob&&output_knob);
 model.source_split=0;model.source[0].fx.count=1;model.source[0].fx.stage[0].kind=FX_STAGE_EQ;model.source[0].fx.stage[0].eq.count=1;model.source[0].fx.stage[0].eq.band[0]=(struct fx_eq_band){1000,0,1,FX_EQ_BELL,1};
 s.source_page=1;s.source_tab=1;s.page=MIXER_KNOB_FX;s.fx_parameters=1;s.fx_signal=&signal;input_spectrum=0;paint_trace(argv[1],"source2-synth-eq",&s,&painter);assert(input_spectrum&&amber_spectrum);
 /* The original Input FX EQ gets the same visible right-only input spectrum. */
 model.input=model.source[0];s.source_page=0;s.master=2;s.input_tab=1;input_spectrum=0;paint_trace(argv[1],"input-eq-right",&s,&painter);assert(input_spectrum);
 model.input.fx_bypass=1;input_spectrum=0;paint_trace(argv[1],"input-eq-right-bypass",&s,&painter);assert(input_spectrum);
 s.source_page=2;s.source_tab=2;s.page=MIXER_OVERVIEW;s.master=0;s.fx_parameters=0;s.cursor=1;
 choice_probe=1;for(unsigned value=0;value<=2;++value){s.input_edit=1;s.input_value=value;choice_left=choice_right=0;mixer_view_paint(&s,&painter);assert(choice_left==(value>0)&&choice_right==(value<2));}
 s.input_edit=0;choice_left=choice_right=0;mixer_view_paint(&s,&painter);assert(!choice_left&&!choice_right);choice_probe=0;
 puts("PASS finite choice painter: first/right, middle/both, last/left, inactive/none; bounded text");
 puts("PASS source MIX/FX/Route and EQ painter fit 320x240; quiet right-only Input FX EQ draws an input spectrum, including bypass");return 0;
}
