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
/* One atomic UI-published word freezes source and Tune together for a Down.
 * Releases always use the physical key's existing voice ownership. */
static inline unsigned am_arrange_pad_tone(unsigned source,int semitones){return source<128&&semitones>=-60&&semitones<=67?0x10000u|source|((unsigned)(semitones+60)<<7):0x20000u;}
static inline unsigned am_arrange_pad_chops(unsigned source,unsigned count){return source<128&&count>=1&&count<=128?0x40000u|source|((count-1)<<7):0;}
static inline int am_arrange_pad_voice(unsigned word,unsigned key,unsigned pad,unsigned velocity,int down,
 int(*plain)(unsigned,unsigned,unsigned,int),int(*tuned)(unsigned,unsigned,unsigned,unsigned,int),int(*chopped)(unsigned,unsigned,unsigned,unsigned,int)){
 if(down&&(word&0x80000u))return 1; /* unavailable Slice: a dark key, no event */
 if(down&&(word&0x20000u))return tuned(key,0,velocity,128,down);
 if(down&&(word&0x40000u)){unsigned count=(word>>7&127u)+1;return pad<count?chopped(key,word&127u,velocity,pad+1,down):1;}
 return down&&(word&0x10000u)?tuned(key,word&127u,velocity,word>>7&127u,down):plain(key,pad,velocity,down);
}
#endif
