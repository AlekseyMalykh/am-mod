#define main previous_mixer_main
#include "check_mixer_control.c"
#undef main
#include <stdlib.h>
static void*fake_create(void*u,uint32_t id,double rate,const float*p){(void)u;(void)rate;(void)p;return (void*)(uintptr_t)id;}
static void fake_destroy(void*u,void*p){(void)u;(void)p;}
static void fake_process(void*u,void*p,float*pcm,size_t n){(void)u;for(size_t i=0;i<n*2;++i)pcm[i]=(uintptr_t)p==101?pcm[i]+1:pcm[i]*2;}
int main(void){
 mixer_defaults(&accepted);struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
 assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);button(c,MIXER_KNOB);
 pad(c,11,1);pad(c,11,0);assert(view(c).fx_catalog&&view(c).fx_slot==3);button(c,MIXER_SELECT);ack(c);
 assert(accepted.track[0].fx.count==4&&accepted.track[0].fx.stage[3].kind==FX_STAGE_EQ);
 for(unsigned i=0;i<3;++i)assert(accepted.track[0].fx.stage[i].kind==FX_STAGE_EMPTY);
 pad(c,10,1);pad(c,10,0);assert(view(c).fx_catalog);button(c,MIXER_SELECT);ack(c);
 assert(accepted.track[0].fx.stage[2].kind==FX_STAGE_EQ&&accepted.track[0].fx.stage[3].kind==FX_STAGE_EQ);
 button(c,MIXER_ERASE);button(c,MIXER_B3);ack(c);
 assert(accepted.track[0].fx.count==4&&!accepted.track[0].fx.stage[2].kind&&accepted.track[0].fx.stage[3].kind==FX_STAGE_EQ);
 pad(c,11,1);pad(c,11,0);button(c,MIXER_B1);
 uint64_t ticket=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_ERASE);mixer_control_button(c,MIXER_SHIFT,0,ticket);
 pad(c,8,1);pad(c,8,0);mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B3);mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c);
 assert(accepted.track[0].fx.stage[0].kind==FX_STAGE_EQ&&accepted.track[0].fx.stage[3].kind==FX_STAGE_EQ);
 mixer_control_button(c,MIXER_SHIFT,1,ticket);cc(c,0x64,1);mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c);
 assert(!accepted.track[0].fx.stage[0].kind&&accepted.track[0].fx.stage[1].kind==FX_STAGE_EQ&&accepted.track[0].fx.stage[3].kind==FX_STAGE_EQ);
 size_t size=0;assert(mixer_encode(&accepted,NULL,0,&size)==MIXER_OK);char*data=malloc(size+1);assert(data&&mixer_encode(&accepted,data,size+1,NULL)==MIXER_OK);struct mixer_project restored;assert(mixer_decode(data,size,&restored)==MIXER_OK);free(data);
 assert(restored.track[0].fx.count==4);
 for(unsigned i=0;i<4;++i){const struct fx_stage*a=&accepted.track[0].fx.stage[i],*b=&restored.track[0].fx.stage[i];assert(a->kind==b->kind&&a->bypass==b->bypass&&a->native_id==b->native_id);
  if(a->kind==FX_STAGE_EQ){assert(a->eq.count==b->eq.count&&a->eq.output_db==b->eq.output_db);for(unsigned j=0;j<a->eq.count;++j)assert(a->eq.band[j].hz==b->eq.band[j].hz&&a->eq.band[j].gain_db==b->eq.band[j].gain_db);}}
 mixer_control_destroy(c);
 struct fx_chain_config chain={0};chain.count=4;chain.stage[1].kind=chain.stage[3].kind=FX_STAGE_NATIVE;chain.stage[1].native_id=101;chain.stage[3].native_id=102;
 struct fx_backend backend={NULL,fake_create,fake_destroy,fake_process};struct fx_program*program=fx_program_prepare(&chain,48000,&backend);assert(program);float pcm[2]={3,3};fx_program_process(program,pcm,1);assert(pcm[0]==8&&pcm[1]==8);fx_program_destroy(program);
 puts("PASS four fixed FX positions: first in slot 4, second in 3, delete preserves slot 4, Copy/Paste into gap, move into gap, sparse codec roundtrip and noncommutative DSP order");return 0;
}
