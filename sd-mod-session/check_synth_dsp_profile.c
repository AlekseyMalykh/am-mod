#include <assert.h>
#include "src/synth_mixer.h"
#include "src/audio_dsp_profile.h"

static unsigned profile_active=1;
static uint64_t profile_calls[AM_DSP_STAGE_COUNT];
static uint64_t profile_failures;
static uint64_t profile_begins;

uint64_t am_dsp_profile_begin(void)
{
    if(!profile_active)return 0;
    ++profile_begins;
    return profile_begins;
}

void am_dsp_profile_end(unsigned stage,uint64_t start)
{
    assert(profile_active);
    assert(stage<AM_DSP_STAGE_COUNT);
    assert(start>0);
    ++profile_calls[stage];
}

void am_dsp_profile_failure(void)
{
    if(profile_active)++profile_failures;
}

#include <assert.h>
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
unsigned music_fx_mode_active(void){return 1;}
static _Atomic uint64_t project=10;
uint64_t pt_epoch(void){return atomic_load(&project);}
static unsigned created,destroyed,processing,fail_create;
struct test_fx {float gain,memory[2];};
static void*create(void*u,uint32_t id,double rate,const float*p){(void)u;assert(!processing&&id==1234&&rate==44100);if(fail_create)return NULL;struct test_fx*f=calloc(1,sizeof *f);assert(f);f->gain=p[0];++created;return f;}
static void destroy(void*u,void*p){(void)u;assert(!processing);++destroyed;free(p);}
static void fx(void*u,void*p,float*pcm,size_t n){(void)u;assert(processing);struct test_fx*f=p;for(size_t i=0;i<n;++i)for(unsigned ch=0;ch<2;++ch){float in=pcm[2*i+ch];pcm[2*i+ch]=(in+f->memory[ch])*f->gain;f->memory[ch]=in*.125f;}}
static unsigned commits,reject_commit;
static int commit(void*user){struct am_synth_mixer*m=user;assert(!processing);++commits;assert(!am_synth_mixer_update(m,NULL,0,10,0));return !reject_commit;}
static float pcm[9][2][256];
static int emit(void*u,unsigned output,const float*l,const float*r,unsigned n){(void)u;assert(output<=8&&n>0&&n<=256);for(unsigned i=0;i<n;++i){assert(isfinite(l[i])&&isfinite(r[i]));pcm[output][0][i]+=l[i];pcm[output][1][i]+=r[i];}return 1;}
static float energy(unsigned out){float sum=0;for(unsigned i=0;i<256;++i)sum+=fabsf(pcm[out][0][i])+fabsf(pcm[out][1][i]);return sum;}
static void block_n(struct am_synth_mixer*m,unsigned n){memset(pcm,0,sizeof pcm);processing=1;assert(am_synth_mixer_render(m,n,0,emit,NULL));processing=0;am_synth_mixer_collect(m);}
static void block(struct am_synth_mixer*m){block_n(m,256);}
static void check_gain_after_fx(void){
 struct am_track_synth instrument={0};instrument.id=1;instrument.carrier=126;instrument.output=2;instrument.parameters[1]=100;instrument.parameters[4]=127;instrument.parameters[6]=100;instrument.parameters[21]=127;
 struct am_synth_channel c={0};c.id=1;c.output=2;c.fx.count=1;c.fx.stage[0].kind=FX_STAGE_NATIVE;c.fx.stage[0].native_id=1234;c.fx.stage[0].parameter[0]=.5f;
 struct fx_backend backend={NULL,create,destroy,fx};struct am_synth_mixer*m=am_synth_mixer_create(44100,256,&backend);assert(m);
 am_synth_tracks_clear();assert(am_synth_tracks_publish("kit",10,7,&instrument,1));assert(am_synth_mixer_update(m,&c,1,10,0));unsigned slot;assert(am_synth_track_slot(1,10,&slot));struct am_synth_handle h;assert(am_synth_instance_owned_on(slot,60,100,&h));block(m);block(m);assert(energy(2)>1&&am_synth_mixer_ready(m));
 unsigned before=created;c.level=-60;c.pan=-50;assert(am_synth_mixer_update(m,&c,1,10,0));block(m);block(m);assert(created==before&&am_synth_mixer_ready(m));assert(energy(2)>0);for(unsigned i=0;i<256;++i)assert(pcm[2][1][i]==0);
 c.mute=1;assert(am_synth_mixer_update(m,&c,1,10,0));block(m);block(m);assert(!energy(2)&&created==before);
 c.solo=1;assert(am_synth_mixer_update(m,&c,1,10,0));block(m);block(m);assert(energy(2)>0); /* same Solo-over-Mute policy as the mixer */
 c.mute=c.solo=0;c.output=8;c.fx_bypass=1;assert(am_synth_mixer_update(m,&c,1,10,0));block(m);block(m);assert(!energy(2)&&energy(8)>0);
 assert(am_synth_instance_owned_off(slot,h));am_synth_mixer_destroy(m);am_synth_tracks_clear();
}

