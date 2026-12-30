#ifndef AM_REPEAT_TOOLBAR_H
#define AM_REPEAT_TOOLBAR_H
#include "ui_controls.h"
#ifdef __cplusplus
extern "C" {
#endif
extern int music_ui_repeat_held(void) __attribute__((weak));
extern unsigned music_ui_repeat_ticks(void) __attribute__((weak));
extern int music_ui_repeat_pick(unsigned) __attribute__((weak));
#ifdef __cplusplus
}
#endif
static inline int am_repeat_button_column(unsigned code){
 return code>=0x0c&&code<=0x0e?(int)(code-0x0c):code>=0x6b&&code<=0x6d?(int)(code-0x6b):-1;
}
static inline int am_repeat_toolbar_visible(void){return music_ui_repeat_held&&music_ui_repeat_held();}
static inline unsigned am_repeat_toolbar_choice(unsigned button,unsigned shift){
 static const unsigned choices[2][3]={{1,3,5},{2,4,6}};return choices[shift!=0][button%3];
}
static inline void am_repeat_toolbar_pick(unsigned button,unsigned shift){if(music_ui_repeat_pick)music_ui_repeat_pick(am_repeat_toolbar_choice(button,shift));}
/* Draw only inside the host header: quick overlay 31, record 32, native 38. */
static inline void am_repeat_toolbar_draw(const struct resample_painter*p,unsigned shift,unsigned height,unsigned rate){
 static const unsigned ticks[]={960,480,320,240,160,120,80};
 static const char*const names[]={"1/4","1/8","1/8T","1/16","1/16T","1/32","1/32T"};
 if(!p||!p->rect||!p->text||height<30||height>38)return;

 p->rect(p->user,0,0,320,(int)height,0xffffc247u);
 for(unsigned k=0;k<3;++k){unsigned i=am_repeat_toolbar_choice(k,shift);int x=am_ui_x(k),w=am_ui_w(k);
  p->text(p->user,names[i],x+3,3,w-6,24,16,0xff000000u,1);
  if(rate==ticks[i])p->rect(p->user,x+10,(int)height-3,w-20,3,0xff000000u);
 }
 p->rect(p->user,am_ui_x(1),0,1,(int)height,0xff805800u);p->rect(p->user,am_ui_x(2),0,1,(int)height,0xff805800u);
}
static inline void am_repeat_toolbar_paint_height(const struct resample_painter*p,unsigned shift,unsigned height){
 if(am_repeat_toolbar_visible())am_repeat_toolbar_draw(p,shift,height,music_ui_repeat_ticks?music_ui_repeat_ticks():240);
}
static inline void am_repeat_toolbar_paint(const struct resample_painter*p,unsigned shift){am_repeat_toolbar_paint_height(p,shift,32);}
#endif
