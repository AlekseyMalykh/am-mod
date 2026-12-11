/* Guitar pedal pictures (Illustrated view). Textual include for fx_visual.inc.
 * Collective look, invented names: painted enclosure, side jacks, skirted knobs with
 * a 0-10 tick ring, chrome-ringed LED; compact pedals get a rubber treadle, small
 * die-cast ones a metal stomp switch. Knobs follow the first parameters. */
#include "fx_guitar.h"
/* compact: 1 = rubber treadle, 0 = die-cast with stomp switch; cap: 0 black, 1 silver, 2 cream. */
struct fxv_pedal_style {uint32_t id,color,ink,tick;unsigned knobs;int compact,w,cap,metal;const char*family;};
static const struct fxv_pedal_style fxv_pedals[]={
 {FX_OWN_GTR_HUSH,   0xff3a4a57u,0xffe8eef2u,0xff8fa0acu,3,1,150,0,0,"NOISE GATE"},
 {FX_OWN_GTR_SQUEEZE,0xff2b78a6u,0xfff2f2f2u,0xff9cc6dfu,4,1,150,0,0,"COMPRESSOR"},
 {FX_OWN_GTR_LIFT,   0xffe6e0d2u,0xff1f1f1fu,0xff6f6a60u,3,0,150,0,0,"CLEAN BOOST"},
 {FX_OWN_GTR_COPPER, 0xffb56a35u,0xff1b120cu,0xff5a3518u,3,0,150,2,1,"OVERDRIVE"},
 {FX_OWN_GTR_GRAVEL, 0xff2b2b2bu,0xffff8a3du,0xffb86a33u,3,1,150,0,0,"DISTORTION"},
 {FX_OWN_GTR_WOOL,   0xff7d2f7du,0xfff2f2f2u,0xffc79ac7u,4,0,184,1,0,"FUZZ"},
 {FX_OWN_GTR_TIDE,   0xff54aebdu,0xff092b36u,0xff276477u,3,1,150,2,0,"STEREO CHORUS"},
 {FX_OWN_GTR_ORBIT,  0xffd58b39u,0xff301b11u,0xff8a4b20u,3,0,150,0,0,"SIX STAGE PHASER"},
 {FX_OWN_GTR_ECHO,   0xff527b4au,0xfff1efcfu,0xffbbd0a6u,3,0,150,2,0,"DAMPED ECHO"},
 {FX_OWN_GTR_COIL,   0xffd2c1a0u,0xff34291fu,0xff80725fu,3,0,150,0,1,"SPRING REVERB"},
};
static const uint32_t fxv_caps[3][5]={ /* rim, skirt, cap, highlight, pointer */
 {0xff3c3c3cu,0xff161616u,0xff2c2c2cu,0xff5c5c5cu,0xfff2f2f2u},
 {0xffd0d0d0u,0xff8e8e8eu,0xffd8d8d8u,0xffffffffu,0xff151515u},
 {0xffe0d4b0u,0xffb8a77cu,0xffefe4c6u,0xfffffaf0u,0xff2a1f10u}};
