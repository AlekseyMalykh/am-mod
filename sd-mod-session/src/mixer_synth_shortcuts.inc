/* Pad 9 selects existing project instruments. The picker never creates
 * a voice or changes the instrument bindings of recorded blocks. */
#include "mixer_runtime.h"
#include "pattern_tools.h"
#include "synth_tracks.h"
#pragma weak pt_arr_synth_channels
#pragma weak pt_serial
#pragma weak mixer_runtime_synth_channel_set
#pragma weak mixer_runtime_synth_peak
#pragma weak am_synth_track_slot
#pragma weak am_synth_instance_peek
#pragma weak pt_history
#pragma weak pt_expect_epoch
#pragma weak pt_arr_add_instrument_track
#pragma weak pt_arr_instrument
#pragma weak pt_arr_new_synth_track
static void synth_shortcuts_open(struct mixer_control*);

static void synth_audition_end(struct mixer_control*c){
    if(!c->view.synth_audition)return;
    if(workflow_synth_pad_queue_cancel)workflow_synth_pad_queue_cancel();
    if(chords_active&&chords_active()&&chords_ui_enable)chords_ui_enable(0);
    synth_keyboard_toggle(c);
    c->view.synth_audition=0;
    c->synth_editor_id=c->synth_editor_epoch=0;
    if(workflow_synth_preview_target)workflow_synth_preview_target(0,0);
}
static void synth_fx_load(struct mixer_control*c,const struct am_synth_channel*channel){
    c->synth_fx_base=*channel;
    memset(&c->synth_fx_edit,0,sizeof c->synth_fx_edit);
    snprintf(c->synth_fx_edit.name,sizeof c->synth_fx_edit.name,"%s",channel->name);
    c->synth_fx_edit.colour=0xc293ff;
    c->synth_fx_edit.fx=channel->fx;c->synth_fx_edit.fx_bypass=channel->fx_bypass;
    c->synth_fx_edit.mix.level_db=channel->level/10.f;c->synth_fx_edit.mix.pan=channel->pan/50.f;
    c->synth_fx_edit.mix.mute=channel->mute;c->synth_fx_edit.mix.solo=channel->solo;
}
static int synth_fx_current(struct mixer_control*c,struct am_synth_channel*out){
    struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
    int n=pt_arr_synth_channels?pt_arr_synth_channels(rows,AM_SYNTH_CHANNELS,&epoch):0;
    if(n<0||n>(int)AM_SYNTH_CHANNELS||epoch!=c->synth_fx_epoch)return 0;
    for(int i=0;i<n;++i)if(rows[i].id==c->synth_fx_base.id&&!rows[i].shared_source){*out=rows[i];return 1;}
    return 0;
}
static void synth_fx_refresh(struct mixer_control*c){
    struct am_synth_channel channel;
    if(synth_fx_current(c,&channel))synth_fx_load(c,&channel);
    else{
        synth_audition_end(c);c->synth_fx_active=c->synth_fx_return=0;c->view.synth_shortcuts=1;
        c->view.page=MIXER_OVERVIEW;clear_fx_page(c);c->message="Synth instrument changed / choose it again";
    }
}
static void synth_fx_commit(struct mixer_control*c){
    struct am_synth_channel current;
    if(!synth_fx_current(c,&current)){synth_fx_refresh(c);return;}
    const struct am_synth_channel*base=&c->synth_fx_base;
    struct am_synth_channel next=current;
    int conflict=0;
    if(!am_synth_fx_same(&c->synth_fx_edit.fx,&base->fx)){
        conflict=!am_synth_fx_same(&current.fx,&base->fx);next.fx=c->synth_fx_edit.fx;
    }
    if(c->synth_fx_edit.fx_bypass!=base->fx_bypass){conflict|=current.fx_bypass!=base->fx_bypass;next.fx_bypass=c->synth_fx_edit.fx_bypass;}
    int level=isfinite(c->synth_fx_edit.mix.level_db)?(int)lroundf(c->synth_fx_edit.mix.level_db*10):-600;
    int pan=(int)lroundf(c->synth_fx_edit.mix.pan*50);
    if(level!=base->level){conflict|=current.level!=base->level;next.level=level;}
    if(pan!=base->pan){conflict|=current.pan!=base->pan;next.pan=pan;}
    if(c->synth_fx_edit.mix.mute!=base->mute){conflict|=current.mute!=base->mute;next.mute=c->synth_fx_edit.mix.mute;}
    if(c->synth_fx_edit.mix.solo!=base->solo){conflict|=current.solo!=base->solo;next.solo=c->synth_fx_edit.mix.solo;}
    uint64_t receipt=pt_serial?pt_serial():0;
    if(!conflict&&receipt&&am_synth_channel_valid(&next)&&mixer_runtime_synth_channel_set&&
       mixer_runtime_synth_channel_set(&next,c->synth_fx_epoch,receipt)){
        synth_fx_load(c,&next);c->message="";
    }else{
        synth_fx_load(c,&current);c->message=conflict?"Synth changed / edit not applied":"Synth edit not applied / stop recording or retry";
    }
}
static int synth_fx_open(struct mixer_control*c,const struct am_synth_channel*channel,uint64_t epoch){
    /* Navigation reads the current draft. Shared edits still use the mixer
     * submission queue, independent inserts use their epoch and receipt. */
    c->message="";
    clear_fx_page(c);c->synth_fx_return=1;c->synth_fx_active=channel&&!channel->shared_source;
    c->view.synth_shortcuts=c->view.synth_shortcut_fx=0;c->view.synth_page=0;
    c->view.source_page=c->synth_fx_active?0:1;c->view.source_tab=1;c->view.master=0;
    c->view.selected=0;c->held_tracks=0;c->view.page=MIXER_KNOB_FX;c->fx_editing=1;c->view.fx_slot=0;
    if(c->synth_fx_active){c->synth_fx_epoch=epoch;synth_fx_load(c,channel);}
    else c->message="Shared Synth Input FX";
    open_fx(c);pickup(c);return 1;
}
static int synth_fx_button(struct mixer_control*c,enum mixer_action action){
    if(c->naming)return 0;
    if((action==MIXER_KNOB&&!c->shift)||action==MIXER_PAD_FX||
       (action==MIXER_B1&&!c->catalog&&!c->view.fx_parameters&&!c->view.fx_delete&&!c->naming)){
        c->synth_fx_active=c->synth_fx_return=0;
        synth_shortcuts_open(c);pickup(c);return 1;
    }
    /* PAD BANK is the reset modifier, including on the Shift layer.
     * Only the physical +/- keys navigate FX or history. */
    if(action==MIXER_BANK)return 1;
    if(action==MIXER_BANK_NEXT||action==MIXER_BANK_PREVIOUS){
        if(c->shift&&!c->synth_fx_active)return 0;
        if(c->shift&&c->synth_fx_active){
            if((rear_native_busy&&rear_native_busy())||(song_ui_arrange_midi_status&&song_ui_arrange_midi_status(NULL))||
               (step_native_transport_state&&(step_native_transport_state()&4u))){c->message="Stop recording before Undo";return 1;}
            if(pt_history&&pt_expect_epoch){pt_expect_epoch(c->synth_fx_epoch);pt_history(action==MIXER_BANK_NEXT?1:-1);synth_fx_refresh(c);}
        }else if(c->view.fx_parameters){struct fx_chain_config*fx=&selected(c)->fx;
            if(c->view.fx_slot<fx->count)select_fx_page(c,fx->stage+c->view.fx_slot,action==MIXER_BANK_PREVIOUS?-1:1,1);
        }
        return 1;
    }
    return 0;
}

