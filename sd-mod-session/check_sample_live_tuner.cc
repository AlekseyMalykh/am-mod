#define SAMPLE_LIVE_TUNER_TEST
#include "src/sample_live_tuner.cc"
#include <cassert>
#include <cstdio>
static unsigned long long generated;
static void tone(uintptr_t program,unsigned pad,unsigned rate,float hz,unsigned count)
{
    float pcm[128];
    for(unsigned at=0;at<count;at+=128){
        unsigned n=std::min(128u,count-at);
        for(unsigned i=0;i<n;++i)pcm[i]=.4f*std::sin((generated+i)*6.283185307179586*hz/rate);
        sample_live_tuner_clock(n,rate);sample_live_tuner_push(program,pad,pcm,pcm,n,rate);generated+=n;
    }
}
int main()
{
    const uintptr_t program=0x12345000;float hz;unsigned pad;
    assert(!read_snapshot(1000,&hz,&pad));
    sample_live_tuner_target(program,14);
    tone(program,14,48000,220,4096);analyse_pending(1000);
    assert(read_snapshot(1000,&hz,&pad)&&pad==14&&std::fabs(hz-220)<2);
    /* The original regression: the same Sound changes pitch while it plays. */
    tone(program,14,48000,440,4096);analyse_pending(1100);
    assert(read_snapshot(1100,&hz,&pad)&&std::fabs(hz-440)<2);
    assert(!read_snapshot(1500,&hz,&pad));analyse_pending(1500);
    assert(!read_snapshot(1500,&hz,&pad));
    tone(program,13,48000,330,4096);analyse_pending(1600);
    assert(!read_snapshot(1600,&hz,&pad));
    tone(program+16,14,48000,330,4096);analyse_pending(1700);
    assert(!read_snapshot(1700,&hz,&pad));
    sample_live_tuner_target(program,15);assert(!read_snapshot(1700,&hz,&pad));
    tone(program,15,192000,110,16384);analyse_pending(1800);
    assert(read_snapshot(1800,&hz,&pad)&&pad==15&&std::fabs(hz-110)<2);
    for(unsigned i=0;i<128;++i){sample_live_tuner_clock(128,192000);sample_live_tuner_push(program,15,nullptr,nullptr,128,192000);}
    analyse_pending(1900);assert(!read_snapshot(1900,&hz,&pad));
    /* A full queue never blocks the audio producer; the worker catches up
     * directly to its latest complete window. Changing target rejects backlog. */
    tone(program,15,48000,330,4096*8);assert(written.load()-queue_read.load()==slots);
    sample_live_tuner_target(program,14);analyse_pending(2000);
    assert(!read_snapshot(2000,&hz,&pad));
    tone(program,14,44100,261.6256f,4096);analyse_pending(2100);
    assert(read_snapshot(2100,&hz,&pad)&&std::fabs(hz-261.6256f)<2);
    /* Missing low/high notes: cover every semitone, not just A3/A4. */
    for(unsigned rate: {44100u,48000u,96000u,192000u})for(int midi=21;midi<=95;++midi){
        sample_live_tuner_target(program,(unsigned)(midi&1));
        float expected=440.f*std::pow(2.f,(midi-69)/12.f);
        tone(program,(unsigned)(midi&1),rate,expected,rate/8);
        analyse_pending(2100);
        assert(read_snapshot(2100,&hz,&pad));
        if(std::fabs(1200*std::log2(hz/expected))>=35){
            std::printf("rate=%u midi=%d expected=%f got=%f\n",rate,midi,expected,hz);assert(false);
        }
    }
    sample_live_tuner_target(program,14);
    float left[128],right[128];
    for(unsigned at=0;at<8192;at+=128){
        for(unsigned i=0;i<128;++i){left[i]=.4f*std::sin((at+i)*6.283185307179586*220/48000);right[i]=-left[i];}
        sample_live_tuner_clock(128,48000);sample_live_tuner_push(program,14,left,right,128,48000);
    }
    analyse_pending(2100);assert(read_snapshot(2100,&hz,&pad)&&std::fabs(hz-220)<2);
    /* Playback clock advances even without a Pad sum: late analysis must not
     * resurrect an old note after the Sound has stopped. */
    tone(program,14,48000,330,4096);
    for(unsigned i=0;i<200;++i)sample_live_tuner_clock(128,48000);
    analyse_pending(2600);assert(!read_snapshot(2600,&hz,&pad));
    sample_live_tuner_target(0,128);assert(!read_snapshot(2200,&hz,&pad));
    sample_live_tuner_target(program,14);sample_live_tuner_key_session(1);
    for(unsigned i=0;i<20;i++){tone(program,14,48000,440,4096);analyse_pending(3000+i);}
    unsigned blocks=0;assert(sample_live_tuner_key(&blocks)==-1&&blocks==20);
    const int phrase[2][8]={{0,4,7,0,5,7,4,0},{0,3,7,0,5,7,3,0}};
    for(int key=0;key<24;++key){
        sample_live_tuner_key_session(2+key);assert(sample_live_tuner_key(&blocks)==-1&&!blocks);
        for(int i=0;i<32;++i){
            tone(program,14,48000,261.625565*std::exp2((key%12+phrase[key/12][i/4])/12.),4096);
            analyse_pending(4000+i);
        }
        assert(sample_live_tuner_key(&blocks)==key);
    }
    sample_live_tuner_target(program,15);assert(sample_live_tuner_key(&blocks)==-1&&!blocks);
    sample_live_tuner_target(TUNER_SYNTH_SOURCE,2);
    tone(TUNER_SYNTH_SOURCE,1,44100,220,8192);analyse_pending(5000);
    assert(!read_snapshot(5000,&hz,&pad));
    tone(TUNER_SYNTH_SOURCE,2,44100,440,8192);analyse_pending(5010);
    assert(read_snapshot(5010,&hz,&pad)&&pad==2&&std::fabs(hz-440)<2);
    assert(input_key_estimate(3,440,&blocks)==-1&&blocks==1);
    assert(input_key_estimate(5,0,&blocks)==-1&&!blocks);
    sample_live_tuner_key_session(0);
    std::puts("PASS Sample Key: 24 transposed phrases, single note rejected, resets between pads and sessions");
    std::puts("PASS live Sample tuner: same-Sound pitch changes, 44.1/48/192k capture, silence/expiry, source isolation, target changes and bounded backlog");
}
