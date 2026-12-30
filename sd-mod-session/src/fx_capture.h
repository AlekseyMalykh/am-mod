#pragma once
#include "mixer_buses.h"
#include "fx_own.h"
#include <math.h>
#include <stdatomic.h>
#include <string.h>
/* Audio owns collecting. The UI releases the published packet after copying it. */
struct fx_capture {
    _Atomic unsigned monitor_ready;
    unsigned monitor_frames,monitor_offset;
    const float *monitor_detector;
    struct mixer_fx_monitor collecting,monitor_packet;
};
static void monitor_stage(void*user,const float*pcm,size_t frames,int after,float minimum_gain)
{
    struct fx_capture*b=user;
    if(!after)fx_own_meter_reset();
    else {float bands[3];b->collecting.processor_id=fx_own_meter(bands);
        for(unsigned i=0;i<3;++i)b->collecting.band_reduction_db[i]=fmaxf(b->collecting.band_reduction_db[i],bands[i]);}
    unsigned n=MIXER_FX_MONITOR_FRAMES-b->monitor_frames;
    if(frames<n)n=(unsigned)frames;
    float peak=0;
    for(unsigned i=0;i<n;++i){
        float l=pcm[i*2],r=pcm[i*2+1];
        peak=fmaxf(peak,fmaxf(fabsf(l),fabsf(r)));
        float *wave=after?b->collecting.pcm:b->collecting.input_pcm;
        wave[b->monitor_frames+i]=.5f*l+.5f*r;
        float *right=after?b->collecting.output_right:b->collecting.input_right;
        right[b->monitor_frames+i]=r;b->collecting.stereo=1;
        if(!after&&b->monitor_detector)
            b->collecting.key_peak=fmaxf(b->collecting.key_peak,b->monitor_detector[b->monitor_offset+i]);
    }
    if(!after){b->collecting.input_peak=fmaxf(b->collecting.input_peak,peak);return;}
    b->collecting.output_peak=fmaxf(b->collecting.output_peak,peak);
    if(minimum_gain<1){
        float reduction=-20.f*log10f(fmaxf(minimum_gain,1e-6f));
        b->collecting.gain_reduction_db=fmaxf(b->collecting.gain_reduction_db,reduction);
    }
    b->monitor_offset+=(unsigned)frames;
    b->monitor_frames+=n;
    if(b->monitor_frames!=MIXER_FX_MONITOR_FRAMES)return;
    if(!atomic_load_explicit(&b->monitor_ready,memory_order_acquire)){
        b->monitor_packet=b->collecting;
        atomic_store_explicit(&b->monitor_ready,1,memory_order_release);
    }
    b->monitor_frames=0;
    b->collecting.input_peak=b->collecting.output_peak=b->collecting.key_peak=0;
    b->collecting.gain_reduction_db=0;
    memset(b->collecting.band_reduction_db,0,sizeof b->collecting.band_reduction_db);
}