static uint32_t fxv_shade(uint32_t c,float f){
 uint32_t out=0xff000000u;
 for(int sh=16;sh>=0;sh-=8){float v=(float)(c>>sh&255);v=f>0?v+(255-v)*f:v*(1+f);
  out|=(uint32_t)lroundf(fmaxf(0,fminf(255,v)))<<sh;}
 return out;
}
static uint32_t fxv_mix(uint32_t a,uint32_t b,float t){
 uint32_t out=0xff000000u;
 for(int sh=16;sh>=0;sh-=8){float v=(float)(a>>sh&255)*(1-t)+(float)(b>>sh&255)*t;out|=(uint32_t)lroundf(v)<<sh;}
 return out;
}
static void fxv_pedal_knob(const struct resample_painter*p,int cx,int cy,float v,uint32_t tick,const uint32_t*cap)
{
 for(int k=0;k<=10;++k){double a=(-135.0+27.0*k)*3.14159265/180.0;
  rect(p,cx+(int)lround(sin(a)*14)-1,cy-(int)lround(cos(a)*14)-1,2,2,tick);}
 fxv_disc(p,cx+1,cy+2,11,0xff080808u);fxv_disc(p,cx,cy,11,cap[0]);fxv_disc(p,cx,cy,10,cap[1]);
 fxv_disc(p,cx,cy,8,cap[2]);rect(p,cx-4,cy-6,5,1,cap[3]);
 double a=(-135.0+270.0*fmax(0.0,fmin(1.0,(double)v)))*3.14159265/180.0;
 fxv_line(p,cx+sin(a)*2,cy-cos(a)*2,cx+sin(a)*9,cy-cos(a)*9,2,cap[4]);
}
static void fxv_guitar(const struct resample_painter*p,const struct fx_catalog_entry*e,const struct fx_stage*stage,const struct mixer_fx_monitor*m)
{
 const struct fxv_pedal_style*st=fxv_pedals;
 for(unsigned i=0;i<sizeof fxv_pedals/sizeof fxv_pedals[0];++i)if(fxv_pedals[i].id==e->id)st=fxv_pedals+i;
 const int w=st->w,h=86,x=FXV_X+(FXV_W-w)/2,y=FXV_Y+5;
 rect(p,FXV_X,FXV_Y,FXV_W,FXV_H,0xff0c1014u);
 /* Jacks (OUT left, IN right) and the DC socket on top. */
 rect(p,x-6,y+22,6,13,0xffb9b9b9u);rect(p,x-6,y+22,6,2,0xffe9e9e9u);
 rect(p,x+w,y+22,6,13,0xffb9b9b9u);rect(p,x+w,y+22,6,2,0xffe9e9e9u);
 text(p,"OUT",x-24,y+24,17,9,7,0xff707070u,0);text(p,"IN",x+w+8,y+24,14,9,7,0xff707070u,0);
 rect(p,x+w/2-8,y-4,16,4,0xff1b1b1bu);rect(p,x+w/2-8,y-4,16,1,0xff444444u);
 /* Enclosure: painted gradient, rounded corners, highlight and shadow. */
 static const int corner[4]={3,2,1,1};
 rect(p,x+2,y+h,w-2,2,0xff050505u);
 for(int r=0;r<h;++r){
  float t=(float)r/(float)(h-1);
  uint32_t c=t<.45f?fxv_mix(fxv_shade(st->color,.18f),st->color,t/.45f):fxv_mix(st->color,fxv_shade(st->color,-.22f),(t-.45f)/.55f);
  int in=r<4?corner[r]:r>=h-4?corner[h-1-r]:0;
  if(st->metal)c=fxv_shade(c,(r/3)%2?.06f:-.04f); /* brushed metal */
  rect(p,x+in,y+r,w-2*in,1,r==1?fxv_shade(st->color,.4f):c);
 }
 /* Knobs on the first parameters, labels under them. */
 for(unsigned k=0;k<st->knobs;++k){
  int cx=x+w/2+(int)lroundf(((float)k-(st->knobs-1)*.5f)*(st->knobs>3?(w>160?40.f:33.f):38.f)),cy=y+17;
  int index=fx_catalog_parameter_index(e,k);
  fxv_pedal_knob(p,cx,cy,index>=0?fxv_p(stage,(unsigned)index):0,st->tick,fxv_caps[st->cap]);
  char label[16];const char*src=index>=0?fx_catalog_parameter_label(e,(unsigned)index):"";
  size_t n=0;for(;src[n]&&n<sizeof label-1;++n)label[n]=(char)(src[n]>='a'&&src[n]<='z'?src[n]-32:src[n]);label[n]=0;if(n>7)label[6]=0; /* THRESHOLD -> THRESH: fits between knobs */
  text(p,label,cx-18,cy+15,36,8,7,st->ink,1);
 }
 /* LED in a chrome ring: Hush lights while the gate is open, the others while active. */
 int lit=!fxv_idle&&(e->id!=FX_OWN_GTR_HUSH||!m||m->gain_reduction_db<3.f);
 fxv_disc(p,x+12,y+45,5,0xffc8c8c8u);fxv_disc(p,x+12,y+45,4,0xff6e6e6eu);
 fxv_disc(p,x+12,y+45,3,lit?0xffff3a26u:0xff4a1612u);if(lit)rect(p,x+11,y+44,1,1,0xffffc0b0u);
 text(p,e->name,x,y+38,w,14,12,st->ink,1);
 text(p,st->family,x,y+52,w,8,7,st->ink,1);
 if(st->compact){
  int ty=y+h-24;rect(p,x+1,ty,w-2,2,fxv_shade(st->color,-.45f));
  for(int r=ty+2;r<y+h-1;++r)rect(p,x+2,r,w-4,1,(r-ty)%3==0?0xff1a1a1au:0xff262626u);
 }else{
  for(int k=0;k<4;++k)fxv_screw(p,x+(k&1?w-6:5),y+(k&2?h-6:6),0xffb7bdc3u);
  int sx=x+w/2,sy=y+h-14;fxv_disc(p,sx,sy+1,10,0xff101010u);fxv_disc(p,sx,sy,10,0xff7a7a7au);
  fxv_disc(p,sx,sy,7,0xffc4c4c4u);fxv_disc(p,sx-1,sy-1,4,0xffeeeeeeu);
 }
 /* Right column: what the pedal is doing to the signal. */
 int bx=FXV_X+FXV_W-34,by=FXV_Y+16,bh=FXV_H-30;
 rect(p,bx,by,10,bh,WELL);
 if(e->id!=FX_OWN_GTR_HUSH&&e->id!=FX_OWN_GTR_SQUEEZE){
  float peak=!fxv_idle&&m?m->output_peak:0;int hi=fxv_level_h(peak,bh);
  if(hi)rect(p,bx+1,by+bh-hi,8,hi,AMBER);
  text(p,"OUT",bx-8,by-11,26,9,7,GREY,1);
 }else{
  float gr=!fxv_idle&&m?fminf(fmaxf(m->gain_reduction_db,0.f),e->id==FX_OWN_GTR_HUSH?80.f:24.f):0;
  int hg=(int)lroundf((float)bh*gr/(e->id==FX_OWN_GTR_HUSH?80.f:24.f));
  if(hg)rect(p,bx+1,by,8,hg,0xffff6a3cu);
  text(p,"GR",bx-8,by-11,26,9,7,GREY,1);
  char buf[12];snprintf(buf,sizeof buf,"-%.0f",gr);text(p,buf,bx-8,by+bh+2,26,9,7,0xffff9a7cu,1);
 }
}
