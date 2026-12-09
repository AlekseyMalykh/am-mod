#include "src/mixer_live_native.c"
#include <assert.h>

static uint64_t saved[AM_FX_PROFILE_SLOTS][7];

static uint32_t test_id(unsigned i)
{
    return UINT32_C(0x10000000)+i*128u;
}

static void record_fx(uint32_t id)
{
    float pcm[256]={0};
    unsigned silent=0;

    uint64_t start=am_fx_profile_begin(pcm,128,&silent);

    assert(start);
    assert(silent==1);

    am_fx_profile_end(
        0,FX_STAGE_NATIVE,id,128,silent,start);
}

static unsigned snapshot_table(
    uint64_t out[AM_FX_PROFILE_SLOTS][7])
{
    unsigned count=0;

    for(unsigned i=0;i<AM_FX_PROFILE_SLOTS;++i){
        memset(out[i],0,sizeof out[i]);

        if(am_fx_profile_read(i,out[i]))
            ++count;
    }

    return count;
}

int main(void)
{
    assert(AM_FX_PROFILE_SLOTS==128);
    assert(snapshot_table(saved)==0);
    assert(am_fx_profile_dropped()==0);

    dsp_local.active=1;
    dsp_local.fx_sample=1;

    assert(am_fx_profile_scope(1)==0);

    /* All keys start in the same hash bucket. */
    for(unsigned i=0;i<AM_FX_PROFILE_SLOTS;++i)
        record_fx(test_id(i));

    assert(snapshot_table(saved)==AM_FX_PROFILE_SLOTS);
    assert(am_fx_profile_dropped()==0);

    unsigned seen[AM_FX_PROFILE_SLOTS]={0};

    for(unsigned i=0;i<AM_FX_PROFILE_SLOTS;++i){
        uint64_t*r=saved[i];

        uint32_t id=(uint32_t)r[0];

        assert(id>=test_id(0));
        assert((id-test_id(0))%128==0);

        unsigned n=(id-test_id(0))/128;

        assert(n<AM_FX_PROFILE_SLOTS);
        assert(!seen[n]);
        seen[n]=1;

        assert(r[1]==1);
        assert(r[2]==128);
        assert(r[3]==1);
        assert(r[4]==r[5]);
        assert(r[6]==r[4]);
    }

    puts("PASS FX capacity: 128 unique colliding keys");

    /* New keys cannot overwrite existing entries. */
    uint64_t dropped=am_fx_profile_dropped();

    for(unsigned i=128;i<256;++i)
        record_fx(test_id(i));

    assert(am_fx_profile_dropped()==dropped+128);

    uint64_t after[AM_FX_PROFILE_SLOTS][7];

    assert(snapshot_table(after)==128);
    assert(!memcmp(saved,after,sizeof saved));

    puts("PASS FX capacity: overflow preserves all rows");

    /* Existing keys remain writable after saturation. */
    for(unsigned i=0;i<128;++i)
        record_fx(test_id(i));

    assert(am_fx_profile_dropped()==dropped+128);
    assert(snapshot_table(after)==128);

    for(unsigned i=0;i<128;++i){
        assert(after[i][0]==saved[i][0]);
        assert(after[i][1]==2);
        assert(after[i][2]==256);
        assert(after[i][3]==2);
        assert(after[i][4]>=saved[i][4]);
        assert(after[i][5]==after[i][4]);
        assert(after[i][6]>=saved[i][6]);
        assert(after[i][6]<=after[i][4]);
    }

    puts("PASS FX capacity: existing keys remain writable");

    memcpy(saved,after,sizeof saved);

    /* Suspended and unsampled contexts cannot publish. */
    float pcm[256]={0};
    unsigned silent=0;

    unsigned previous=am_dsp_profile_suspend();

    assert(previous==1);
    assert(!am_fx_profile_begin(pcm,128,&silent));

    am_fx_profile_end(
        0,FX_STAGE_NATIVE,test_id(0),128,1,1);

    am_dsp_profile_restore(previous);

    dsp_local.fx_sample=0;

    assert(!am_fx_profile_begin(pcm,128,&silent));

    am_fx_profile_end(
        0,FX_STAGE_NATIVE,test_id(0),128,1,1);

    dsp_local.fx_sample=1;

    assert(snapshot_table(after)==128);
    assert(!memcmp(saved,after,sizeof saved));
    assert(am_fx_profile_dropped()==dropped+128);

    puts("PASS FX capacity: suspended/unsampled isolation");

    /* Measure full-table lookup cost, including PCM scan. */
    const unsigned repeats=10000;

    uint64_t start=render_now_ns();

    for(unsigned i=0;i<repeats;++i)
        record_fx(test_id(0));

    uint64_t first_ns=render_now_ns()-start;

    start=render_now_ns();

    for(unsigned i=0;i<repeats;++i)
        record_fx(test_id(127));

    uint64_t last_ns=render_now_ns()-start;

    start=render_now_ns();

    for(unsigned i=0;i<repeats;++i)
        record_fx(test_id(128));

    uint64_t miss_ns=render_now_ns()-start;

    assert(am_fx_profile_dropped()==128+repeats);
    assert(snapshot_table(after)==128);

    printf(
        "FX_CAPACITY_BENCH first_us=%.3f "
        "last_us=%.3f miss_us=%.3f dropped=%llu\n",
        (double)first_ns/repeats/1000.,
        (double)last_ns/repeats/1000.,
        (double)miss_ns/repeats/1000.,
        (unsigned long long)am_fx_profile_dropped());

    puts("PASS FX profile capacity stress test");

    return 0;
}