static void check_profile_offline(void)
{
    struct am_track_synth instrument={0};
    struct am_synth_channel channel={0};

    instrument.id=901;
    instrument.carrier=126;
    instrument.output=2;
    instrument.parameters[1]=100;
    instrument.parameters[4]=127;
    instrument.parameters[6]=100;
    instrument.parameters[21]=127;

    channel.id=901;
    channel.output=2;
    channel.fx.count=1;
    channel.fx.stage[0].kind=FX_STAGE_NATIVE;
    channel.fx.stage[0].native_id=1234;
    channel.fx.stage[0].parameter[0]=.5f;

    struct fx_backend backend={
        NULL,create,destroy,fx
    };

    struct am_synth_mixer*m=
        am_synth_mixer_create(44100,256,&backend);

    assert(m);

    am_synth_tracks_clear();

    assert(am_synth_tracks_publish(
        "kit",10,7,&instrument,1));

    assert(am_synth_mixer_update(
        m,&channel,1,10,0));

    unsigned slot;
    struct am_synth_handle held;

    assert(am_synth_track_slot(901,10,&slot));
    assert(am_synth_instance_owned_on(
        slot,60,100,&held));

    uint64_t gen=profile_calls[AM_DSP_SYNTH_GEN];
    uint64_t fx_count=profile_calls[AM_DSP_SYNTH_FX];

    block(m);
    block(m);

    assert(profile_calls[AM_DSP_SYNTH_GEN]>gen);
    assert(profile_calls[AM_DSP_SYNTH_FX]>fx_count);

    assert(energy(2)>0);

    gen=profile_calls[AM_DSP_SYNTH_GEN];
    fx_count=profile_calls[AM_DSP_SYNTH_FX];

    uint64_t begins=profile_begins;
    uint64_t failures=profile_failures;

    /* Keep the profiling context active deliberately. */
    for(unsigned i=0;i<8;++i){
        memset(pcm,0,sizeof pcm);

        processing=1;

        assert(am_synth_mixer_render(
            m,256,1,emit,NULL));

        processing=0;

        am_synth_mixer_collect(m);

        assert(profile_calls[AM_DSP_SYNTH_GEN]==gen);
        assert(profile_calls[AM_DSP_SYNTH_FX]==fx_count);
        assert(profile_begins==begins);
        assert(profile_failures==failures);
    }

    /* Invalid live render must increment failure counter. */
    assert(!am_synth_mixer_render(
        m,257,0,emit,NULL));

    assert(profile_failures==failures+1);

    /* Invalid offline render must not affect live counters. */
    assert(!am_synth_mixer_render(
        m,257,1,emit,NULL));

    assert(profile_failures==failures+1);

    block(m);

    assert(profile_calls[AM_DSP_SYNTH_GEN]>gen);
    assert(profile_calls[AM_DSP_SYNTH_FX]>fx_count);

    assert(am_synth_instance_owned_off(slot,held));

    am_synth_mixer_destroy(m);
    am_synth_tracks_clear();

    assert(created==destroyed);

    puts("PASS active Synth profiling and offline isolation");
}

