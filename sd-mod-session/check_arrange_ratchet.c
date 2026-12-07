#include "src/arrange_ratchet.h"
#include <assert.h>
#include <stdio.h>

int main(void){
    struct am_arrange_ratchet_part p;

    /* Quarter note, four repeats. */
    for(unsigned i=0;i<4;++i){
        assert(am_arrange_ratchet_part_get(
            0,960,4,i,&p));

        assert(p.onset==240*i);
        assert(p.duration==240);
    }

    /* Quarter note, triplet. */
    for(unsigned i=0;i<3;++i){
        assert(am_arrange_ratchet_part_get(
            960,960,3,i,&p));

        assert(p.onset==960+320*i);
        assert(p.duration==320);
    }

    /* Preserve complete duration even when
     * duration is not divisible by repeat count.
     */
    for(unsigned count=1;count<=8;++count){
        for(int64_t length=8;
            length<=4096;++length){

            int64_t cursor=100;
            int64_t total=0;

            for(unsigned i=0;i<count;++i){
                assert(am_arrange_ratchet_part_get(
                    100,length,count,i,&p));

                assert(p.onset==cursor);
                assert(p.duration>0);

                cursor+=p.duration;
                total+=p.duration;
            }

            assert(total==length);
            assert(cursor==100+length);
        }
    }

    /* Gate crossing a five-beat loop boundary. */
    assert(am_arrange_ratchet_part_get(
        4560,960,4,3,&p));

    assert(p.onset==5280);
    assert(p.duration==240);

    /* Repeat 1 preserves original note exactly. */
    assert(am_arrange_ratchet_part_get(
        123,777,1,0,&p));

    assert(p.onset==123);
    assert(p.duration==777);

    /* Preserve existing zero-duration gate policy. */
    assert(am_arrange_ratchet_part_get(
        123,0,1,0,&p));

    assert(p.duration==0);

    /* Reject invalid or unrepresentable subdivisions. */
    assert(!am_arrange_ratchet_part_get(
        0,960,0,0,&p));

    assert(!am_arrange_ratchet_part_get(
        0,960,9,0,&p));

    assert(!am_arrange_ratchet_part_get(
        0,960,4,4,&p));

    assert(!am_arrange_ratchet_part_get(
        0,2,8,0,&p));

    assert(!am_arrange_ratchet_part_get(
        INT64_MAX,960,4,0,&p));

    puts("PASS Ratchet 1-8 musical subdivisions");
    puts("PASS exact duration and remainder preservation");
    puts("PASS loop crossing and overflow protection");

    return 0;
}
