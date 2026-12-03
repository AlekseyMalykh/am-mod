#ifndef AM_ARRANGE_PAD_CAPTURE_H
#define AM_ARRANGE_PAD_CAPTURE_H
/* Physical producer state only. The bank belongs to Down; a later bank/UI
 * change cannot redirect or lose its release. No playback events use this API. */
struct am_arrange_pad_capture {unsigned owned,absolute[16];};
static inline int am_arrange_pad_capture(struct am_arrange_pad_capture*s,unsigned key,int bank,
 int down,int up,int active,unsigned velocity,int(*queue)(unsigned,unsigned,unsigned,int)){
 if(key>=16)return 0;
 unsigned bit=1u<<key;if(!(s->owned&bit)&&!active)return 0;
 if(down&&!(s->owned&bit)){
  if(bank<0||bank>7)bank=0;
  s->absolute[key]=(unsigned)bank*16+key;s->owned|=bit;
  queue(key,s->absolute[key],velocity?velocity:100,1);
 }
 if(up&&(s->owned&bit)){queue(key,s->absolute[key],0,0);s->owned&=~bit;}
 return 1;
}
#endif
