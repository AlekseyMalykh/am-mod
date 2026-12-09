#include "piano_roll.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int enc(void*u,const struct pr_note*n,struct step_event*out){(void)u;*out=n->event;out->data[32]=(unsigned char)n->sound;return 1;}
static int commit(void*u,const struct pr_plan*p){(void)u;(void)p;return 1;}
int main(void){
 struct piano_roll p;struct pr_ops ops={0};ops.encode=enc;ops.commit=commit;assert(pr_init(&p,ops));
 struct pr_note n[2];memset(n,0,sizeof n);
 for(int i=0;i<2;++i){n[i].event.time=i*960;n[i].event.type=3;float v=1;memcpy(n[i].event.data,&v,4);int64_t d=240;memcpy(n[i].event.data+24,&d,8);
  n[i].event.data[32]=(unsigned char)(10+i);n[i].sound=10+i;n[i].event.data[34]=100;n[i].event.data[36]=0x18|(unsigned)i;n[i].event.data[37]=0x5a;}
 unsigned char loaded[128]={0};loaded[10]=loaded[11]=1;
 assert(pr_load(&p,n,2,3840,1,loaded));
 pr_select_all(&p);
 assert(pr_edit_ex(&p,0,0,0,0,-30,2)&&p.plan.added_count==2);
 for(unsigned i=0;i<2;++i){const struct step_event*e=p.plan.added+i;
  assert(e->data[34]==70);assert((e->data[36]&7)==2+i);assert((e->data[36]&~7u)==0x18);assert(e->data[37]==0x5a);}
 assert(pr_edit_ex(&p,0,0,0,0,-500,99)&&p.edit_probability_delta==-100&&p.edit_ratchet_delta==6);
 assert(p.plan.added[0].data[34]==0&&(p.plan.added[0].data[36]&7)==6&&(p.plan.added[1].data[36]&7)==7);
 assert(pr_edit(&p,0,0,0,0)&&p.plan.added_count==0);
 puts("PASS piano roll probability/ratchet: native bytes, bounds, other bits kept, pr_edit unchanged");
 pr_destroy(&p);return 0;}
