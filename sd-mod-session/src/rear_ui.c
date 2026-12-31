#define _GNU_SOURCE
#include "shift_badge.h"
#include "ui_controls.h"
#include "rear_native.h"
#ifdef MPC_MULTI_INPUT_STAGE3
#include "sample_record_ui.h"
#endif
#include "music_settings.h"
#include "music_ui.h"
#include "music_lighting.h"
#include "control_takeover.h"
#ifdef MPC_CHORDS
#include "chords.h"
#endif
static struct am_control_takeover pad_layout_knobs[3],synth_layout_knobs[3];
#include "note_native.h"
#pragma weak music_lighting_levels_state
#pragma weak note_native_current
#pragma weak note_native_tick
#pragma weak music_light_colour_index
#include "pad_workflow_colour.h"
#include "step_native.h"
#include "resample_view.h"
extern void am_midi_ui_open_input(void*) __attribute__((weak));
extern int am_midi_ui_input_host(void*) __attribute__((weak));
extern int am_midi_ui_input_opened(void*) __attribute__((weak));
extern int am_midi_ui_route_take(void) __attribute__((weak));
extern void am_midi_ui_input_gone(void) __attribute__((weak));
extern void phone_native_open_input_route(void) __attribute__((weak));
extern void am_midi_ui_paint(void*,void*) __attribute__((weak));
extern void am_midi_ui_destroyed(void*) __attribute__((weak));
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <math.h>
#include <time.h>

#define FIELD(p,o,T) (*(T *)((char *)(p)+(o)))
#define FN(o,T) ((T)(image+(o)))
static uintptr_t image;
static void *roots[2];
static _Atomic unsigned dead[2], visible_roots, open_panel, fault;
static unsigned confirm, overwrite;
static _Atomic unsigned panel_on_record;
static _Atomic unsigned tuner_open;
/* Sample Record B2 "To Seq": recording is placed into the sequence (SampQOL-style). */
static _Atomic unsigned to_seq;
unsigned rear_ui_to_seq(void){return atomic_load(&to_seq);}
extern void mixer_view_tuner_mode(const struct resample_painter*,unsigned) __attribute__((weak));
extern void mixer_view_tuner(const struct resample_painter*) __attribute__((weak));
extern const char*mixer_input_row_apply(unsigned,int,int,unsigned) __attribute__((weak));
extern void mixer_view_route_text(unsigned,char*,unsigned,char*,unsigned) __attribute__((weak));
extern unsigned input_fx_mode(void) __attribute__((weak));
extern int am_synth_keys_get(void) __attribute__((weak));
extern void am_synth_keys_get_cfg(unsigned*,unsigned*,unsigned*,unsigned*,unsigned*,unsigned char*) __attribute__((weak));
extern void am_synth_keys_cfg(unsigned,unsigned,unsigned,unsigned,unsigned,const unsigned char*) __attribute__((weak));
extern void mixer_view_synth_cfg_text(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,const unsigned char*,char*,unsigned,char*,unsigned) __attribute__((weak));
extern unsigned music_light_colour_count(void) __attribute__((weak));
extern unsigned music_light_colour_choice(unsigned) __attribute__((weak));
/* 16 Levels colour roles as the Mixer synth page: Mono/Piano 1 (Original), Scale 4, Degrees 5; field = index into the colour slots */
static unsigned synth_role_count(unsigned layout){static const unsigned char n[4]={1,1,4,5};return n[layout%4];}
static unsigned synth_role_field(unsigned layout,unsigned role){static const unsigned char scale[4]={0,1,2,3},degrees[5]={0,1,5,4,3};layout%=4;return layout<2?3u:layout==3?degrees[role%5]:scale[role%4];}
static unsigned rec_role;
/* Sample Record with the synth keyboard on (16 Levels): K1 Layout / Shift Key, K3 Octave / Shift Scale. */
extern int sample_record_ui_keys_mode(void) __attribute__((weak));
static int synth_keys_knobs(void){return am_synth_keys_get&&am_synth_keys_get()&&am_synth_keys_get_cfg&&am_synth_keys_cfg;}
static int knob_focus=-1;
static _Atomic unsigned waiting_right;
static _Atomic unsigned selected_mask;
static _Atomic uint64_t light_phase;
static _Atomic unsigned held[112];
#ifdef MPC_MULTI_INPUT_STAGE3
static _Atomic unsigned sample_record_blocked;
static int sample_record_blocked_code(unsigned kind,unsigned code){
    if(!atomic_load(&sample_record_blocked))return 0;
    if(kind==1)return (code>=0x10&&code<=0x12)||code==0x14||code==0x64;
    return kind==2&&((code>=0x0d&&code<=0x0e)||(code>=0x6c&&code<=0x6d)||code==0x6f||code==0x49||code==0x50||code==0x51||code==0x52);
}
#endif
/* One snapshot for RGB readers. High bits store bank+1, low bits store occupancy. */
static _Atomic unsigned bank_lights;
extern void rear_ui_wake(void);
extern unsigned phone_native_button_light(unsigned code);
static const char *const modes[]={"Stereo","Rear L","Rear R","L+R Split","L+R Mix"};
/* InputConfig's final row is a stock FX Select control. The Mixer has its
 * own Input FX/Wet path, so omit that row at its single native insertion. */
