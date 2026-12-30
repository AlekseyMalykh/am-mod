#ifndef AM_UI_CONTROLS_H
#define AM_UI_CONTROLS_H
#include "resample_view.h"
#include <string.h>

/* 320x240. Hardware B and K share column boundaries. The last column
 * absorbs the two remaining pixels. Compact Arrange keeps its status row. */
#define AM_UI_PANEL 0xff11171du
#define AM_UI_FOCUS 0xff283440u
#define AM_UI_RULE 0xff36424du
#define AM_UI_ACCENT 0xffffc247u
#define AM_UI_HINT 0xff9ba5b0u
#define AM_UI_PRESSED 0xff4a3a10u
static inline int am_ui_x(unsigned i){return (int)i*106;}
static inline int am_ui_w(unsigned i){return i==2?108:106;}
/* Native screens set the ink on the graphics context before each draw.
 * Keep these adapters independent of the native graphics ABI. */
#define AM_UI_NATIVE_BUTTONS(g) do { \
 colour((g),AM_UI_PANEL); \
 for(unsigned ui_i_=0;ui_i_<3;++ui_i_)rect((g),am_ui_x(ui_i_)+2,2,am_ui_w(ui_i_)-4,26); \
 colour((g),AM_UI_RULE);rect((g),0,30,320,1);colour((g),0xffffffffu); \
} while(0)
#define AM_UI_NATIVE_ROW(g,x,y,w,h,sel,edit) do { \
 int ui_sel_=!!(sel); \
 colour((g),ui_sel_?AM_UI_FOCUS:AM_UI_PANEL);rect((g),(x),(y),(w),(h)); \
 if(ui_sel_){colour((g),AM_UI_ACCENT);rect((g),(x),(y),2,(h)); \
 if(edit)rect((g),(x),(y)+(h)-1,(w),1);} \
} while(0)
#define AM_UI_COMPACT_K(g,col,label,value,focus) do { \
 int ui_x_=am_ui_x(col),ui_w_=am_ui_w(col),ui_focus_=!!(focus); \
 colour((g),ui_focus_?AM_UI_FOCUS:AM_UI_PANEL);rect((g),ui_x_+2,212,ui_w_-4,28); \
 colour((g),ui_focus_?AM_UI_ACCENT:AM_UI_RULE);rect((g),ui_x_+2,212,ui_w_-4,1); \
 colour((g),AM_UI_HINT);text((g),(label),ui_x_+4,213,ui_w_-8,11,10); \
 colour((g),AM_UI_ACCENT);text((g),(value),ui_x_+4,225,ui_w_-8,14,12); \
} while(0)
static inline void am_ui_buttons(const struct resample_painter*p,unsigned active){
 for(unsigned i=0;i<3;i++)
  p->rect(p->user,am_ui_x(i)+2,2,am_ui_w(i)-4,26,
          active&(1u<<i)?AM_UI_PRESSED:AM_UI_PANEL);
 p->rect(p->user,0,30,320,1,AM_UI_RULE);
}
static inline void am_ui_row(const struct resample_painter*p,int x,int y,int w,int h,int selected,int editing){
 p->rect(p->user,x,y,w,h,selected?AM_UI_FOCUS:AM_UI_PANEL);
 if(selected)p->rect(p->user,x,y,2,h,AM_UI_ACCENT);
 if(selected&&editing)p->rect(p->user,x,y+h-1,w,1,AM_UI_ACCENT);
}
static inline void am_ui_knob(const struct resample_painter*p,unsigned i,const char*label,
 const char*value,unsigned badge,uint32_t bg,uint32_t edge,uint32_t caption,uint32_t ink){
 int x=am_ui_x(i),w=am_ui_w(i);
 size_t n=strlen(label);
 p->rect(p->user,x+2,198,w-4,40,bg);
 p->rect(p->user,x+2,198,w-4,1,edge);
 p->text(p->user,label,x+4,200,badge?w-22:w-8,12,n>14?9:n>11?10:12,caption,1);
 p->text(p->user,value,x+4,211,w-8,19,16,ink,1);
}
#endif
