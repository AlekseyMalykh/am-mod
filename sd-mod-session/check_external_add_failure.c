#include "src/mixer_control.h"
#include "src/fx_catalog.h"
#include "src/external_plugin_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static char failure[256]="External plugin history memory limit reached";
static unsigned attempted,submitted;
static struct fx_catalog_entry external={.id=0x58000001,.name="Fixture External",.category="VST2"};
unsigned am_external_catalog_count(void){return 1;}
const struct fx_catalog_entry*am_external_catalog_at(unsigned index){return index?NULL:&external;}
const struct fx_catalog_entry*am_external_catalog_find(uint32_t id){return id==external.id?&external:NULL;}
int am_external_catalog_stage(unsigned index,double rate,struct fx_stage*out){assert(index==0&&rate==44100&&out);++attempted;return 0;}
const char*am_external_error(void){return failure;}
static int submit(void*u,const struct mixer_project*p,uint64_t old,uint64_t*next){(void)u;assert(p->track[0].fx.count==1&&p->track[0].fx.stage[0].kind!=FX_STAGE_EXTERNAL);++submitted;*next=old+1;return 1;}
static void button(struct mixer_control*c,enum mixer_action a){uint64_t t=mixer_control_ticket(c);assert(mixer_control_button(c,a,1,t)&&mixer_control_button(c,a,0,t));}
int main(void){
 struct mixer_project p;mixer_defaults(&p);struct mixer_control_ops ops={NULL,submit};
 struct mixer_control*c=mixer_control_create(&ops,44100);assert(c&&mixer_control_confirm(c,&p,1,1)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);
 button(c,MIXER_KNOB);button(c,MIXER_SELECT);fx_mixer_search_set("Fixture External");assert(fx_mixer_filtered_count(0)==1);
 button(c,MIXER_SELECT);assert(attempted==1&&!strcmp(mixer_control_message(c),failure));
 strcpy(failure,"later error");assert(!strcmp(mixer_control_message(c),"External plugin history memory limit reached"));
 struct mixer_view_state view;mixer_control_view(c,1000,&view);assert(view.fx_catalog&&!view.project->track[0].fx.count);mixer_control_tick(c);assert(!submitted);
 failure[0]=0;button(c,MIXER_SELECT);assert(attempted==2&&!strcmp(mixer_control_message(c),"Cannot add selected effect"));
 fx_mixer_search_set(fx_catalog_at(0)->name);button(c,MIXER_SELECT);mixer_control_tick(c);assert(submitted==1);
 mixer_control_destroy(c);puts("PASS external add failure: visible stable reason, empty-reason fallback, no invalid submission, browser stays usable and builtin add still works");
}
