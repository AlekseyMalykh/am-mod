#include "src/mixer_buses.h"
#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *capture;

static enum mixer_bus_result capture_finish(
    struct mixer_buses*b,
    struct mixer_meters*m,
    uint64_t epoch)
{
    enum mixer_bus_result rc=mixer_buses_finish(b,m,epoch);

    if(rc==MIXER_BUS_OK){
        for(unsigned bus=0;bus<MIXER_METER_BUSES;++bus){
            struct mixer_pcm_view v;
            assert(mixer_buses_view(b,bus,&v));

            for(unsigned ch=0;ch<2;++ch)
                assert(fwrite(v.channel[ch],sizeof(float),
                              v.frames,capture)==v.frames);
        }
    }

    return rc;
}

#define mixer_buses_finish capture_finish

static struct mixer_project project;
static void compare(float actual,float expected){assert(fabsf(actual-expected)<.00002f);}
static float value(struct mixer_buses*b,unsigned bus,unsigned ch,unsigned sample){struct mixer_pcm_view v;assert(mixer_buses_view(b,bus,&v)&&sample<v.frames);return v.channel[ch][sample];}
static struct mixer_buses*prepare(void){enum mixer_bus_result error;struct mixer_buses*b=mixer_buses_prepare(&project,0,48000,128,NULL,&error);assert(b&&error==MIXER_BUS_OK);return b;}
static void routing(void)
{
    mixer_defaults(&project);
    for(unsigned i=0;i<8;++i)assert(mixer_set_output(&project,i*16,i+1)==MIXER_OK);
    struct mixer_buses*b=prepare();struct mixer_meters*m=mixer_meters_create(48000);assert(m);
    /* The audio graph owns a prepared snapshot, not the mutable UI model. */
    project.output[0]=8;project.track[0].mix.level_db=-30;
    float l[128],r[128];struct mixer_pcm_view view;
    assert(!mixer_buses_view(b,0,&view));assert(mixer_buses_begin(b,128)==MIXER_BUS_OK);
    for(unsigned track=0;track<8;++track){for(unsigned i=0;i<128;++i){l[i]=(float)(track+1)/64;r[i]=-l[i];}
        assert(mixer_buses_accumulate(b,track*16,l,r,2,0)==MIXER_BUS_OK);assert(l[0]==(float)(track+1)/64);}
    for(unsigned i=0;i<128;++i)l[i]=.125f;
    assert(mixer_buses_accumulate(b,127,l,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,m,1)==MIXER_BUS_OK);
    for(unsigned track=0;track<8;++track){compare(value(b,track,0,0),(float)(track+1)/64);compare(value(b,track,1,127),-(float)(track+1)/64);}
    compare(value(b,MIXER_METER_DIRECT,0,0),.125f);compare(value(b,MIXER_METER_DIRECT,1,0),.125f);
    compare(value(b,MIXER_METER_MASTER,0,0),.6875f);compare(value(b,MIXER_METER_MASTER,1,127),-.4375f);
    struct mixer_meter_snapshot meter;assert(mixer_meters_take(m,1,&meter)&&meter.valid_mask==1023);
    compare(meter.peak[MIXER_METER_MASTER][0],.6875f);compare(meter.peak[0][1],1.f/64);
    /* More than one voice/pad adds to one Track; other banks share the one
     * project Output table. Master Direct still contains only direct pads. */
    assert(mixer_buses_begin(b,8)==MIXER_BUS_OK);
    for(unsigned i=0;i<8;++i)l[i]=.25f;
    assert(mixer_buses_accumulate(b,0,l,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_accumulate(b,0,l,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
    compare(value(b,0,0,0),.5f);compare(value(b,MIXER_METER_DIRECT,0,0),0);
    compare(value(b,MIXER_METER_MASTER,0,0),.5f);
    assert(mixer_buses_pcm_bytes(b)==128*(22+FX_SIDECHAIN_KEYS+2*MIXER_TRACKS)*sizeof(float));
    mixer_meters_destroy(m);mixer_buses_destroy(b);
    puts("PASS all eight independent stereo Tracks, all-bank Pad mapping, polyphonic accumulation, Direct isolation, final sum and real bus meter taps");
}
static void controls(void)
{
    mixer_defaults(&project);project.output[0]=1;project.output[1]=2;
    project.track[0].mix.level_db=-6.0206f;project.track[0].mix.pan=1;
    project.track[1].mix.level_db=-INFINITY;project.master.mix.level_db=-6.0206f;
    struct mixer_buses*b=prepare();float pcm[]={.5f,.25f};
    assert(mixer_buses_begin(b,2)==MIXER_BUS_OK);
    assert(mixer_buses_accumulate(b,0,pcm,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_accumulate(b,1,pcm,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
    compare(value(b,0,0,0),0);compare(value(b,0,1,0),.25f);
    compare(value(b,1,0,0),0);compare(value(b,MIXER_METER_MASTER,1,0),.125f);
    mixer_buses_destroy(b);
    project.track[0].mix.pan=0;project.track[0].mix.level_db=0;project.track[0].mix.mute=1;
    project.track[1].mix.level_db=0;project.track[1].mix.solo=1;project.master.mix.level_db=0;
    struct mixer_scene*s=project.scene;s->part_id=11;s->fields[0]=MIXER_SCENE_MUTE|MIXER_SCENE_SOLO;
    s->track[0].mute=0;s->track[0].solo=1;project.scene_count=1;
    enum mixer_bus_result error;b=mixer_buses_prepare(&project,11,48000,128,NULL,&error);assert(b);
    assert(mixer_buses_begin(b,2)==MIXER_BUS_OK);
    for(unsigned pad=0;pad<3;++pad)assert(mixer_buses_accumulate(b,pad,pcm,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
    compare(value(b,0,0,0),.5f);compare(value(b,1,0,0),.5f);compare(value(b,MIXER_METER_DIRECT,0,0),0);
    compare(value(b,MIXER_METER_MASTER,0,0),1);
    assert(project.track[0].mix.mute&&project.output[2]==0);mixer_buses_destroy(b);
    /* Solo overrides Mute: both tracks muted and soloed still play; unsoloed muted tracks stay silent. */
    s->fields[0]=MIXER_SCENE_MUTE|MIXER_SCENE_SOLO;
    s->track[0].mute=1;s->track[0].solo=1;project.track[1].mix.mute=1;project.track[1].mix.solo=1;
    b=mixer_buses_prepare(&project,11,48000,128,NULL,&error);assert(b);
    assert(mixer_buses_begin(b,2)==MIXER_BUS_OK);
    for(unsigned pad=0;pad<3;++pad)assert(mixer_buses_accumulate(b,pad,pcm,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
    compare(value(b,0,0,0),.5f);compare(value(b,1,0,0),.5f);compare(value(b,MIXER_METER_MASTER,0,0),1);
    mixer_buses_destroy(b);
    project.track[1].mix.solo=0;
    b=mixer_buses_prepare(&project,11,48000,128,NULL,&error);assert(b);
    assert(mixer_buses_begin(b,2)==MIXER_BUS_OK);
    for(unsigned pad=0;pad<3;++pad)assert(mixer_buses_accumulate(b,pad,pcm,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
    compare(value(b,0,0,0),.5f);compare(value(b,1,0,0),0);
    mixer_buses_destroy(b);
    b=prepare();assert(mixer_buses_begin(b,2)==MIXER_BUS_OK);
    for(unsigned pad=0;pad<3;++pad)assert(mixer_buses_accumulate(b,pad,pcm,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);compare(value(b,0,0,0),0);compare(value(b,MIXER_METER_MASTER,0,0),.5f);
    mixer_buses_destroy(b);
    puts("PASS Track gain/pan/Off/Mute/Solo, Master gain, Part Scene resolution and unchanged project/routing");
}
struct processor {uint32_t id;float memory[2];};
static unsigned creates,destroys,processes;
static void*create(void*user,uint32_t id,double rate,const float*params){(void)user;(void)params;assert(rate==48000);if(id==999)return NULL;struct processor*p=calloc(1,sizeof(*p));assert(p);p->id=id;++creates;return p;}
static void destroy(void*user,void*instance){(void)user;++destroys;free(instance);}
static void process(void*user,void*instance,float*pcm,size_t frames){(void)user;++processes;struct processor*p=instance;
    for(size_t i=0;i<frames;++i)for(unsigned ch=0;ch<2;++ch){float*v=pcm+i*2+ch;
        if(p->id==1)*v*=2;else if(p->id==2)*v+=.1f;
        else if(p->id==3){*v+=p->memory[ch]*.5f;p->memory[ch]=*v;}
        else if(p->id==4)*v=NAN;
    }
}
static void stage(struct mixer_channel*c,unsigned slot,uint32_t id){c->fx.count=slot+1;c->fx.stage[slot].kind=FX_STAGE_NATIVE;c->fx.stage[slot].native_id=id;}
static void effects(void)
{
    mixer_defaults(&project);project.output[0]=1;project.output[1]=2;
    stage(project.track,0,1);stage(project.track,1,2);stage(&project.master,0,1);
    struct fx_backend backend={NULL,create,destroy,process};enum mixer_bus_result error;
    struct mixer_buses*b=mixer_buses_prepare(&project,0,48000,8,&backend,&error);assert(b);float pcm[]={.25f};
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK&&mixer_buses_accumulate(b,0,pcm,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);compare(value(b,0,0,0),.6f);compare(value(b,1,0,0),0);compare(value(b,MIXER_METER_MASTER,0,0),1.2f);
    mixer_buses_destroy(b);assert(creates==destroys);
    project.track[0].fx_bypass=1;b=mixer_buses_prepare(&project,0,48000,8,&backend,&error);assert(b);
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK&&mixer_buses_accumulate(b,0,pcm,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);compare(value(b,0,0,0),.25f);compare(value(b,MIXER_METER_MASTER,0,0),.5f);
    mixer_buses_destroy(b);assert(creates==destroys);
    project.track[0].fx_bypass=0;project.track[0].fx.stage[1].native_id=999;
    assert(!mixer_buses_prepare(&project,0,48000,8,&backend,&error)&&error==MIXER_BUS_FX_ERROR);assert(creates==destroys);
    mixer_defaults(&project);project.output[0]=1;project.output[1]=2;stage(project.track,0,3);stage(project.track+1,0,3);
    b=mixer_buses_prepare(&project,0,48000,8,&backend,&error);assert(b);
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK&&mixer_buses_accumulate(b,0,pcm,NULL,1,0)==MIXER_BUS_OK&&mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK&&mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
    compare(value(b,0,0,0),.125f);compare(value(b,1,0,0),0);mixer_buses_destroy(b);assert(creates==destroys&&processes>0);
    puts("PASS per-Track FX order, independent state/tails, Master FX placement, bypass and partial preparation cleanup");
}
static void sends(void)
{
    mixer_defaults(&project);
    project.output[0]=2;project.track[1].mix.send=.5f;
    project.output[1]=3;project.track[2].mix.send=.5f;
    project.output[2]=1;
    assert(mixer_set_send_to(&project,6,1)&&!mixer_set_send_to(&project,1,2));
    struct mixer_buses*b=prepare();
    struct mixer_meters*m=mixer_meters_create(48000);assert(m);
    float pcm[]={.5f},inverse[]={-.5f},dry[]={.125f};
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK);
    assert(mixer_buses_accumulate(b,0,pcm,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_accumulate(b,2,dry,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,m,1)==MIXER_BUS_OK);
    compare(value(b,1,0,0),.5f);compare(value(b,0,0,0),.375f);compare(value(b,9,0,0),.875f);
    struct mixer_meter_snapshot snapshot;
    assert(mixer_meters_take(m,1,&snapshot)&&snapshot.return_mask==1);
    compare(snapshot.return_peak[0],.25f);
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK);
    assert(mixer_buses_accumulate(b,0,pcm,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_accumulate(b,1,inverse,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_accumulate(b,2,dry,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
    float returns[MIXER_TRACKS];
    assert(mixer_buses_return_peaks(b,returns)==1);
    compare(returns[0],0);compare(value(b,0,0,0),.125f);
    project.track[0].mix.solo=1;
    struct mixer_bus_update *update=mixer_buses_update_prepare(&project,0,48000,1,NULL,NULL);
    assert(update&&mixer_buses_publish(b,update)==MIXER_BUS_OK);
    float block[128];for(unsigned i=0;i<128;++i)block[i]=.5f;
    for(unsigned i=0;i<2;++i){
        assert(mixer_buses_begin(b,128)==MIXER_BUS_OK);
        assert(mixer_buses_accumulate(b,0,block,NULL,1,0)==MIXER_BUS_OK);
        assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
    }
    compare(value(b,1,0,127),0);
    compare(value(b,0,0,127),.25f);compare(value(b,9,0,127),.25f);
    assert(mixer_buses_return_peaks(b,returns)==1);compare(returns[0],.25f);
    mixer_buses_destroy(b);
    project.track[1].mix.mute=1;b=prepare();
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK);
    assert(mixer_buses_accumulate(b,0,pcm,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
    compare(value(b,9,0,0),0);
    puts("PASS soloed return keeps the send through a live Solo update; explicit source Mute still cuts it");
    mixer_meters_destroy(m);mixer_buses_destroy(b);
}
static void sidechain(void)
{
    mixer_defaults(&project);
    project.output[0]=1;project.output[1]=2;
    project.track[1].mix.mute=1;
    project.track[0].fx.count=1;
    project.track[0].fx.stage[0]=(struct fx_stage){
        .kind=FX_STAGE_SIDECHAIN,.native_id=FX_SIDECHAIN_ID,.parameter={.25f,.5f,1,0,0,1}};
    enum mixer_bus_result error;
    struct mixer_buses*b=mixer_buses_prepare(&project,0,8000,128,NULL,&error);
    assert(b);
    float tone[128],kick[128];
    for(unsigned i=0;i<128;++i){tone[i]=.5f;kick[i]=1.f;}
    for(unsigned block=0;block<5;++block){
        assert(mixer_buses_begin(b,128)==MIXER_BUS_OK);
        assert(mixer_buses_accumulate(b,0,tone,NULL,1,0)==MIXER_BUS_OK);
        if(block==1)assert(mixer_buses_accumulate(b,1,kick,NULL,1,0)==MIXER_BUS_OK);
        assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
        float actual=value(b,0,0,127);
        if(block==0)compare(actual,.5f);
        if(block==1)assert(actual<.05f);
        if(block==4)assert(actual>.48f);
        compare(value(b,1,0,127),0);
        compare(value(b,9,0,127),actual);
    }
    mixer_buses_destroy(b);
    b=mixer_buses_prepare(&project,0,8000,128,NULL,&error);assert(b);
    mixer_buses_monitor(b,0,0);
    struct mixer_fx_monitor monitor;
    for(unsigned block=0;block<2*MIXER_FX_MONITOR_FRAMES/128;++block){
        assert(mixer_buses_begin(b,128)==MIXER_BUS_OK);
        assert(mixer_buses_accumulate(b,0,tone,NULL,1,0)==MIXER_BUS_OK);
        if(block==0)assert(mixer_buses_accumulate(b,1,kick,NULL,1,0)==MIXER_BUS_OK);
        assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
        if((block+1)*128%MIXER_FX_MONITOR_FRAMES==0){
            assert(mixer_buses_take_monitor(b,&monitor));
            compare(monitor.input_pcm[0],.5f);
            compare(monitor.key_peak,block<MIXER_FX_MONITOR_FRAMES/128?1:0);
            if(block<MIXER_FX_MONITOR_FRAMES/128){
                assert(monitor.pcm[127]<.05f&&monitor.gain_reduction_db>20);
            }else assert(monitor.gain_reduction_db<.01f);
        }
    }
    mixer_buses_destroy(b);
    puts("PASS Sidechain key from muted Track B ducks Track A, stays out of the mix and reaches the FX detector meter");
}
static void serial_eq_monitor(void)
{
    mixer_defaults(&project);project.output[0]=1;
    struct fx_chain_config *chain=&project.track[0].fx;chain->count=2;
    for(unsigned i=0;i<2;++i){chain->stage[i].kind=FX_STAGE_EQ;fx_eq_default(&chain->stage[i].eq);}
    chain->stage[0].eq.count=1;
    chain->stage[0].eq.band[0]=(struct fx_eq_band){300,0,.707,FX_EQ_LOW_PASS,1};
    struct mixer_buses*b=prepare();mixer_buses_monitor(b,0,1);
    struct fx_eq first,second;assert(fx_eq_init(&first,48000,&chain->stage[0].eq));assert(fx_eq_init(&second,48000,&chain->stage[1].eq));
    struct mixer_fx_monitor monitor;float tone[128],reference[256],window[MIXER_FX_MONITOR_FRAMES];
    for(unsigned block=0;block<96;++block){
        for(unsigned i=0;i<128;++i){unsigned frame=block*128+i;tone[i]=.3f*sinf((float)(frame*6.283185307179586*6000/48000));reference[2*i]=reference[2*i+1]=tone[i];}
        fx_eq_process(&first,reference,128);
        for(unsigned i=0;i<128;++i)window[(block%32)*128+i]=reference[2*i];
        fx_eq_process(&second,reference,128);
        assert(mixer_buses_begin(b,128)==MIXER_BUS_OK);
        assert(mixer_buses_accumulate(b,0,tone,NULL,1,0)==MIXER_BUS_OK);
        assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
        for(unsigned i=0;i<128;++i)compare(value(b,0,0,i),reference[2*i]);
        if((block+1)%32==0){
            assert(mixer_buses_take_monitor(b,&monitor)&&monitor.slot==1);
            for(unsigned i=0;i<MIXER_FX_MONITOR_FRAMES;++i){compare(monitor.input_pcm[i],window[i]);compare(monitor.pcm[i],window[i]);}
            if(block>32)assert(monitor.input_peak<.001f&&monitor.output_peak<.001f);
        }
    }
    mixer_buses_destroy(b);
    puts("PASS sequential EQs: second-slot input/output spectrum PCM equals first EQ output, 6kHz cut by preceding 300Hz low-pass; final audio matches serial reference");
}
static void failures(void)
{
    mixer_defaults(&project);enum mixer_bus_result error;project.master.mix.send=.5f;
    assert(!mixer_buses_prepare(&project,0,48000,8,NULL,&error)&&error==MIXER_BUS_UNSUPPORTED);
    project.master.mix.send=0;struct mixer_buses*b=prepare();float bad[]={NAN},good[]={.25f};struct mixer_pcm_view out;
    assert(mixer_buses_accumulate(b,0,good,NULL,1,0)==MIXER_BUS_STATE);
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK&&mixer_buses_begin(b,1)==MIXER_BUS_STATE);
    assert(mixer_buses_accumulate(b,0,bad,NULL,1,0)==MIXER_BUS_AUDIO_ERROR);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_AUDIO_ERROR&&!mixer_buses_view(b,9,&out));
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK&&mixer_buses_accumulate(b,0,NULL,NULL,2,1)==MIXER_BUS_OK&&mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
    compare(value(b,9,0,0),0);
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK&&mixer_buses_accumulate(b,128,good,NULL,1,0)==MIXER_BUS_INVALID);
    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_INVALID&&!mixer_buses_view(b,9,&out));
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK);float large[]={FLT_MAX};
    assert(mixer_buses_accumulate(b,0,large,NULL,1,0)==MIXER_BUS_OK);
    assert(mixer_buses_accumulate(b,0,large,NULL,1,0)==MIXER_BUS_AUDIO_ERROR&&mixer_buses_finish(b,NULL,0)==MIXER_BUS_AUDIO_ERROR);
    mixer_buses_destroy(b);
    mixer_defaults(&project);project.output[0]=1;stage(project.track,0,4);struct fx_backend backend={NULL,create,destroy,process};
    b=mixer_buses_prepare(&project,0,48000,8,&backend,&error);assert(b);
    assert(mixer_buses_begin(b,1)==MIXER_BUS_OK&&mixer_buses_finish(b,NULL,0)==MIXER_BUS_AUDIO_ERROR&&!mixer_buses_view(b,9,&out));
    mixer_buses_destroy(b);assert(creates==destroys);
    puts("PASS invalid PCM/overflow/FX fault blocks incomplete output; explicit clear silence and unsupported Send rejection");
}
static void variable_blocks(void){
    static float l[8192],r[8192];
    const unsigned sizes[]={
        8192,128,1,63,129,512,8192,128
    };

    mixer_defaults(&project);

    for(unsigned i=0;i<8;++i)
        project.output[i]=i+1;

    enum mixer_bus_result error;
    struct mixer_buses*b=mixer_buses_prepare(
        &project,0,48000,8192,NULL,&error);

    assert(b&&error==MIXER_BUS_OK);

    for(unsigned block=0;
        block<sizeof sizes/sizeof sizes[0];++block){

        unsigned n=sizes[block];

        assert(mixer_buses_begin(b,n)==MIXER_BUS_OK);

        if(block%2==0){
            for(unsigned i=0;i<n;++i){
                l[i]=(float)(i%31)/64.f;
                r[i]=-(float)(i%17)/64.f;
            }

            for(unsigned pad=0;pad<9;++pad)
                assert(mixer_buses_accumulate(
                    b,pad,l,r,2,0)==MIXER_BUS_OK);
        }

        assert(mixer_buses_finish(
            b,NULL,0)==MIXER_BUS_OK);

        if(block%2)
            for(unsigned bus=0;
                bus<MIXER_METER_BUSES;++bus)
                for(unsigned ch=0;ch<2;++ch)
                    for(unsigned i=0;i<n;++i)
                        assert(value(b,bus,ch,i)==0.f);
    }

    mixer_buses_destroy(b);

    puts("PASS variable block size and stale PCM isolation");
}


static void transition_block(
    struct mixer_buses*b,
    unsigned n,
    int signal)
{
    float l[128],r[128];

    assert(n<=128);

    for(unsigned i=0;i<n;++i){
        l[i]=.125f;
        r[i]=-.0625f;
    }

    assert(mixer_buses_begin(b,n)==MIXER_BUS_OK);

    if(signal)
        assert(mixer_buses_accumulate(
            b,0,l,r,2,0)==MIXER_BUS_OK);

    assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);
}

static void publish_revision(
    struct mixer_buses*b,
    const struct fx_backend*backend,
    uint64_t revision)
{
    enum mixer_bus_result error;

    struct mixer_bus_update*u=mixer_buses_update_prepare(
        &project,0,48000,revision,backend,&error);

    assert(u&&error==MIXER_BUS_OK);
    assert(mixer_buses_publish(b,u)==MIXER_BUS_OK);
}

static void fx_transitions(void)
{
    mixer_defaults(&project);
    project.output[0]=1;

    struct fx_backend backend={
        NULL,create,destroy,process
    };

    enum mixer_bus_result error;

    struct mixer_buses*b=mixer_buses_prepare(
        &project,0,48000,8192,&backend,&error);

    assert(b&&error==MIXER_BUS_OK);

    /* Initial empty chain. */
    transition_block(b,128,1);
    compare(value(b,0,0,127),.125f);

    /* Empty -> stateful active processor. */
    stage(project.track,0,3);
    publish_revision(b,&backend,1);

    transition_block(b,64,1);

    assert(mixer_buses_applied_revision(b)<1);

    /* Queue another update during the first crossfade. */
    project.track[0].fx.stage[0].native_id=1;
    publish_revision(b,&backend,2);

    for(unsigned i=0;i<4;++i)
        transition_block(b,64,1);

    assert(mixer_buses_applied_revision(b)==1);

    /* Deferred collection must delay the next update. */
    transition_block(b,128,1);
    assert(mixer_buses_applied_revision(b)==1);

    mixer_buses_collect(b);

    for(unsigned i=0;i<8;++i){
        transition_block(b,64,1);
        mixer_buses_collect(b);
    }

    assert(mixer_buses_applied_revision(b)==2);
    compare(value(b,0,0,63),.25f);

    /* Restore a stateful effect and feed it signal. */
    project.track[0].fx.stage[0].native_id=3;
    publish_revision(b,&backend,3);

    for(unsigned i=0;i<8;++i){
        transition_block(b,64,1);
        mixer_buses_collect(b);
    }

    assert(mixer_buses_applied_revision(b)==3);

    /* No new input: existing processor must emit its tail. */
    transition_block(b,1,0);
    assert(fabsf(value(b,0,0,0))>0.f);

    /* Active -> Empty. */
    memset(&project.track[0].fx,0,
           sizeof project.track[0].fx);

    publish_revision(b,&backend,4);

    for(unsigned i=0;i<8;++i){
        transition_block(b,64,1);
        mixer_buses_collect(b);
    }

    assert(mixer_buses_applied_revision(b)==4);
    compare(value(b,0,0,63),.125f);

    /* Empty, silent, no residual PCM. */
    transition_block(b,128,0);

    for(unsigned i=0;i<128;++i){
        assert(value(b,0,0,i)==0.f);
        assert(value(b,0,1,i)==0.f);
    }

    /* Monitor must still work with an empty FX chain. */
    mixer_buses_monitor(b,0,0);

    for(unsigned i=0;i<MIXER_FX_MONITOR_FRAMES/128;++i)
        transition_block(b,128,1);

    struct mixer_fx_monitor monitor;

    assert(mixer_buses_take_monitor(b,&monitor));
    assert(monitor.channel==0&&monitor.slot==0);

    for(unsigned i=0;i<MIXER_FX_MONITOR_FRAMES;++i){
        compare(monitor.input_pcm[i],.03125f);
        compare(monitor.pcm[i],.03125f);
        compare(monitor.input_right[i],-.0625f);
        compare(monitor.output_right[i],-.0625f);
    }

    assert(fwrite(monitor.input_pcm,sizeof(float),
        MIXER_FX_MONITOR_FRAMES,capture)==MIXER_FX_MONITOR_FRAMES);

    assert(fwrite(monitor.pcm,sizeof(float),
        MIXER_FX_MONITOR_FRAMES,capture)==MIXER_FX_MONITOR_FRAMES);

    mixer_buses_monitor(b,9,0);
    transition_block(b,128,1);

    assert(!mixer_buses_take_monitor(b,&monitor));

    mixer_buses_collect(b);
    mixer_buses_destroy(b);

    assert(creates==destroys);

    puts("PASS FX transitions: empty/active, queued update, deferred collection, tails and empty monitor");
}

int main(int argc,char**argv){
    assert(argc==2);
    capture=fopen(argv[1],"wb");
    assert(capture);
    variable_blocks();
    fx_transitions();
routing();controls();effects();sends();sidechain();serial_eq_monitor();failures();puts("PASS real PCM eight-bus core (native Pad adapter not installed)");assert(!fclose(capture));return 0;}
