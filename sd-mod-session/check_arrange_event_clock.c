#include "src/arrange_event_clock.h"
#include <assert.h>
#include <stdio.h>

int main(void){
    unsigned at=999;

    assert(am_arrange_event_offset(
        0,1,0,128,&at)==1 && at==0);

    assert(am_arrange_event_offset(
        0,1,127,128,&at)==1 && at==127);

    assert(am_arrange_event_offset(
        0,1,128,128,&at)==0);

    assert(am_arrange_event_offset(
        128,1,128,128,&at)==1 && at==0);

    assert(am_arrange_event_offset(
        0,0.5L,10.25L,128,&at)==1 && at==21);

    assert(am_arrange_event_offset(
        0,1,127.5L,128,&at)==0);

    assert(am_arrange_event_offset(
        128,1,127.5L,128,&at)==1 && at==0);

    assert(am_arrange_event_offset(
        128,1,127,128,&at)==0);

    assert(am_arrange_event_offset(
        0,0,10,128,&at)==-1);

    assert(am_arrange_event_offset(
        0,1,10,0,&at)==-1);

    /*
     * Five-beat loop, 128 BPM, 44100 Hz.
     * Verify repeated crossings with no lost or duplicate
     * events at audio-buffer boundaries.
     */
    const long double step=128.0L*16/44100;
    const unsigned sizes[]={63,128,129,256};
    unsigned hits=0;
    uint64_t frame=0;

    for(unsigned lap=1;lap<=64;++lap){
        long double target=4800.0L*lap;
        unsigned found=0;

        while(!found){
            unsigned n=sizes[(frame/63)%4];
            unsigned offset;

            int r=am_arrange_event_offset(
                frame*step,step,target,n,&offset);

            assert(r>=0);

            if(r==1){
                long double position=
                    (frame+offset)*step;

                assert(position+1e-8L>=target);
                assert(position-target<step+1e-8L);

                ++found;
                ++hits;
            }

            frame+=n;
        }
    }

    assert(hits==64);

    puts("PASS event offsets and 64 five-beat loop crossings");
    return 0;
}
