#ifndef AM_PERFORMANCE_KEYS_H
#define AM_PERFORMANCE_KEYS_H
#include <stdint.h>
#include <string.h>
/* UI owner. Physical roots and sounding gates are separate. Deduplicate shared
 * chord tones without letting one key-up release another root's note. */
struct am_keys_note {uint64_t tone;int pitch;unsigned velocity;};
struct am_keys_voice {struct am_keys_note note;unsigned refs,sounding;uint64_t order;};
struct am_performance_keys {struct am_keys_voice voice[16];unsigned physical,gate,rate,pattern,step,seed;int64_t slot,off,last;uint64_t order;};
typedef int(*am_keys_emit)(void*,unsigned,const struct am_keys_note*,int,int64_t);
static inline void am_keys_reset(struct am_performance_keys*s){memset(s,0,sizeof *s);s->slot=s->off=s->last=-1;s->seed=0x9e3779b9u;}
static inline int am_keys_send(struct am_performance_keys*s,unsigned i,int down,int64_t tick,am_keys_emit emit,void*user){
 if(!emit(user,i,&s->voice[i].note,down,tick))return 0;
 s->voice[i].sounding=down!=0;return 1;
}
static inline int am_keys_release(struct am_performance_keys*s,unsigned key,int64_t tick,am_keys_emit emit,void*user){
 if(key>=16)return 0;
 unsigned bit=1u<<key;s->physical&=~bit;
 for(unsigned i=0;i<16;++i)if(s->voice[i].refs&bit){s->voice[i].refs&=~bit;
  if(!s->voice[i].refs&&s->voice[i].sounding&&!am_keys_send(s,i,0,tick,emit,user))return 0;
 }
 return 1;
}
static inline int am_keys_press(struct am_performance_keys*s,unsigned key,const struct am_keys_note*notes,unsigned count,int64_t tick,am_keys_emit emit,void*user){
 if(key>=16||!notes||!count||count>16)return 0;
 unsigned bit=1u<<key;if(s->physical&bit)return 1;
 unsigned needed=0,free=0;
 for(unsigned i=0;i<16;++i)free+=!s->voice[i].refs&&!s->voice[i].sounding;
 for(unsigned n=0;n<count;++n){int found=0;for(unsigned i=0;i<16;++i)found|=s->voice[i].refs&&s->voice[i].note.tone==notes[n].tone;for(unsigned j=0;j<n;++j)found|=notes[j].tone==notes[n].tone;if(!found)++needed;}
 if(needed>free)return 0;
 if(!s->physical)s->slot=-1;
 s->physical|=bit;
 for(unsigned n=0;n<count;++n){unsigned i=0;while(i<16&&(!s->voice[i].refs||s->voice[i].note.tone!=notes[n].tone))++i;
  if(i==16){i=0;while(i<16&&(s->voice[i].refs||s->voice[i].sounding))++i;s->voice[i].note=notes[n];s->voice[i].order=++s->order;}
  s->voice[i].refs|=bit;
  if(!s->gate&&!s->voice[i].sounding&&!am_keys_send(s,i,1,tick,emit,user))return 0;
 }
 return 1;
}
static inline int am_keys_silence(struct am_performance_keys*s,int64_t tick,am_keys_emit emit,void*user){
 for(unsigned i=0;i<16;++i)if(s->voice[i].sounding&&!am_keys_send(s,i,0,tick,emit,user))return 0;
 return 1;
}
/* Pattern numbers match Chords: 1 Up, 2 Down, 3 Up-Down, 4 ends repeated,
 * 5 Random, 6 As Played, 7 whole chord. Releasing Repeat restores held notes. */
static inline int am_keys_step(struct am_performance_keys*s,int repeat,unsigned pattern,unsigned rate,int64_t tick,am_keys_emit emit,void*user){
 if(!emit||tick<0||!rate||pattern<1||pattern>7)return 0;
 if(!repeat){if(s->gate){if(!am_keys_silence(s,tick,emit,user))return 0;for(unsigned i=0;i<16;++i)if(s->voice[i].refs&&!am_keys_send(s,i,1,tick,emit,user))return 0;}
  s->gate=0;s->slot=s->off=-1;s->last=tick;return 1;
 }
 int changed=!s->gate||s->slot<0||s->rate!=rate||s->pattern!=pattern||tick<s->last;
 s->gate=1;s->rate=rate;s->pattern=pattern;s->last=tick;
 if(s->off>=0&&tick>=s->off){if(!am_keys_silence(s,s->off,emit,user))return 0;s->off=-1;}
 int64_t slot=tick/rate;if(!changed&&slot==s->slot)return 1;
 if(!am_keys_silence(s,tick,emit,user))return 0;
 if(changed)s->step=0;
 s->slot=slot;unsigned ids[16],count=0;
 for(unsigned i=0;i<16;++i)if(s->voice[i].refs)ids[count++]=i;
 for(unsigned i=1;i<count;++i){unsigned id=ids[i],j=i;while(j&&(pattern==6?s->voice[ids[j-1]].order>s->voice[id].order:s->voice[ids[j-1]].note.pitch>s->voice[id].note.pitch)){ids[j]=ids[j-1];--j;}ids[j]=id;}
 if(!count)return 1;
 unsigned pos=s->step%count;
 if(pattern==2)pos=count-1-pos;
 else if(pattern==3){unsigned period=count>1?2*count-2:1,p=s->step%period;pos=p<count?p:period-p;}
 else if(pattern==4){unsigned p=s->step%(2*count);pos=p<count?p:2*count-1-p;}
 else if(pattern==5){s->seed^=s->seed<<13;s->seed^=s->seed>>17;s->seed^=s->seed<<5;pos=s->seed%count;}
 int64_t onset=changed?tick:slot*rate;
 for(unsigned n=0;n<count;++n)if(pattern==7||n==pos)if(!am_keys_send(s,ids[n],1,onset,emit,user))return 0;
 ++s->step;s->off=onset+(rate>1?rate/2:1);return 1;
}
#endif
