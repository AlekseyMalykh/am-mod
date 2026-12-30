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
 /* Fixed 27 degree graduations, rounded to the original 14 px radius. */
 static const signed char marks[11][2]={{-10,10},{-13,4},{-14,-2},{-11,-8},{-6,-12},{0,-14},{6,-12},{11,-8},{14,-2},{13,4},{10,10}};
 for(int k=0;k<=10;++k){
  rect(p,cx+marks[k][0]-1,cy+marks[k][1]-1,2,2,tick);}
 fxv_disc(p,cx+1,cy+2,11,0xff080808u);fxv_disc(p,cx,cy,11,cap[0]);fxv_disc(p,cx,cy,10,cap[1]);
 fxv_disc(p,cx,cy,8,cap[2]);rect(p,cx-4,cy-6,5,1,cap[3]);
 double a=(-135.0+270.0*fmax(0.0,fmin(1.0,(double)v)))*3.14159265/180.0;
 fxv_line(p,cx+sin(a)*2,cy-cos(a)*2,cx+sin(a)*9,cy-cos(a)*9,2,cap[4]);
}
/* Small diagrams identify the pedal even when its name is unfamiliar.
 * These are static symbols, separate from the measured meter on the right. */
struct pedal_guide {const char*type,*hint; signed char y[11];};
static const struct pedal_guide pedal_guides[]={
 {"Gate","Noise gate   /   Mutes noise between notes",{0,0,0,0,0,4,8,12,16,20,24}},
 {"Compressor","Compressor   /   Tames loud peaks",{0,4,8,12,16,18,19,20,21,22,23}},
 {"Boost","Boost   /   Raises the level before an amp",{0,3,6,9,12,15,18,21,24,24,24}},
 {"Overdrive","Overdrive   /   Adds soft grit to notes",{12,19,22,22,19,12,5,2,2,5,12}},
 {"Distortion","Distortion   /   Hard clipping and sustain",{12,23,23,23,23,12,1,1,1,1,12}},
 {"Fuzz","Fuzz   /   Thick, buzzy distortion",{12,24,21,24,22,4,0,3,1,4,12}},
 {"Chorus","Chorus   /   Widens and doubles the sound",{12,18,22,22,18,12,6,2,2,6,12}},
 {"Phaser","Phaser   /   Sweeps notches through the tone",{21,19,4,19,21,19,4,19,21,19,4}},
 {"Delay","Delay   /   Adds fading repeats",{24,0,0,16,0,0,10,0,0,5,0}},
 {"Reverb","Spring reverb   /   Adds a ringing tail",{24,10,20,8,15,6,10,4,6,2,3}}
};
static const struct pedal_guide*pedal_guide_for(uint32_t id){
 return fx_guitar_is(id)?&pedal_guides[id-FX_OWN_GTR_HUSH]:NULL;
}
static void pedal_symbol(const struct resample_painter*p,uint32_t id){
 const struct pedal_guide*g=pedal_guide_for(id);
 if(!g)return;
 const int x=18,y=154;
 rect(p,x,y,42,1,0xff3d505fu);
 for(int i=0;i<11;++i){
  if(id==FX_OWN_GTR_ECHO||id==FX_OWN_GTR_COIL){
   if(g->y[i])rect(p,x+i*4,y-g->y[i],2,g->y[i],AMBER);
  }else if(i){
   if(id==FX_OWN_GTR_TIDE)fxv_line(p,x+4*i-4,y-g->y[i-1]+5,x+4*i,y-g->y[i]+5,1,BLUE);
   fxv_line(p,x+4*i-4,y-g->y[i-1],x+4*i,y-g->y[i],2,AMBER);
  }
 }
}
static void fxv_guitar(const struct resample_painter*p,const struct fx_catalog_entry*e,const struct fx_stage*stage,const struct mixer_fx_monitor*m)
{
 const struct fxv_pedal_style*st=fxv_pedals;
 for(unsigned i=0;i<sizeof fxv_pedals/sizeof fxv_pedals[0];++i)if(fxv_pedals[i].id==e->id)st=fxv_pedals+i;
 const int w=st->w,h=86,x=FXV_X+(FXV_W-w)/2,y=FXV_Y+5;
 rect(p,FXV_X,FXV_Y,FXV_W,FXV_H,0xff0c1014u);
 pedal_symbol(p,e->id);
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

#include "fx_pedal_print.inc"
static int fxv_blit_frame(const struct resample_painter*);
static unsigned pedal_shift;
static uint32_t plate[DECK_H][DECK_W];
static unsigned cached_id;
static int pedal_printed_face(const struct resample_painter*p,const struct fx_catalog_entry*e,
                              const struct fx_stage*stage,const struct mixer_fx_monitor*m)
{
 if(!am_deck_blit||!p->user||!e||!fx_guitar_is(e->id))return 0;
 unsigned k=e->id-FX_OWN_GTR_HUSH;
 const struct fxv_pedal_style*style=&fxv_pedals[k];
 static const uint32_t enamel[]={0xff211d46,0xff122e62,0xffffeabe,0xff571c18,0xff281c22,
    0xff661448,0xff075754,0xffffb61c,0xff103d32,0xff063d49};
 static const uint32_t trim[]={0xffffcd64,0xff62efd8,0xff844612,0xffffa451,0xffff6544,
    0xffffb5d3,0xff93f0e2,0xff64341b,0xfff6d88c,0xffffcf62};
 uint32_t accent=trim[k],ink=k==2||k==7?0xff24170du:0xfffff1d8u;
 /* Keep only one painted enclosure. Bypass dims the working copy. */

 if(cached_id!=e->id){
  rack_box(0,0,296,94,0xff101318u);
  for(int j=0;j<2;++j){
   int x=j?272:0;
   rack_box(x,33,12,23,0xff25252au);
   for(int y=34;y<55;++y)rack_box(x,y,12,1,fxv_shade(0xff939393u,.75f-abs(y-41)*.12f));
  }
  for(int y=1;y<93;++y){
   int r=y<5?5-y:y>88?y-88:0;
   uint32_t base=fxv_shade(enamel[k],y==1?.46f:y>89?-.48f:.13f-y*.0033f);
   rack_box(9+r,y,264-2*r,1,base);
  }
  rack_box(12,4,70,86,accent);
  for(int y=0;y<84;++y)memcpy(&deck_frame[y+5][13],pedal_print[k][y],sizeof pedal_print[k][y]);
  for(int j=0;j<4;++j)deck_metal(j&1?267:88,j&2?85:8,3);
  deck_line(95,54,258,54,accent);
  deck_line(95,56,258,56,fxv_shade(enamel[k],-.38f));
  for(int j=0;j<3;++j){
   int x=114+j*57;
   for(int i=0;i<11;++i){
    double t=2.35+.472*i;
    rack_box(x+(int)lround(cos(t)*19)-1,24+(int)lround(sin(t)*19)-1,2,2,accent);
   }
  }
  rack_disc(230,74,16,0xff19191au);deck_metal(229,72,16);
  rack_disc(229,72,12,0xff1a1718u);deck_metal(229,72,11);
  rack_disc(229,72,6,0xffc7c5bdu);rack_disc(227,70,3,0xfff9f8efu);
  deck_metal(255,71,6);
  memcpy(plate,deck_frame,sizeof plate);cached_id=e->id;
 }
 memcpy(deck_frame,plate,sizeof plate);
 int idx[3];
 for(int j=0;j<3;++j){
  idx[j]=fx_catalog_parameter_index(e,j+(pedal_shift?3:0));
  rack_knob(114+j*57,24,14,idx[j]>=0?fxv_p(stage,(unsigned)idx[j]):0);
 }
 int lit=!fxv_idle&&(e->id!=FX_OWN_GTR_HUSH||!m||m->gain_reduction_db<3);
 rack_disc(255,71,4,lit?0xffff472cu:0xff351910u);
 if(lit)rack_disc(254,70,2,0xffffd6a5u);
 int gr=k<2;
 float v=m&&!fxv_idle?(gr?m->gain_reduction_db/(k?24.f:80.f):fxv_history_level(m->output_peak)):0;
 for(int j=0;j<14;++j)rack_box(285,82-5*j,8,3,v*14>j?(j>11?0xffff5b42u:j>8?0xffffc45du:0xff65e9b5u):0xff303840u);
 if(!fxv_blit_frame(p))return 0;
 for(int j=0;j<3;++j)if(idx[j]>=0)
  text(p,fx_catalog_parameter_label(e,(unsigned)idx[j]),FXV_X+87+j*57,FXV_Y+41,54,12,10,ink,1);
 text(p,e->name,FXV_X+94,FXV_Y+57,116,18,16,ink,1);
 text(p,style->family,FXV_X+94,FXV_Y+75,116,12,10,accent,1);
 text(p,gr?"GR":"OUT",FXV_X+275,FXV_Y+2,21,10,7,GREY,1);
 return 1;
}

/* Cabinet and fabric are regenerated only when voice or cabinet changes.
 * Reuse the printed pedal cache: just one insert is visible at a time. */
static int amp_face(const struct resample_painter*p,const struct fx_stage*st,const struct mixer_fx_monitor*m){
 if(!am_deck_blit||!p->user)return 0;
 unsigned v=fx_amp_model_index(st),cab=(unsigned)lroundf(10*fxv_p(st,9)),key=1+16*v+cab;
 static const struct {uint32_t body,panel,grille,trim;const char*tag;} skin[]={
  {0xff43281a,0xff291c15,0xff735536,0xffffda8b,"ORIGINAL"},
  {0xff14212c,0xff131a22,0xffa4adb3,0xffc7efff,"CLEAN"},
  {0xff4b291a,0xff341413,0xff57332a,0xffffcf76,"CHIME"},
  {0xff17181b,0xffbb914a,0xff404039,0xffffd675,"CRUNCH"},
  {0xff16161a,0xff383a41,0xff23242a,0xffff7463,"MODERN"},
  {0xff142635,0xff0f1721,0xff3d5060,0xff94d9ff,"BASS"},
  {0xff956334,0xff392117,0xffa47742,0xffffdda1,"BASS"},
  {0xff1a2028,0xff273340,0xff293a43,0xff6ce8cd,"BASS"}
 };
 uint32_t gold=skin[v].trim;
 if(cached_id!=key){
  rack_box(0,0,296,94,0xff0c0e11u);
  for(int y=1;y<91;++y)for(int x=5;x<291;++x){
   int edge=x<10?10-x:x>285?x-285:0;
   if(y<edge||y>91-edge)continue;
   float grain=((x*43+y*19+x*y*3)%17-8)*.009f;
   if(v==6)grain+=(x+y*2)%6<2?.11f:-.04f;
   deck_frame[y][x]=fxv_shade(skin[v].body,grain+(y==2?.4f:y>87?-.35f:0.f));
  }
  rack_box(13,5,270,81,gold);rack_box(14,6,268,79,0xff101010u);
  for(int y=7;y<37;++y)rack_box(15,y,266,1,fxv_shade(skin[v].panel,.11f-(y-7)*.008f));
  int speakers=cab==0?0:cab==6||cab==7||cab==9?4:cab==1||cab==4||cab==5?2:1;
  for(int y=0;y<45;++y)for(int x=0;x<266;++x){
   float tone=0;
   int ax=abs(x-133),ay=abs(y-22);
   int dx=speakers==1?ax:abs(ax-79),dy=speakers==4?abs(ay-11):ay;
   int rr=dx*dx+dy*dy,r=speakers==4?11:21;
   if(speakers&&rr<r*r)tone=rr<(r-2)*(r-2)?(rr<r*r/9?-.65f:-.38f):-.72f;
   if(v==2){
    if((x+y*2)%20<2||(x+90-y*2)%20<2)tone+=.32f;
    else if((x+y*2)%10==0)tone+=.12f;
   }else if(v==4||v==7){
    tone+=((x+(y/3%2)*2)%5<3&&y%3!=0)?-.5f:.16f;
   }else{
    tone+=((x+y%2)%4==0?.14f:0)+(y%3==0?-.2f:0);
    if(v==6&&x%8==0)tone+=.14f;
   }
   deck_frame[y+39][x+15]=fxv_shade(skin[v].grille,fmaxf(-.92f,tone));
  }
  for(int j=0;j<4;++j)deck_metal(j&1?286:9,j&2?83:9,3);
  for(int j=0;j<2;++j)rack_box(j?249:21,91,26,3,0xff313336);
  for(int j=0;j<5;++j){
   int x=74+j*41;
   for(int a=0;a<9;++a){
    double t=2.35+.59*a;
    rack_box(x+(int)lround(12*cos(t)),18+(int)lround(12*sin(t)),1,2,v==3?0xff322514u:gold);
   }
  }
  deck_metal(32,18,8);rack_disc(32,18,5,0xff0d1013u);
  rack_box(106,50,84,23,gold);rack_box(107,51,82,21,0xff121617u);
  for(int j=0;j<3;++j)for(int side=0;side<2;++side){
   int len=20-5*j;
   rack_box(side?193:103-len,57+4*j,len,1,gold);
  }
  memcpy(plate,deck_frame,sizeof plate);cached_id=key;
 }
 memcpy(deck_frame,plate,sizeof plate);
 static const int param[]={0,4,5,7,8};
 static const char*label[]={"DRIVE","BASS","MID","TREB","OUT"};
 for(int j=0;j<5;++j)rack_knob(74+41*j,18,8,fxv_p(st,param[j]));
 deck_metal(264,18,6);rack_disc(264,18,4,fxv_idle?0xff422b22u:m&&m->output_peak>.01f?0xffffe495u:0xffe25129u);
 if(!fxv_blit_frame(p))return 0;
 for(int j=0;j<5;++j)text(p,label[j],FXV_X+55+j*41,FXV_Y+27,38,10,8,v==3?0xff21150du:0xffffefd8u,1);
 text(p,skin[v].tag,FXV_X+15,FXV_Y+27,38,10,7,v==3?0xff21150du:gold,1);
 text(p,fx_amp_model_name(v),FXV_X+107,FXV_Y+51,82,21,13,gold,1);
 return 1;
}
