/* Mixer control owner. Bindings store addresses, not pointers into an FX chain. */
#include "mixer_runtime.h"
#include "pattern_tools.h"
#include "synth_tracks.h"
#pragma weak pt_arr_synth_channels
#pragma weak pt_arr_synth_by_id
#pragma weak pt_serial
#pragma weak pt_epoch
#pragma weak mixer_runtime_synth_channel_set
#pragma weak mixer_runtime_synth_parameter_set
#pragma weak am_synth_instance_param_get
#pragma weak am_synth_instance_param_set
static struct mixer_channel *quick_channel(struct mixer_control*c,unsigned bus,uint64_t id,int effect){
    if(bus==MIXER_QUICK_SYNTH_BUS){
        if(!id)return &c->desired.source[0];
        struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
        uint64_t receipt=pt_serial?pt_serial():0;
        int n=pt_arr_synth_channels?pt_arr_synth_channels(rows,AM_SYNTH_CHANNELS,&epoch):0;
        if(n<0||n>(int)AM_SYNTH_CHANNELS||!receipt)return NULL;
        for(int i=0;i<n;++i)if(rows[i].id==id){
            c->quick_synth_base=rows[i];c->quick_synth_epoch=epoch;c->quick_synth_receipt=receipt;
            if(effect&&rows[i].shared_source)return &c->desired.source[0];
            struct mixer_channel*ch=&c->quick_synth_edit;memset(ch,0,sizeof *ch);
            snprintf(ch->name,sizeof ch->name,"%s",rows[i].name);ch->fx=rows[i].fx;ch->fx_bypass=rows[i].fx_bypass;
            ch->mix.level_db=rows[i].level/10.f;ch->mix.pan=rows[i].pan/50.f;ch->mix.mute=rows[i].mute;ch->mix.solo=rows[i].solo;
            return ch;
        }
        return NULL;
    }
    return bus==MIXER_TRACKS?&c->desired.master:&c->desired.track[bus];
}
static void quick_channel_changed(struct mixer_control*c,struct mixer_channel*ch){
    if(ch!=&c->quick_synth_edit){changed(c);return;}
    struct am_synth_channel next=c->quick_synth_base;
    next.fx=ch->fx;next.fx_bypass=ch->fx_bypass;
    next.level=isfinite(ch->mix.level_db)?(int)lroundf(ch->mix.level_db*10):-600;next.pan=(int)lroundf(ch->mix.pan*50);
    if(!mixer_runtime_synth_channel_set||!mixer_runtime_synth_channel_set(&next,c->quick_synth_epoch,c->quick_synth_receipt))
        c->message="Synth edit not applied / stop recording or retry";
}
static void quick_bus_label(struct mixer_control*c,unsigned bus,uint64_t id,char*out,size_t size){
    if(bus==MIXER_QUICK_SYNTH_BUS){
        struct mixer_channel*ch=quick_channel(c,bus,id,0);
        if(ch)snprintf(out,size,"%.23s",id?ch->name:"Synth Input");
        else snprintf(out,size,"Synth unavailable");
    }else if(bus==MIXER_TRACKS)snprintf(out,size,"Master");
    else snprintf(out,size,"%c",'A'+bus);
}
static float synth_mix_current(uint64_t id,unsigned field,float base){
    uint64_t epoch=0,lap=0;int64_t tick=0;
    if(!id||!am_arrange_playback_automation_clock||!pt_arr_auto_target_values)return base;
    tick=am_arrange_playback_automation_clock(&epoch,&lap);if(tick<0)return base;
    struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
    unsigned n=pt_arr_auto_target_values(epoch,AM_AUTO_SYNTH_MIX,id,tick,values);
    for(unsigned i=0;i<n;++i)if(values[i].parameter==field)return am_synth_mix_value(field,values[i].value);
    return base;
}
static int record_synth_mix(struct mixer_control*c,uint64_t id,const char*name,unsigned field,float value,float base){
    uint64_t epoch=0,lap=0;int64_t tick=0;
    if(!automation_clock(&epoch,&tick,&lap))return 0;
    if(!id){c->message="Choose a project Synth for channel automation";return 1;}
    struct am_auto_plugin_target target={.instance=id,.parameter=field,.kind=AM_AUTO_SYNTH_MIX};
    snprintf(target.label,sizeof target.label,"%.38s / %s",name,field==AM_AUTO_PAN?"Pan":"Level");
    record_parameter(c,&target,am_synth_mix_normalized(field,value),am_synth_mix_normalized(field,base),epoch,tick,lap);return 1;
}
static unsigned quick_instrument_parameter(unsigned ordinal,unsigned*out){
    unsigned count=0;
    for(unsigned i=0;i<36;++i)if(am_synth_auto_parameter(i)){if(out&&count==ordinal)*out=i;++count;}
    return count;
}
struct quick_instrument_state {struct pt_track_instrument sound;uint64_t owner,ref,epoch,receipt;};
static int quick_instrument_state(struct mixer_control*c,uint64_t id,struct quick_instrument_state*out){
    memset(out,0,sizeof *out);out->owner=id;
    if(id){
        if(!pt_arr_synth_by_id||!pt_arr_synth_by_id(id,&out->sound,NULL,0))return 0;
        out->epoch=pt_epoch?pt_epoch():0;out->receipt=pt_serial?pt_serial():0;
        if(out->sound.follow_input)out->owner=0;
    }
    for(unsigned i=0;i<c->desired.external_instrument_count;++i)
        if(c->desired.external_instrument[i].id==out->owner){out->ref=c->desired.external_instrument[i].state;break;}
    return 1;
}
static int quick_instrument_target(struct mixer_control*c,const struct mixer_quick_binding*q,
                                   struct am_auto_plugin_target*target,float*base,float*requested){
    struct quick_instrument_state state;
    if(q->kind!=MIXER_QUICK_INSTRUMENT||!quick_instrument_state(c,q->instrument,&state))return 0;
    if(state.ref){
        int ok=q->effect&&q->instance&&am_external_snapshot_id&&am_external_snapshot_id(state.ref)==q->effect&&
            am_external_automation_target&&am_external_automation_target(state.ref,q->parameter,requested,base,target)&&
            target->instance==q->instance;
        if(ok){char name[24],label[AM_AUTO_PLUGIN_LABEL];quick_bus_label(c,q->bus,q->instrument,name,sizeof name);
            snprintf(label,sizeof label,"%.20s / %.31s",name,target->label);snprintf(target->label,sizeof target->label,"%s",label);}
        return ok;
    }
    if(q->effect||q->instance||!am_synth_auto_parameter(q->parameter))return 0;
    unsigned maximum=am_synth_parameter_max(q->parameter),value=0;
    if(state.owner)value=state.sound.parameters[q->parameter];
    else if(am_synth_instance_param_get)value=am_synth_instance_param_get(0,q->parameter);
    else if(am_synth_param_get)value=am_synth_param_get(q->parameter);
    else return 0;
    *base=value/(float)maximum;
    if(requested)*requested=roundf(*requested*maximum)/maximum;
    target->kind=state.owner?AM_AUTO_SYNTH_INSTANCE:AM_AUTO_SYNTH;
    target->instance=state.owner?state.owner:1;target->parameter=q->parameter;
    char name[24];quick_bus_label(c,q->bus,q->instrument,name,sizeof name);
    unsigned field=q->parameter<7?q->parameter:q->parameter+6;
    const char*parameter=mixer_view_synth_name?mixer_view_synth_name((int)field):"Parameter";
    snprintf(target->label,sizeof target->label,"%.23s / %.27s",name,parameter);
    return 1;
}
static int quick_instrument_apply(struct mixer_control*c,const struct mixer_quick_binding*q,float value){
    struct quick_instrument_state state;
    if(!quick_instrument_state(c,q->instrument,&state))return 0;
    if(state.ref){
        struct fx_stage stage={.kind=FX_STAGE_EXTERNAL,.native_id=q->effect,.external_state=state.ref};
        if(!am_external_stage_set||!am_external_stage_set(&stage,q->parameter,value))return 0;
        for(unsigned i=0;i<c->desired.external_instrument_count;++i)
            if(c->desired.external_instrument[i].id==state.owner&&c->desired.external_instrument[i].state==state.ref){
                c->desired.external_instrument[i].state=stage.external_state;changed(c);return 1;
            }
        return 0;
    }
    unsigned adjusted=(unsigned)lroundf(value*am_synth_parameter_max(q->parameter));
    if(!state.owner){
        if(am_synth_instance_param_set)return am_synth_instance_param_set(0,q->parameter,adjusted);
        if(am_synth_param_set){am_synth_param_set(q->parameter,adjusted);return 1;}
        return 0;
    }
    return mixer_runtime_synth_parameter_set&&
        mixer_runtime_synth_parameter_set(state.owner,q->parameter,adjusted,state.epoch,state.receipt);
}