static unsigned synth_shortcut_channels(struct am_synth_channel rows[AM_SYNTH_CHANNELS],uint64_t*epoch){
    int n=pt_arr_synth_channels?pt_arr_synth_channels(rows,AM_SYNTH_CHANNELS,epoch):0;
    return n>0&&(unsigned)n<=AM_SYNTH_CHANNELS?(unsigned)n:0;
}

static struct am_synth_channel*synth_shortcut_find(struct am_synth_channel*rows,unsigned count,uint64_t id){
    for(unsigned i=0;i<count;++i)if(rows[i].id==id)return rows+i;
    return NULL;
}
/* Resolve anew so a replaced instrument cannot inherit another slot's Solo. */
static int synth_editor_solo(struct mixer_control*c,int toggle){
    struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
    uint64_t serial=toggle&&pt_serial?pt_serial():0;
    unsigned n=synth_shortcut_channels(rows,&epoch);
    struct am_synth_channel*v=synth_shortcut_find(rows,n,c->synth_editor_id);
    if(!v||v->shared_source||epoch!=c->synth_editor_epoch){
        if(toggle)c->message="Synth changed / reopen instrument";
        return 0;
    }
    if(toggle){
        v->solo=!v->solo;
        if(!serial||!mixer_runtime_synth_channel_set||!mixer_runtime_synth_channel_set(v,epoch,serial))
            c->message="Solo unavailable / finish recording or retry";
    }
    return v->solo;
}
static uint64_t synth_shortcut_owner(const struct mixer_synth_shortcut*s,struct am_synth_channel*rows,unsigned n){
    struct pt_track_instrument sound={0};
    struct am_synth_channel*channel=synth_shortcut_find(rows,n,s->instrument);
    int follows=pt_arr_synth_by_id&&s->instrument&&pt_arr_synth_by_id(s->instrument,&sound,NULL,0)?
        sound.follow_input:channel&&channel->shared_source;
    return s->kind==MIXER_SYNTH_INPUT||follows?0:s->instrument;
}
/* UI owner. Store is authoritative; Mixer keeps only a serialized/ALSA mirror.
 * Preserve old independent IDs and legacy block references. Shared aliases get
 * distinct state snapshots before adoption, without creating Arrange tracks. */
