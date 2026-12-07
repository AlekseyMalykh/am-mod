#include "arrange_sampler_registry.h"
#include <assert.h>
#include <stdio.h>

int main(void){
    am_sampler_registry registry={0};
    am_sampler_registry_entry entries[4];
    am_sampler_registry_entry old,current,other;

    assert(am_sampler_registry_init(
        &registry,entries,4,1
    ));

    uint64_t g1=am_sampler_registry_begin(
        &registry,1000
    );

    assert(g1);

    assert(!am_sampler_registry_lookup(
        &registry,1000,&old
    ));

    assert(am_sampler_registry_bind(
        &registry,1000,100
    ));

    assert(am_sampler_registry_lookup(
        &registry,1000,&old
    ));

    assert(old.generation==g1);
    assert(old.owner==100);
    assert(old.epoch==1);

    puts("PASS complete token lookup");

    assert(am_sampler_registry_begin(
        &registry,2000
    ));

    assert(am_sampler_registry_bind(
        &registry,2000,200
    ));

    assert(am_sampler_registry_lookup(
        &registry,2000,&other
    ));

    // Reuse a native voice address.
    uint64_t g2=am_sampler_registry_begin(
        &registry,1000
    );

    assert(g2>g1);

    assert(am_sampler_registry_bind(
        &registry,1000,100
    ));

    assert(am_sampler_registry_lookup(
        &registry,1000,&current
    ));

    assert(!am_sampler_registry_retire_exact(
        &registry,&old
    ));

    assert(registry.count==2);

    assert(am_sampler_registry_valid(
        &registry,current.voice,current.owner,
        current.generation,current.epoch
    ));

    puts("PASS reused address protected from stale retirement");

    am_sampler_registry_entry wrong=current;
    wrong.owner=999;

    assert(!am_sampler_registry_retire_exact(
        &registry,&wrong
    ));

    wrong=current;
    wrong.epoch=999;

    assert(!am_sampler_registry_retire_exact(
        &registry,&wrong
    ));

    puts("PASS incorrect owner and epoch rejected");

    assert(am_sampler_registry_retire_exact(
        &registry,&current
    ));

    assert(registry.count==1);

    assert(am_sampler_registry_valid(
        &registry,other.voice,other.owner,
        other.generation,other.epoch
    ));

    assert(!am_sampler_registry_retire_exact(
        &registry,&current
    ));

    puts("PASS exact retirement preserves adjacent voice");

    // Fill the registry.
    assert(am_sampler_registry_begin(
        &registry,3000
    ));
    assert(am_sampler_registry_begin(
        &registry,4000
    ));
    assert(am_sampler_registry_begin(
        &registry,5000
    ));

    assert(registry.count==4);

    assert(!am_sampler_registry_begin(
        &registry,6000
    ));

    assert(registry.count==4);

    puts("PASS capacity overflow preserves registry");

    // Simulated project replacement after owner quiescence.
    uint64_t previous=registry.generation;

    assert(am_sampler_registry_init(
        &registry,entries,4,2
    ));

    assert(registry.count==0);

    uint64_t g3=am_sampler_registry_begin(
        &registry,2000
    );

    assert(g3>previous);

    assert(am_sampler_registry_bind(
        &registry,2000,200
    ));

    assert(!am_sampler_registry_retire_exact(
        &registry,&other
    ));

    assert(registry.count==1);

    assert(am_sampler_registry_lookup(
        &registry,2000,&current
    ));

    assert(current.epoch==2);
    assert(current.generation==g3);

    assert(am_sampler_registry_retire_exact(
        &registry,&current
    ));

    assert(registry.count==0);

    puts("PASS project epoch isolation");
    puts("PASS monotonic generation across project reset");
    puts("PASS Native Voice Registry Exact Lifecycle");

    return 0;
}