static int quick_target(struct mixer_control*c,const struct mixer_quick_binding*q,
                        struct am_auto_plugin_target*target,float*base,
                        struct fx_stage**stage,float *requested){
    if(q->kind!=MIXER_QUICK_EFFECT)return 0;
    struct mixer_channel*channel=quick_channel(c,q->bus,q->instrument,1);
    if(!channel)return 0;
    struct fx_chain_config *chain=&channel->fx;
    if(q->slot>=chain->count)return 0;
    struct fx_stage*s=&chain->stage[q->slot];
    if(fx_auto_effect(s)!=q->effect)return 0;
    *stage=s;
    if(s->kind==FX_STAGE_EXTERNAL){
        return q->instance&&am_external_automation_target&&
            am_external_automation_target(s->external_state,q->parameter,requested,base,target)&&
            target->instance==q->instance;
    }
    if(q->instance||!fx_auto_parameter(s,q->parameter))return 0;
    const struct fx_catalog_entry *entry=s->kind==FX_STAGE_EQ?NULL:fx_catalog_find(s->native_id);
    char eq[24];
    const char *name=entry?fx_catalog_parameter_label(entry,q->parameter):NULL;
    if(s->kind==FX_STAGE_EQ){
        const char* const fields[]={"Freq","Gain","Type","Q","Enable"};
        if(q->parameter==FX_AUTO_OUTPUT)snprintf(eq,sizeof eq,"Output");
        else snprintf(eq,sizeof eq,"Band %u %s",1+q->parameter/FX_AUTO_BAND_FIELDS,fields[q->parameter%FX_AUTO_BAND_FIELDS]);
        name=eq;
    }
    if(!name||!*name)return 0;
    unsigned bus=q->bus+1;
    target->kind=AM_AUTO_BUILTIN_FX;
    target->instance=am_auto_fx_address(bus,q->slot,q->effect);
    target->parameter=q->parameter;
    if(q->bus==MIXER_QUICK_SYNTH_BUS&&q->instrument&&channel==&c->quick_synth_edit){
        target->kind=AM_AUTO_SYNTH_FX;target->instance=q->instrument;
        if(!am_synth_fx_parameter(s,q->slot,q->parameter,&target->parameter))return 0;
    }
    const char *effect=s->kind==FX_STAGE_EQ?"EQ":entry->name;
    snprintf(target->label,sizeof target->label,"%.21s / %.27s",effect,name);
    *base=s->kind==FX_STAGE_EQ?fx_auto_eq_value(&s->eq,q->parameter):s->parameter[q->parameter];
    return 1;
}