static void synth_slots_sync(struct mixer_control*c){
    if(!c->project_slots||!pt_synth_slots||!pt_synth_slots_initialized||!pt_synth_slots_adopt||!pt_serial||c->dirty||c->submitted)return;
    if((rear_native_busy&&rear_native_busy())||(song_ui_arrange_midi_status&&song_ui_arrange_midi_status(NULL))||(step_native_transport_state&&(step_native_transport_state()&5u)))return;
    uint64_t ids[3],epoch=0,receipt=0;if(!pt_synth_slots(ids,&epoch,&receipt)||!epoch)return;
    if(!pt_synth_slots_initialized()){
        if(c->synth_slots_attempt_epoch==epoch&&c->synth_slots_attempt_receipt==receipt)return;
        c->synth_slots_attempt_epoch=epoch;c->synth_slots_attempt_receipt=receipt;
        struct pt_track_instrument sounds[3];struct am_synth_channel channels[3];uint64_t refs[3]={0};
        struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t e=0;unsigned n=synth_shortcut_channels(rows,&e);
        for(unsigned k=0;k<3;++k){
            memset(sounds+k,0,sizeof sounds[k]);sounds[k].synth=1;
            for(unsigned p=0;p<36;++p)sounds[k].parameters[p]=(unsigned char)am_synth_parameter_default(p);
            channels[k]=(struct am_synth_channel){.id=1};
            const struct mixer_synth_shortcut*pick=c->desired.synth_shortcut+k;
            struct am_synth_channel*original=synth_shortcut_find(rows,n,pick->instrument);
            if(pick->kind==MIXER_SYNTH_INSTRUMENT&&(!pt_arr_synth_by_id||!pt_arr_synth_by_id(pick->instrument,sounds+k,NULL,0))){c->message="Saved Synth unavailable / migration deferred";return;}
            uint64_t owner=synth_shortcut_owner(pick,rows,n);
            if(original)channels[k]=*original;
            if(pick->kind==MIXER_SYNTH_INPUT||sounds[k].follow_input){
                sounds[k].follow_input=1;
                for(unsigned p=0;p<36;++p)sounds[k].parameters[p]=(unsigned char)(am_synth_param_get?am_synth_param_get(p):am_synth_parameter_default(p));
                const struct mixer_channel*input=c->desired.source;
                channels[k].fx=input->fx;channels[k].fx_bypass=input->fx_bypass;
                channels[k].level=isfinite(input->mix.level_db)?(int)lroundf(input->mix.level_db*10):-600;
                channels[k].pan=(int)lroundf(input->mix.pan*50);channels[k].output=c->desired.source_output[0];channels[k].mute=input->mix.mute;channels[k].solo=input->mix.solo;
            }
            if(pick->kind!=MIXER_SYNTH_EMPTY)for(unsigned j=0;j<c->desired.external_instrument_count;++j)if(c->desired.external_instrument[j].id==owner)refs[k]=c->desired.external_instrument[j].state;
            int clone=!sounds[k].id||sounds[k].follow_input;
            for(unsigned j=0;j<k;++j)if(sounds[k].id&&sounds[k].id==sounds[j].id)clone=1;
            if(clone){
                if(refs[k]){struct fx_stage stage={.kind=FX_STAGE_EXTERNAL,.external_state=refs[k]};if(!am_external_stage_capture_clone||!am_external_stage_capture_clone(&stage)){c->message="Wait for Synth state / retry";c->synth_slots_attempt_receipt=0;return;}refs[k]=stage.external_state;}
                for(unsigned j=0;j<channels[k].fx.count;++j)if(channels[k].fx.stage[j].kind==FX_STAGE_EXTERNAL&&(!am_external_stage_clone||!am_external_stage_clone(channels[k].fx.stage+j))){c->message="Cannot separate Synth FX";return;}
            }
            channels[k].shared_source=0;
        }
        unsigned needed=0;for(unsigned k=0;k<3;++k)needed+=refs[k]!=0;
        if(c->desired.external_instrument_count+needed>9){c->message="Free unused external instruments before migration";return;}
        if(!pt_synth_slots_adopt(sounds,channels,epoch,receipt,ids)){c->message="Synth slot migration deferred / check limits";return;}
        for(unsigned k=0;k<3;++k)if(refs[k]){
            unsigned j=0;while(j<c->desired.external_instrument_count&&c->desired.external_instrument[j].id!=ids[k])++j;
            if(j==c->desired.external_instrument_count)++c->desired.external_instrument_count;
            c->desired.external_instrument[j].id=ids[k];c->desired.external_instrument[j].state=refs[k];
        }
        changed(c);
    }
    for(unsigned k=0;k<3;++k){struct mixer_synth_shortcut next={.kind=ids[k]?MIXER_SYNTH_INSTRUMENT:MIXER_SYNTH_EMPTY,.instrument=ids[k]};
        if(c->desired.synth_shortcut[k].kind!=next.kind||c->desired.synth_shortcut[k].instrument!=next.instrument){c->desired.synth_shortcut[k]=next;changed(c);}
    }
}

/* A strip owns one instrument. Old projects may contain aliases; read them,
 * but do not silently edit another strip through an alias. Shared-input
 * instruments and the explicit Synth Input tile have the same owner (0). */
static int synth_shortcut_conflict(struct mixer_control*c,const struct mixer_synth_shortcut*choice){
    if(choice->kind==MIXER_SYNTH_EMPTY)return 0;
    struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
    unsigned n=synth_shortcut_channels(rows,&epoch);
    uint64_t owner=synth_shortcut_owner(choice,rows,n);
    for(unsigned i=0;i<MIXER_SYNTH_SHORTCUTS;++i){
        const struct mixer_synth_shortcut*s=c->desired.synth_shortcut+i;
        if(i==c->view.synth_shortcut_row||s->kind==MIXER_SYNTH_EMPTY)continue;
        uint64_t other=synth_shortcut_owner(s,rows,n);
        if(owner==other)return 1;
    }
    return 0;
}

