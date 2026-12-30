#include "source_channel.h"
#include <stdatomic.h>
#include <math.h>
#include <string.h>
#if ATOMIC_INT_LOCK_FREE != 2
#error Source channels require lock-free integer atomics
#endif
#define DEFAULT_SETTINGS (600u | (100u<<10) | (1u<<19))
static _Atomic unsigned settings[SOURCE_CHANNELS]={DEFAULT_SETTINGS,DEFAULT_SETTINGS,DEFAULT_SETTINGS,DEFAULT_SETTINGS};
static _Atomic unsigned peaks[SOURCE_CHANNELS][2];
static float gains[SOURCE_CHANNELS][2];
static unsigned rates[SOURCE_CHANNELS];
static struct {float pcm[2][8192];unsigned frames,active,consumed,external_audible;} monitor;
static atomic_flag monitor_busy=ATOMIC_FLAG_INIT;
static _Thread_local unsigned monitor_owner;
static _Atomic unsigned submitted,consumed,missed;
#ifdef MPC_MULTI_INPUT_STAGE2
static float inputs[2][2][8192];
static unsigned input_mask;
#endif
unsigned source_channel_get(unsigned channel,unsigned field){
 if(channel>=SOURCE_CHANNELS||field>SOURCE_MONITOR)return 0;
 unsigned value=atomic_load_explicit(&settings[channel],memory_order_relaxed);
 if(field==SOURCE_LEVEL)return value&1023u;
 if(field==SOURCE_PAN)return (value>>10)&255u;
 return (value>>(field==SOURCE_MUTE?18:19))&1u;
}
int source_channel_set(unsigned channel,unsigned field,unsigned value){
 if(channel>=SOURCE_CHANNELS||field>SOURCE_MONITOR||value>(field==SOURCE_LEVEL?720u:field==SOURCE_PAN?200u:1u))return 0;
 unsigned shift=field==SOURCE_LEVEL?0:field==SOURCE_PAN?10:field==SOURCE_MUTE?18:19;
 unsigned mask=(field==SOURCE_LEVEL?1023u:field==SOURCE_PAN?255u:1u)<<shift;
 unsigned previous=atomic_load_explicit(&settings[channel],memory_order_relaxed);
 while(!atomic_compare_exchange_weak_explicit(&settings[channel],&previous,(previous&~mask)|(value<<shift),memory_order_release,memory_order_relaxed)){}
 return 1;
}
void source_channel_reset(void){for(unsigned i=0;i<SOURCE_CHANNELS;++i)atomic_store_explicit(&settings[i],DEFAULT_SETTINGS,memory_order_release);}
static float sample(float v){return isfinite(v)?v:0.f;}
static void publish_peak(unsigned channel,unsigned side,float v){unsigned bits;memcpy(&bits,&v,4);atomic_store_explicit(&peaks[channel][side],bits,memory_order_relaxed);}
void source_channel_peaks(unsigned channel,float out[2]){
 if(!out)return;
 out[0]=out[1]=0;if(channel>=SOURCE_CHANNELS)return;
 for(unsigned side=0;side<2;++side){unsigned bits=atomic_load_explicit(&peaks[channel][side],memory_order_relaxed);memcpy(out+side,&bits,4);}
}
void source_channel_process(unsigned channel,const float*l,const float*r,float*out_l,float*out_r,unsigned frames,unsigned rate){
 if(channel>=SOURCE_CHANNELS||!out_l||!out_r||!frames||frames>8192||rate<8000||rate>192000)return;
 unsigned value=atomic_load_explicit(&settings[channel],memory_order_acquire);
 float level=powf(10.f,((float)(value&1023u)-600.f)/200.f),pan=((float)((value>>10)&255u)-100.f)/100.f;
 float target[2];
 if(channel>=SOURCE_REAR_L){target[0]=level*cosf((pan+1.f)*.7853981633974483f);target[1]=level*sinf((pan+1.f)*.7853981633974483f);}
 else {target[0]=level*(pan>0?1.f-pan:1.f);target[1]=level*(pan<0?1.f+pan:1.f);}
 if((value&(1u<<18))||!(value&(1u<<19)))target[0]=target[1]=0;
 if(rates[channel]!=rate){rates[channel]=rate;gains[channel][0]=gains[channel][1]=0;}
 const float smooth=1.f-expf(-1.f/(rate*.005f));float peak[2]={0};
 for(unsigned n=0;n<frames;++n){float a=l?sample(l[n]):0,b=r?sample(r[n]):0;
  if(channel>=SOURCE_REAR_L)b=a;
  peak[0]=fmaxf(peak[0],fabsf(a));peak[1]=fmaxf(peak[1],fabsf(b));
  for(unsigned side=0;side<2;++side)gains[channel][side]+=(target[side]-gains[channel][side])*smooth;
  out_l[n]+=a*gains[channel][0];out_r[n]+=b*gains[channel][1];
 }
 for(unsigned side=0;side<2;++side){float old[2];source_channel_peaks(channel,old);publish_peak(channel,side,fmaxf(peak[side],old[side]*expf(-(float)frames/(rate*.25f))));}
}
int source_monitor_begin(unsigned frames){
 if(monitor_owner||!frames||frames>8192||atomic_flag_test_and_set_explicit(&monitor_busy,memory_order_acquire))return 0;
 monitor_owner=1;
#ifdef MPC_MULTI_INPUT_STAGE2
 input_mask=0;
#endif
 atomic_fetch_add_explicit(&submitted,1,memory_order_relaxed);
 monitor.frames=frames;monitor.active=1;monitor.consumed=0;monitor.external_audible=1;
 /* SOURCE-OPT2: consumers are bounded by monitor.frames. Do not evict the
  * render's working set by clearing the unused maximum-size tail. */
 if(frames==8192)memset(monitor.pcm,0,sizeof monitor.pcm);
 else for(unsigned ch=0;ch<2;++ch)memset(monitor.pcm[ch],0,(size_t)frames*sizeof(float));
 return 1;
}
void source_monitor_external_monitor(int audible){if(monitor_owner&&monitor.active&&!monitor.consumed)monitor.external_audible=audible!=0;}
int source_monitor_external_audible(void){return !monitor_owner||!monitor.active?1:(int)monitor.external_audible;}
void source_monitor_accumulate(unsigned channel,const float*l,const float*r,unsigned frames,unsigned rate){
#ifdef MPC_MULTI_INPUT_STAGE2
 if(!monitor_owner||!monitor.active||monitor.consumed||frames!=monitor.frames||channel>1||rate<8000||rate>192000)return;
 float peak[2]={0};for(unsigned n=0;n<frames;++n){inputs[channel][0][n]=l?sample(l[n]):0;inputs[channel][1][n]=r?sample(r[n]):0;for(unsigned side=0;side<2;++side)peak[side]=fmaxf(peak[side],fabsf(inputs[channel][side][n]));}
 input_mask|=1u<<channel;
 const float decay=expf(-(float)frames/(rate*.25f));
 for(unsigned side=0;side<2;++side){float previous[2];source_channel_peaks(channel,previous);publish_peak(channel,side,fmaxf(peak[side],previous[side]*decay));}
 if(channel==SOURCE_REAR_STEREO)for(unsigned side=0;side<2;++side){unsigned mono=side?SOURCE_REAR_R:SOURCE_REAR_L;float previous[2];source_channel_peaks(mono,previous);float value=fmaxf(peak[side],previous[0]*decay);publish_peak(mono,0,value);publish_peak(mono,1,value);}
#else
 if(monitor_owner&&monitor.active&&!monitor.consumed&&frames==monitor.frames)source_channel_process(channel,l,r,monitor.pcm[0],monitor.pcm[1],frames,rate);
#endif
}
int source_monitor_input(unsigned channel,unsigned frames,const float**l,const float**r){
#ifdef MPC_MULTI_INPUT_STAGE2
 if(!l||!r||!monitor_owner||!monitor.active||monitor.consumed||frames!=monitor.frames||channel>=SOURCE_CHANNELS)return 0;
 unsigned slot=channel==SOURCE_SYNTH?0:1;if(!(input_mask&(1u<<slot)))return 0;
 *l=inputs[slot][channel==SOURCE_REAR_R?1:0];*r=channel>=SOURCE_REAR_L?*l:inputs[slot][1];return 1;
#else
 (void)channel;(void)frames;(void)l;(void)r;return 0;
#endif
}
int source_monitor_complete(unsigned frames){if(!monitor_owner||!monitor.active||monitor.consumed||frames!=monitor.frames)return 0;monitor.consumed=1;return 1;}
int source_monitor_mix(float*l,float*r,unsigned frames,int silent){
 if(!monitor_owner||!monitor.active||monitor.consumed||!l||!r||frames!=monitor.frames)return 0;
 for(unsigned i=0;i<frames;++i){l[i]=(silent?0:sample(l[i]))+monitor.pcm[0][i];r[i]=(silent?0:sample(r[i]))+monitor.pcm[1][i];}
 monitor.consumed=1;return 1;
}
int source_monitor_end(void){if(!monitor_owner)return 0;int used=monitor.active&&monitor.consumed;atomic_fetch_add_explicit(used?&consumed:&missed,1,memory_order_relaxed);monitor.active=monitor.consumed=monitor.frames=0;monitor_owner=0;atomic_flag_clear_explicit(&monitor_busy,memory_order_release);return used;}
void source_monitor_diagnostics(unsigned out[3]){if(!out)return;out[0]=atomic_load_explicit(&submitted,memory_order_relaxed);out[1]=atomic_load_explicit(&consumed,memory_order_relaxed);out[2]=atomic_load_explicit(&missed,memory_order_relaxed);}