static void input_effects_row(void *list,void *row,void *control){
    if(music_fx_mode_active()!=1)FN(0x3b6ff70,void(*)(void*,void*,void*))(list,row,control);
}
static int install_input_effects_row(void){
    const uintptr_t site=0x16237a4;
    if(FIELD((void*)image,site,uint32_t)!=0x949531f3u)return 0;
    void *relay=MAP_FAILED;
    for(uintptr_t off=0x7700000;off-site<0x7ff0000;off+=0x10000){
        relay=mmap((void*)(image+off),4096,PROT_READ|PROT_WRITE,
            MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
        if(relay!=MAP_FAILED)break;
    }
    if(relay==MAP_FAILED)return 0;
    const uint32_t jump[]={0xd503245f,0x58000070,0xd61f0200,0xd503201f};
    memcpy(relay,jump,sizeof jump);FIELD(relay,16,uintptr_t)=(uintptr_t)input_effects_row;
    __builtin___clear_cache(relay,(char*)relay+24);
    if(mprotect(relay,4096,PROT_READ|PROT_EXEC)){munmap(relay,4096);return 0;}
    void *page=(void*)((image+site)&~(uintptr_t)4095);
    if(mprotect(page,4096,PROT_READ|PROT_WRITE)){munmap(relay,4096);return 0;}
    FIELD((void*)image,site,uint32_t)=0x94000000u|((uint32_t)(((uintptr_t)relay-image-site)/4)&0x3ffffffu);
    __builtin___clear_cache((char*)image+site,(char*)image+site+4);
    if(mprotect(page,4096,PROT_READ|PROT_EXEC))_exit(121);
    return 1;
}
static int visible(void *p){return p&&FN(0x112fd50,int(*)(void*))(p)&&!FN(0x112f6b0,int(*)(void*))(p);}
static void repaint(void){for(unsigned i=0;i<2;++i)if(roots[i]&&!atomic_load(&dead[i]))FN(0x1149880,void(*)(void*,uint64_t,uint64_t))(roots[i],0,FIELD(roots[i],0x28,uint64_t));}

extern unsigned step_native_transport_playing(void) __attribute__((weak));
static _Atomic uint64_t play_notice_until;
static uint64_t now_ms_ui(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;}
static _Atomic uint64_t k2_until;
static int to_seq_needs_play(void){return atomic_load(&to_seq)&&!(step_native_transport_playing&&step_native_transport_playing());}
static void play_notice(void){atomic_store(&play_notice_until,now_ms_ui()+2500);repaint();}
static void rect(void *g,int x,int y,int w,int h,uint32_t colour){FN(0x102d5e0,void(*)(void*,uint32_t))(g,colour);FN(0x102e000,void(*)(void*,int,int,int,int))(g,x,y,w,h);}
static void text_aligned(void *g,const char *value,int x,int y,int w,int h,float height,uint32_t colour,int align){
    uint64_t s=0,font=0;FN(0xf535c0,void(*)(void*,const char*))(&s,value);FN(0x1082810,void(*)(void*,int,float))(&font,0,height);
    FN(0x102dca0,void(*)(void*,const void*))(g,&font);FN(0x102d5e0,void(*)(void*,uint32_t))(g,colour);
    FN(0x10817b0,void(*)(void*,const void*,int,int,int,int,int,int,float))(g,&s,x,y,w,h,align,1,.7f);
    FN(0x1070d60,void(*)(void*))(&font);FN(0xf0a290,void(*)(void*))(&s);
}
static void text(void *g,const char *value,int x,int y,int w,int h,float height,uint32_t colour){text_aligned(g,value,x,y,w,h,height,colour,0x24);}
static void left(void *g,const char *value,int x,int y,int w,int h,float height,uint32_t colour){text_aligned(g,value,x,y,w,h,height,colour,0x21);}
static void right(void *g,const char *value,int x,int y,int w,int h,float height,uint32_t colour){text_aligned(g,value,x,y,w,h,height,colour,0x22);}
#define REAR_WHITE 0xffffffffu
#define REAR_GREY 0xff8a8a8au
#define REAR_AMBER 0xffffc247u
#define REAR_RED 0xffff4040u
/* Stock K panel: label, value, thin value bar and the Shift arrow. */
static void panel(void *g,unsigned i,const char *label,const char *value,int badge,int shift,unsigned position,unsigned count){
    int x=am_ui_x(i),w=am_ui_w(i);
    int focused=knob_focus==(int)i&&*label;
    uint32_t ink=focused?REAR_AMBER:REAR_WHITE;
    rect(g,x,198,w,42,0xff000000u);
    rect(g,x+2,198,w-4,40,focused?AM_UI_FOCUS:AM_UI_PANEL);
    rect(g,x+2,198,w-4,1,focused?ink:AM_UI_RULE);
    text(g,label,x+4,200,badge?w-22:w-8,12,12,AM_UI_HINT);text(g,value,x+4,211,w-8,19,16,ink);
    if(badge){
        int bx=(int)i*106+94;uint32_t c=shift?0xffff4747u:REAR_WHITE;
        SHIFT_BADGE_COLOURED(rect,g,bx,200,c);}
    if(count>1){rect(g,x+6,235,w-12,2,0xff3b3b3bu);int span=w-12,seg=span/(int)count;if(seg<4)seg=4;
        int at=(int)position*(span-seg)/((int)count-1);rect(g,x+6+at,235,seg,2,REAR_WHITE);}
}
static void tuner_rect(void *g,int x,int y,int w,int h,uint32_t colour){if(w>0&&h>0)rect(g,x,y,w,h,colour);}
static void tuner_text(void *g,const char *s,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre){text_aligned(g,s,x,y,w,h,(float)size,colour,centre?0x24:0x21);}
/* B1's native label is 98x38 (SampleRecord::resized). Rear routing disables
 * the recorder's dry monitor switch to avoid doubling audio. Show the user's
 * three-state setting here, rather than that temporarily suppressed switch. */
static void monitor_header(void *g,unsigned mode){
    if(mode>2)mode=0;
    const char *names[]={"Off","Record","On"};
    uint32_t ink=mode?REAR_WHITE:REAR_GREY;
    rect(g,0,0,98,38,0xff000000u);rect(g,1,1,96,28,0xff202020u);
    /* Headphones. Only Off carries a slash; Record has its own status dot. */
    rect(g,10,8,13,2,ink);rect(g,8,10,2,13,ink);rect(g,23,10,2,13,ink);
    rect(g,10,17,3,9,ink);rect(g,20,17,3,9,ink);
    if(!mode)for(int i=0;i<19;++i)rect(g,7+i,26-i,2,1,ink);
    if(mode==1)rect(g,27,8,3,3,REAR_RED);
    text(g,names[mode],32,2,62,25,14,ink);
}
static void pad_name(char *s,unsigned pad){snprintf(s,8,"%c%02u",'A'+pad/16,pad%16+1);}
static unsigned mask(void){unsigned mode=rear_setting(0,REAR_MODE);return mode==REAR_DUAL?3:(mode==REAR_LEFT||mode==REAR_MIX)?1:mode==REAR_RIGHT?2:0;}

static _Atomic unsigned record_stop_owned;
static void cancel_choice(void){waiting_right=confirm=overwrite=0;atomic_store(&selected_mask,0);repaint();}
static void close_panel(void){atomic_store(&open_panel,0);knob_focus=-1;cancel_choice();}
static void start_recording(void){
    if(to_seq_needs_play()){play_notice();return;}
    unsigned selected=mask(),occupied=0;
    for(unsigned ch=0;ch<2;++ch)if(selected&(1u<<ch)){
        unsigned target=rear_setting(ch,REAR_TARGET);
        if(rear_native_bank_occupied(target/16)&(1u<<(target%16)))occupied|=1u<<ch;
    }
    waiting_right=0;
    if(occupied){overwrite=occupied;confirm=1;repaint();return;}
    rear_native_start(0);repaint();
}
static void meter(void *g,unsigned ch,int y){
    float levels[2];rear_audio_meters(levels);
    float level=levels[ch]>0?20.f*log10f(levels[ch]):-60.f;
    int width=(int)((level+60.f)*144.f/60.f);if(width<0)width=0;if(width>144)width=144;
    int x=ch?168:8;
    rect(g,x,y,144,4,0xff242424u);if(width)rect(g,x,y,width,4,level>=-.1f?REAR_RED:0xff1fd8a0u);
}
static void pan_name(char *s,unsigned ch){int p=(int)rear_setting(ch,REAR_PAN)-50;if(!p)snprintf(s,24,"C");else snprintf(s,24,"%c%d",p<0?'L':'R',p<0?-p:p);}
static void synth_keys_paint(const struct resample_painter*p,unsigned compact){
    if(!p||!synth_keys_knobs()||!mixer_view_synth_cfg_text)return;
    unsigned l,r,sc,o,t,shifted=music_ui_shift_active()!=0;unsigned char cols[16]={0};char lab[24],val[24];
    am_synth_keys_get_cfg(&l,&r,&sc,&o,&t,cols);rec_role%=synth_role_count(l);
    for(unsigned k=0;k<3;++k){static const unsigned normal[]={14,11,12},shift[]={10,16,15};
        int x=am_ui_x(k),w=am_ui_w(k);
        mixer_view_synth_cfg_text(shifted?shift[k]:normal[k],l,r,sc,t,rec_role,cols,lab,sizeof lab,val,sizeof val);
#ifdef MPC_CHORDS
        if(shifted){snprintf(lab,sizeof lab,"%s",k==0?"Layout":k==1?"Arp":"Pattern");
         if(!k){static const char*const layouts[]={"Monochrome","Piano","Scale","Degrees","Chords"};snprintf(val,sizeof val,"%s",layouts[music_performance(1,2)?4:l%4]);}
         else snprintf(val,sizeof val,"%s",k==1?(music_performance(1,0)?"On":"Off"):chords_arp_names[music_performance(1,1)]);
        }
#endif
        if(!shifted&&!k&&music_levels_k1_octave()){snprintf(lab,sizeof lab,"Octave");snprintf(val,sizeof val,"%+d",((int)t-24)/(l==3?7:12));}
        p->rect(p->user,x+2,compact?209:198,w-4,compact?31:40,AM_UI_PANEL);
  p->rect(p->user,x+2,compact?209:198,w-4,1,AM_UI_RULE);
        p->text(p->user,lab,x+4,compact?210:200,w-8,compact?11:12,compact?10:11,0xffaaaaaau,1);
        p->text(p->user,val,x+4,compact?222:211,w-8,compact?16:19,compact?13:16,0xffffffffu,1);
    }
}
void rear_ui_keys_paint(const struct resample_painter*p){synth_keys_paint(p,0);}
void rear_ui_keys_paint_compact(const struct resample_painter*p){synth_keys_paint(p,1);}
int rear_ui_pad_keys_active(void){
 unsigned enabled=0,mode=0,origin=0;
 return music_lighting_levels_state&&music_lighting_levels_state(&enabled,&mode,&origin)&&enabled&&mode==1;
}
static int pad_keys_settings(char*name,struct music_sample*s){
 if(!rear_ui_pad_keys_active()||!note_native_current||!note_native_current(name,MUSIC_NAME_BYTES))return 0;
 music_get_sample(name,s);return 1;
}
int rear_ui_keys_octave(int synth,int direction){
 int tonic=0,scale=0;music_get_key(&tonic,&scale);
 if(synth){
  if(!synth_keys_knobs())return 0;
  unsigned l,r,sc,o,t;am_synth_keys_get_cfg(&l,&r,&sc,&o,&t,NULL);
  if(sc)scale=(int)sc-1;
  int next=music_octave_step((int)t-24,direction,l==3,scale);
  am_synth_keys_cfg(l,r,sc,o,(unsigned)(next+24),NULL);
 }else{
  char name[MUSIC_NAME_BYTES];struct music_sample cfg;
  if(!pad_keys_settings(name,&cfg))return 0;
  if(cfg.scale>=0)scale=cfg.scale;
  int next=music_octave_step(cfg.transpose,direction,cfg.mode==MUSIC_DEGREES&&cfg.root>=0,scale);
  if(next!=cfg.transpose&&music_set_sample(name,MUSIC_TRANSPOSE,next)&&note_native_tick)note_native_tick();
 }
 return 1;
}
int rear_ui_pad_keys_control(unsigned cc,unsigned value,unsigned shift){
 if(cc<0x10||cc>0x12||value>127)return 0;
 char name[MUSIC_NAME_BYTES];struct music_sample s;if(!pad_keys_settings(name,&s))return 0;
 int field,next;
 if(shift&&cc!=0x10){
#ifdef MPC_CHORDS
 unsigned field=cc==0x11?0:1;int current=(int)music_performance(0,field),next=current;
 if(am_control_takeover_input(pad_layout_knobs+cc-0x10,am_control_takeover_mode(image,cc),0x800000u+field,value,current,field?1:0,field?ARP_PATTERNS-1:1,&next))music_set_performance(0,field,(unsigned)next);
#endif
 return 1;
 }
 if(shift){field=MUSIC_MODE;next=music_mode_from_ui_index((int)(value*MUSIC_LAYOUT_CHOICES/128));}
 else if(cc==0x10){field=MUSIC_TRANSPOSE;next=(int)(value*49/128)-24;}
 else if(cc==0x11){field=MUSIC_LOCAL_TONIC;next=(int)(value*13/128)-1;}
 else{field=MUSIC_LOCAL_SCALE;next=(int)(value*9/128)-1;}
 int lo=field==MUSIC_MODE?0:field==MUSIC_TRANSPOSE?-24:-1,hi=field==MUSIC_MODE?MUSIC_LAYOUT_CHOICES-1:field==MUSIC_TRANSPOSE?24:field==MUSIC_LOCAL_TONIC?11:7;
 int current=field==MUSIC_MODE?music_mode_ui_index(s.mode):field==MUSIC_TRANSPOSE?s.transpose:field==MUSIC_LOCAL_TONIC?s.tonic:s.scale;
 unsigned octave=field==MUSIC_TRANSPOSE&&music_levels_k1_octave(),unit=s.mode==MUSIC_DEGREES?7:12;
 if(octave){current=s.transpose/(int)unit;if(current< -2)current=-2;if(current>2)current=2;lo=-2;hi=2;}
 uint64_t key=(uint64_t)(unsigned)s.mode<<16|(unsigned)field|((uint64_t)octave<<32);
 for(const unsigned char*n=(const unsigned char*)name;*n;++n)key=key*131+*n;
 if(!am_control_takeover_input(pad_layout_knobs+cc-0x10,am_control_takeover_mode(image,cc),key,value,current,lo,hi,&next))return 1;
 if(field==MUSIC_MODE)next=music_mode_from_ui_index(next);
 if(octave)next*=(int)unit;
 music_set_sample(name,field,next);if(note_native_tick)note_native_tick();return 1;
}
void rear_ui_pad_keys_paint(const struct resample_painter*p,unsigned compact){
 char name[MUSIC_NAME_BYTES];struct music_sample s;if(!p||!pad_keys_settings(name,&s))return;
 unsigned shift=music_ui_shift_active()!=0;
 for(unsigned k=0;k<3;++k){char value[32];const char*label;
  if(shift){static const char*const layouts[]={"Monochrome","Piano","Scale","Degrees"};label=k?"":"Layout";snprintf(value,sizeof value,"%s",k?"--":layouts[music_mode_ui_index(s.mode)]);}
#ifdef MPC_CHORDS
  if(shift&&k){label=k==1?"Arp":"Pattern";snprintf(value,sizeof value,"%s",k==1?(music_performance(0,0)?"On":"Off"):chords_arp_names[music_performance(0,1)]);}
#endif
  else if(!shift&&!k){label=music_levels_k1_octave()?"Octave":"Transpose";snprintf(value,sizeof value,"%+d%s",music_levels_k1_octave()?s.transpose/(s.mode==MUSIC_DEGREES?7:12):s.transpose,music_levels_k1_octave()?"":" st");}
  else if(!shift&&k==1){label="Key";snprintf(value,sizeof value,"%s",s.tonic<0?"Project":music_note_names[s.tonic%12]);}
  else if(!shift){label="Scale";snprintf(value,sizeof value,"%s",s.scale<0?"Project":music_scale_names[s.scale%8]);}
  int x=am_ui_x(k),w=am_ui_w(k);
  p->rect(p->user,x+2,compact?209:198,w-4,compact?31:40,AM_UI_PANEL);
  p->rect(p->user,x+2,compact?209:198,w-4,1,AM_UI_RULE);
  p->text(p->user,label,x+4,compact?210:200,w-8,compact?11:12,compact?10:11,0xffaaaaaau,1);
  p->text(p->user,value,x+4,compact?222:211,w-8,compact?16:19,compact?13:16,0xffffffffu,1);
 }
}
int rear_ui_keys_control(unsigned cc,unsigned value,unsigned shift){
    if(cc<0x10||cc>0x12||!synth_keys_knobs())return 0;
    unsigned l,r,sc,o,t;unsigned char cols[16]={0};
    am_synth_keys_get_cfg(&l,&r,&sc,&o,&t,cols);
#ifdef MPC_CHORDS
    if(shift&&cc!=0x10){unsigned field=cc==0x11?0:1;int current=(int)music_performance(1,field),next=current;
     if(am_control_takeover_input(synth_layout_knobs+cc-0x10,am_control_takeover_mode(image,cc),0x900000u+field,value,current,field?1:0,field?ARP_PATTERNS-1:1,&next))music_set_performance(1,field,(unsigned)next);
     return 1;
    }
#endif
    int current,lo=0,hi,next=0;unsigned octave=!shift&&cc==0x10&&music_levels_k1_octave(),unit=l==3?7:12;
    if(cc==0x10){current=shift?(music_performance(1,2)?4:(int)l):octave?((int)t-24)/(int)unit:(int)t;lo=octave?-2:0;hi=shift?4:octave?2:48;}
    else if(cc==0x11){current=shift?(int)rec_role:(int)r;hi=shift?(int)synth_role_count(l)-1:12;}
    else if(shift){unsigned n=music_light_colour_count?music_light_colour_count():6;unsigned colour=cols[synth_role_field(l,rec_role%synth_role_count(l))];current=music_light_colour_index?(int)music_light_colour_index(colour):0;hi=(int)n-1;}
    else{current=(int)sc;hi=8;}
    if(current<lo)current=lo;
    if(current>hi)current=hi;
    uint64_t key=((uint64_t)(shift!=0)<<32)|((uint64_t)l<<16)|(unsigned)(cc-0x10)|((uint64_t)octave<<8);
    if(!am_control_takeover_input(synth_layout_knobs+cc-0x10,am_control_takeover_mode(image,cc),key,value,current,lo,hi,&next))return 1;
    if(cc==0x10){if(shift){music_set_performance(1,2,next==4);l=next==4?3u:(unsigned)next;rec_role%=synth_role_count(l);}else t=(unsigned)(octave?next*(int)unit+24:next);}
    else if(cc==0x11){if(shift)rec_role=(unsigned)next;else r=(unsigned)next;}
    else if(shift){if(music_light_colour_choice)cols[synth_role_field(l,rec_role%synth_role_count(l))]=(unsigned char)music_light_colour_choice((unsigned)next);}
    else sc=(unsigned)next;
    am_synth_keys_cfg(l,r,sc,o,t,cols);knob_focus=(int)(cc-0x10);return 1;
}
int rear_ui_keys_reset(unsigned column,unsigned shift){
    if(column>2||!synth_keys_knobs())return 0;
    unsigned l,r,sc,o,t;unsigned char cols[16]={0};
    am_synth_keys_get_cfg(&l,&r,&sc,&o,&t,cols);
    if(!column){if(shift){l=2;rec_role=0;music_set_performance(1,2,0);}else t=24;}
    else if(column==1){if(shift)music_set_performance(1,0,0);else r=0;}
    else if(shift)music_set_performance(1,1,1);
    else sc=0;
    am_synth_keys_cfg(l,r,sc,o,t,cols);return 1;
}
static void paint(void *p,void *g){
    unsigned kind=FIELD(p,0,uintptr_t)==image+0x6e22970?1:0;
    rear_ui_wake();roots[kind]=p;atomic_store(&dead[kind],0);
    int host_repeat=0;
#ifdef MPC_MULTI_INPUT_STAGE3
    host_repeat=kind&&music_ui_repeat_host_owned()&&sample_record_ui_active()&&!sample_record_ui_arranging();
#endif
    if(!visible(p)||(music_ui_repeat_active()&&!host_repeat)||music_ui_knob_fx_active())return;
    if(!kind&&am_midi_ui_input_opened)am_midi_ui_input_opened(p);
    if(!kind&&am_midi_ui_input_host&&am_midi_ui_input_host(p)&&am_midi_ui_paint){am_midi_ui_paint(p,g);return;}
#ifdef MPC_MULTI_INPUT_STAGE3
    if(kind&&music_fx_mode_active()==1){
        if(!sample_record_ui_sample_open()){
            atomic_store(&sample_record_blocked,1);
            rect(g,0,0,320,240,0xff000000u);
            text(g,"Arrange recording active",8,65,304,28,17,REAR_AMBER);
            text(g,"Return to Arrange to finish the take",8,100,304,35,12,0xffffffffu);return;
        }
        atomic_store(&sample_record_blocked,0);
        if(!sample_record_ui_active())sample_record_ui_tick(1);
        const struct resample_painter painter={g,tuner_rect,tuner_text};sample_record_ui_paint(&painter);return;}
#endif
    if(kind&&mixer_view_tuner&&atomic_load(&tuner_open)){
        const struct resample_painter painter={g,tuner_rect,tuner_text};
        if(mixer_view_tuner_mode)mixer_view_tuner_mode(&painter,atomic_load(&tuner_open));
        else mixer_view_tuner(&painter);
        return;
    }
    if(!atomic_load(&open_panel)){
        if(!kind&&am_midi_ui_open_input)text(g,"MIDI In",214,2,105,23,14,0xffffffffu);
        if(kind)monitor_header(g,(unsigned)rear_native_monitor());
        if(kind&&mixer_view_tuner)text(g,"Tuner",206,19,70,17,14,0xffddddddu);
        if(kind){
            /* Signal routing belongs to Input; Sample Record B2 is To Seq. */
            unsigned on=atomic_load(&to_seq);
            rect(g,107,0,105,35,0xff000000u);
            if(rear_ui_waiting_for_play())text(g,"Waiting for Play",107,8,105,22,12,REAR_AMBER);
            else if(now_ms_ui()<atomic_load(&play_notice_until))text(g,"Start playback",107,8,105,22,14,0xffff6040u);
            else text(g,"To Seq",107,8,105,22,14,on?REAR_AMBER:0xffffffffu);
            if(on)rect(g,107+105/2-22,31,44,2,REAR_AMBER);
            if(synth_keys_knobs()&&mixer_view_synth_cfg_text){
                unsigned l,r,sc,o,t,shifted=music_ui_shift_active()!=0;char lab[24],val[24];unsigned char cols[16]={0};
                am_synth_keys_get_cfg(&l,&r,&sc,&o,&t,cols);rec_role%=synth_role_count(l);
                /* as the Tune tab: K1 Layout / Shift Transpose16, K2 Tonic / Shift Role, K3 Scale / Shift Colour */
                mixer_view_synth_cfg_text(shifted?10:14,l,r,sc,t,rec_role,cols,lab,sizeof lab,val,sizeof val);panel(g,0,lab,val,1,shifted,0,0);
                mixer_view_synth_cfg_text(shifted?16:11,l,r,sc,t,rec_role,cols,lab,sizeof lab,val,sizeof val);panel(g,1,lab,val,1,shifted,0,0);
                mixer_view_synth_cfg_text(shifted?15:12,l,r,sc,t,rec_role,cols,lab,sizeof lab,val,sizeof val);panel(g,2,lab,val,1,shifted,0,0);
            }else if(mixer_view_route_text){
                char lab[24],val[24];unsigned src=(unsigned)rear_native_source(),shifted=music_ui_shift_active()!=0;
                int has_mode=src==5||src==6||src==7;
                mixer_view_route_text(shifted&&has_mode?6:5,lab,sizeof lab,val,sizeof val);
                panel(g,0,lab,val,has_mode,shifted&&has_mode,0,0);
            }
            return;
        }
        if(rear_native_source()!=1)return;
        rect(g,107,0,105,35,0xff000000u);
        text(g,"Routing",107,2,105,17,14,0xffffffffu);
        text(g,"B2",107,19,105,13,10,0xffbbbbbb);
        return;
    }
    if(kind!=panel_on_record)return;
    rect(g,0,0,320,240,0xff000000u);
    if(confirm){
        /* Stock confirmation: framed box, B1 Cancel and a red destructive B3. */
        text(g,"Cancel",0,5,106,23,14,REAR_WHITE);text(g,"Replace",214,5,106,23,14,REAR_RED);
        rect(g,6,51,308,145,REAR_WHITE);rect(g,7,52,306,143,0xff000000u);
        left(g,"Replace pads",24,66,272,26,19,REAR_WHITE);rect(g,24,100,272,1,REAR_WHITE);
        char s[80],l[8],r[8];pad_name(l,rear_setting(0,REAR_TARGET));pad_name(r,rear_setting(1,REAR_TARGET));
        snprintf(s,sizeof(s),"%s%s%s",overwrite&1?l:"",overwrite==3?" and ":"",overwrite&2?r:"");
        left(g,s,24,112,272,24,19,REAR_AMBER);
        left(g,overwrite==3?"Both pads will be overwritten.":"The pad will be overwritten.",24,144,272,20,13,REAR_WHITE);
        return;
    }
    unsigned busy=rear_native_busy(),selected=kind?mask():0,shift=music_ui_shift_active()!=0;
    for(unsigned i=0;i<3;++i)rect(g,am_ui_x(i)+2,2,am_ui_w(i)-4,26,AM_UI_PANEL);
    text(g,waiting_right?"Cancel":"Back",2,2,102,25,13,REAR_WHITE);
    for(unsigned ch=0;ch<2;++ch){
        unsigned on=rear_setting(ch,REAR_MONITOR);int x=ch?214:107,w=ch?106:105;
        text(g,ch?"Mon R":"Mon L",x,7,w,24,14,on?REAR_AMBER:REAR_GREY);
        if(on)rect(g,x+w/2-18,29,36,2,REAR_AMBER);
    }
    left(g,"Rear Routing",8,34,180,22,15,REAR_AMBER);
    right(g,kind?(rear_setting(0,REAR_MODE)==REAR_MIX?"Stereo mix":"Mono recording"):"Monitor",190,34,122,22,12,REAR_GREY);
    for(unsigned ch=0;ch<2;++ch){
        char s[40],pan[24];int x=ch?168:8;pan_name(pan,ch);
        left(g,ch?"Rear R":"Rear L",x,60,144,20,15,REAR_WHITE);
        if(kind){
            unsigned destination=rear_setting(0,REAR_MODE)==REAR_MIX?0:ch;
            unsigned used=rear_setting(0,REAR_MODE)==REAR_MIX?1:(selected>>ch)&1u,target=rear_setting(destination,REAR_TARGET);char pad[8];pad_name(pad,target);
            if(!used)right(g,"not recorded",x,60,144,20,11,REAR_GREY);
            else if((atomic_load(&selected_mask)>>(rear_setting(0,REAR_MODE)==REAR_MIX?0:ch))&1u){snprintf(s,sizeof(s),"to %s",pad);right(g,s,x,60,144,20,13,REAR_AMBER);}
            else right(g,"choose pad",x,60,144,20,11,REAR_GREY);
        }
        meter(g,ch,84);
        snprintf(s,sizeof(s),"Pan %s",pan);left(g,s,x,94,64,18,12,REAR_GREY);
        snprintf(s,sizeof(s),"Level %u%%",rear_setting(ch,REAR_LEVEL));right(g,s,x+64,94,80,18,12,REAR_GREY);
    }
    rect(g,8,120,304,1,0xff3b3b3bu);
    char status[96];unsigned state=rear_record_state();uint32_t ink=REAR_WHITE;
    if(busy){snprintf(status,sizeof(status),"%s  %.1f s",state==REAR_RECORDING?"Recording":state==REAR_WAITING?"Waiting for input":"Saving",(double)rear_record_frames()/44100.);ink=state==REAR_RECORDING?REAR_RED:REAR_WHITE;}
    else if(waiting_right)snprintf(status,sizeof(status),"Now press the pad for R");
    else if(rear_native_status())snprintf(status,sizeof(status),"%s",rear_native_message());
    else snprintf(status,sizeof(status),"%s",!kind?"Independent Rear L / R controls":selected==3?"Press the pad for L":"Press a pad to record");
    text(g,status,8,130,304,26,17,ink);
    const char *hint=busy?"STOP: finish recording":waiting_right?"B1 or STOP: cancel":kind?"Pad Bank + pads 1-8: bank":"B2 / B3: monitor on or off";
    text(g,hint,8,158,304,16,12,REAR_GREY);
    text(g,kind&&rear_setting(0,REAR_MODE)==REAR_MIX?"Pan / Level: recorded and monitored":"Input meters  /  Pan and Level: monitor only",8,177,304,14,11,REAR_GREY);
    char value[24];
    if(kind)panel(g,0,"Record",modes[rear_setting(0,REAR_MODE)],0,0,rear_setting(0,REAR_MODE)?rear_setting(0,REAR_MODE)-1:0,4);
    else {
        unsigned mon=(unsigned)rear_native_monitor();if(mon>2)mon=0;
        const char*names[]={"Off","Auto","On"};
        panel(g,0,"Monitor",names[mon],0,0,mon,3);
    }
    for(unsigned ch=0;ch<2;++ch){
        char label[16];snprintf(label,sizeof(label),shift?"Level %c":"Pan %c",ch?'R':'L');
        if(shift){snprintf(value,sizeof(value),"%u %%",rear_setting(ch,REAR_LEVEL));panel(g,1+ch,label,value,1,1,rear_setting(ch,REAR_LEVEL),101);}
        else{pan_name(value,ch);panel(g,1+ch,label,value,1,0,rear_setting(ch,REAR_PAN),101);}
    }
}
static void destroy(void *p){unsigned i=FIELD(p,0,uintptr_t)==image+0x6e22970;if(!i&&am_midi_ui_destroyed)am_midi_ui_destroyed(p);atomic_store(&dead[i],1);FN(i?0x1682430:0x16248e0,void(*)(void*))(p);}
static void deleting(void *p){unsigned i=FIELD(p,0,uintptr_t)==image+0x6e22970;if(!i&&am_midi_ui_destroyed)am_midi_ui_destroyed(p);atomic_store(&dead[i],1);FN(i?0x1682d70:0x1624d50,void(*)(void*))(p);}
static void secondary_destroy_record(void *p){atomic_store(&dead[1],1);FN(0x1682430,void(*)(void*))((char*)p-0xb0);}
static void secondary_delete_record(void *p){atomic_store(&dead[1],1);FN(0x1682d70,void(*)(void*))((char*)p-0xb0);}
static void secondary_destroy_config(void *p){if(am_midi_ui_destroyed)am_midi_ui_destroyed((char*)p-0xb0);atomic_store(&dead[0],1);FN(0x16248e0,void(*)(void*))((char*)p-0xb0);}
static void secondary_delete_config(void *p){if(am_midi_ui_destroyed)am_midi_ui_destroyed((char*)p-0xb0);atomic_store(&dead[0],1);FN(0x1624d50,void(*)(void*))((char*)p-0xb0);}
int rear_ui_install(uintptr_t base){
    image=base;
    const uintptr_t offsets[]={0x6e22970+0xd8,0x6e1dd80+0xd8,0x6e22970,0x6e22978,0x6e1dd80,0x6e1dd88,0x6e22ae8,0x6e22af0,0x6e1def8,0x6e1df00};
    const uintptr_t expected[]={0x10e2e10,0x10e2e10,0x1682430,0x1682d70,0x16248e0,0x1624d50,0x1682d60,0x1682da0,0x1624d40,0x1624d80};
    uintptr_t callbacks[]={(uintptr_t)paint,(uintptr_t)paint,(uintptr_t)destroy,(uintptr_t)deleting,(uintptr_t)destroy,(uintptr_t)deleting,(uintptr_t)secondary_destroy_record,(uintptr_t)secondary_delete_record,(uintptr_t)secondary_destroy_config,(uintptr_t)secondary_delete_config};
    for(unsigned n=0;n<10;++n)if(*(uintptr_t*)(base+offsets[n])!=base+expected[n])return 0;
    if(!install_input_effects_row())return 0;
    for(unsigned n=0;n<10;++n){void *p=(void*)((base+offsets[n])&~(uintptr_t)4095);if(mprotect(p,4096,PROT_READ|PROT_WRITE))return 0;*(uintptr_t*)(base+offsets[n])=callbacks[n];if(mprotect(p,4096,PROT_READ))_exit(121);}
    return 1;
}
int rear_ui_input_config_visible(void){return (atomic_load(&visible_roots)&1u)!=0;}
extern int step_native_insert_pad_note_at(unsigned,int64_t,uintptr_t) __attribute__((weak));
extern int rear_native_mic_event(unsigned *);
/* To Seq: one take start = one note, at the position where the take started (audio thread), else now. */
static int to_seq_insert(unsigned pad,int64_t start){
    uintptr_t seq=rear_native_current_sequence();
    return step_native_insert_pad_note_at?step_native_insert_pad_note_at(pad,start,seq):-2;
}
/* To Seq waits for Play: until then the input is held silent, which a threshold of -inf / very low would
 * still accept, so the take would start before Play. Raise it to -60 dB while waiting; restore exactly. */
static void to_seq_threshold(int waiting){
    static int raised;static float saved;
    if(waiting&&!raised){
        float db;
        if(rear_native_threshold_raw(&db)&&!(db>-60.f)&&rear_native_threshold_set(-60.f)){
            saved=db;raised=1;fprintf(stderr,"TO_SEQ threshold %.1f -> -60 dB until Play\n",(double)db);}
    }else if(!waiting&&raised){
        float cur=0.f;raised=0;
        if(rear_native_threshold_raw(&cur)&&cur==-60.f)
            fprintf(stderr,"TO_SEQ threshold restored %.1f result=%d\n",(double)saved,rear_native_threshold_restore(saved));
        else fprintf(stderr,"TO_SEQ threshold changed by user (%.1f), not restored\n",(double)cur);
    }
}
int rear_ui_tick(void){
    if(atomic_exchange(&fault,0))close_panel();
    unsigned visible_mask=0;
    for(unsigned i=0;i<2;++i){if(atomic_exchange(&dead[i],0)){roots[i]=NULL;close_panel();}if(visible(roots[i]))visible_mask|=1u<<i;}
    atomic_store(&visible_roots,visible_mask);
    if(!(visible_mask&1)&&am_midi_ui_input_gone)am_midi_ui_input_gone();
    if((visible_mask&1)&&am_midi_ui_route_take&&am_midi_ui_route_take()&&phone_native_open_input_route)phone_native_open_input_route();
    if(!(visible_mask&2))atomic_store(&tuner_open,0);
    rear_native_tick((visible_mask&2)!=0);
#ifdef MPC_MULTI_INPUT_STAGE3
    atomic_store(&sample_record_blocked,(visible_mask&2)&&music_fx_mode_active()==1&&!sample_record_ui_sample_open());
    sample_record_ui_tick(sample_record_ui_arranging()||((visible_mask&2)&&music_fx_mode_active()==1));
    if(sample_record_ui_active())atomic_store(&to_seq,0); /* the grouped recorder owns its own To Seq transaction */
#endif
    {static int shown;uint64_t until=atomic_load(&play_notice_until);int active=until&&now_ms_ui()<until;if(shown&&!active)repaint();shown=active;}
    {static int waiting;int now=rear_ui_waiting_for_play();if(now!=waiting)repaint();waiting=now;}
    to_seq_threshold(atomic_load(&to_seq)&&(visible_mask&2)&&!rear_native_busy()&&
        !(step_native_transport_playing&&step_native_transport_playing()));
    static int64_t start_tick=-1;static uint64_t start_at;int64_t start=-1;
    {int64_t t;if(rear_native_take_hit(&t)){start_tick=t;start_at=now_ms_ui();}}
    if(start_tick>=0&&now_ms_ui()-start_at<2000)start=start_tick; /* a start older than 2 s belongs to no take */
    int used_start=0;
    {unsigned mic_pad;
     if(rear_native_mic_event(&mic_pad)&&atomic_load(&to_seq)){
       int result=to_seq_insert(mic_pad,start);used_start=1;
       fprintf(stderr,"TO_SEQ mic pad=%u start=%lld result=%d\n",mic_pad,(long long)start,result);}}
    {   /* To Seq: the recorder just got its signal -> put the target pad(s) into the playing sequence. */
        static unsigned last_status;
        unsigned status=rear_native_status();
        if(status==REAR_RECORDING&&last_status!=REAR_RECORDING&&atomic_load(&to_seq)){
            unsigned selected=atomic_load(&selected_mask)?atomic_load(&selected_mask):mask();
            for(unsigned ch=0;ch<2;++ch)if(selected&(1u<<ch)){
                unsigned pad=rear_setting(ch,REAR_TARGET);
                int result=to_seq_insert(pad,start);used_start=1;
                fprintf(stderr,"TO_SEQ pad=%u start=%lld result=%d\n",pad,(long long)start,result);
            }
        }
        last_status=status;
    }
    if(used_start)start_tick=-1;
    {static int last_keys=-1;int keys=synth_keys_knobs()?1:0;if(keys!=last_keys){last_keys=keys;if(visible_mask&2)repaint();}} /* K panels switch between Source and the synth keyboard settings */
    {static int k2_busy;uint64_t until=atomic_load(&k2_until);int now=until&&now_ms_ui()<until;if((now||k2_busy)&&(visible_mask&2))repaint();k2_busy=now;}
    {static unsigned last_repeat=~0u;unsigned state=(unsigned)music_ui_repeat_held()|(music_ui_repeat_ticks()<<1);if(state!=last_repeat){last_repeat=state;if(visible_mask&2)repaint();}}
    {static int last_shift=-1;int sh=music_ui_shift_active()!=0;if(sh!=last_shift){last_shift=sh;if(visible_mask&2)repaint();}} /* Shift badge and the shifted K1/K3 values follow the button */
    static int last_monitor=-1;
    int monitor=rear_native_monitor();
    if(monitor!=last_monitor){last_monitor=monitor;if(visible_mask&2)repaint();}
    static int last_rear;
    int rear=rear_native_source()==1;
    if(atomic_load(&open_panel)&&(!rear||!(visible_mask&(1u<<panel_on_record)))){
        if(rear_native_busy())rear_record_cancel();
        close_panel();
    }
    if(rear!=last_rear){last_rear=rear;if(visible_mask)repaint();}
    int bank=visible_mask?step_native_browser_bank(-1):-1;
    unsigned occupied=bank>=0&&atomic_load(&open_panel)?rear_native_bank_occupied((unsigned)bank):0;
    atomic_store(&bank_lights,((unsigned)(bank+1)<<16)|occupied);
    if(!visible_mask){if(atomic_load(&open_panel))close_panel();if(rear_native_busy())rear_record_cancel();return rear_native_busy()||rear_setting(0,REAR_ENABLED);}
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);atomic_store(&light_phase,(uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000);
    if(atomic_load(&open_panel)||rear_native_busy()||atomic_load(&tuner_open)
#ifdef MPC_MULTI_INPUT_STAGE3
       ||sample_record_ui_active()
#endif
       )repaint();
    return 1;
}

int rear_ui_owns(unsigned kind,unsigned code){
#ifdef MPC_MULTI_INPUT_STAGE3
    if(sample_record_blocked_code(kind,code))return 1;
    if(!music_ui_repeat_active()&&!music_ui_knob_fx_active()&&sample_record_ui_owns(kind,code))return 1;
#endif
    if(kind==1&&code==0x11&&(atomic_load(&visible_roots)&2))atomic_store(&k2_until,now_ms_ui()+500); /* K2 (Free/Seq) is the stock's: repaint the screen while it turns so the switch redraws */
    if(kind==1&&((code==0x12||code==0x11)&&synth_keys_knobs()&&(atomic_load(&visible_roots)&2)&&!atomic_load(&open_panel)&&!music_ui_repeat_active()&&!music_ui_knob_fx_active()))return 1;
    if(kind==1&&code==0x10&&(atomic_load(&visible_roots)&2)&&!atomic_load(&open_panel)&&mixer_input_row_apply&&!music_ui_repeat_active()&&!music_ui_knob_fx_active())return 1; /* Sample Record: K1 = input Source */
    if(kind==1)return atomic_load(&open_panel)&&atomic_load(&visible_roots)&&code!=0x13&&!music_ui_repeat_active()&&!music_ui_knob_fx_active();
    if(kind!=2)return 0;
    if(code==0x51&&record_stop_owned)return 1;
    if(code<112&&held[code])return 1;
    if(music_ui_repeat_active()||music_ui_knob_fx_active())return 0;
    if(!atomic_load(&visible_roots))return 0;
    unsigned panel=atomic_load(&open_panel);
    if(!panel&&(atomic_load(&visible_roots)&1)&&am_midi_ui_open_input&&!(am_midi_ui_input_host&&am_midi_ui_input_host(roots[0]))&&(code==0x0e||code==0x6d))return 1;
    if(atomic_load(&tuner_open)&&(atomic_load(&visible_roots)&2))return code==0x0c||code==0x0d||code==0x0e||code==0x6b||code==0x6c||code==0x6d;
    if(!panel&&mixer_view_tuner&&(atomic_load(&visible_roots)&2)&&(code==0x0e||code==0x6d))return 1;
    if(code==0x0d||code==0x6c)return panel||(atomic_load(&visible_roots)&2)||((atomic_load(&visible_roots)&1)&&rear_native_source()==1);
    if(!panel)return 0;
    return code==0x51||code==0x49||code==0x6f||code==0x0c||code==0x0e||code==0x6b||code==0x6d;
}
int rear_ui_button(void *event){
    unsigned code=FIELD(event,8,unsigned char),down=FIELD(event,9,unsigned char)!=0;
#ifdef MPC_MULTI_INPUT_STAGE3
    if(sample_record_blocked_code(2,code))return 1;
    if(!music_ui_repeat_active()&&!music_ui_knob_fx_active()&&sample_record_ui_button_at(code,(int)down,music_ui_shift_active())){repaint();return 1;}
#endif
    if(code==0x36||code==0x37)return 0; /* Unclaimed pairs belong to stock. */
    if(code>=112||!rear_ui_owns(2,code))return 0;
    if(code==0x51){
        if(!down&&record_stop_owned){held[code]=0;record_stop_owned=0;return 1;}
        if(down&&(record_stop_owned||rear_native_busy())){
            record_stop_owned=1;held[code]=1;rear_native_stop();return 1;
        }
    }
    if(!down){held[code]=0;return code!=0x51;}if(held[code])return code!=0x51;held[code]=1;
    if(!atomic_load(&open_panel)&&(atomic_load(&visible_roots)&1)&&am_midi_ui_open_input&&!(am_midi_ui_input_host&&am_midi_ui_input_host(roots[0]))&&(code==0x0e||code==0x6d)){
        am_midi_ui_open_input(roots[0]);return 1;
    }
    if(atomic_load(&tuner_open)){
        static unsigned session;
        unsigned mode=atomic_load(&tuner_open);
        if(code==0x0c||code==0x6b)atomic_store(&tuner_open,0);
        else if(code==0x0d||code==0x6c)atomic_store(&tuner_open,mode>1?1:(session+=2));
        else if(mode>1&&(code==0x0e||code==0x6d))atomic_store(&tuner_open,(session+=2));
        repaint();return 1;
    }
    if(!atomic_load(&open_panel)&&(code==0x0e||code==0x6d)){atomic_store(&tuner_open,1);repaint();return 1;}
    /* An idle Stop still reaches the transport. Active Rear captures own
     * both Stop edges so stock cannot close Record and cancel the WAV. */
    if(code==0x51||code==0x49){if(rear_native_busy())rear_native_stop();else cancel_choice();return code!=0x51;}
    if(rear_native_busy()&&code!=0x0d&&code!=0x0e&&code!=0x6c&&code!=0x6d)return 1;
    if(!atomic_load(&open_panel)&&(atomic_load(&visible_roots)&2)&&(code==0x0d||code==0x6c)){
        if(!music_ui_shift_active()){atomic_store(&to_seq,!atomic_load(&to_seq));fprintf(stderr,"TO_SEQ %u\n",atomic_load(&to_seq));repaint();return 1;}
        return 1; /* Shift+B2 no longer opens routing in Sample Record. */
    }
    if(!atomic_load(&open_panel)){
        panel_on_record=(atomic_load(&visible_roots)&2)!=0;cancel_choice();
        if(panel_on_record&&!rear_setting(0,REAR_MODE))rear_set_setting(0,REAR_MODE,REAR_LEFT);
        rear_native_clear();atomic_store(&open_panel,1);repaint();return 1;
    }
    unsigned button=code>=0x6b&&code<=0x6d?code-0x6b:code>=0x0c&&code<=0x0e?code-0x0c:3;
    if(confirm){if(button==0)cancel_choice();else if(button==2){confirm=0;rear_native_start(overwrite);}repaint();return 1;}
    if(button==0){if(waiting_right)cancel_choice();else close_panel();return 1;}
    if(button==1||button==2){
        unsigned ch=button-1,on=!rear_setting(ch,REAR_MONITOR);
        rear_set_setting(ch,REAR_MONITOR,on);rear_set_setting(0,REAR_ENABLED,1);
        if(on)rear_native_monitor_on();
    }
    repaint();return 1;
}
static unsigned adjusted(unsigned value,unsigned max){unsigned n=value*(max+1)/128;return n>max?max:n;}
/* Pad Bank + K: Rear Routing K2/K3 back to the defaults of rear_audio.cc
 * (Pan: Rear L hard left 0, Rear R hard right 100; Shift Level 100 %).
 * K1 (record mode) is a choice, not a parameter: consumed, unchanged. */
int rear_ui_reset_knob(unsigned column,unsigned shift){
#ifdef MPC_MULTI_INPUT_STAGE3
    if(atomic_load(&sample_record_blocked))return column<=3;
#endif
#ifdef MPC_MULTI_INPUT_STAGE3
    if(!music_ui_repeat_active()&&!music_ui_knob_fx_active()&&sample_record_ui_reset(column,shift)){repaint();return 1;}
#endif
    if(column>2||!rear_ui_owns(1,0x10+column))return 0;
    if(confirm||column==0)return 1;
    unsigned ch=column-1;
    knob_focus=(int)column;
    rear_set_setting(ch,shift?REAR_LEVEL:REAR_PAN,shift?100:(ch?100:0));
    repaint();return 1;
}
int rear_ui_control_at(void *event,unsigned shift){
    unsigned cc=FIELD(event,8,unsigned char),value=FIELD(event,9,unsigned char);
#ifdef MPC_MULTI_INPUT_STAGE3
    if(sample_record_blocked_code(1,cc))return 1;
#endif
#ifdef MPC_MULTI_INPUT_STAGE3
    if(!music_ui_repeat_active()&&!music_ui_knob_fx_active()&&sample_record_ui_control(cc,value,shift)){repaint();return 1;}
#endif
    if(!rear_ui_owns(1,cc))return 0;
    if(cc==0x13)return 0;
    if((cc==0x10||cc==0x11||cc==0x12)&&!atomic_load(&open_panel)&&synth_keys_knobs()){
        rear_ui_keys_control(cc,value,shift);repaint();return 1;
    }
    if(cc==0x10&&!atomic_load(&open_panel)&&mixer_input_row_apply){
        /* Sample Record K1: input Source (Mic, Rear, USB, Resample, Synth); Shift+K1: Rear mode / USB mode. */
        unsigned src=(unsigned)rear_native_source();
        if(shift){
            if(src==5||src==6||src==7)mixer_input_row_apply(6,0,1,value); /* Rear mode stays on Shift+B2 (its pad choice lives there) */
        }else{
            unsigned before=src;
            mixer_input_row_apply(5,0,1,value);
            /* Leaving Rear: drop its pad targets and panel so no pad stays selected. */
            if(before==1&&rear_native_source()!=1){cancel_choice();rear_native_clear();if(atomic_load(&open_panel))close_panel();}
        }
        knob_focus=0;repaint();return 1;
    }
    if(confirm||(rear_native_busy()&&cc==0x10))return 1;
    if(cc==0x10&&!panel_on_record){knob_focus=0;if(mixer_input_row_apply)mixer_input_row_apply(1,0,1,value);}
    else if(cc==0x10&&panel_on_record){knob_focus=0;unsigned mode=1+adjusted(value,3);if(mode!=rear_setting(0,REAR_MODE)){cancel_choice();rear_set_setting(0,REAR_MODE,mode);rear_native_clear();}}
    else if(cc==0x11||cc==0x12){knob_focus=(int)(cc-0x10);rear_set_setting(cc-0x11,shift?REAR_LEVEL:REAR_PAN,adjusted(value,100));}
    repaint();return 1;
}
int rear_ui_control(void *event){return rear_ui_control_at(event,music_ui_shift_active());}
int rear_ui_pad_owns(void){
#ifdef MPC_MULTI_INPUT_STAGE3
    if(!music_ui_repeat_active()&&!music_ui_knob_fx_active()&&sample_record_ui_pad_owns())return 1;
#endif
    return atomic_load(&panel_on_record)&& !music_ui_repeat_active()&&!music_ui_knob_fx_active()&&atomic_load(&open_panel);}

int rear_ui_waiting_for_play(void){return to_seq_needs_play()&&rear_native_mic_waiting();}
void rear_ui_pad(unsigned pad,int down){
#ifdef MPC_MULTI_INPUT_STAGE3
    if(sample_record_ui_active()){sample_record_ui_pad(pad,down);repaint();return;}
#endif
    if(!down||pad>=16||!atomic_load(&open_panel)||!panel_on_record||confirm||rear_native_busy())return;
    int bank=step_native_browser_bank(-1);if(bank<0||bank>=8)return;
    unsigned target=(unsigned)bank*16+pad,mode=rear_setting(0,REAR_MODE);
    rear_native_clear();
    if(mode==REAR_DUAL){
        if(!waiting_right){rear_set_setting(0,REAR_TARGET,target);waiting_right=1;atomic_store(&selected_mask,1);repaint();return;}
        if(target==rear_setting(0,REAR_TARGET)){cancel_choice();return;}
        rear_set_setting(1,REAR_TARGET,target);atomic_store(&selected_mask,3);
    }else{
        rear_set_setting(mode==REAR_RIGHT,REAR_TARGET,target);atomic_store(&selected_mask,mask());
    }
    start_recording();
}
int rear_ui_light(unsigned pad,uint64_t *out){
#ifdef MPC_MULTI_INPUT_STAGE3
    if(!music_ui_repeat_active()&&!music_ui_knob_fx_active()&&sample_record_ui_light(pad,out))return 1;
#endif
    if(pad>=16||!rear_ui_pad_owns())return 0;
    unsigned lights=atomic_load(&bank_lights), bank=(lights>>16)-1;
    if(bank>=8)return 0;
    unsigned target=bank*16+pad;
    for(unsigned ch=0;ch<2;++ch)if((atomic_load(&selected_mask)&(1u<<ch))&&target==rear_setting(ch,REAR_TARGET)){
        if(waiting_right){*out=pad_light(atomic_load(&light_phase)%600<300?PAD_SELECT:0,1.f);return 1;}
        *out=pad_light(music_service_rgb((lights&(1u<<pad))?MUSIC_SERVICE_DANGER:MUSIC_SERVICE_FREE),1.f);
        return 1;
    }
    *out=pad_target_colour(target,(lights&(1u<<pad))!=0,0,0,0);
    return 1;
}
void rear_ui_fault(void){rear_record_cancel();
#ifdef MPC_MULTI_INPUT_STAGE3
sample_record_cancel();
#endif
atomic_store(&fault,1);}
