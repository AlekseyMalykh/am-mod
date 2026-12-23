/* Pinned Program voice call at 286c318. Adjust only this owned voice's
 * contribution before native per-pad FX/summing. Existing/manual voices,
 * velocity, filters, source samples and pad settings stay unchanged. */
extern int am_arrange_pad_voice_mix(void*,float*,float*) __attribute__((weak));
static int arrange_pad_voice_render(void*voice,unsigned frames,unsigned offset){
 float gain[2]={1,1};
 if(!am_arrange_pad_voice_mix||!am_arrange_pad_voice_mix(voice,gain,gain+1)||
    (gain[0]==1.f&&gain[1]==1.f)||!frames||frames>64||offset>8192-frames)
  return ((int(*)(void*,unsigned,unsigned))(image+0x221ee10))(voice,frames,offset);
 void*instrument=F(voice,2296,void*);void*buffer[2]={0};float*pcm[2][2]={{0}};
 float before[2][2][64];unsigned clear[2]={0};
 if(!instrument||((unsigned long(*)(void*))(image+0x276abe0))(instrument)<2)
  return ((int(*)(void*,unsigned,unsigned))(image+0x221ee10))(voice,frames,offset);
 for(unsigned b=0;b<2;++b){
  buffer[b]=((void*(*)(void*,unsigned long))(image+0x276abc0))(instrument,b);
  if(!buffer[b]||F(buffer[b],0,unsigned)!=2||F(buffer[b],4,unsigned)<offset+frames||!F(buffer[b],16,float**))
   return ((int(*)(void*,unsigned,unsigned))(image+0x221ee10))(voice,frames,offset);
  clear[b]=F(buffer[b],0x128,unsigned char)&1u;
  for(unsigned ch=0;ch<2;++ch){pcm[b][ch]=F(buffer[b],16,float**)[ch];if(!pcm[b][ch])return ((int(*)(void*,unsigned,unsigned))(image+0x221ee10))(voice,frames,offset);}
 }
 if(buffer[0]==buffer[1])return ((int(*)(void*,unsigned,unsigned))(image+0x221ee10))(voice,frames,offset);
 for(unsigned b=0;b<2;++b)for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i)before[b][ch][i]=clear[b]?0.f:pcm[b][ch][offset+i];
 int result=((int(*)(void*,unsigned,unsigned))(image+0x221ee10))(voice,frames,offset);
 for(unsigned b=0;b<2;++b)if(!(F(buffer[b],0x128,unsigned char)&1u))for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i){
  float prior=before[b][ch][i];pcm[b][ch][offset+i]=prior+(pcm[b][ch][offset+i]-prior)*gain[ch];
 }
 return result;
}
