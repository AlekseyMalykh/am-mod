#define _POSIX_C_SOURCE 200809L
#include "src/mixer_buses.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define FRAMES 128
#define BLOCKS 10000
#define WARMUP 256

static struct mixer_project project;

static double now_us(void)
{
    struct timespec t;
    assert(clock_gettime(CLOCK_MONOTONIC,&t)==0);
    return (double)t.tv_sec*1000000.0+
           (double)t.tv_nsec/1000.0;
}

int main(int argc,char**argv)
{
    assert(argc==3);

    unsigned capacity=(unsigned)atoi(argv[1]);
    unsigned effects=(unsigned)atoi(argv[2]);

    assert(capacity>=FRAMES&&capacity<=8192);
    assert(effects<=9);

    mixer_defaults(&project);

    for(unsigned i=0;i<8;++i)
        project.output[i]=i+1;

    for(unsigned i=0;i<effects;++i){
        struct mixer_channel*c=
            i<8?project.track+i:&project.master;

        c->fx.count=1;
        c->fx.stage[0].kind=FX_STAGE_EQ;

        fx_eq_default(&c->fx.stage[0].eq);

        c->fx.stage[0].eq.count=1;
        c->fx.stage[0].eq.band[0]=
            (struct fx_eq_band){
                1000,6,.707f,FX_EQ_BELL,1
            };
    }

    enum mixer_bus_result error;

    struct mixer_buses*b=mixer_buses_prepare(
        &project,0,44100,capacity,NULL,&error);

    assert(b&&error==MIXER_BUS_OK);

    float l[FRAMES],r[FRAMES];

    for(unsigned i=0;i<FRAMES;++i){
        l[i]=(float)(i%31)/128.f;
        r[i]=-(float)(i%17)/128.f;
    }

    double total=0,max=0;
    double checksum=0;

    for(unsigned k=0;k<BLOCKS+WARMUP;++k){

        double start=now_us();

        assert(mixer_buses_begin(b,FRAMES)==MIXER_BUS_OK);

        for(unsigned pad=0;pad<9;++pad)
            assert(mixer_buses_accumulate(
                b,pad,l,r,2,0)==MIXER_BUS_OK);

        assert(mixer_buses_finish(b,NULL,0)==MIXER_BUS_OK);

        double elapsed=now_us()-start;

        if(k>=WARMUP){
            total+=elapsed;
            if(elapsed>max)max=elapsed;
        }

        struct mixer_pcm_view v;

        assert(mixer_buses_view(
            b,MIXER_METER_MASTER,&v));

        checksum+=v.channel[0][k%FRAMES];
    }

    printf(
        "MIX_BENCH capacity=%u fx=%u mean_us=%.3f "
        "max_us=%.3f checksum=%.12f\n",
        capacity,effects,total/BLOCKS,max,checksum
    );

    mixer_buses_destroy(b);

    return 0;
}
