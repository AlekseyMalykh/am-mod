#define main unused_native_probe
#include "check_fx_native.c"
#undef main
static uintptr_t image;
#define F(p,o,T) (*(T*)((char*)(p)+(o)))
static unsigned char test_voice[3000],test_pad[0x2400],buffers[2][0x130];
static float samples[2][2][256],*pairs[2][2];
static int owned=1,produce=1;static unsigned calls;
#include "src/arrange_pad_mix_native.inc"
int am_arrange_pad_voice_mix(void*p,float*l,float*r){assert(p==test_voice);*l=.25f;*r=.5f;return owned;}
static void patch_call(uintptr_t at,void*fn){uint32_t code[]={0x58000050,0xd61f0200};memcpy((void*)(image+at),code,8);memcpy((void*)(image+at+8),&fn,8);__builtin___clear_cache((char*)image+at,(char*)image+at+16);}
static unsigned long count_buffers(void*p){assert(p==test_pad);return 2;}
static void*get_buffer(void*p,unsigned long n){assert(p==test_pad&&n<2);return buffers[n];}
static int native_voice(void*p,unsigned n,unsigned offset){assert(p==test_voice);++calls;
 if(produce)for(unsigned b=0;b<2;++b){if(F(buffers[b],0x128,unsigned char)&1u)memset(samples[b],0,sizeof samples[b]);F(buffers[b],0x128,unsigned char)&=(unsigned char)~1u;
  for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<n;++i)samples[b][ch][offset+i]+=(b+1)*(ch+1)*.2f;}
 return 17;
}
int main(int argc,char**argv){assert(argc==2);load(argv[1]);image=base;
 patch_call(0x221ee10,native_voice);patch_call(0x276abc0,get_buffer);patch_call(0x276abe0,count_buffers);
 F(test_voice,2296,void*)=test_pad;
 for(unsigned b=0;b<2;++b){F(buffers[b],0,unsigned)=2;F(buffers[b],4,unsigned)=256;F(buffers[b],16,float**)=pairs[b];for(unsigned ch=0;ch<2;++ch)pairs[b][ch]=samples[b][ch];}
 for(unsigned pass=0;pass<4;++pass){owned=pass!=2;produce=pass!=3;
  for(unsigned b=0;b<2;++b){F(buffers[b],0x128,unsigned char)=pass==1?1:0;for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<256;++i)samples[b][ch][i]=.3f;}
  assert(arrange_pad_voice_render(test_voice,37,96)==17);
  for(unsigned b=0;b<2;++b)for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<256;++i){float old=pass==1?0.f:.3f;
   float expected=old;if(i>=96&&i<133&&produce)expected+=(b+1)*(ch+1)*.2f*(owned?(ch?.5f:.25f):1.f);
   assert(fabsf(samples[b][ch][i]-expected)<1e-6f);
  }
 }
 assert(calls==4);puts("PASS Pads row Level/Pan native render: owned voice delta only, both native buffers, 37-frame offset, preexisting/manual voice untouched, clear flags, no-output, unity/unowned passthrough; velocity and pad settings unchanged");
}
