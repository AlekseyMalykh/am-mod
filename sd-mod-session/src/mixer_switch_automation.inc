/* UI transaction: audible automation never rewrites the saved Mixer base. */
#pragma weak pt_arr_manual_switches
static int mixer_switch_action(struct mixer_control*c,unsigned action,int down,uint64_t ticket,int pad){
 uint64_t epoch,lap;int64_t tick;
 /* When a lane is playing, toggle what is audible, leaving the curve intact.
  * Tracks without automation still go through the normal project edit. */
 if(!pad&&down&&c&&c->active&&ticket==c->ticket&&c->view.page==MIXER_OVERVIEW&&
    !c->view.master&&!c->view.source_page&&!c->view.synth_page&&
#ifdef MPC_MULTI_INPUT_STAGE2
    !c->view.synth_shortcuts&&
#endif
    !c->view.quick.open&&!c->naming&&!c->view.plugin_buttons&&!c->view.fx_delete&&
    (action==MIXER_MUTE||action==MIXER_B3)&&!(c->owned_buttons&(1u<<action))&&
    pt_arr_manual_switches&&pt_arr_auto_mix&&am_arrange_playback_automation_clock&&
    !(pt_arr_auto_armed&&pt_arr_auto_armed())&&
    (tick=am_arrange_playback_automation_clock(&epoch,&lap))>=0){
  struct am_auto_mix live[8]={0};
  unsigned field=action==MIXER_B3,mask=0,bits=0,all=1;
  unsigned selected_tracks=c->shift?255u:c->view.selected;
  if(pt_arr_auto_mix(epoch,tick,live)){
   for(unsigned i=0;i<8;++i)if(selected_tracks&(1u<<i)){
    const struct mixer_mix*m=&c->desired.track[i].mix;
    unsigned value=field?m->solo:m->mute;
    if(live[i].switch_mask&(1u<<field)){
     value=field?live[i].solo:live[i].mute;mask|=1u<<(2*i+field);
    }
    if(!value)all=0;
   }
   if(mask){
    unsigned next=!c->shift&&!all;
    if(next)bits=mask;
    pt_arr_manual_switches(epoch,mask,bits);
    for(unsigned i=0;i<8;++i)if((selected_tracks&(1u<<i))&&!(mask&(1u<<(2*i+field)))){
     struct mixer_mix*m=&c->desired.track[i].mix;
     if(field)m->solo=next;else m->mute=next;
     changed(c);
    }
    c->owned_buttons|=1u<<action;c->message="Manual until Stop";return 1;
   }
  }
 }
 if(!c||!c->active||ticket!=c->ticket||!down||c->naming||
    c->catalog||c->view.fx_delete||(!pad&&action==MIXER_B3&&c->shift&&c->view.page==MIXER_KNOB_FX)||
    (!pad&&action!=MIXER_MUTE&&action!=MIXER_B2&&action!=MIXER_B3)||
    !automation_clock(&epoch,&tick,&lap)||tick<0)return pad?mixer_pad_base(c,action,down,ticket):mixer_button_base(c,(enum mixer_action)action,down,ticket);
 unsigned base[8][3],before[8][3],dirty=c->dirty;
 struct mixer_project original=c->desired;
 unsigned fx_base[9][FX_CHAIN_MAX],fx_before[9][FX_CHAIN_MAX];
 for(unsigned bus=0;bus<9;++bus){
  struct fx_chain_config*fx=bus<8?&c->desired.track[bus].fx:&c->desired.master.fx;
  for(unsigned slot=0;slot<fx->count;++slot){
   struct fx_stage*s=fx->stage+slot;fx_base[bus][slot]=fx_before[bus][slot]=s->bypass;
   struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
   unsigned n=pt_arr_auto_target_values?pt_arr_auto_target_values(epoch,AM_AUTO_FX_SWITCH,am_auto_fx_address(bus+1,slot,fx_auto_effect(s)),tick,values):0;
   for(unsigned j=0;j<n;++j)if(values[j].parameter==0)fx_before[bus][slot]=values[j].value>=.5f;
   s->bypass=fx_before[bus][slot];
  }
 }
 for(unsigned i=0;i<8;++i){
  struct mixer_channel*ch=c->desired.track+i;
  base[i][0]=ch->mix.mute;base[i][1]=ch->mix.solo;base[i][2]=ch->fx_bypass;
  memcpy(before[i],base[i],sizeof base[i]);
  struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
  unsigned n=pt_arr_auto_target_values?pt_arr_auto_target_values(epoch,AM_AUTO_MIX_SWITCH,i+1,tick,values):0;
  for(unsigned j=0;j<n;++j)if(values[j].parameter<3)before[i][values[j].parameter]=values[j].value>=.5f;
  ch->mix.mute=before[i][0];ch->mix.solo=before[i][1];ch->fx_bypass=before[i][2];
 }
 int result=pad?mixer_pad_base(c,action,down,ticket):mixer_button_base(c,(enum mixer_action)action,down,ticket);unsigned musical=0;
 for(unsigned bus=0;bus<9;++bus){
  struct fx_chain_config*fx=bus<8?&c->desired.track[bus].fx:&c->desired.master.fx;
  for(unsigned slot=0;slot<fx->count;++slot){struct fx_stage*s=fx->stage+slot;
   if(s->bypass!=fx_before[bus][slot]){
    struct am_auto_plugin_target target={.instance=am_auto_fx_address(bus+1,slot,fx_auto_effect(s)),.parameter=0,.kind=AM_AUTO_FX_SWITCH};
    snprintf(target.label,sizeof target.label,"%s %c FX%u Bypass",bus==8?"Master":"Track",bus==8?'M':'A'+bus,slot+1);
    record_parameter(c,&target,(float)s->bypass,(float)fx_base[bus][slot],epoch,tick,lap);musical=1;
   }
   s->bypass=fx_base[bus][slot];
  }
 }
 for(unsigned i=0;i<8;++i){
  struct mixer_channel*ch=c->desired.track+i;unsigned after[]={ch->mix.mute,ch->mix.solo,ch->fx_bypass};
  for(unsigned field=0;field<3;++field)if(after[field]!=before[i][field]){
   struct am_auto_plugin_target target={.instance=i+1,.parameter=field,.kind=AM_AUTO_MIX_SWITCH};
   snprintf(target.label,sizeof target.label,"%c %s",'A'+i,field==0?"Mute":field==1?"Solo":"FX Bypass");
   record_parameter(c,&target,(float)after[field],(float)base[i][field],epoch,tick,lap);musical=1;
  }
  ch->mix.mute=base[i][0];ch->mix.solo=base[i][1];ch->fx_bypass=base[i][2];
 }
 if(musical&&!memcmp(&original,&c->desired,sizeof original))c->dirty=dirty;
 return result;
}
int mixer_control_button(struct mixer_control*c,enum mixer_action action,int down,uint64_t ticket){return mixer_switch_action(c,(unsigned)action,down,ticket,0);}
int mixer_control_pad(struct mixer_control*c,unsigned pad,int down,uint64_t ticket){return mixer_switch_action(c,pad,down,ticket,1);}
