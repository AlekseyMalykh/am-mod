#include "arrange_sampler_native.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>

typedef uint64_t (*InitFn)(
    uintptr_t,uintptr_t,uintptr_t,uintptr_t,
    uintptr_t,uintptr_t,uintptr_t,uintptr_t,
    uintptr_t,float,float,float
);

typedef void (*PairFn)(void*,void*);

static unsigned init_calls;
static unsigned register_calls;
static unsigned retire_calls;

static uint64_t native_init(
    uintptr_t a,uintptr_t b,
    uintptr_t c,uintptr_t d,
    uintptr_t e,uintptr_t f,
    uintptr_t g,uintptr_t h,
    uintptr_t stack_arg,
    float x,float y,float z
){
    assert(a==0x101);
    assert(b==0x202);
    assert(c==0x303);
    assert(d==0x404);
    assert(e==0x505);
    assert(f==0x606);
    assert(g==0x707);
    assert(h==0x808);
    assert(stack_arg==0x909);

    assert(x==0.25f);
    assert(y==0.75f);
    assert(z==-2.5f);

    ++init_calls;

    return UINT64_C(0x123456789abcdef0);
}

static void native_register(void* owner,void* voice){
    assert((uintptr_t)owner==0x111);
    assert((uintptr_t)voice==0x222);
    ++register_calls;
}

static void native_retire(void* pool,void* voice){
    assert((uintptr_t)pool==0x333);
    assert((uintptr_t)voice==0x222);
    ++retire_calls;
}

int main(void){
    am_sampler_init_original=(void*)native_init;
    am_sampler_register_original=(void*)native_register;
    am_sampler_retire_original=(void*)native_retire;

    InitFn init=(InitFn)(uintptr_t)am_sampler_init_stub;
    PairFn reg=(PairFn)(uintptr_t)am_sampler_register_stub;
    PairFn retire=(PairFn)(uintptr_t)am_sampler_retire_stub;

    for(unsigned i=0;i<1000;++i){
        uint64_t result=init(
            0x101,0x202,0x303,0x404,
            0x505,0x606,0x707,0x808,
            0x909,0.25f,0.75f,-2.5f
        );

        assert(result==UINT64_C(0x123456789abcdef0));

        reg((void*)0x111,(void*)0x222);
        retire((void*)0x333,(void*)0x222);
    }

    am_sampler_native_stats stats={0};
    am_sampler_native_read(&stats);

    assert(init_calls==1000);
    assert(register_calls==1000);
    assert(retire_calls==1000);

    assert(stats.initialized==1000);
    assert(stats.registered==1000);
    assert(stats.retired==1000);
    assert(stats.invalid==0);

    puts("PASS Native Sampler ARM64 ABI");
    puts("PASS Integer arguments x0-x7");
    puts("PASS Floating arguments s0-s2");
    puts("PASS Stack argument");
    puts("PASS Return value");
    puts("PASS 3000 lifecycle callbacks");

    return 0;
}
