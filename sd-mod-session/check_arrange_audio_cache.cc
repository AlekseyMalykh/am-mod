#include "src/arrange_audio_cache.h"
#include "src/batch_copy.h"
#include <cassert>
#include <cstdio>
#include <cstring>
static uintptr_t samples[128];static uint64_t frames[128],stamp=1,epoch=1,reserved[2];static unsigned phase=BATCH_JOB_IDLE,calls=0,releases=0,routes=0;static bool route_ready=true,accept=true;static batch_audio_range queued[16];static unsigned total,refresh_calls;static bool refresh_job;
extern "C" uint64_t pt_serial(){return stamp;}
extern "C" int rear_native_arrange_context(uintptr_t*b,void**c,void**s,uintptr_t*p,uint64_t*e,uint64_t*r){*b=1;*c=(void*)2;*s=(void*)3;*p=4;*e=epoch;r[0]=reserved[0];r[1]=reserved[1];return 1;}
extern "C" uintptr_t rear_native_arrange_sample(unsigned p,uint64_t*n){*n=frames[p];return samples[p];}
extern "C" unsigned rear_native_bank_occupied(unsigned bank){unsigned bits=0;for(unsigned i=0;i<16;++i)if(samples[bank*16+i])bits|=1u<<i;return bits;}
extern "C" void batch_copy_poll(batch_copy_progress*p){*p={phase,total,total};}
extern "C" int batch_copy_release(){++releases;phase=BATCH_JOB_IDLE;return 1;}
extern "C" int batch_range_begin(uintptr_t,void*,void*,const batch_audio_range*r,unsigned n){refresh_job=false;++calls;if(!accept)return 0;total=n;std::memcpy(queued,r,n*sizeof *r);phase=BATCH_JOB_PREPARE;return 1;}
extern "C" int batch_audio_refresh_begin(uintptr_t,void*,const batch_audio_refresh*r,unsigned n){if(!accept)return 0;++refresh_calls;refresh_job=true;total=n;for(unsigned i=0;i<n;++i){assert(samples[r[i].source]==r[i].expected_source&&samples[r[i].target]==r[i].expected_target);queued[i]={r[i].source,r[i].target,0,frames[r[i].target],r[i].expected_source};}phase=BATCH_JOB_PREPARE;return 1;}
extern "C" int arrange_audio_route_copy(unsigned s,unsigned p){assert(s!=p);++routes;return 1;}
extern "C" int arrange_audio_routes_ready(){return route_ready;}
static void finish(){for(unsigned i=0;i<total;++i){if(!refresh_job)samples[queued[i].target]=1000+calls*16+i;frames[queued[i].target]=queued[i].end-queued[i].first;}phase=BATCH_JOB_DONE;}
int main(){
 samples[5]=105;frames[5]=44100;samples[6]=106;frames[6]=44100;reserved[0]=1;
 arrange_audio_window w[3]={{1,44100,100,200,0,100,5,5,0},{2,44100,100,200,100,100,5,5,0},{3,44100,0,44100,0,100,6,6,0}};
 assert(arrange_audio_cache_prepare(w,3,stamp)==0&&calls==1&&total==1&&queued[0].target==1&&queued[0].expected_sample==105);assert(w[0].pad==1&&w[1].pad==1&&w[2].pad==6);
 assert(arrange_audio_cache_prepare(w,3,stamp)==0&&calls==1);finish();assert(arrange_audio_cache_prepare(w,3,stamp)==1&&calls==1&&releases==1&&routes==2);
 assert(arrange_audio_cache_prepare(w,3,stamp)==1&&calls==1);route_ready=false;assert(arrange_audio_cache_prepare(w,3,stamp)==0&&calls==1);route_ready=true;
 auto malformed=w[0];w[0].source=128;assert(arrange_audio_cache_prepare(w,1,stamp)==-1);w[0]=malformed;w[0].length=0;assert(arrange_audio_cache_prepare(w,1,stamp)==-1);w[0]=malformed;assert(arrange_audio_cache_prepare(nullptr,1,stamp)==-1);
 auto good=w[0];w[0].frames++;assert(arrange_audio_cache_prepare(w,1,stamp)==1&&w[0].pad==128&&arrange_audio_cache_missing()==1);w[0]=good;assert(arrange_audio_cache_prepare(w,1,stamp-1)==-1);
 unsigned before_calls=calls,before_releases=releases;reserved[0]|=2;assert(arrange_audio_cache_prepare(w,1,stamp)==0&&queued[0].target==2);finish();assert(arrange_audio_cache_prepare(w,1,stamp)==1);reserved[0]=1;samples[2]=0;frames[2]=0;assert(calls==before_calls+1&&releases==before_releases+1);
 samples[1]=999;assert(arrange_audio_cache_prepare(w,1,stamp)==0&&calls==before_calls+2&&queued[0].target==2);phase=BATCH_JOB_FAILED;assert(arrange_audio_cache_prepare(w,1,stamp)==-1&&releases==before_releases+2);
 accept=false;assert(arrange_audio_cache_prepare(w,1,stamp)==-1);accept=true;
 assert(arrange_audio_cache_prepare(w,1,stamp)==0);arrange_audio_cache_abandon();arrange_audio_cache_tick();assert(phase==BATCH_JOB_PREPARE);finish();arrange_audio_cache_tick();assert(phase==BATCH_JOB_IDLE);
 ++epoch;assert(arrange_audio_cache_prepare(w,1,stamp)==0);++epoch;finish();assert(arrange_audio_cache_prepare(w,1,stamp)==-1);
 w[0]=good;assert(arrange_audio_cache_prepare(w,1,stamp)==0);finish();assert(arrange_audio_cache_prepare(w,1,stamp)==1);uintptr_t pcm=samples[w[0].pad];unsigned extracts=calls;
 arrange_audio_cache_consumed();assert(arrange_audio_cache_prepare(w,1,stamp)==0&&refresh_calls==1&&calls==extracts);finish();assert(arrange_audio_cache_prepare(w,1,stamp)==1&&samples[w[0].pad]==pcm&&calls==extracts);assert(arrange_audio_cache_prepare(w,1,stamp)==1&&refresh_calls==1);
 for(unsigned i=0;i<128;++i){samples[i]=2000+i;frames[i]=44100;}w[0]=good;assert(arrange_audio_cache_prepare(w,1,stamp)==-1&&std::strstr(arrange_audio_cache_error(),"free playback pad"));
 std::memset(samples,0,sizeof samples);std::memset(frames,0,sizeof frames);++epoch;samples[5]=105;frames[5]=44100;arrange_audio_window many[20]{};
 for(unsigned i=0;i<20;++i)many[i]={i+1,44100,100+i*100,180+i*100,(int64_t)i*100,100,5,5,0};
 assert(arrange_audio_cache_prepare(many,16,stamp)==0);finish();assert(arrange_audio_cache_prepare(many,16,stamp)==1);assert(arrange_audio_cache_prepare(many+16,4,stamp)==0);finish();assert(arrange_audio_cache_prepare(many+16,4,stamp)==1);
 unsigned before_refresh=refresh_calls;extracts=calls;arrange_audio_cache_consumed();assert(arrange_audio_cache_prepare(many,20,stamp)==0&&total==16);finish();assert(arrange_audio_cache_prepare(many,20,stamp)==0&&total==4);finish();assert(arrange_audio_cache_prepare(many,20,stamp)==1&&refresh_calls==before_refresh+2&&calls==extracts);
 uintptr_t present=samples[5];samples[5]=0;extracts=calls;assert(arrange_audio_cache_prepare(many,20,stamp)==1&&arrange_audio_cache_missing()==20&&calls==extracts);for(unsigned i=0;i<20;++i)assert(many[i].pad==128);samples[5]=present;
 std::puts("PASS Arrange audio cache: reserved/occupied pads, range deduplication, async completion/failure, reuse, changed target, source length, stale receipt, FX refresh without new PCM in batches of 16, routing wait, cancelled-job drain, project change and no-free-pad refusal; native services are fixtures.");
}
