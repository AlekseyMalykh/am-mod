#define _POSIX_C_SOURCE 200809L
#include "src/synth.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef FRAMES
#define FRAMES 128
#endif
#define BLOCKS ((65536u+FRAMES-1u)/FRAMES)
#define VOICES 8

unsigned music_fx_mode_active(void){return 1;}

static uint64_t now_ns(void){
    struct timespec t;
    assert(!clock_gettime(CLOCK_MONOTONIC,&t));
    return (uint64_t)t.tv_sec*1000000000ull+t.tv_nsec;
}

static void param(unsigned slot,unsigned p,unsigned v){
    assert(am_synth_instance_param_set(slot,p,v));
}

static void setup(unsigned slot,unsigned profile){
    if(profile>=6){
        unsigned n=profile-6;

        param(slot,0,n%4);
        param(slot,1,55);
        param(slot,2,0);
        param(slot,4,127);
        param(slot,5,0);

        param(slot,11,1+n%2);
        param(slot,12,70);

        param(slot,13,(n&1)?85:0);
        param(slot,14,80);
        param(slot,15,n<12?95:0);
        param(slot,16,n%3);

        param(slot,17,n%4);
        param(slot,18,45);
        param(slot,19,80);

        param(slot,22,(n+1)%4);
        param(slot,23,65);
        param(slot,25,30);
        param(slot,26,15);
        param(slot,27,45);

        param(slot,30,30);
        param(slot,31,45);
        param(slot,32,55);
        param(slot,33,40);

        param(slot,34,(n&2)?85:0);
        param(slot,35,n%4);

        return;
    }

    param(slot,2,0);
    param(slot,4,127);
    param(slot,5,0);

    if(profile==1 || profile==5){
        param(slot,22,1);
        param(slot,23,80);
    }

    if(profile==2 || profile==5){
        param(slot,17,3);
        param(slot,18,70);
        param(slot,19,100);
    }

    if(profile==3 || profile==5){
        param(slot,11,1);
        param(slot,12,65);
    }

    if(profile==4 || profile==5){
        param(slot,14,70);
        param(slot,15,85);
        param(slot,16,0);
    }

    if(profile==5){
        param(slot,25,40);
        param(slot,26,20);
        param(slot,27,65);
    }
}

int main(int argc,char **argv){
    assert(argc==4);

    unsigned slots=(unsigned)atoi(argv[1]);
    unsigned profile=(unsigned)atoi(argv[2]);

    assert(slots>=1 && slots<=AM_SYNTH_INSTANCES);
    assert(profile<24);

    FILE *out=fopen(argv[3],"wb");
    assert(out);

    struct am_synth_handle notes[AM_SYNTH_INSTANCES][VOICES];

    for(unsigned s=0;s<slots;++s){
        setup(s,profile);

        for(unsigned v=0;v<VOICES;++v)
            assert(am_synth_instance_owned_on(
                s,36+v*5,100,&notes[s][v]));
    }

    float l[FRAMES],r[FRAMES];
    uint64_t total=0,maximum=0;
    unsigned measured=0;

    for(unsigned b=0;b<BLOCKS;++b){

        if(b==BLOCKS-((8192u+FRAMES-1u)/FRAMES))
            for(unsigned s=0;s<slots;++s)
                for(unsigned v=0;v<VOICES;++v)
                    assert(am_synth_instance_owned_off(
                        s,notes[s][v]));

        memset(l,0,sizeof l);
        memset(r,0,sizeof r);

        uint64_t start=now_ns();

        for(unsigned s=0;s<slots;++s)
            am_synth_instance_render(s,l,r,FRAMES);

        uint64_t elapsed=now_ns()-start;

        if(b>=16 && b<BLOCKS-((8192u+FRAMES-1u)/FRAMES)){
            total+=elapsed;
            if(elapsed>maximum)maximum=elapsed;
            ++measured;
        }

        for(unsigned f=0;f<FRAMES;++f)
            assert(isfinite(l[f])&&isfinite(r[f]));

        assert(fwrite(l,sizeof l,1,out)==1);
        assert(fwrite(r,sizeof r,1,out)==1);
    }

    for(unsigned s=0;s<slots;++s)
        assert(!am_synth_instance_active(s));

    assert(!fclose(out));

    printf("SYNTH_BENCH slots=%u voices=%u "
           "profile=%u mean_us=%.3f max_us=%.3f\n",
           slots,slots*VOICES,profile,
           (double)total/measured/1000.,
           maximum/1000.);

    return 0;
}
