#define main unused_fx_main
#include "check_fx_native.c"
#undef main
#include "src/music_lighting.h"
#include <pthread.h>
#include "src/resample_view.h"
#include "src/music_settings.h"
#include "src/pad_palette.h"
static unsigned panel_shift,panel_labels,panel_rects;
int music_ui_shift_active(void){return (int)panel_shift;}
int note_native_current(char*name,size_t size){return snprintf(name,size,"Panel Sample")>0;}
int note_native_tick(void){struct music_sample v;music_get_sample("Panel Sample",&v);music_publish(&v,0);return 1;}
extern void rear_ui_pad_keys_paint(const struct resample_painter*,unsigned);
extern int rear_ui_pad_keys_control(unsigned,unsigned,unsigned);
static void panel_rect(void*u,int x,int y,int w,int h,uint32_t c){(void)u;(void)c;assert(x>=0&&y>=198&&w>0&&h>0&&x+w<=320&&y+h<=240);++panel_rects;}
static void panel_text(void*u,const char*t,int x,int y,int w,int h,unsigned size,uint32_t c,int centre){(void)u;(void)x;(void)y;(void)w;(void)h;(void)size;(void)c;(void)centre;
 if(!strcmp(t,"Transpose"))panel_labels|=1;
 if(!strcmp(t,"Key"))panel_labels|=2;
 if(!strcmp(t,"Scale"))panel_labels|=4;
 if(!strcmp(t,"Layout"))panel_labels|=8;
 if(!strcmp(t,"Degrees"))panel_labels|=16;}
static void check_sample_panel(void){
 assert(music_set_sample("Panel Sample",MUSIC_ROOT,0)&&music_set_sample("Panel Sample",MUSIC_MODE,MUSIC_DEGREES)&&music_set_sample("Panel Sample",MUSIC_TRANSPOSE,2));
 struct music_sample other,before;music_get_sample("Other Sample",&before);struct resample_painter p={NULL,panel_rect,panel_text};
 panel_shift=0;panel_labels=panel_rects=0;rear_ui_pad_keys_paint(&p,1);assert(panel_labels==7&&panel_rects==3);
 panel_shift=1;panel_labels=panel_rects=0;rear_ui_pad_keys_paint(&p,0);assert(panel_labels==24&&panel_rects==3);
 assert(rear_ui_pad_keys_control(0x10,80,1));struct music_sample v;music_get_sample("Panel Sample",&v);assert(v.mode==music_mode_from_ui_index(80*MUSIC_LAYOUT_CHOICES/128));
 assert(rear_ui_pad_keys_control(0x10,127,0)&&rear_ui_pad_keys_control(0x11,0,0)&&rear_ui_pad_keys_control(0x12,127,0));
 music_get_sample("Panel Sample",&v);assert(v.transpose==24&&v.tonic==-1&&v.scale==7);
 music_get_sample("Other Sample",&other);assert(!memcmp(&other,&before,sizeof other));panel_shift=0;
 puts("PASS actual Sample layout panel after Levels: compact/open render, Transpose/Key/Scale, Shift Layout with saved Degrees, real controls edit only selected Sample");
}
static void property(void*p){
 memset(p,0,0x58);*(void**)((char*)p+8)=(char*)p+8;*(void**)((char*)p+16)=(char*)p+8;
 assert(!pthread_mutex_init((pthread_mutex_t*)((char*)p+0x20),NULL));
}
int main(int argc,char**argv){
 assert(argc==2);load(argv[1]);music_lighting_init(base);
 _Alignas(8) unsigned char props[0x300]={0},layer[0x100]={0};
 property(props+0x38);property(props+0x1d8);property(props+0x2a8);
 *(uintptr_t*)layer=base+0x6e10a60;*(void**)(layer+0xe8)=props;
 *(int*)(props+0x228)=-1;
 assert(!music_lighting_levels_tune_toggle());music_lighting_created(layer);
 unsigned on,mode,origin;assert(music_lighting_levels_tune_toggle());
 assert(music_lighting_levels_state(&on,&mode,&origin)&&on&&mode==1&&origin==3);
 /* Execute actual native Tune processor against these real property values. */
 _Alignas(8) unsigned char event[64]={0};
 ((void(*)(void*,int,void*))(base+0x21472f0))(props,7,event);
 assert(((int(*)(void*,int,int))(base+0x27e4230))(event+0x14,0,0)==4);
 assert(music_lighting_levels_tune_toggle());assert(music_lighting_levels_state(&on,&mode,&origin)&&!on);
 assert(music_lighting_levels_tune_toggle());assert(music_lighting_levels_state(&on,&mode,&origin)&&on);
 assert(music_lighting_chop_toggle());assert(music_lighting_levels_state(&on,&mode,&origin)&&on&&mode==8);
 for(unsigned k=0;k<128;++k){memset(event,0,sizeof event);((void(*)(void*,int,void*))(base+0x21472f0))(props,(int)k,event);
  assert(((int(*)(void*,int,int))(base+0x27e4230))(event+0x14,15,0)==(int)k+1);}
 assert(music_lighting_chop_toggle());assert(music_lighting_levels_state(&on,&mode,&origin)&&!on);
 assert(music_lighting_levels_tune_toggle());check_sample_panel();
 /* Actual palette mapper after toggles: no reliance on cached native RGB. */
 uint64_t palette[16];
 const int layouts[]={MUSIC_PIANO,MUSIC_SCALE,MUSIC_DEGREES};
 for(unsigned k=0;k<3;++k){assert(music_set_sample("Panel Sample",MUSIC_MODE,layouts[k]));note_native_tick();
  assert(music_lighting_sample_palette(37,7,0,palette)==1);
  for(unsigned i=0;i<16;++i){int replace=0;uint64_t expected=music_pad_light(music_published(),i,3,&replace);assert(replace&&palette[i]==expected);}
 }
 assert(music_set_sample("Panel Sample",MUSIC_MODE,MUSIC_MONO));note_native_tick();assert(music_lighting_sample_palette(37,0,0,palette)==1);
 for(unsigned i=0;i<16;++i){uint32_t expected=((uint32_t(*)(uint32_t,float))(base+0x1a4c9d0))(0xa000ffu,(float)i/16.f);assert(palette[i]==pad_light(expected,1.f));}
 assert(music_lighting_chop_toggle()&&music_set_pad_colour(37,4));
 for(unsigned bank=0;bank<8;++bank){assert(music_lighting_sample_palette(37,bank,19,palette)==8);
  for(unsigned i=0;i<16;++i)assert(palette[i]==(bank*16+i<19?pad_light(music_pad_rgb(37),PAD_BRIGHT_CONTENT):pad_light(0,0)));
 }
 assert(music_lighting_sample_palette(128,0,19,palette)==8);for(unsigned i=0;i<16;++i)assert(!(palette[i]&0xffffffu));
 assert(music_lighting_chop_toggle()&&!music_lighting_sample_palette(37,0,19,palette));
 puts("PASS actual Tune/Chop palette: saved Piano/Scale/Degrees, native Mono fallback, 19 Slice count across banks, empty keys dark, invalid source dark, Off releases palette");
 music_lighting_destroyed(layer);memset(layer,0xa5,sizeof layer);assert(!music_lighting_levels_tune_toggle());
 puts("PASS actual native observable setters toggle Tune without Sample screen: Off/On/Off/On, default reference, real processor pitch and 128 Chop values, destroyed layer rejected");
}
