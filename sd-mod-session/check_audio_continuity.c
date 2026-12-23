#define _GNU_SOURCE
#define AM_PCM_CONTINUITY_IMPLEMENTATION
#include "src/audio_continuity.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    float l[128],r[128];for(unsigned i=0;i<128;++i){l[i]=.25f;r[i]=-.5f;}
    float before[128];memcpy(before,l,sizeof l);
    am_pcm_continuity_begin();assert(am_pcm_continuity_frames()==0);
    am_pcm_continuity_note(AM_PCM_PRE_MASTER,l,r,128,0);
    am_pcm_continuity_note(AM_PCM_POST_MASTER,l,r,128,0);
    assert(am_pcm_continuity_frames()==128);
    assert(!memcmp(before,l,sizeof l));
    /* A silence flag overrides stale nonzero backing storage without reads. */
    am_pcm_continuity_note(AM_PCM_POST_MASTER,NULL,NULL,128,1);
    am_pcm_continuity_note(AM_PCM_POST_MASTER,l,r,128,1);
    for(unsigned i=0;i<17;++i)l[i]=r[i]=0;
    am_pcm_continuity_note(AM_PCM_POST_MASTER,l,r,128,0);
    uint64_t v[AM_PCM_STATS];assert(am_pcm_continuity_read(AM_PCM_POST_MASTER,v));
    assert(v[AM_PCM_BLOCKS]==4&&v[AM_PCM_FRAMES]==512&&v[AM_PCM_ZERO_FRAMES]==273);
    assert(v[AM_PCM_ZERO_BLOCKS]==2&&v[AM_PCM_MAX_ZERO_RUN]==273&&v[AM_PCM_CURRENT_ZERO_RUN]==0);
    assert(v[AM_PCM_NONFINITE]==0&&v[AM_PCM_INVALID]==0);
    am_pcm_continuity_note(AM_PCM_POST_MASTER,NULL,r,128,0);
    assert(am_pcm_continuity_read(AM_PCM_POST_MASTER,v)&&v[AM_PCM_INVALID]==1);
    assert(am_pcm_continuity_read(AM_PCM_PRE_MASTER,v)&&v[AM_PCM_ZERO_FRAMES]==0);
    assert(!am_pcm_continuity_read(3,v));
    l[0]=NAN;am_pcm_continuity_note(AM_PCM_DEVICE,l,r,128,0);
    assert(am_pcm_continuity_read(AM_PCM_DEVICE,v)&&v[AM_PCM_NONFINITE]==1);
    assert(before[20]==l[20]);
    uint64_t period=128000000000ull/44100;
    am_pcm_continuity_cadence(1,1001,128,44100);
    am_pcm_continuity_cadence(1+period,1+2*period+1,128,44100);
    am_pcm_continuity_cadence(1+4*period,1+4*period+1000,128,44100);
    uint64_t c[6];am_pcm_continuity_cadence_read(c);
    assert(c[0]==3&&c[1]==period+1&&c[2]==1&&c[3]==3*period&&c[4]==1&&c[5]==period);
    am_pcm_continuity_begin();assert(am_pcm_continuity_frames()==0);
    for(unsigned i=0;i<128;++i){l[i]=1.e-20f;r[i]=-1.e-20f;}
    am_pcm_continuity_note(AM_PCM_PRE_MASTER,l,r,128,0);
    assert(am_pcm_continuity_read(AM_PCM_PRE_MASTER,v));
    assert(v[AM_PCM_ZERO_FRAMES]==0&&v[AM_PCM_QUIET24_FRAMES]==128&&v[AM_PCM_QUIET24_BLOCKS]==1&&v[AM_PCM_MAX_QUIET24_RUN]==128);
    am_pcm_continuity_phase(0,10,110);am_pcm_continuity_phase(0,110,310);
    am_pcm_continuity_phase(AM_PCM_PHASES,10,100);am_pcm_continuity_phase(1,100,10);
    uint64_t phases[AM_PCM_PHASES*3];am_pcm_continuity_phase_read(phases);
    assert(phases[0]==2&&phases[1]==300&&phases[2]==200&&phases[3]==0);
    assert(am_pcm_continuity_now()>0);
    puts("PASS PCM continuity: stereo silence, cross-block run, flags, nonfinite, independent stages, cadence; PCM unchanged");
}