/* UI and takeover read the same live target as DSP, independent of Record arm. */
static float quick_target_current(const struct am_auto_plugin_target*target,float base){
    if(!am_arrange_playback_automation_clock||!pt_arr_auto_target_values)return base;
    uint64_t epoch=0,lap=0;int64_t tick=am_arrange_playback_automation_clock(&epoch,&lap);
    if(tick<0)return base;
    struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
    unsigned n=pt_arr_auto_target_values(epoch,target->kind,target->instance,tick,values);
    for(unsigned i=0;i<n;++i)if(values[i].parameter==target->parameter)return values[i].value;
    return base;
}
static float quick_mix_current(unsigned bus,unsigned field,float base){
    if(bus>=AM_AUTO_TRACKS||!pt_arr_auto_mix||!am_arrange_playback_automation_clock)return base;
    uint64_t epoch=0,lap=0;int64_t tick=am_arrange_playback_automation_clock(&epoch,&lap);
    struct am_auto_mix values[AM_AUTO_TRACKS]={0};
    return tick>=0&&pt_arr_auto_mix(epoch,tick,values)&&(values[bus].mask&(1u<<field))?values[bus].value[field]:base;
}
static void quick_label(struct mixer_control*c,const struct mixer_quick_binding*q,
                        char*label,size_t size,char*value,size_t value_size){
    char bus[24];quick_bus_label(c,q->bus,q->instrument,bus,sizeof bus);
    if(!q->kind){snprintf(label,size,"Unassigned");return;}
    if(q->kind==MIXER_QUICK_INSTRUMENT){
        struct am_auto_plugin_target target={0};float base=0,requested=0;
        if(!quick_instrument_target(c,q,&target,&base,&requested)){snprintf(label,size,"Synth parameter unavailable");return;}
        snprintf(label,size,"%s",target.label);snprintf(value,value_size,"%.0f%%",quick_target_current(&target,base)*100);return;
    }
    if(q->kind==MIXER_QUICK_EFFECT){
        struct am_auto_plugin_target target={0};
        struct fx_stage *stage=NULL;
        float base=0,requested=0;
        if(!quick_target(c,q,&target,&base,&stage,&requested)){
            snprintf(label,size,"%s FX%u / Unavailable",bus,1+q->slot);
            return;
        }
        snprintf(label,size,"%s FX%u / %.39s",bus,1+q->slot,target.label);
        snprintf(value,value_size,"%.0f%%",quick_target_current(&target,base)*100);
        return;
    }
    const struct mixer_channel*channel=quick_channel(c,q->bus,q->instrument,0);
    if(!channel){snprintf(label,size,"Synth unavailable");return;}
    const struct mixer_mix *mix=&channel->mix;
    const int pan=q->kind==MIXER_QUICK_PAN;
    float shown=pan?mix->pan:mix->level_db;
    if(q->bus==MIXER_QUICK_SYNTH_BUS&&q->instrument)shown=synth_mix_current(q->instrument,pan?AM_AUTO_PAN:AM_AUTO_LEVEL,shown);
    else shown=quick_mix_current(q->bus,pan?AM_AUTO_PAN:AM_AUTO_LEVEL,shown);
    snprintf(label,size,"%s / %s",bus,pan?"Pan":"Level");
    if(pan)snprintf(value,value_size,"%+.0f%%",shown*100);
    else if(isfinite(shown))snprintf(value,value_size,"%.1f dB",shown);
    else snprintf(value,value_size,"Off");
}

