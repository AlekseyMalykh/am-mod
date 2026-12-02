#ifndef AM_NATIVE_METER_H
#define AM_NATIVE_METER_H
#include <stdint.h>
#include <string.h>
struct am_meter_bbt {int bar,beat,tick;};
typedef struct am_meter_bbt (*am_meter_position)(void*,int64_t);
/* Ask the pinned native signature map, including a change at the next bar.
 * No tree layout/denominator encoding is guessed. All searches are bounded. */
static inline int am_meter_read(void*map,am_meter_position position,int64_t tick,unsigned*beats,unsigned*unit){
 if(!map||!position||tick<0||!beats||!unit)return 0;
 struct am_meter_bbt p=position(map,tick);if(p.bar<0||p.beat<0)return 0;
 int64_t lo=0,hi=tick;
 while(lo<hi){int64_t mid=lo+(hi-lo)/2;if(position(map,mid).bar<p.bar)lo=mid+1;else hi=mid;}
 int64_t start=lo;lo=tick+1;hi=tick+INT64_C(122880);
 if(position(map,hi).bar<=p.bar)return 0;
 while(lo<hi){int64_t mid=lo+(hi-lo)/2;if(position(map,mid).bar<=p.bar)lo=mid+1;else hi=mid;}
 int64_t end=lo;lo=start+1;hi=end;
 while(lo<hi){int64_t mid=lo+(hi-lo)/2;struct am_meter_bbt q=position(map,mid);if(q.bar==p.bar&&q.beat==0)lo=mid+1;else hi=mid;}
 int64_t length=lo-start,span=end-start;
 if(length<1||length>3840||span%length||span/length<1||span/length>32)return 0;
 *beats=(unsigned)(span/length);*unit=(unsigned)length;return 1;
}
static inline int am_native_meter(uintptr_t image,void*seq,int64_t tick,unsigned*beats,unsigned*unit){
 if(!image||!seq)return 0;
 void*map=((void*(*)(void*))(image+0x29becf0))((char*)seq+0xe0);if(!map)return 0;
 void*first;memcpy(&first,(char*)map+0x30,sizeof first);if(!first||first==(char*)map+0x30)return 0;
 return am_meter_read(map,(am_meter_position)(image+0x29bf230),tick,beats,unit);
}
#endif
