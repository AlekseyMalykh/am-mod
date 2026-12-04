#ifndef AM_UI_CHOICE_ARROWS_H
#define AM_UI_CHOICE_ARROWS_H
#include "resample_view.h"
/* Finite choices: value must use the same ordinal and bounds as the encoder. */
static inline unsigned ui_choice_directions(int value,int first,int last){
 return (value>first?1u:0u)|(value<last?2u:0u);
}
static inline void ui_choice_arrows(const struct resample_painter*p,int x,int y,int w,int h,unsigned directions,uint32_t colour){
 if(!p||!p->rect||w<20||h<9)return;
 for(int i=0;i<4;++i){
  if(directions&1u)p->rect(p->user,x+3+i,y+h/2-i,1,i*2+1,colour);
  if(directions&2u)p->rect(p->user,x+w-4-i,y+h/2-i,1,i*2+1,colour);
 }
}
#endif