static unsigned quick_builtin_choices(const struct fx_stage*s,unsigned ordinal,unsigned*index){
    const struct fx_catalog_entry*entry=fx_catalog_find(s->native_id);
    unsigned count=0;
    for(unsigned i=0;entry&&i<FX_CHAIN_PARAMETERS;++i){
        if(!fx_auto_parameter(s,i)||!*fx_catalog_parameter_label(entry,i))continue;
        if(index&&count==ordinal)*index=i;
        ++count;
    }
    return count;
}

static unsigned quick_choices(struct mixer_control*c){
    const struct mixer_quick_view *view=&c->view.quick;
    if(!view->step||view->step==4)return MIXER_QUICK_SLOTS;
    if(view->step==1)return MIXER_TRACKS+1+MIXER_SYNTH_SHORTCUTS;
    struct mixer_channel*channel=quick_channel(c,c->quick_bus,c->quick_instrument,1);
    if(!channel)return 0;
    const struct fx_chain_config *chain=&channel->fx;
    if(view->step==2)return 2+chain->count+(c->quick_bus==MIXER_QUICK_SYNTH_BUS);
    if(c->quick_bus==MIXER_QUICK_SYNTH_BUS&&c->quick_fx_slot==MIXER_FX_SLOTS){
        struct quick_instrument_state state;
        if(!quick_instrument_state(c,c->quick_instrument,&state))return 0;
        if(!state.ref)return quick_instrument_parameter(0,NULL);
        unsigned count=am_external_snapshot_id&&am_external_parameter_count?
            am_external_parameter_count(am_external_snapshot_id(state.ref)):0;
        return count>AM_AUTO_PLUGIN_PARAMETERS?AM_AUTO_PLUGIN_PARAMETERS:count;
    }
    if(c->quick_fx_slot>=chain->count)return 0;
    const struct fx_stage*s=&chain->stage[c->quick_fx_slot];
    if(s->kind==FX_STAGE_EQ)return s->eq.count*FX_AUTO_BAND_FIELDS+1;
    if(s->kind==FX_STAGE_EXTERNAL){
        unsigned n=am_external_parameter_count?am_external_parameter_count(s->native_id):0;
        return n>AM_AUTO_PLUGIN_PARAMETERS?AM_AUTO_PLUGIN_PARAMETERS:n;
    }
    return quick_builtin_choices(s,0,NULL);
}