static void synth_audition_toggle(struct mixer_control*c){
    if(c->view.synth_audition){synth_audition_end(c);return;}
    uint64_t id=0,epoch=0;
    if(c->synth_fx_active){
        struct am_synth_channel channel;
        if(!synth_fx_current(c,&channel)){synth_fx_refresh(c);return;}
        id=channel.id;epoch=c->synth_fx_epoch;
    }else if(c->view.synth_shortcuts){
        struct mixer_synth_shortcut*s=c->desired.synth_shortcut+c->view.synth_shortcut_row;
        if(!s->kind){c->message="Assign a Synth first";return;}
        if(s->kind==MIXER_SYNTH_INSTRUMENT){
            struct am_synth_channel rows[AM_SYNTH_CHANNELS];
            unsigned n=synth_shortcut_channels(rows,&epoch);
            struct am_synth_channel*channel=synth_shortcut_find(rows,n,s->instrument);
            if(!channel){c->message="Synth instrument unavailable";return;}
            if(!channel->shared_source)id=channel->id;
        }
    }
    if((rear_native_busy&&rear_native_busy())||(song_ui_arrange_midi_status&&song_ui_arrange_midi_status(NULL))||
       (step_native_transport_state&&(step_native_transport_state()&4u))){
        c->message="Finish recording before changing instrument";return;
    }
    if((workflow_synth_preview_target&&!workflow_synth_preview_target(id,epoch))||
       (workflow_synth_seq_select&&!workflow_synth_seq_select(id))){
        if(workflow_synth_preview_target)workflow_synth_preview_target(0,0);
        c->message="Instrument preview unavailable / retry";return;
    }
    c->synth_editor_id=id;c->synth_editor_epoch=epoch;
    c->view.synth_keys=0;c->view.synth_audition=1;
    synth_keyboard_toggle(c);
}
static void synth_shortcuts_open(struct mixer_control*c){
    if(!c->view.synth_audition){
        c->view.synth_keys=0;
        c->synth_editor_id=c->synth_editor_epoch=0;
        c->synth_editor_return=0;
    }
    c->synth_fx_active=c->synth_fx_return=0;
    clear_fx_page(c);
    c->view.synth_shortcuts=1;
    c->view.source_page=0;
    c->view.master=0;
    c->view.page=MIXER_OVERVIEW;
    c->view.synth_shortcut_assign=0;
    c->view.synth_shortcut_fx=0;
    c->view.synth_shortcut_midi=0;
    c->held_tracks=0;
    memset(c->synth_shortcut_takeover,0,sizeof c->synth_shortcut_takeover);
}

static int synth_shortcut_index(const struct mixer_synth_shortcut *s,const struct am_synth_channel*rows,unsigned count){
    if(s->kind==MIXER_SYNTH_INPUT)return 1;
    if(s->kind==MIXER_SYNTH_INSTRUMENT)
        for(unsigned i=0;i<count;++i)if(rows[i].id==s->instrument)return (int)i+2;
    return 0;
}

static void synth_shortcuts_view(struct mixer_control*c,struct mixer_view_state*out){
    if(!out->synth_shortcuts)return;
    out->synth_slots_fixed=pt_synth_slots_initialized&&pt_synth_slots_initialized();
    struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
    unsigned count=synth_shortcut_channels(rows,&epoch);
    for(unsigned i=0;i<MIXER_SYNTH_SHORTCUTS;++i){
        const struct mixer_synth_shortcut*s=c->desired.synth_shortcut+i;
        struct am_synth_channel*v=synth_shortcut_find(rows,count,s->instrument);
        out->synth_strip[i].kind=s->kind;
        out->synth_strip[i].midi_channel=c->desired.synth_midi_channel[i];
        out->synth_strip[i].available=s->kind==MIXER_SYNTH_INPUT||v!=NULL;
        const char *name=s->kind==MIXER_SYNTH_INPUT?"Synth Input":v?v->name:s->kind==MIXER_SYNTH_EMPTY?"Empty":"Unavailable";
        snprintf(out->synth_strip[i].name,sizeof out->synth_strip[i].name,"%s",name);
        const struct mixer_mix *mix=&c->desired.source[0].mix;
        out->synth_strip[i].level=v?v->level/10.f:mix->level_db;
        out->synth_strip[i].pan=v?v->pan/50.f:mix->pan;
        if(v){out->synth_strip[i].level=synth_mix_current(v->id,AM_AUTO_LEVEL,out->synth_strip[i].level);out->synth_strip[i].pan=synth_mix_current(v->id,AM_AUTO_PAN,out->synth_strip[i].pan);}
        out->synth_strip[i].output=v?v->output:c->desired.source_output[0];
        out->synth_strip[i].solo=v?v->solo:mix->solo;
        out->synth_strip[i].mute=v?v->mute:mix->mute;
        out->synth_strip[i].inserts=v?v->fx.count:c->desired.source[0].fx.count;
        out->synth_strip[i].bypass=v?v->fx_bypass:c->desired.source[0].fx_bypass;
        out->synth_strip[i].peak=0;out->synth_strip[i].shared_meter=v&&v->shared_source?2:s->kind==MIXER_SYNTH_INPUT?1:0;
        if(s->kind==MIXER_SYNTH_INPUT||(v&&v->shared_source)){
            float peak[2]={0};source_channel_peaks(0,peak);out->synth_strip[i].peak=fmaxf(peak[0],peak[1]);
        }else if(v&&mixer_runtime_synth_peak)mixer_runtime_synth_peak(v->id,epoch,&out->synth_strip[i].peak);
        if(i==out->synth_shortcut_row&&out->synth_shortcut_fx){
            const struct fx_chain_config*fx=v?&v->fx:&c->desired.source[0].fx;
            out->synth_shortcut_fx_count=out->synth_strip[i].available?fx->count:0;
            out->synth_shortcut_fx_bypass=v?v->fx_bypass:c->desired.source[0].fx_bypass;
            for(unsigned k=0;k<out->synth_shortcut_fx_count;++k){
                const struct fx_stage*stage=&fx->stage[k];
                const struct fx_catalog_entry*entry=fx_catalog_find(stage->native_id);
                snprintf(out->synth_shortcut_fx_names[k],sizeof out->synth_shortcut_fx_names[k],"%s",
                         stage->kind==FX_STAGE_EQ?"EQ":entry?entry->name:"FX");
            }
        }
    }
    const struct mixer_synth_shortcut*pick=&c->synth_shortcut_choice;
    out->synth_shortcut_copy=pick->kind!=MIXER_SYNTH_EMPTY;
    if(out->synth_shortcuts&&out->synth_shortcut_row<MIXER_SYNTH_SHORTCUTS){
        const struct mixer_synth_shortcut*s=c->desired.synth_shortcut+out->synth_shortcut_row;
        struct am_synth_channel*v=synth_shortcut_find(rows,count,s->instrument);
        if(v){c->synth_fx_display=(struct mixer_channel){0};snprintf(c->synth_fx_display.name,sizeof c->synth_fx_display.name,"%s",v->name);c->synth_fx_display.fx=v->fx;c->synth_fx_display.fx_bypass=v->fx_bypass;out->synth_fx_channel=&c->synth_fx_display;}
        else if(s->kind==MIXER_SYNTH_INPUT)out->synth_fx_channel=&c->desired.source[0];
    }
    const struct am_synth_channel*chosen=synth_shortcut_find(rows,count,pick->instrument);
    snprintf(out->synth_shortcut_choice,sizeof out->synth_shortcut_choice,"%s",
             pick->kind==MIXER_SYNTH_INPUT?"Synth Input":chosen?chosen->name:
             pick->kind==MIXER_SYNTH_EMPTY?"Empty":"Unavailable");
}

