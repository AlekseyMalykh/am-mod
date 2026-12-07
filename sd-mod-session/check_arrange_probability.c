#include "src/arrange_probability.h"
#include <assert.h>
#include <stdio.h>

int main(void){
    struct am_arrange_probability_key k={
        .seed=123456,
        .track=1,
        .clip=10,
        .pattern=20,
        .event=100,
        .cycle=0,
        .lap=0
    };

    assert(!am_arrange_probability_accept(&k,0));
    assert(am_arrange_probability_accept(&k,100));
    assert(!am_arrange_probability_accept(&k,101));

    uint64_t original=
        am_arrange_probability_hash(&k);

    assert(original==
        am_arrange_probability_hash(&k));

    ++k.clip;

    assert(original!=
        am_arrange_probability_hash(&k));

    --k.clip;
    ++k.seed;

    assert(original!=
        am_arrange_probability_hash(&k));

    --k.seed;

    unsigned hits25=0,hits50=0,hits75=0;

    for(unsigned i=0;i<10000;++i){
        k.lap=i;

        int a=am_arrange_probability_accept(&k,25);
        int b=am_arrange_probability_accept(&k,50);
        int c=am_arrange_probability_accept(&k,75);

        assert(a<=b && b<=c);

        hits25+=a;
        hits50+=b;
        hits75+=c;

        assert(b==
            am_arrange_probability_accept(&k,50));
    }

    assert(hits25>2300 && hits25<2700);
    assert(hits50>4800 && hits50<5200);
    assert(hits75>7300 && hits75<7700);

    printf(
        "PASS probability: 25%%=%u 50%%=%u 75%%=%u\n",
        hits25,hits50,hits75);

    puts("PASS deterministic event identity");

    return 0;
}