static int quick_candidate_at(struct mixer_control*c,unsigned pick,struct mixer_quick_binding*q){
    const struct mixer_quick_view *view=&c->view.quick;
    if(pick>=quick_choices(c))return 0;
    *q=(struct mixer_quick_binding){.bus=c->quick_bus,.instrument=c->quick_instrument};
    if(view->step==2&&pick<2){q->kind=MIXER_QUICK_LEVEL+pick;return 1;}
    if(view->step!=3)return 0;
    if(c->quick_bus==MIXER_QUICK_SYNTH_BUS&&c->quick_fx_slot==MIXER_FX_SLOTS){
        struct quick_instrument_state state;
        if(!quick_instrument_state(c,c->quick_instrument,&state))return 0;
        q->kind=MIXER_QUICK_INSTRUMENT;q->parameter=(uint16_t)pick;
        if(state.ref){
            struct am_auto_plugin_target target={0};float base=0,requested=0;
            if(!am_external_snapshot_id||!am_external_automation_target||
               !am_external_automation_target(state.ref,q->parameter,&requested,&base,&target))return 0;
            q->effect=am_external_snapshot_id(state.ref);q->instance=target.instance;
        }else{unsigned parameter=0;quick_instrument_parameter(pick,&parameter);q->parameter=(uint16_t)parameter;}
        return 1;
    }
    struct mixer_channel*channel=quick_channel(c,c->quick_bus,c->quick_instrument,1);
    if(!channel)return 0;
    const struct fx_stage*s=&channel->fx.stage[c->quick_fx_slot];
    q->kind=MIXER_QUICK_EFFECT;q->slot=c->quick_fx_slot;q->effect=fx_auto_effect(s);
    unsigned parameter=pick;
    if(s->kind==FX_STAGE_EQ&&parameter==s->eq.count*FX_AUTO_BAND_FIELDS)parameter=FX_AUTO_OUTPUT;
    else if(s->kind!=FX_STAGE_EQ&&s->kind!=FX_STAGE_EXTERNAL)
        quick_builtin_choices(s,pick,&parameter);
    q->parameter=(uint16_t)parameter;
    struct am_auto_plugin_target target={0};
    float requested=0,base=0;
    if(s->kind==FX_STAGE_EXTERNAL){
        if(!am_external_automation_target||
           !am_external_automation_target(s->external_state,q->parameter,&requested,&base,&target))return 0;
        q->instance=target.instance;
    }
    struct fx_stage *stage=NULL;
    return quick_target(c,q,&target,&base,&stage,&requested);
}
static int quick_candidate(struct mixer_control*c,struct mixer_quick_binding*q){return quick_candidate_at(c,c->view.quick.pick,q);}

