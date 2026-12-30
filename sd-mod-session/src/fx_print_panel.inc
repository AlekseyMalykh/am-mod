/* Each print belongs to a DSP ID, independent of catalogue position.
 * All storage is read-only except the existing UI-owned blit buffer. */
#include "fx_prints.inc"
static int fx_print_index(uint32_t id){
    switch(id){
    case 0x6146446c:return 0; case 0x61464444:return 1; case 0x534d444c:return 2;
    case 0x41435663:return 3; case 0x41435662:return 4; case 0x61465346:return 5;
    case 0x61464c6d:return 6; case 0x61465075:return 7; case 0x61465472:return 8;
    case 0x61464e47:return 9; case 0x61465444:return 10;case 0x6153436c:return 11;
    case 0x6146456e:return 12;case 0x61464d43:return 13;case 0x61465073:return 14;
    case 0x6146466c:return 15;case 0x41435679:return 16;case 0x41435671:return 17;
    case FX_SIDECHAIN_ID:return 18;case FX_OWN_PITCH:return 19;case FX_OWN_REVERSE:return 20;
    case FX_OWN_TREMOLO:return 21;case FX_OWN_SWELL:return 22;case FX_OWN_RING:return 23;
    case FX_OWN_CRUSH:return 24;case FX_OWN_HS_SATURATOR:return 25;case FX_OWN_HS_BASS:return 26;
    case FX_OWN_HS_HEAT:return 27;case FX_OWN_DYNAMIC_EQ:return 28;case FX_OWN_MULTIBAND:return 29;
    case FX_OWN_DEESSER:return 30;case 0:return 31;
    default:return -1;
    }
}
static uint32_t fx_print_ink(unsigned n){
    static const uint32_t inks[]={
        0x52e5e0,0xffbd51,0xffdfae,0xffad43,0x52dfdd,0xffcc68,
        0xff9653,0xff796d,0xffdb44,0xffdf96,0xffad4d,0xff8465,
        0xffe6ae,0x6acdff,0xe4acff,0x92cbff,0xc0e76a,0xffcb6d,
        0xf0c287,0x76dce8,0xffb76b,0xff9d66,0xbeea63,0xe49dff,
        0xff9556,0xff775a,0xffc460,0xff9a5e,0x52e5e0,0xffb477,
        0xffebc0,0x8cddf6,0xb7acff};
    return 0xff000000u|inks[n];
}
static int fx_print_panel(const struct resample_painter*p,unsigned n,const char*title,unsigned pages){
    if(!am_deck_blit||!p->user||n>=sizeof fx_prints/sizeof *fx_prints)return 0;
    uint32_t ink=fx_print_ink(n);
    for(int y=0;y<94;y++){
        int v=49-y/4+(y%3==0?4:0);
        rack_box(0,y,296,1,deck_rgb(v,v+4,v+9));
    }
    rack_box(0,0,296,1,0xff666b6du);rack_box(0,92,296,2,0xff111316u);
    rack_box(3,3,88,88,0xff090b0du);rack_box(4,4,86,86,ink);
    for(int y=0;y<84;y++)for(int x=0;x<84;x++){
        unsigned a=fx_prints[n][y][x],r=a>>11,g=(a>>5)&63,b=a&31;
        deck_frame[y+5][x+5]=deck_rgb((r<<3)|(r>>2),(g<<2)|(g>>4),(b<<3)|(b>>2));
    }
    rack_box(94,4,198,86,0xff0a1015u);
    rack_box(94,4,198,17,0xff182129u);
    rack_box(94,4,3,17,ink);
    if(pages>1&&pages<=5){
        for(unsigned i=0;i<pages;i++)rack_box(288-5*(pages-i),10,3,6,i==fxv_page?ink:0xff506068u);
    }else rack_box(276,11,10,2,ink);
    if(!fxv_blit_frame(p))return 0;
    text(p,title,FXV_X+102,FXV_Y+4,161,17,13,ink,0);
    return 1;
}
/* Project both traces and their labels into the instrument display. Retain
 * one-pixel transients, and clip at the bezel before calling native Graphics. */
struct fx_screen {const struct resample_painter*host;int height;};
static int fx_screen_fit(struct fx_screen*d,int*x,int*y,int*w,int*h){
    int l=*x-FXV_X,t=*y-FXV_Y,r=l+*w,b=t+*h;
    if(r<=0||b<=0||l>=296||t>=d->height)return 0;
    l=l<0?0:l*192/296;t=t<0?0:t*65/d->height;
    r=r>296?192:r*192/296;b=b>d->height?65:b*65/d->height;
    *x=FXV_X+97+l;*y=FXV_Y+23+t;*w=r>l?r-l:1;*h=b>t?b-t:1;
    return 1;
}
static void fx_screen_rect(void*u,int x,int y,int w,int h,uint32_t c){
    struct fx_screen*d=u;
    if(!fx_screen_fit(d,&x,&y,&w,&h))return;
    if(c==PANEL||c==WELL)c=0xff0a1015u;
    rect(d->host,x,y,w,h,c);
}
static void fx_screen_text(void*u,const char*s,int x,int y,int w,int h,unsigned z,uint32_t c,int centre){
    struct fx_screen*d=u;
    if(!fx_screen_fit(d,&x,&y,&w,&h))return;
    if(h<9){y-=y>98?1:0;h=9;}
    if(y+h>165)y=165-h;
    text(d->host,s,x,y,w,h,z>10?10:z<9?8:9,c,centre);
}
static void fx_print_eq(const struct mixer_view_state*s,const struct resample_painter*p,const struct fx_eq_config*eq){
    if(!s->fx_illustrated||!plugin_graphics_on()){eq_plot(s,p,eq);return;}
    const struct mixer_channel*ch=mixer_view_selected(s);
    fxv_idle=eq->bypass||ch->fx_bypass||(s->fx_slot<ch->fx.count&&ch->fx.stage[s->fx_slot].bypass);
    struct resample_painter dim={(void*)p,fxv_dim_rect,fxv_dim_text};
    struct fx_screen display={fxv_idle?&dim:p,114};
    struct resample_painter plot={&display,fx_screen_rect,fx_screen_text};
    int painted=fx_print_panel(display.host,31,"Frequency response",1);
    eq_plot(s,painted?&plot:p,eq);
    fxv_idle=0;
}
