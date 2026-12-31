/* One live render owner. Every native pointer below expires at engine return.
 * Offline/Stock/nested callbacks keep their native processing unchanged. */
extern int am_arrange_playback_flex_position(unsigned,void*,unsigned*) __attribute__((weak));
extern unsigned music_fx_mode_active(void) __attribute__((weak));
extern void am_performance_apply(void*,unsigned) __attribute__((weak));
static void (*flex_original)(void*,void*);
static _Atomic uint64_t flex_blocks,flex_calls,flex_clicks,flex_rejected;
struct flex_playhead {const void **vtable;unsigned char position[88];};
static int flex_position_get(void*p,void*out){memcpy(out,((struct flex_playhead*)p)->position,88);return 1;}
static const void *flex_playhead_vtable[]={NULL,NULL,(const void*)flex_position_get};
struct flex_block {
 unsigned active,frames,finished,failed;
 void *effect,*output,*metronome;
 _Alignas(8) unsigned char click_buffer[0x130];
 float *click_channel[2];
 float click[2][8192];
 struct flex_playhead playhead;
};
static _Thread_local struct flex_block flex;
static void *flex_ptr(const void*p,unsigned off){void*v;memcpy(&v,(const char*)p+off,sizeof v);return v;}
static unsigned flex_word(const void*p,unsigned off){unsigned v;memcpy(&v,(const char*)p+off,4);return v;}
static int flex_stereo(void*b,unsigned n){
 if(!b||flex_word(b,0)!=2||flex_word(b,4)<n||*((unsigned char*)b+0x128)>1)return 0;
 float**v=flex_ptr(b,16);return v&&v[0]&&v[1]&&v[0]!=v[1];
}
extern uintptr_t am_arrange_take_click_key(unsigned) __attribute__((weak));
static void flex_begin(void*output,unsigned frames,int eligible){
 uintptr_t key=am_arrange_take_click_key?am_arrange_take_click_key(frames):0;
 flex.active=0;flex.effect=NULL;flex.finished=flex.failed=0;
 unsigned available=0;
 if(!eligible||!frames||frames>8192||!flex_stereo(output,frames)||
    !music_fx_mode_active||music_fx_mode_active()!=1||!am_arrange_playback_flex_position||
    !am_arrange_playback_flex_position(0,flex.playhead.position,&available)||!available)return;
 if(!key)return;
 flex.output=output;flex.frames=frames;flex.metronome=(void*)key;
 flex.playhead.vtable=flex_playhead_vtable;
 memcpy(flex.click_buffer,output,0x130);flex.click_channel[0]=flex.click[0];flex.click_channel[1]=flex.click[1];
 void*channels=flex.click_channel;memcpy(flex.click_buffer+16,&channels,sizeof channels);
 for(unsigned ch=0;ch<2;++ch)memset(flex.click[ch],0,frames*sizeof(float));
 flex.click_buffer[0x128]=1;flex.active=1;
}
static void flex_process(void*effect,void*buffer){
 void(*apply)(void*,unsigned)=am_performance_apply;
 if(clock_scope&&apply)apply(effect,1);
 if(!clock_scope||!flex.active||flex.finished||!flex_stereo(buffer,flex.frames)){
  flex_original(effect,buffer);return;
 }
 // At most one stock performance processor belongs to the master bridge.
 if(flex.effect&&flex.effect!=effect){flex.failed=1;atomic_fetch_add(&flex_rejected,1);flex_original(effect,buffer);return;}
 flex.effect=effect;
}
static int flex_metronome_sum(void*i,void*s,void*d,const void*r,unsigned n,int*result){
 if(!clock_scope||!flex.active||flex.finished||i!=flex.metronome)return 0;
 if(d!=flex.output||n!=flex.frames||!flex_stereo(s,n)){
  flex.failed=1;atomic_fetch_add(&flex_rejected,1);return 0;
 }
 // Reuse the stock summing routine: route mapping, gains and silent flag all
 // retain native semantics. The click never enters the musical FX history.
 *result=ops.route.sum(i,s,flex.click_buffer,r,n);atomic_fetch_add(&flex_clicks,1);return 1;
}
void am_arrange_flex_music(float*l,float*r,unsigned frames,unsigned*silent){
 if(!flex.active||flex.finished||frames!=flex.frames||!l||!r||!silent)return;
 flex.finished=1;
 if(*silent){memset(l,0,frames*sizeof(float));memset(r,0,frames*sizeof(float));}
 if(flex.effect&&!flex.failed){
  void*previous=flex_ptr(flex.effect,16),*head=&flex.playhead;
  memcpy((char*)flex.effect+16,&head,sizeof head);
  unsigned at=0;
  while(at<frames){
   unsigned n=0;
   if(!am_arrange_playback_flex_position(at,flex.playhead.position,&n)||!n){
    flex.failed=1;atomic_fetch_add(&flex_rejected,1);break;
   }
   if(n>frames-at)n=frames-at;
   _Alignas(8) unsigned char buffer[0x130]={0};float*channel[2]={l+at,r+at};void*p=channel;
   unsigned two=2;memcpy(buffer,&two,4);memcpy(buffer+4,&n,4);memcpy(buffer+16,&p,sizeof p);
   // Native Flex consumes the actual buffer length, unlike capacity-only
   // Program buffers. A silent input can still emit its stored history.
   buffer[0x128]=(unsigned char)*silent;flex_original(flex.effect,buffer);
   at+=n;atomic_fetch_add(&flex_calls,1);
  }
  memcpy((char*)flex.effect+16,&previous,sizeof previous);atomic_fetch_add(&flex_blocks,1);
 }
 unsigned zero=1,click_silent=flex.click_buffer[0x128];
 for(unsigned at=0;at<frames;++at){
  if(!click_silent){l[at]+=flex.click[0][at];r[at]+=flex.click[1][at];}
  if(l[at]!=0||r[at]!=0)zero=0;
 }
 *silent=zero;
}
static void flex_end(void){
 if(flex.active&&!flex.finished&&flex_stereo(flex.output,flex.frames)){
  float**pcm=flex_ptr(flex.output,16);unsigned silent=*((unsigned char*)flex.output+0x128);
  am_arrange_flex_music(pcm[0],pcm[1],flex.frames,&silent);
  *((unsigned char*)flex.output+0x128)=(unsigned char)silent;
 }
 flex.active=0;flex.effect=flex.output=flex.metronome=NULL;
}
void am_arrange_flex_stats(uint64_t out[4]){
 out[0]=atomic_load(&flex_blocks);out[1]=atomic_load(&flex_calls);out[2]=atomic_load(&flex_clicks);out[3]=atomic_load(&flex_rejected);
}