static void quick_choice(struct mixer_control*c,unsigned pick,char*out,size_t size){
    unsigned step=c->view.quick.step;
    if(step==1){
        if(pick==MIXER_TRACKS)snprintf(out,size,"Master");
        else if(pick>MIXER_TRACKS){
            unsigned slot=pick-MIXER_TRACKS-1;const struct mixer_synth_shortcut*s=c->desired.synth_shortcut+slot;
            char name[24];quick_bus_label(c,MIXER_QUICK_SYNTH_BUS,s->instrument,name,sizeof name);
            snprintf(out,size,"Synth %u / %s",slot+1,s->kind?name:"Empty");
        }
        else snprintf(out,size,"Track %c / %.24s",'A'+pick,c->desired.track[pick].name);
    }else if(step==2&&pick<2)snprintf(out,size,"%s",pick?"Pan":"Level");
    else if(step==2&&pick>=2&&pick<quick_choices(c)){
        if(c->quick_bus==MIXER_QUICK_SYNTH_BUS&&pick==2){snprintf(out,size,"Instrument parameter");return;}
        struct mixer_channel*channel=quick_channel(c,c->quick_bus,c->quick_instrument,1);
        if(!channel){snprintf(out,size,"Synth unavailable");return;}
        unsigned start=c->quick_bus==MIXER_QUICK_SYNTH_BUS?3:2;
        const struct fx_stage*s=&channel->fx.stage[pick-start];
        const struct fx_catalog_entry*entry=fx_catalog_find(s->native_id);
        snprintf(out,size,"FX %u / %.60s",pick-start+1,
                 s->kind==FX_STAGE_EQ?"EQ":entry?entry->name:"Empty");
    }else{
        struct mixer_quick_binding target;
        char value[14];
        if(quick_candidate_at(c,pick,&target))quick_label(c,&target,out,size,value,sizeof value);
        else snprintf(out,size,"Parameter unavailable");
        if(step==3){char*last=out;for(char*at=out;(at=strstr(at," / "))!=NULL;at+=3)last=at+3;if(last!=out)memmove(out,last,strlen(last)+1);}
    }
}
static void quick_view(struct mixer_control*c,struct mixer_quick_view*out){
    if(!out->open)return;
    for(unsigned i=0;i<MIXER_QUICK_SLOTS;++i)
        quick_label(c,&c->desired.quick[i],out->label[i],sizeof out->label[i],out->value[i],sizeof out->value[i]);
    out->count=quick_choices(c);out->list_count=out->list_first=0;
    if(!out->step)return;
    if(out->step==4){
        snprintf(out->list_title,sizeof out->list_title,"Assign knobs");out->list_count=MIXER_QUICK_SLOTS;
        for(unsigned i=0;i<MIXER_QUICK_SLOTS;++i)snprintf(out->list[i],sizeof out->list[i],"%s",out->label[i]);
        return;
    }
    char name[24];quick_bus_label(c,c->quick_bus,c->quick_instrument,name,sizeof name);
    if(out->step==1)snprintf(out->list_title,sizeof out->list_title,"Choose source");
    else snprintf(out->list_title,sizeof out->list_title,out->step==2?"%s / Mixer or effect":"%s / Parameter",name);
    unsigned pick=out->count?(out->pick<out->count?out->pick:out->count-1):0;
    out->list_first=pick>1?pick-1:0;
    if(out->list_first+4>out->count)out->list_first=out->count>4?out->count-4:0;
    out->list_count=out->count-out->list_first;if(out->list_count>4)out->list_count=4;
    for(unsigned i=0;i<out->list_count;++i)quick_choice(c,out->list_first+i,out->list[i],sizeof out->list[i]);
    if(out->count)quick_choice(c,pick,out->choice,sizeof out->choice);
}

int mixer_control_quick_open(struct mixer_control*c,int exit_on_close){
    if(!c||!c->active||c->naming||c->view.fx_delete||c->view.plugin_buttons||
       c->view.synth_pick)return 0;
    c->view.quick=(struct mixer_quick_view){.open=1};
    c->quick_exit=exit_on_close!=0;
    memset(c->quick_takeover,0,sizeof c->quick_takeover);
    c->message="";
    return 1;
}

static int quick_button(struct mixer_control*c,enum mixer_action action){
    struct mixer_quick_view*view=&c->view.quick;
    if(action==MIXER_LEVELS&&c->view.synth_page){synth_keyboard_toggle(c);return 1;}
    if(action==MIXER_STOP||action==MIXER_RECORD)return 0;
    if(action==MIXER_B1||action==MIXER_KNOB){
        if(action==MIXER_B1&&view->step){
            view->step=view->step==4?0:view->step==1?4:view->step-1;view->pick=0;
        }else{
            view->open=0;
            if(c->quick_exit){c->exit_requested=1;mixer_control_close(c);}
        }
    }else if(action==MIXER_B3&&(!view->step||view->step==4)){
        if(c->desired.quick[view->slot].kind){
            c->desired.quick[view->slot]=(struct mixer_quick_binding){0};
            c->quick_takeover[view->slot].valid=0;changed(c);
        }
    }else if(action==MIXER_B2||action==MIXER_SELECT){
        if(!view->step){view->step=4;view->pick=0;}
        else if(view->step==4){view->step=1;unsigned bus=c->desired.quick[view->slot].bus;view->pick=bus<=MIXER_TRACKS?bus:0;}
        else if(view->step==1){
            if(view->pick>MIXER_TRACKS){
                const struct mixer_synth_shortcut*s=c->desired.synth_shortcut+view->pick-MIXER_TRACKS-1;
                if(!s->kind){c->message="Assign an instrument to this Synth slot first";return 1;}
                c->quick_bus=MIXER_QUICK_SYNTH_BUS;c->quick_instrument=s->instrument;
            }else{c->quick_bus=view->pick;c->quick_instrument=0;}
            if(!quick_channel(c,c->quick_bus,c->quick_instrument,0)){c->message="Synth unavailable";return 1;}
            view->step=2;view->pick=0;
        }
        else if(view->step==2&&view->pick>=2){
            c->quick_fx_slot=c->quick_bus==MIXER_QUICK_SYNTH_BUS&&view->pick==2?MIXER_FX_SLOTS:
                view->pick-(c->quick_bus==MIXER_QUICK_SYNTH_BUS?3:2);
            view->step=3;view->pick=0;
        }else{
            struct mixer_quick_binding next;
            if(!quick_candidate(c,&next)){c->message="Choose an available parameter";return 1;}
            c->desired.quick[view->slot]=next;
            c->quick_takeover[view->slot].valid=0;view->step=0;changed(c);
        }
    }
    return 1;
}