static int synth_shortcut_copy(struct mixer_control*c){
    const struct mixer_synth_shortcut*pick=&c->synth_shortcut_choice;
    struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
    unsigned n=synth_shortcut_channels(rows,&epoch);uint64_t receipt=pt_serial?pt_serial():0;
    struct am_synth_channel*original=synth_shortcut_find(rows,n,pick->instrument);
    struct pt_track_instrument sound={.synth=1};
    if(!epoch||!receipt||!pt_arr_new_synth_track||
       (pick->kind==MIXER_SYNTH_INSTRUMENT&&(!original||!pt_arr_synth_by_id||!pt_arr_synth_by_id(pick->instrument,&sound,NULL,0)))){
        c->message="Synth copy unavailable / retry";return 0;
    }
    uint64_t owner=synth_shortcut_owner(pick,rows,n),ref=0;
    struct am_synth_channel channel=original?*original:(struct am_synth_channel){.id=1};
    if(pick->kind==MIXER_SYNTH_INPUT||(original&&original->shared_source)){
        const struct mixer_channel*input=&c->desired.source[0];
        channel.fx=input->fx;channel.fx_bypass=input->fx_bypass;
        channel.level=isfinite(input->mix.level_db)?(int)lroundf(input->mix.level_db*10):-600;
        channel.pan=(int)lroundf(input->mix.pan*50);channel.output=c->desired.source_output[0];
        channel.mute=input->mix.mute;channel.solo=input->mix.solo;
    }
    if(!owner)for(unsigned i=0;i<36;++i)sound.parameters[i]=(unsigned char)(am_synth_param_get?am_synth_param_get(i):am_synth_parameter_default(i));
    sound.id=0;sound.follow_input=0;channel.shared_source=0;
    for(unsigned i=0;i<c->desired.external_instrument_count;++i)if(c->desired.external_instrument[i].id==owner)ref=c->desired.external_instrument[i].state;
    if(ref){
        if(!external_instrument_room(c)){c->message="External instrument limit reached";return 0;}
        struct fx_stage stage={.kind=FX_STAGE_EXTERNAL,.external_state=ref};
        if(!am_external_stage_capture_clone||!am_external_stage_capture_clone(&stage)){c->message="Wait for plugin state / retry copy";return 0;}
        ref=stage.external_state;
    }
    for(unsigned i=0;i<channel.fx.count;++i)if(channel.fx.stage[i].kind==FX_STAGE_EXTERNAL&&
        (!am_external_stage_clone||!am_external_stage_clone(channel.fx.stage+i))){c->message="Cannot copy plugin FX state";return 0;}
    char name[32];snprintf(name,sizeof name,"Synth %u",c->view.synth_shortcut_row+1);uint64_t id=0;
    if(!pt_arr_new_synth_track(name,&sound,&channel,epoch,receipt,&id)||!id){c->message="Cannot create independent Synth / check limits";return 0;}
    if(ref){unsigned at=c->desired.external_instrument_count++;c->desired.external_instrument[at].id=id;c->desired.external_instrument[at].state=ref;}
    c->desired.synth_shortcut[c->view.synth_shortcut_row]=(struct mixer_synth_shortcut){.kind=MIXER_SYNTH_INSTRUMENT,.instrument=id};
    changed(c);c->view.synth_shortcut_assign=0;
    memset(c->synth_shortcut_takeover,0,sizeof c->synth_shortcut_takeover);
    c->message="Independent copy created / B2 Edit";return 1;
}

