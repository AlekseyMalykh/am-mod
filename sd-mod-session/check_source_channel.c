#include "src/source_channel.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
static float l[8192],r[8192],a[8192],b[8192];
static void clear(void){memset(a,0,sizeof a);memset(b,0,sizeof b);}
static void*foreign_render(void*unused){(void)unused;assert(!source_monitor_mix(a,b,16,0));assert(!source_monitor_end());assert(!source_monitor_begin(16));return NULL;}
int main(void){
 source_channel_reset();for(unsigned i=0;i<8192;++i){l[i]=.25f;r[i]=-.5f;}
 assert(!source_channel_set(SOURCE_CHANNELS,SOURCE_LEVEL,0));assert(!source_channel_set(0,SOURCE_LEVEL,721));
 assert(!source_channel_set(0,SOURCE_PAN,201));assert(!source_channel_set(0,SOURCE_MONITOR,2));
 clear();source_channel_process(SOURCE_REAR_STEREO,l,r,a,b,8192,44100);
 assert(fabsf(a[8191]-.25f)<.0001f&&fabsf(b[8191]+.5f)<.0001f); /* no L/R sum or crossfeed */
 source_channel_set(SOURCE_REAR_L,SOURCE_PAN,0);clear();source_channel_process(SOURCE_REAR_L,l,NULL,a,b,8192,44100);
 assert(fabsf(a[8191]-.25f)<.0001f&&fabsf(b[8191])<.0001f);
 source_channel_set(SOURCE_REAR_R,SOURCE_PAN,200);clear();source_channel_process(SOURCE_REAR_R,r,NULL,a,b,8192,44100);
 assert(fabsf(a[8191])<.0001f&&fabsf(b[8191]+.5f)<.0001f);
 source_channel_set(SOURCE_SYNTH,SOURCE_MUTE,1);clear();source_channel_process(SOURCE_SYNTH,l,r,a,b,8192,44100);
 assert(fabsf(a[8191])<.0001f&&fabsf(b[8191])<.0001f);
 float peaks[2];source_channel_peaks(SOURCE_SYNTH,peaks);assert(peaks[0]==.25f&&peaks[1]==.5f); /* pre mute meters */
 clear();source_channel_process(SOURCE_REAR_STEREO,l,r,a,b,8192,44100);assert(fabsf(b[8191]+.5f)<.0001f); /* Synth mute leaves Rear */
 source_channel_set(SOURCE_REAR_STEREO,SOURCE_PAN,200);clear();source_channel_process(SOURCE_REAR_STEREO,l,r,a,b,8192,44100);
 assert(fabsf(a[8191])<.0001f&&fabsf(b[8191]+.5f)<.0001f); /* stereo balance */
 source_channel_reset();
 for(unsigned pass=0;pass<2;++pass){assert(source_monitor_begin(8192));assert(!source_monitor_begin(8192));
 source_monitor_accumulate(SOURCE_SYNTH,l,r,8192,44100);
 source_monitor_accumulate(SOURCE_REAR_L,l,NULL,8192,44100);
 source_monitor_accumulate(SOURCE_REAR_R,r,NULL,8192,44100);
 clear();assert(!source_monitor_mix(a,b,8191,1));assert(source_monitor_mix(a,b,8192,1));
 assert(fabsf(a[8191]-(.25f-.25f*.70710678f))<.001f);
 assert(fabsf(b[8191]-(-.5f-.25f*.70710678f))<.001f);
 float last=a[8191];assert(!source_monitor_mix(a,b,8192,0));assert(a[8191]==last);assert(source_monitor_end());
 assert(!source_monitor_mix(a,b,8192,0));}
 assert(source_monitor_begin(16));pthread_t foreign;assert(!pthread_create(&foreign,NULL,foreign_render,NULL));assert(!pthread_join(foreign,NULL));
 source_monitor_accumulate(SOURCE_SYNTH,l,r,16,44100);assert(!source_monitor_end()); /* abandoned block cannot leak */
 clear();assert(!source_monitor_mix(a,b,16,0));
 l[0]=NAN;r[0]=INFINITY;clear();source_channel_process(SOURCE_REAR_STEREO,l,r,a,b,8192,48000);
 for(unsigned i=0;i<8192;++i)assert(isfinite(a[i])&&isfinite(b[i]));
 puts("PASS independent Synth/Rear stereo/split, level/balance/pan, mute, input meters, nonfinite PCM, scoped single-consumption pre-Master handoff");return 0;
}