static int quick_instrument_cc(struct mixer_control*c,const struct mixer_quick_binding*q,unsigned slot,unsigned value){
    struct am_auto_plugin_target target={0};float base=0,requested=0;
    if(!quick_instrument_target(c,q,&target,&base,&requested)){c->message="Synth changed / assign this control again";return 1;}
    float current=quick_target_current(&target,base);uint64_t epoch=0,lap=0;int64_t tick=0;int armed=automation_clock(&epoch,&tick,&lap);
    if(armed&&tick>=0&&pt_arr_auto_target_values){
        struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
        unsigned count=pt_arr_auto_target_values(epoch,target.kind,target.instance,tick,values);
        for(unsigned i=0;i<count;++i)if(values[i].parameter==target.parameter){current=values[i].value;break;}
    }
    int next=0,position=(int)lroundf(current*127);
    if(!am_control_takeover_input(&c->quick_takeover[slot],c->takeover_mode[1],1,value,position,0,127,&next))return 1;
    float adjusted=next/127.f;
    if(!quick_instrument_target(c,q,&target,&base,&adjusted))return 1;
    if(armed)record_parameter(c,&target,adjusted,base,epoch,tick,lap);
    else if(adjusted!=base&&!quick_instrument_apply(c,q,adjusted))c->message="Synth parameter not applied / stop recording or retry";
    return 1;
}
static int quick_cc(struct mixer_control*c,unsigned cc,unsigned value){
    struct mixer_quick_view*view=&c->view.quick;
    if(cc==0x64){
        unsigned count=quick_choices(c);
        int delta=value==64?0:value>64?(int)value-128:(int)value;
        unsigned *cursor=view->step&&view->step!=4?&view->pick:&view->slot;
        int next=(int)*cursor+delta;
        *cursor=next<0||!count?0:(unsigned)next>=count?count-1:(unsigned)next;
        return 1;
    }
    if(cc>=0x10&&cc<=0x12&&view->step==4){view->slot=cc-0x10+(c->shift?3:0);return 1;}
    if(cc<0x10||cc>0x12||view->step)return 1;
    const unsigned slot=cc-0x10+(c->shift?3:0);
    view->slot=slot;
    const struct mixer_quick_binding*q=&c->desired.quick[slot];
    if(!q->kind)return 1;
    if(q->kind==MIXER_QUICK_INSTRUMENT)return quick_instrument_cc(c,q,slot,value);
    struct mixer_channel*channel=quick_channel(c,q->bus,q->instrument,q->kind==MIXER_QUICK_EFFECT);
    if(!channel){c->message="Synth unavailable / assign this control again";return 1;}
    struct mixer_mix *mix=&channel->mix;
    struct am_auto_plugin_target target={0};
    struct fx_stage *stage=NULL;
    float base=0,requested=0;
    const int fx=q->kind==MIXER_QUICK_EFFECT;
    const int pan=q->kind==MIXER_QUICK_PAN;
    if(fx&&!quick_target(c,q,&target,&base,&stage,&requested)){
        c->message="FX changed / assign this control again";return 1;
    }
    if(!fx)base=pan?mix->pan:mix->level_db;
    float current=fx?quick_target_current(&target,base):quick_mix_current(q->bus,pan?AM_AUTO_PAN:AM_AUTO_LEVEL,base);
    uint64_t epoch=0,lap=0;int64_t tick=0;
    const int armed=automation_clock(&epoch,&tick,&lap);
    if(armed&&fx&&q->bus==MIXER_QUICK_SYNTH_BUS&&target.kind!=AM_AUTO_SYNTH_FX){c->message="Shared Synth Input FX automation is unavailable";return 1;}
    if(!fx&&q->bus==MIXER_QUICK_SYNTH_BUS)current=synth_mix_current(q->instrument,pan?AM_AUTO_PAN:AM_AUTO_LEVEL,base);
    if(armed&&tick>=0){
        if(fx&&pt_arr_auto_target_values){
            struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
            unsigned count=pt_arr_auto_target_values(epoch,target.kind,target.instance,tick,values);
            for(unsigned i=0;i<count;++i)if(values[i].parameter==target.parameter){current=values[i].value;break;}
        }else if(!fx&&q->bus<AM_AUTO_TRACKS&&pt_arr_auto_mix){
            struct am_auto_mix values[AM_AUTO_TRACKS]={0};
            unsigned field=pan?AM_AUTO_PAN:AM_AUTO_LEVEL;
            if(pt_arr_auto_mix(epoch,tick,values)&&(values[q->bus].mask&(1u<<field)))current=values[q->bus].value[field];
        }
    }
    int position=(int)lroundf(fx?fminf(1,fmaxf(0,current))*127:
        pan?64+current*(current<0?64:63):am_fader_curve_position(fader_curve(),current));
    int next=0;
    if(!am_control_takeover_input(&c->quick_takeover[slot],c->takeover_mode[1],1,value,position,0,127,&next))return 1;
    float adjusted=fx?next/127.f:pan?(next-64)/(next<64?64.f:63.f):mixer_fader_db((unsigned)next);
    if(fx){
        if(stage->kind==FX_STAGE_EXTERNAL){
            if(!am_external_automation_target(stage->external_state,q->parameter,&adjusted,&base,&target))return 1;
        }else if(stage->kind!=FX_STAGE_EQ){
            unsigned choices=fx_catalog_choice_count(fx_catalog_find(stage->native_id),q->parameter);
            if(choices>1)adjusted=roundf(adjusted*(choices-1))/(choices-1);
        }
        if(armed){
            char label[AM_AUTO_PLUGIN_LABEL];
            if(q->bus==MIXER_QUICK_SYNTH_BUS){char name[24];quick_bus_label(c,q->bus,q->instrument,name,sizeof name);snprintf(label,sizeof label,"%.20s FX%u %.27s",name,q->slot+1,target.label);}
            else if(q->bus==MIXER_TRACKS)snprintf(label,sizeof label,"Master FX%u %.42s",q->slot+1,target.label);
            else snprintf(label,sizeof label,"%c FX%u %.45s",'A'+q->bus,q->slot+1,target.label);
            snprintf(target.label,sizeof target.label,"%s",label);
            record_parameter(c,&target,adjusted,base,epoch,tick,lap);
        }else if(adjusted!=current){
            if(stage->kind==FX_STAGE_EXTERNAL){
                if(am_external_stage_set&&am_external_stage_set(stage,q->parameter,adjusted))quick_channel_changed(c,channel);
            }else{
                if(stage->kind==FX_STAGE_EQ)fx_auto_eq_set(&stage->eq,q->parameter,adjusted,c->rate);
                else stage->parameter[q->parameter]=adjusted;
                quick_channel_changed(c,channel);
            }
        }
        return 1;
    }
    if(q->bus==MIXER_QUICK_SYNTH_BUS&&record_synth_mix(c,q->instrument,channel->name,pan?AM_AUTO_PAN:AM_AUTO_LEVEL,adjusted,base))return 1;
    if(armed&&tick>=0){
        if(q->bus>=AM_AUTO_TRACKS||!pt_arr_auto_record){c->message="Mixer automation uses tracks A–H";return 1;}
        if(adjusted!=current){
            float values[AM_AUTO_TRACKS]={0};values[q->bus]=adjusted;
            int recorded=pt_arr_auto_record(pan?AM_AUTO_PAN:AM_AUTO_LEVEL,1u<<q->bus,values,epoch,tick,lap);
            c->message=recorded>0?"Recording automation":"Automation point not recorded";
        }
    }else if(adjusted!=base){
        if(pan)mix->pan=adjusted;else mix->level_db=adjusted;
        quick_channel_changed(c,channel);
    }
    return 1;
}