static void synth_fx_feedback(struct mixer_control*c){
    if(!am_external_stage_feedback||!mixer_runtime_synth_channel_set||!pt_serial)return;
    struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
    unsigned n=synth_shortcut_channels(rows,&epoch);
    if(c->synth_feedback_epoch!=epoch){memset(c->synth_feedback,0,sizeof c->synth_feedback);c->synth_feedback_epoch=epoch;}
    unsigned capacity=AM_SYNTH_CHANNELS*FX_CHAIN_MAX;
    for(unsigned i=0;i<capacity;++i)if(c->synth_feedback[i].id){
        struct am_synth_channel*channel=synth_shortcut_find(rows,n,c->synth_feedback[i].id);
        unsigned slot=c->synth_feedback[i].slot;
        if(!channel||slot>=channel->fx.count||channel->fx.stage[slot].kind!=FX_STAGE_EXTERNAL||
           channel->fx.stage[slot].native_id!=c->synth_feedback[i].plugin||channel->fx.stage[slot].external_state!=c->synth_feedback[i].base)
            memset(c->synth_feedback+i,0,sizeof c->synth_feedback[i]);
    }
    for(unsigned row=0;row<n;++row){int edited=0;struct am_synth_channel*channel=rows+row;
        if(channel->shared_source)continue;
        for(unsigned slot=0;slot<channel->fx.count;++slot){struct fx_stage*stage=channel->fx.stage+slot;
            if(stage->kind!=FX_STAGE_EXTERNAL)continue;
            unsigned pending=capacity,empty=capacity;
            for(unsigned k=0;k<capacity;++k){if(!c->synth_feedback[k].id)empty=k;
                else if(c->synth_feedback[k].id==channel->id&&c->synth_feedback[k].slot==slot)pending=k;}
            uint64_t base=stage->external_state;
            if(pending<capacity){stage->external_state=c->synth_feedback[pending].state;edited=1;}
            if(am_external_stage_feedback(stage)){
                if(pending==capacity)pending=empty;
                if(pending<capacity){c->synth_feedback[pending].id=channel->id;c->synth_feedback[pending].slot=slot;
                    c->synth_feedback[pending].plugin=stage->native_id;c->synth_feedback[pending].base=base;
                    c->synth_feedback[pending].state=stage->external_state;edited=1;}
            }
        }
        if(edited&&mixer_runtime_synth_channel_set(channel,epoch,pt_serial())){
            for(unsigned k=0;k<capacity;++k)if(c->synth_feedback[k].id==channel->id)memset(c->synth_feedback+k,0,sizeof c->synth_feedback[k]);
            break;
        }
    }
}
static int synth_shortcut_button(struct mixer_control*c,enum mixer_action action){
    struct mixer_view_state*v=&c->view;
    struct mixer_synth_shortcut*s=c->desired.synth_shortcut+v->synth_shortcut_row;
    if(action==MIXER_STOP||action==MIXER_RECORD)return 0;
    if(action==MIXER_B1){
        if(v->synth_shortcut_midi)v->synth_shortcut_midi=0;
        else if(v->synth_shortcut_assign)v->synth_shortcut_assign=0;
        else if(v->synth_shortcut_fx)v->synth_shortcut_fx=0;
        else {
            synth_audition_end(c);
            v->synth_shortcuts=0;
            if(!v->selected&&v->primary<MIXER_TRACKS)v->selected=1u<<v->primary;
        }
        return 1;
    }
    if(v->synth_shortcut_midi){
        if(action==MIXER_B3||action==MIXER_SELECT){
            unsigned row=v->synth_shortcut_row,channel=v->synth_shortcut_channel;
            unsigned previous=c->desired.synth_midi_channel[row];
            if(!mixer_synth_midi_channel_set(&c->desired,row,channel)){
                c->message="Channel is assigned to another Synth slot";return 1;
            }
            if(previous!=channel)changed(c);
            v->synth_shortcut_midi=0;
        }
        return 1;
    }
    if(v->synth_shortcut_assign){
        if(action==MIXER_B3){
            if(c->dirty||c->submitted){c->message="Wait for mixer settings";return 1;}
            if((rear_native_busy&&rear_native_busy())||(song_ui_arrange_midi_status&&song_ui_arrange_midi_status(NULL))||(step_native_transport_state&&(step_native_transport_state()&4u))){c->message="Finish recording before creating instrument";return 1;}
            if(c->synth_shortcut_choice.kind!=MIXER_SYNTH_EMPTY){synth_shortcut_copy(c);return 1;}
            struct pt_track_instrument sound={.synth=1};uint64_t row=0;
            for(unsigned k=0;k<36;++k)sound.parameters[k]=(unsigned char)am_synth_parameter_default(k);
            char name[32];snprintf(name,sizeof name,"Synth %u",v->synth_shortcut_row+1);
            if(!pt_arr_add_instrument_track||!pt_arr_instrument||!pt_arr_add_instrument_track(name,&sound,&row)||!pt_arr_instrument(row,&sound)||!sound.id){
                c->message="Cannot create Synth / check instrument and track limits";return 1;
            }
            *s=(struct mixer_synth_shortcut){.kind=MIXER_SYNTH_INSTRUMENT,.instrument=sound.id};
            changed(c);v->synth_shortcut_assign=0;
            memset(c->synth_shortcut_takeover,0,sizeof c->synth_shortcut_takeover);
            c->message="New AM Synth / B2 Edit / Shift+DATA chooses plugin";
            return 1;
        }
        if(action==MIXER_SELECT||action==MIXER_B2){
            struct mixer_synth_shortcut selected=c->synth_shortcut_choice;
            if(synth_shortcut_conflict(c,&selected)){
                c->message="Already used by another Synth / B3 New synth";return 1;
            }
            if(selected.kind==MIXER_SYNTH_INSTRUMENT){
                struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
                unsigned n=synth_shortcut_channels(rows,&epoch);
                if(!synth_shortcut_find(rows,n,selected.instrument)){c->message="Instrument unavailable";return 1;}
            }
            if(s->kind!=selected.kind||s->instrument!=selected.instrument){
                *s=selected;changed(c);
                memset(c->synth_shortcut_takeover,0,sizeof c->synth_shortcut_takeover);
            }
            v->synth_shortcut_assign=0;
        }
        return 1;
    }
    if(action==MIXER_B2||(action==MIXER_B3&&c->shift))synth_audition_end(c);
    if(action==MIXER_B3&&c->shift&&!v->synth_shortcut_fx){
        v->synth_shortcut_channel=c->desired.synth_midi_channel[v->synth_shortcut_row];
        v->synth_shortcut_midi=1;
    }else if(action==MIXER_B2&&c->shift&&!v->synth_shortcut_fx){
        if(pt_synth_slots_initialized&&pt_synth_slots_initialized()){c->message="B2 Edit / Shift+DATA chooses this slot's instrument";return 1;}
        c->synth_shortcut_choice=*s;
        v->synth_shortcut_assign=1;
    }else if(action==MIXER_B2&&!v->synth_shortcut_fx){
        if(synth_shortcut_conflict(c,s)){
            c->synth_shortcut_choice=*s;v->synth_shortcut_assign=1;
            c->message="Shared Synth / B3 creates an independent copy";return 1;
        }
        if(s->kind==MIXER_SYNTH_EMPTY){c->synth_shortcut_choice=*s;v->synth_shortcut_assign=1;c->message="B3 creates a new independent Synth";return 1;}
        struct pt_track_instrument instrument={0};
        uint64_t id=s->kind==MIXER_SYNTH_INSTRUMENT?s->instrument:0;
        struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
        unsigned n=synth_shortcut_channels(rows,&epoch);
        if(!s->kind||(id&&(!pt_arr_synth_by_id||!pt_arr_synth_by_id(id,&instrument,NULL,0)||!synth_shortcut_find(rows,n,id)))){
            c->message="Assign an instrument with Shift+B2";return 1;
        }
        if(instrument.follow_input)id=0;
        if((rear_native_busy&&rear_native_busy())||(song_ui_arrange_midi_status&&song_ui_arrange_midi_status(NULL))||(step_native_transport_state&&(step_native_transport_state()&4u))){c->message="Finish recording before changing instrument";return 1;}
        if(workflow_synth_seq_select&&!workflow_synth_seq_select(id)){
            c->message="Finish recording before changing instrument";return 1;
        }
        synth_release_all(c);v->synth_shortcuts=0;
        c->synth_editor_id=id;c->synth_editor_epoch=epoch;c->synth_editor_return=1;
        source_instrument(c,0);
        if(workflow_synth_preview_target&&!workflow_synth_preview_target(id,epoch)){
            c->view.synth_page=0;synth_shortcuts_open(c);c->message="Instrument preview unavailable / retry";return 1;
        }
        c->synth_editor_id=id;c->synth_editor_epoch=epoch;c->synth_editor_return=1;
        pickup(c);
    }else if(action==MIXER_B3||action==MIXER_KNOB){
        if(s->kind==MIXER_SYNTH_INPUT){
            synth_fx_open(c,NULL,0);
        }else if(s->kind==MIXER_SYNTH_INSTRUMENT){
            struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
            unsigned n=synth_shortcut_channels(rows,&epoch);
            struct am_synth_channel*channel=synth_shortcut_find(rows,n,s->instrument);
            if(channel)synth_fx_open(c,channel,epoch);
            else c->message="Synth instrument unavailable";
        }
    }
    return 1;
}

