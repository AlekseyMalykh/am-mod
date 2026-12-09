#ifndef AM_AUDIO_DSP_PROFILE_H
#define AM_AUDIO_DSP_PROFILE_H

#include <stdint.h>

enum am_dsp_profile_stage {
    AM_DSP_SYNTH_GEN = 0,
    AM_DSP_SYNTH_FX = 1,
    AM_DSP_ARRANGE_PCM = 2,
    AM_DSP_SOURCE = 3,
    AM_DSP_TRACK_MIX = 4,
    AM_DSP_MASTER_MIX = 5,
    AM_DSP_STAGE_COUNT = 6
};

#ifdef MPC_AUDIO_DSP_PROFILE

extern void am_dsp_profile_stage_failure(unsigned)
    __attribute__((weak));

extern unsigned am_dsp_profile_suspend(void)
    __attribute__((weak));

extern void am_dsp_profile_restore(unsigned)
    __attribute__((weak));

static inline void am_dsp_stage_failure(unsigned stage)
{
    if(am_dsp_profile_stage_failure)
        am_dsp_profile_stage_failure(stage);
}

static inline unsigned am_dsp_suspend(void)
{
    return am_dsp_profile_suspend ?
        am_dsp_profile_suspend() : 0;
}

static inline void am_dsp_restore(unsigned previous)
{
    if(am_dsp_profile_restore)
        am_dsp_profile_restore(previous);
}


extern uint64_t am_dsp_profile_begin(void)
    __attribute__((weak));

extern void am_dsp_profile_end(unsigned,uint64_t)
    __attribute__((weak));

extern void am_dsp_profile_failure(void)
    __attribute__((weak));

static inline uint64_t am_dsp_begin(void)
{
    return am_dsp_profile_begin ?
        am_dsp_profile_begin() : 0;
}

static inline void am_dsp_end(unsigned stage,uint64_t start)
{
    if(start&&am_dsp_profile_end)
        am_dsp_profile_end(stage,start);
}

static inline void am_dsp_failure(void)
{
    if(am_dsp_profile_failure)
        am_dsp_profile_failure();
}

#else

static inline void am_dsp_stage_failure(unsigned stage)
{
    (void)stage;
}

static inline unsigned am_dsp_suspend(void)
{
    return 0;
}

static inline void am_dsp_restore(unsigned previous)
{
    (void)previous;
}

static inline uint64_t am_dsp_begin(void)
{
    return 0;
}

static inline void am_dsp_end(unsigned stage,uint64_t start)
{
    (void)stage;
    (void)start;
}

static inline void am_dsp_failure(void)
{
}

#endif
#endif