int main(void){
 check_profile_offline();

 check_gain_after_fx();
 struct am_track_synth voices[2]={0};struct am_synth_channel channels[2]={0};struct am_synth_handle held[2];unsigned slots[2];
 for(unsigned i=0;i<2;++i){voices[i].id=100+i;voices[i].carrier=126-i;voices[i].output=i+1;voices[i].parameters[0]=i;voices[i].parameters[1]=100;voices[i].parameters[4]=127;voices[i].parameters[6]=100;voices[i].parameters[21]=127;
  channels[i].id=voices[i].id;channels[i].output=i+1;channels[i].fx.count=1;channels[i].fx.stage[0].kind=FX_STAGE_NATIVE;channels[i].fx.stage[0].native_id=1234;channels[i].fx.stage[0].parameter[0]=i?.75f:.25f;}
 struct fx_backend backend={NULL,create,destroy,fx};struct am_synth_mixer*m=am_synth_mixer_create(44100,256,&backend);assert(m&&am_synth_mixer_update(m,channels,2,10,0));
 assert(am_synth_tracks_publish("kit",10,7,voices,2));for(unsigned i=0;i<2;++i)assert(am_synth_track_slot(voices[i].id,10,slots+i)&&am_synth_instance_owned_on(slots[i],60+i*7,100,held+i));
 block(m);assert(energy(1)>0&&energy(2)>0);unsigned before=created;
 /* Reorder and mix-only edits reuse BOTH exact live processors. */
 struct am_synth_channel reordered[2]={channels[1],channels[0]};assert(am_synth_mixer_update(m,reordered,2,10,0));block(m);block(m);assert(created==before);
 channels[0].fx.stage[0].parameter[0]=.9f;assert(am_synth_mixer_update(m,channels,2,10,0));block(m);block(m);assert(created==before+1&&energy(2)>0);
 unsigned saved_commits=commits;reject_commit=1;channels[0].fx.stage[0].parameter[0]=.8f;
 assert(!am_synth_mixer_update_committed(m,channels,2,10,commit,m)&&commits==saved_commits+1);block(m);assert(energy(1)>0&&am_synth_mixer_ready(m));reject_commit=0;
 fail_create=1;assert(!am_synth_mixer_update_committed(m,channels,2,10,commit,m)&&commits==saved_commits+1);fail_create=0;
 assert(am_synth_mixer_update_committed(m,channels,2,10,commit,m)&&commits==saved_commits+2);block(m);block(m);assert(am_synth_mixer_ready(m));
 /* Failed FX construction is transactional: bank and voices remain audible. */
 fail_create=1;channels[0].fx.stage[0].parameter[0]=.1f;assert(!am_synth_mixer_update(m,channels,2,10,0));block(m);block(m);assert(energy(1)>0&&energy(2)>0&&am_synth_mixer_ready(m));fail_create=0;
 channels[0].fx.stage[0].parameter[0]=.9f;channels[1].solo=1;assert(am_synth_mixer_update(m,channels,2,10,0));block(m);block(m);assert(!energy(1)&&energy(2)>0);
 channels[1].solo=0;assert(am_synth_mixer_update(m,channels,2,10,0));block(m);block(m);assert(energy(1)>0&&energy(2)>0);
 assert(am_synth_instance_owned_off(slots[1],held[1]));for(unsigned i=0;i<40;++i)block(m);assert(energy(1)>0&&energy(2)<.00001f);
 /* New instrument On during another channel transition uses its prepared
  * pending processor immediately, even before the old-bank collector runs. */
 channels[0].fx.stage[0].parameter[0]=.5f;assert(am_synth_mixer_update(m,channels,2,10,0));block_n(m,64);
 struct am_track_synth three[3]={voices[0],voices[1],voices[0]};three[2].id=303;three[2].carrier=124;three[2].output=3;
 struct am_synth_channel added[3]={channels[0],channels[1],channels[0]};added[2].id=303;added[2].output=3;
 assert(am_synth_mixer_update(m,added,3,10,0)&&am_synth_tracks_publish("kit",10,7,three,3));unsigned third;struct am_synth_handle first;
 assert(am_synth_track_slot(303,10,&third)&&am_synth_instance_owned_on(third,72,100,&first));block_n(m,64);assert(energy(3)>0);
 block(m);block(m);assert(am_synth_mixer_ready(m)&&energy(3)>0);
 /* No old-project delay/voice is emitted after epoch invalidation. */
 atomic_store(&project,11);block(m);assert(!energy(1)&&!energy(2));
 assert(am_synth_mixer_update(m,NULL,0,11,0));block(m);block(m);assert(am_synth_mixer_ready(m));
 am_synth_mixer_destroy(m);am_synth_tracks_clear();assert(created==destroyed);
 puts("PASS Synth channel DSP: per-ID independent FX, post-FX gain/pan/out, group Solo/Mute, reorder and other-channel tail preservation, atomic backend failure, voice releases, epoch silence, processor lifetime off audio");return 0;
}