static int synth_shortcut_cc(struct mixer_control*c,unsigned cc,unsigned value){
    struct mixer_view_state*v=&c->view;
    if(cc==0x64){
        if(v->synth_shortcut_fx)return 1;
        int delta=value==64?0:value>64?(int)value-128:(int)value;
        if(v->synth_shortcut_midi){
            int next=(int)v->synth_shortcut_channel+delta;
            v->synth_shortcut_channel=next<0?0:next>16?16:(unsigned)next;
            c->message="";
        }else if(v->synth_shortcut_assign){
            struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
            unsigned n=synth_shortcut_channels(rows,&epoch);
            int next=synth_shortcut_index(&c->synth_shortcut_choice,rows,n)+delta;
            if(next<0)next=0;
            if(next>(int)n+1)next=(int)n+1;
            c->synth_shortcut_choice=(struct mixer_synth_shortcut){
                .kind=next>1?MIXER_SYNTH_INSTRUMENT:(unsigned)next,
                .instrument=next>1?rows[next-2].id:0};
        }else{
            int next=(int)v->synth_shortcut_row+delta;
            unsigned row=next<0?0:next>=(int)MIXER_SYNTH_SHORTCUTS?MIXER_SYNTH_SHORTCUTS-1:(unsigned)next;
            if(row!=v->synth_shortcut_row){
                unsigned playing=v->synth_audition;
                int chord_mode=playing&&chords_active&&chords_active();
                synth_audition_end(c);
                v->synth_shortcut_row=row;
                if(playing){
                    synth_audition_toggle(c);
                    if(chord_mode&&v->synth_audition&&chords_ui_enable)chords_ui_enable(1);
                }
                memset(c->synth_shortcut_takeover[row],0,sizeof c->synth_shortcut_takeover[row]);
            }
        }
        return 1;
    }
    if(v->synth_shortcut_midi||v->synth_shortcut_assign||v->synth_shortcut_fx||c->shift||cc==0x12)return 1;
    struct mixer_synth_shortcut*s=c->desired.synth_shortcut+v->synth_shortcut_row;
    if(!s->kind)return 1;
    struct mixer_mix*mix=&c->desired.source[0].mix;
    struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0,receipt=0;
    struct am_synth_channel*instrument=NULL;
    if(s->kind==MIXER_SYNTH_INSTRUMENT){
        receipt=pt_serial?pt_serial():0;
        unsigned n=synth_shortcut_channels(rows,&epoch);
        instrument=synth_shortcut_find(rows,n,s->instrument);
        if(!instrument||!receipt||!mixer_runtime_synth_channel_set)return 1;
    }
    unsigned output=instrument?instrument->output:c->desired.source_output[0];
    float level=instrument?instrument->level/10.f:mix->level_db;
    float pan=instrument?instrument->pan/50.f:mix->pan;
    float base_level=level,base_pan=pan;
    if(instrument&&cc!=0x11){level=synth_mix_current(instrument->id,AM_AUTO_LEVEL,level);pan=synth_mix_current(instrument->id,AM_AUTO_PAN,pan);}
    unsigned knob=cc==0x14?2:cc-0x10;
    int position=(int)lroundf(cc==0x14?am_fader_curve_position(fader_curve(),level):
                                cc==0x10?64+pan*(pan<0?64:63):(float)output);
    int next=0;
    if(!am_control_takeover_input(&c->synth_shortcut_takeover[v->synth_shortcut_row][knob],
                                 c->takeover_mode[cc==0x14?2:0],1,value,position,0,cc==0x11?MIXER_TRACKS:127,&next))return 1;
    if(cc==0x14)level=mixer_fader_db((unsigned)next);
    else if(cc==0x10)pan=(next-64)/(next<64?64.f:63.f);
    else output=(unsigned)next; /* Keep takeover in discrete Master, A..H units. */
    if(instrument&&(cc==0x14||cc==0x10)&&record_synth_mix(c,instrument->id,instrument->name,
        cc==0x14?AM_AUTO_LEVEL:AM_AUTO_PAN,cc==0x14?level:pan,cc==0x14?base_level:base_pan))return 1;
    if(instrument){
        int db=isfinite(level)?(int)lroundf(level*10):-600;
        int p=(int)lroundf(pan*50);
        if(instrument->level!=db||instrument->pan!=p||instrument->output!=output){
            instrument->level=db;instrument->pan=p;instrument->output=output;
            if(!mixer_runtime_synth_channel_set(instrument,epoch,receipt))c->message="Synth mix update unavailable";
        }
    }else if(mix->level_db!=level||mix->pan!=pan||c->desired.source_output[0]!=output){
        mix->level_db=level;mix->pan=pan;c->desired.source_output[0]=(unsigned char)output;changed(c);
    }
    return 1;
}
static int synth_shortcut_reset(struct mixer_control*c,unsigned cc,int shift){
    if(shift||c->view.synth_shortcut_assign||c->view.synth_shortcut_midi)return 1;
    if(cc!=0x10&&cc!=0x11&&cc!=0x14)return 1;
    struct mixer_synth_shortcut*s=c->desired.synth_shortcut+c->view.synth_shortcut_row;
    if(!s->kind)return 1;
    if(s->kind==MIXER_SYNTH_INPUT){
        if(cc==0x10)c->desired.source[0].mix.pan=0;
        else if(cc==0x14)c->desired.source[0].mix.level_db=0;
        else c->desired.source_output[0]=0;
        changed(c);
    }else{
        struct am_synth_channel rows[AM_SYNTH_CHANNELS];uint64_t epoch=0;
        unsigned n=synth_shortcut_channels(rows,&epoch);struct am_synth_channel*v=synth_shortcut_find(rows,n,s->instrument);
        if(v&&mixer_runtime_synth_channel_set&&pt_serial){
            if(cc==0x10)v->pan=0;else if(cc==0x14)v->level=0;else v->output=0;
            if(!mixer_runtime_synth_channel_set(v,epoch,pt_serial()))c->message="Synth reset unavailable / retry";
        }
    }
    memset(c->synth_shortcut_takeover[c->view.synth_shortcut_row],0,sizeof c->synth_shortcut_takeover[0]);return 1;
}
