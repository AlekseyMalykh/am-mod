extern unsigned music_fx_view(void) __attribute__((weak));
static int plugin_graphics_on(void){return !music_fx_view||music_fx_view()!=0;}
extern const char *input_fx_status(void) __attribute__((weak));
extern unsigned music_levels_k1_octave(void) __attribute__((weak));
extern unsigned music_performance(unsigned,unsigned) __attribute__((weak));
#include "mixer_view.h"
#ifdef MPC_SAMPLE_LIVE_TUNER
#include "sample_live_tuner.h"
#endif
#include "repeat_toolbar.h"
#include "external_plugin_ui.h"
#include "external_plugin_runtime.h"
#include "synth.h"
#include "fader_curve.h"
extern unsigned music_mixer_fader_curve(void) __attribute__((weak));
#include "ui_choice_arrows.h"
#include "ui_list_geometry.h"
#include "rear_audio.h"
#ifdef MPC_MULTI_INPUT_STAGE1
#include "source_channel.h"
#include "source_input.h"
#endif
extern unsigned rear_setting(unsigned,unsigned) __attribute__((weak));
extern int rear_native_source(void) __attribute__((weak));
extern int rear_native_threshold(float *db) __attribute__((weak));
extern unsigned input_fx_mode(void) __attribute__((weak));
extern int workflow_synth_seq_target(unsigned*,uint64_t*) __attribute__((weak));
extern unsigned am_synth_record_mode_get(void) __attribute__((weak));
#include "fx_catalog.h"
#include "fx_own.h"
#include "fx_automation.h"
#include "synth_values.h"
#pragma weak pt_arr_auto_target_values
#include "fx_addon.h"
#include "compressor.h"
#include "shift_badge.h"
#include "spectrum_plot.h"
#include "spectrum_trace.h"
#include "fx_advanced.h"
#include "fx_guitar.h"
#include "mixer_sample_feedback.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char*channel_title(const struct mixer_view_state*s,const struct mixer_channel*c,char name[40]){
#ifdef MPC_MULTI_INPUT_STAGE2
    if(s->source_page&&s->source_page!=1){snprintf(name,40,"%s %s",source_input_name(rear_native_source?rear_native_source():-1),s->project->source_split?(s->source_page==2?"L":"R"):"Stereo");return name;}
#else
    (void)s;(void)name;
#endif
    return c->name;
}
#define BLACK 0xff000000u
#define WHITE 0xffffffffu
#define GREY 0xff9ba5b0u
#define DARK 0xff28313au
#include "ui_controls.h"
#define PANEL AM_UI_PANEL
#define SELECTED 0xff1c252eu
#define LINE 0xff36424du
#define WELL 0xff080d12u
#define BLUE 0xff71c1e8u
#define KEY 0xffb5a3ffu
#define SEND 0xffff4040u
#define AMBER 0xffffc247u
static void rect(const struct resample_painter*p,int x,int y,int w,int h,uint32_t c)
{
    if(w>0&&h>0)p->rect(p->user,x,y,w,h,c);
}
static void text(const struct resample_painter*p,const char*s,int x,int y,int w,int h,unsigned size,uint32_t c,int centre)
{
    p->text(p->user,s,x,y,w,h,size,c,centre);
}
static void track_title(const struct resample_painter*p,const char*name,int x,int y,int w,int h,
                        unsigned size,uint32_t ink,int centred,uint64_t elapsed)
{
    /* Draw only complete UTF-8 glyphs inside the viewport while scrolling. */
    const unsigned char*start[MIXER_NAME_BYTES+8];
    int offsets[MIXER_NAME_BYTES+9]={0};
    unsigned count=0;
    const unsigned char*next=(const unsigned char*)name;
    while(*next&&count<MIXER_NAME_BYTES+8){
        start[count]=next++;
        while((*next&0xc0)==0x80)++next;
        unsigned ch=*start[count];
        int advance=(int)(size*(ch<128&&strchr(" ilI.,'!",(int)ch)?.36:
                                      ch<128&&strchr("MWmw",(int)ch)?.82:.65));
        offsets[count+1]=offsets[count]+advance;
        ++count;
    }
    int length=offsets[count];
    if(length<=w){text(p,name,x,y,w,h,size,ink,centred);return;}
    uint64_t travel=(uint64_t)(length-w+5)*53;
    uint64_t phase=elapsed%(travel+2600);
    int scroll=phase<1700?0:phase>=1700+travel?length-w+5:(int)((phase-1700)/53);
    for(unsigned i=0;i<count;++i){
        int pos=offsets[i]-scroll,advance=offsets[i+1]-offsets[i];
        if(pos<0||pos+advance>w)continue;
        const unsigned char*end=i+1<count?start[i+1]:next;
        char glyph[5]={0};
        if(end-start[i]>4)continue;
        memcpy(glyph,start[i],(size_t)(end-start[i]));
        text(p,glyph,x+pos,y,advance,h,size,ink,1);
    }
}
static void border(const struct resample_painter*p,int x,int y,int w,int h,uint32_t c)
{
    rect(p,x,y,w,1,c);rect(p,x,y+h-1,w,1,c);rect(p,x,y,1,h,c);rect(p,x+w-1,y,1,h,c);
}
int mixer_view_gain_y(float db)
{
    if(!isfinite(db))return 177;
    if(db<-60)db=-60;
    if(db>6)db=6;
    return db>0?114-(int)lroundf(db*2):114+(int)lroundf(-db);
}
float mixer_view_gain_db(int y)
{
    if(y>=177)return -INFINITY;
    if(y<=102)return 6;
    if(y<=114)return (114-y)*.5f;
    return y>=174?-60.f:(float)(114-y);
}
static void pan(char*out,size_t size,float position)
{
    int percent=(int)lroundf(position*100);
    if(!percent)snprintf(out,size,"C");
    else snprintf(out,size,"%c%d",percent<0?'L':'R',percent<0?-percent:percent);
}
static int available(const struct mixer_view_state*s,unsigned bus)
{
    return s->meter&&s->meter->epoch==s->epoch&&s->now_ms>=s->meter_ms&&s->now_ms-s->meter_ms<=250&&
        (s->meter->valid_mask&(1u<<bus));
}
static void level_text(char*out,size_t size,float db)
{
    if(db==0)db=0.f;
    if(!isfinite(db))snprintf(out,size,"OFF");else snprintf(out,size,"%+.1f dB",(double)db);
}
/* Vertical stereo meter (two bars) in [x,x+w) x [y,y+h). */
static void vmeter(const struct mixer_view_state*s,unsigned bus,int x,int y,int w,int h,const struct resample_painter*p)
{
    rect(p,x,y,w,h,WELL);
    if(!available(s,bus)){text(p,"N/A",x-6,y+h/2-6,w+12,12,8,GREY,1);return;}
    int bar=(w-1)/2;
    for(unsigned c=0;c<2;++c){float db=mixer_meter_dbfs(s->meter->peak[bus][c]);
        int fill=isfinite(db)?(int)lroundf((fmaxf(-60,fminf(0,db))+60)*h/60):0;
        int left=x+(int)c*(bar+1);
        rect(p,left,y,bar,h,DARK);
        if(fill>0)rect(p,left,y+h-fill,bar,fill,(s->meter->clip_mask&(1u<<bus))?SEND:AMBER);
        for(int db=12;db<60;db+=12)rect(p,left,y+db*h/60,bar,1,WELL);}
}
extern void input_fx_peak(float*left,float*right) __attribute__((weak));
static void input_meter(int x,int y,int w,int h,const struct resample_painter*p)
{
    float peak[2]={0,0};
    if(input_fx_peak)input_fx_peak(peak,peak+1);
    rect(p,x,y,w,h,WELL);
    int bar=(w-1)/2;
    for(unsigned c=0;c<2;++c){
        float db=mixer_meter_dbfs(peak[c]);
        int fill=isfinite(db)?(int)lroundf((fmaxf(-60,fminf(0,db))+60)*h/60):0;
        int left=x+(int)c*(bar+1);
        rect(p,left,y,bar,h,DARK);
        if(fill>0)rect(p,left,y+h-fill,bar,fill,db>-1.f?SEND:AMBER);
        for(int d=12;d<60;d+=12)rect(p,left,y+d*h/60,bar,1,WELL);
    }
}
static void send_meter(const struct mixer_view_state*s,unsigned track,
                       int x,int y,int h,const struct resample_painter*p)
{
    if(track>=MIXER_TRACKS)return;
    int receiving=available(s,track)&&(s->meter->return_mask&(1u<<track));
    rect(p,x,y,2,h,receiving?0xff351619u:WELL);
    if(!receiving)return;
    float db=mixer_meter_dbfs(s->meter->return_peak[track]);
    if(!isfinite(db))return;
    int height=(int)lroundf(fmaxf(0,fminf(60,db+60))*h/60);
    if(height)rect(p,x,y+h-height,2,height,SEND);
}
static void pan_bar(float position,int x,int y,int w,const struct resample_painter*p)
{
    int centre=x+w/2;if(!(position>=-1))position=-1;if(position>1)position=1;
    int at=centre+(int)lroundf(position*(float)(w/2-1));
    rect(p,x,y,w,8,WELL);rect(p,x,y+3,w,2,DARK);rect(p,centre,y,1,8,GREY);
    if(at<centre)rect(p,at,y+2,centre-at,4,AMBER);else if(at>centre)rect(p,centre+1,y+2,at-centre,4,AMBER);
    rect(p,at-1,y,3,8,WHITE);
}
static int rail_y(float db,int top,int height)
{
    /* Same law as the classic strip: 0 dB at 1/6 from the top, +6 at top,
     * -60 near the bottom, Off at the bottom. */
    if(!isfinite(db))return top+height-1;
    if(db>6)db=6;
    if(db< -60)db=-60;
    int unity=top+height/6;
    if(db>=0)return unity-(int)lroundf(db*(float)(unity-top)/6.f);
    return unity+(int)lroundf(-db*(float)(top+height-3-unity)/60.f);
}
static void fader_rail(float db,int selected,int focused,int x,int y,int h,int cap,const struct resample_painter*p)
{
    static const float marks[]={6,0,-6,-12,-24,-36,-60};
    rect(p,x-2,y,5,h,0xff303236u);
    rect(p,x-1,y+1,3,h-2,0xff090a0bu);
    for(unsigned i=0;i<sizeof(marks)/sizeof(marks[0]);++i){
        int mark=rail_y(marks[i],y,h);
        rect(p,x-(i==1?10:8),mark,i==1?6:4,1,i==1?0xffa5a8adu:0xff44474cu);
    }

    int t=rail_y(db,y,h);
    if(t<y+4)t=y+4;
    if(t>y+h-5)t=y+h-5;
    int left=x-cap/2;
    rect(p,left,t-4,cap,9,0xff111214u);
    rect(p,left+1,t-3,cap-2,7,focused?AMBER:selected?0xffaa783bu:0xff787d84u);
    rect(p,left+1,t-3,cap-2,1,focused?0xffffe7bfu:selected?0xffffcf81u:0xffcdd0d4u);
    rect(p,left+2,t-1,cap-4,1,0xff414246u);
    rect(p,left+2,t+1,cap-4,1,0xff414246u);
    rect(p,left+2,t,cap-4,1,focused?0xff302412u:selected?0xffffe7bf:WHITE);
    rect(p,left+1,t+3,cap-2,1,0xff38393bu);
}
static void mixer_key(const struct resample_painter*p,const char*label,int x,int y,int w,int h,
                      unsigned size,uint32_t ink,int lit)
{
    if(!*label)return;
    /* Leave the shared transport strip clear; retain the physical top-key
     * hit areas and the channel heading below y20. */
    if(y==1&&h==18){y=5;h=15;}
    rect(p,x,y,w,h,lit?SELECTED:0xff202020u);
    rect(p,x,y+h-1,w,1,lit?ink:LINE);
    text(p,label,x+2,y,w-4,h-1,size,ink,1);
}
static uint32_t fx_ink(const struct mixer_channel*c)
{
    if(!c->fx.count)return GREY;
    if(!c->fx_bypass){
        for(unsigned i=0;i<c->fx.count;++i)
            if(!c->fx.stage[i].bypass)return AMBER;
    }
    return 0xff000000u|MIXER_MUTE_RGB;
}
/* Keep project/Scene settings intact and overlay the values heard at the
 * current playback position on the Mixer readouts and controls. */
static void resolve_display_mix(const struct mixer_view_state*s,struct mixer_mix out[MIXER_TRACKS])
{
    mixer_scene_resolve(s->project,s->part_id,out);
    for(unsigned i=0;i<MIXER_TRACKS;++i){
        const struct am_auto_mix*a=&s->automation[i];
        if(a->switch_mask&1u)out[i].mute=a->mute;
        if(a->switch_mask&2u)out[i].solo=a->solo;
        if(a->mask&(1u<<AM_AUTO_LEVEL))out[i].level_db=a->value[AM_AUTO_LEVEL];
        if(a->mask&(1u<<AM_AUTO_PAN))out[i].pan=a->value[AM_AUTO_PAN];
    }
}
/* Grid cell of one Track: colour strip, Pan (top left), Fader (left),
 * meter (centre, full height), letter and S/M/fx (right). */
static void cell(const struct mixer_view_state*s,unsigned track,int x,int y,const struct resample_painter*p)
{
    const int w=80,h=77;
    const struct mixer_channel*c=s->project->track+track;
    struct mixer_mix resolved[8];resolve_display_mix(s,resolved);const struct mixer_mix*m=resolved+track;
    int selected=!s->master&&(s->selected&(1u<<track));
    rect(p,x,y,w,h,BLACK);
    rect(p,x+2,y+1,w-4,h-2,selected?SELECTED:PANEL);
    if(selected)border(p,x+2,y+1,w-4,h-2,s->primary==track?AMBER:GREY);
    rect(p,x+4,y+3,w-8,2,0xff000000u|c->colour);
    pan_bar(m->pan,x+5,y+8,34,p);
    fader_rail(m->level_db,selected,selected&&s->cursor==PARAM_LEVEL&&!s->name_edit,x+14,y+20,h-26,14,p);
    vmeter(s,track,x+34,y+18,12,h-24,p);
    send_meter(s,track,x+22,y+20,h-26,p);
    char letter[2]={(char)('A'+track),0};
    text(p,letter,x+50,y+6,26,22,23,s->primary==track&&!s->master?AMBER:WHITE,1);
    mixer_key(p,"S",x+53,y+27,20,13,10,m->solo?(0xff000000u|MIXER_SOLO_RGB):GREY,m->solo);
    mixer_key(p,"M",x+53,y+40,20,13,10,m->mute?(0xff000000u|MIXER_MUTE_RGB):GREY,m->mute);
    mixer_key(p,"fx",x+53,y+53,20,13,10,fx_ink(c),c->fx.count!=0);
    unsigned destination=s->project->send_to[track];
    if(destination){
        char to[2]={(char)('A'+destination-1),0};
        text(p,to,x+52,y+65,22,11,10,m->send>0?AMBER:GREY,1);
    }
#ifdef MPC_MULTI_INPUT_STAGE2
    {char sources[8]={0};unsigned n=0;if(destination){sources[n++]=(char)('A'+destination-1);sources[n++]='.';}
     for(unsigned i=0;i<MIXER_SOURCES;++i){int active=i==0||(s->project->source_split?i>=2:i==1);if(active&&s->project->source_output[i]==track+1&&n<sizeof(sources)-1)sources[n++]=i==0?'S':i==1?'I':i==2?'L':'R';}
     if(n>(destination?2u:0u)){rect(p,x+49,y+65,28,11,PANEL);text(p,sources,x+49,y+65,28,11,8,AMBER,1);}}
#endif
}
#ifdef MPC_MULTI_INPUT_STAGE2
static void source_strip_meter(unsigned id,int x,const struct resample_painter*p){
    float peak[2];source_channel_peaks(id,peak);for(unsigned ch=0;ch<2;++ch){float dbfs=peak[ch]>0?20.f*log10f(peak[ch]):-60;int h=(int)lroundf(fmaxf(0,fminf(1,(dbfs+60)/60))*86);rect(p,x+46+(int)ch*7,106,6,86,DARK);if(h)rect(p,x+46+(int)ch*7,192-h,6,h,dbfs>=0?SEND:AMBER);}
}
/* One post-FX peak per instrument, rendered on the same dB scale as the Mixer. */
static void synth_meter(float peak,int x,int y,int w,int h,const struct resample_painter*p){
    float db=mixer_meter_dbfs(peak);
    int fill=isfinite(db)?(int)lroundf((fmaxf(-60,fminf(0,db))+60)*h/60):0;
    rect(p,x,y,w,h,DARK);
    if(fill>0)rect(p,x,y+h-fill,w,fill,peak>=1.f?SEND:AMBER);
    for(int mark=12;mark<60;mark+=12)rect(p,x,y+mark*h/60,w,1,WELL);
}
#endif
void mixer_view_channel_strip(const struct mixer_view_state*s,unsigned track,int x,int width,const struct resample_painter*p)
{
#ifdef MPC_MULTI_INPUT_STAGE2
    if(s->source_page&&!s->synth_fx_shared){unsigned id=s->source_page==1?0:s->project->source_split?(s->source_page==3?3:2):1;const struct mixer_channel*c=s->project->source+id;const struct mixer_mix*m=&c->mix;
        rect(p,x,36,80,162,BLACK);rect(p,x+3,37,74,158,PANEL);rect(p,x+3,37,74,2,0xff000000u|c->colour);
        char source_name[32];snprintf(source_name,sizeof source_name,id==0?"Synth":"%s %s",source_input_name(rear_native_source?rear_native_source():-1),id==1?"ST":id==2?"L":"R");
        text(p,source_name,x+5,43,70,28,16,WHITE,1);
        char db[24];level_text(db,sizeof db,m->level_db);text(p,db,x+2,76,76,14,11,WHITE,1);pan_bar(m->pan,x+8,93,64,p);fader_rail(m->level_db,1,0,x+22,106,86,18,p);
        source_strip_meter(id,x,p);
        mixer_key(p,"S",x+62,114,16,15,10,m->solo?(0xff000000u|MIXER_SOLO_RGB):GREY,m->solo);
        mixer_key(p,"M",x+62,134,16,15,10,m->mute?SEND:GREY,m->mute);mixer_key(p,"fx",x+62,154,16,15,10,fx_ink(c),c->fx.count!=0);
        unsigned output=s->project->source_output[id];char name[2]={output?(char)('A'+output-1):'M',0};text(p,name,x+62,174,16,14,11,AMBER,1);return;
    }
#endif
    /* Left area on PAD FX / KNOB FX: big name (A-H or MSTR), Fader, meter. */
    (void)width;
    const struct mixer_channel*synth=NULL;
    unsigned synth_output=0;
#ifdef MPC_MULTI_INPUT_STAGE2
    synth=s->synth_fx_shared?mixer_view_selected(s):s->synth_fx_channel;
    if(synth){track=8;synth_output=s->synth_fx_output;}
#endif
    const struct mixer_channel*c=synth?synth:track<8?s->project->track+track:s->master==2?&s->project->input:&s->project->master;
    struct mixer_mix resolved[8];const struct mixer_mix*m=track<8?(resolve_display_mix(s,resolved),resolved+track):&c->mix;
    rect(p,x,36,80,162,BLACK);
    rect(p,x+3,37,74,158,PANEL);
    rect(p,x+3,37,74,2,0xff000000u|c->colour);
    char name[8],stock[12];
    if(track<8)snprintf(name,sizeof(name),"%c",'A'+track);else snprintf(name,sizeof(name),s->master==2?"INPUT":"MSTR");
    snprintf(stock,sizeof(stock),"Track %c",'A'+track);
    int custom=synth||(track<8&&strcmp(c->name,stock)!=0);
#ifdef MPC_MULTI_INPUT_STAGE2
    if(synth)snprintf(name,sizeof name,"S%u",s->synth_shortcut_row%3+1);
#endif
    if(custom)text(p,name,x+7,41,16,12,10,0xff000000u|c->colour,1);
    track_title(p,custom?c->name:name,x+5,custom?53:43,70,custom?23:32,custom?19:track<8?34:21,WHITE,1,s->name_elapsed);
    int level_focus=s->page==MIXER_ASSIGN&&s->cursor==PARAM_LEVEL;
    char db[24];level_text(db,sizeof(db),m->level_db);text(p,db,x+2,76,76,14,11,level_focus?AMBER:WHITE,1);
    pan_bar(m->pan,x+8,93,64,p);
    fader_rail(m->level_db,1,level_focus,x+22,106,86,18,p);
#ifdef MPC_MULTI_INPUT_STAGE2
    if(s->synth_fx_shared)source_strip_meter(0,x,p);
    else if(synth)synth_meter(s->synth_fx_peak,x+46,106,14,86,p);
    else
#endif
    if(s->master!=2)vmeter(s,track<8?track:9,x+46,106,14,86,p);
    else input_meter(x+46,106,14,86,p);
    if(track<8)send_meter(s,track,x+32,106,86,p);
    if(track<8||synth){
        mixer_key(p,"S",x+62,114,16,15,10,m->solo?(0xff000000u|MIXER_SOLO_RGB):GREY,m->solo);
        mixer_key(p,"M",x+62,134,16,15,10,m->mute?(0xff000000u|MIXER_MUTE_RGB):GREY,m->mute);
    }
    if(s->master==2)mixer_key(p,"M",x+62,134,16,15,10,m->mute?(0xff000000u|MIXER_MUTE_RGB):GREY,m->mute);
    mixer_key(p,"fx",x+62,154,16,15,10,fx_ink(c),c->fx.count!=0);
    if(synth){
        char dest[2]={synth_output?(char)('A'+synth_output-1):'M',0};
        text(p,dest,x+62,170,16,14,11,AMBER,1);return;
    }
    unsigned destination=track<8?s->project->send_to[track]:0;
    if(destination){
        char to[2]={(char)('A'+destination-1),0};
        text(p,to,x+62,170,16,14,11,m->send>0?AMBER:GREY,1);
    }
}
void mixer_view_overview(const struct mixer_view_state*s,const struct resample_painter*p)
{
    /* Bottom row A-D, top row E-H. */
    for(unsigned i=0;i<8;++i)cell(s,i,(int)(i%4)*80,i<4?121:44,p);
}
static void master_fader(const struct mixer_view_state*s,const struct resample_painter*p,int x,int w)
{
    float db=s->project->master.mix.level_db;
    /* Match the physical fader taper: Off, -60 dB, unity, +6 dB. */
    int travel=w-8,unity=(int)lroundf(travel*103.f/127.f);
    int position=0;
    if(isfinite(db)){
        if(db<0)position=1+(int)lroundf((unity-1)*(db+60.f)/60.f);
        else position=unity+(int)lroundf((travel-unity)*db/6.f);
    }
    rect(p,x,38,w,2,0xff3b3b3bu);
    rect(p,x+4+unity,35,1,8,GREY);
    int left=x+position;
    rect(p,left,35,8,8,BLACK);
    uint32_t ink=s->master?(s->cursor==PARAM_LEVEL?AMBER:0xffaa783bu):0xff787d84u;
    rect(p,left+1,36,6,6,ink);
    rect(p,left+3,37,1,4,s->master&&s->cursor==PARAM_LEVEL?0xff302412u:WHITE);
}
static void header(const struct mixer_view_state*s,const struct resample_painter*p)
{
    rect(p,0,0,320,s->page==MIXER_OVERVIEW?44:36,BLACK);
    /* B1 B2 B3 functions on top (no "B1" text in the names). */
    int sub=s->page==MIXER_ASSIGN||s->page==MIXER_INSPECT||s->page==MIXER_KNOB_FX;
    int soloed=0;struct mixer_mix all[8];resolve_display_mix(s,all);
    if(!s->master)for(unsigned i=0;i<8;++i)if(s->selected&(1u<<i))soloed|=all[i].solo;
#ifdef MPC_MULTI_INPUT_STAGE2
    if(s->source_page||s->synth_fx_channel)soloed=mixer_view_selected(s)->mix.solo;
#endif
    const char*names[3]={sub?"Back":"Exit",s->page==MIXER_OVERVIEW?"Route":"","Solo"};
    int lit[3]={0,0,soloed},off=s->page==MIXER_INSPECT||s->page==MIXER_KNOB_FX;
    if(s->page==MIXER_KNOB_FX&&s->fx_editing){
        names[1]=s->shifted?"Chain Bypass":"Bypass";
        const struct mixer_channel*ch=mixer_view_selected(s);
        lit[1]=s->shifted?ch->fx_bypass!=0:(s->fx_slot<ch->fx.count?ch->fx.stage[s->fx_slot].bypass:s->fx_slot==MIXER_COMP_SLOT&&s->comp.bypass);
        names[2]=s->shifted?"Paste":"Solo";
        lit[2]=s->shifted?0:soloed;
        off=0;
    }
    if(s->page==MIXER_INSPECT){
        static const char *previous[]={"< Sidechain","< Pads","< Sends"};
        static const char *next[]={"Sends >","Sidechain >","Pads >"};
        unsigned tab=s->route_tab<MIXER_ROUTE_TABS?s->route_tab:0;
        names[1]=previous[tab];names[2]=next[tab];lit[2]=0;off=0;
    }
    if(s->page==MIXER_ASSIGN){
        names[1]=s->shifted?"":s->pad_lock?"Pad Lock: On":"Pad Lock: Off";
    }
    if(s->page==MIXER_KNOB_FX&&s->fx_parameters){
        names[0]="FX List";names[1]="Bypass";
        const struct mixer_channel*ch=mixer_view_selected(s);
        lit[1]=s->fx_slot<ch->fx.count&&ch->fx.stage[s->fx_slot].bypass;
        if(s->shifted){names[1]="Chain Bypass";lit[1]=ch->fx_bypass!=0;names[2]="Paste";lit[2]=0;}
        else if(s->fx_slot<ch->fx.count&&ch->fx.stage[s->fx_slot].kind==FX_STAGE_NATIVE){
            names[2]=s->fx_grid?(s->fx_illustrated&&plugin_graphics_on()?"Skin":"Classic"):"Params";lit[2]=off=0;
        }
        else if(s->fx_slot<ch->fx.count&&ch->fx.stage[s->fx_slot].kind==FX_STAGE_EXTERNAL){names[2]=!plugin_graphics_on()?"Graphics Off":am_external_ui_author_mode?(am_external_ui_author_mode(ch->fx.stage[s->fx_slot].external_state)?"Params":"Skin"):"Skin / Params";lit[2]=0;}

    }
    if(s->page==MIXER_KNOB_FX&&s->fx_parameters&&s->master&&s->fx_slot==MIXER_COMP_SLOT&&s->comp.visible){
        names[1]="Bypass";lit[1]=s->comp.bypass!=0;
        names[2]=s->comp.type?"Type: Opto":"Type: Duck";lit[2]=0;off=0;
    }
    if(s->page==MIXER_KNOB_FX&&s->fx_catalog){names[0]="FX List";names[1]="Search";names[2]="";lit[1]=lit[2]=0;}
    if(s->page==MIXER_KNOB_FX&&s->shifted){
        names[1]="Chain Bypass";names[2]="Paste";
        lit[1]=mixer_view_selected(s)->fx_bypass!=0;lit[2]=0;off=0;
    }
    int input_tabs=s->master==2&&s->page==MIXER_KNOB_FX&&!s->fx_parameters&&!s->fx_catalog&&!s->fx_delete&&!s->name_edit;
    if(input_tabs){
        const char*tab[3]={"Back",s->shifted?"Chain Bypass":"FX",s->shifted?"Paste":"ROUTE"};
        for(unsigned i=0;i<3;++i){int x=am_ui_x(i),w=am_ui_w(i);
            if(i==2){if(s->sequence_muted)w-=25;if(s->automation_armed)w-=20;}
            int on=s->shifted?(i==1&&s->project->input.fx_bypass!=0):(i>0&&s->input_tab==i);
            uint32_t ink=s->shifted?(on?SEND:i==0?WHITE:GREY):on?AMBER:WHITE;
            mixer_key(p,tab[i],x+2,1,w-4,18,strlen(tab[i])>10?(i==2&&s->sequence_muted?10:12):14,ink,on);}
    }
    if(s->name_edit){names[0]="Cancel";names[1]=s->shifted?"Clear":"Erase";names[2]=s->name_title&&s->name_title[0]=='F'?"Find":"Save";lit[1]=lit[2]=off=0;}
    else if(s->shifted&&s->page==MIXER_OVERVIEW){names[1]="Rename";names[2]="Clear Solo";lit[2]=0;}
    for(unsigned i=0;i<3&&!input_tabs;++i){int x=am_ui_x(i),w=am_ui_w(i);
        if(i==2){if(s->sequence_muted)w-=25;if(s->automation_armed)w-=20;}
        uint32_t active=i==1?(0xff000000u|MIXER_MUTE_RGB):(s->shifted&&s->page==MIXER_KNOB_FX?SEND:0xff000000u|MIXER_SOLO_RGB);
        int gates=!s->source_page&&!s->name_edit&&!s->shifted&&(s->page==MIXER_OVERVIEW||s->page==MIXER_ASSIGN||s->page==MIXER_KNOB_FX);
        uint32_t ink=i&&(off||(i==2&&(s->master&&gates)))?GREY:lit[i]?active:i==2&&gates?GREY:WHITE;
        mixer_key(p,names[i],x+2,1,w-4,18,strlen(names[i])>10?(i==2&&s->sequence_muted?10:12):14,ink,lit[i]);}
    if(s->sequence_muted)text(p,"SM",294,5,24,15,12,0xffff4747u,1);
    unsigned group=0;for(unsigned i=0;i<8;++i)if(s->selected&(1u<<i))++group;
    int overview=s->page==MIXER_OVERVIEW&&!s->name_edit;
    if(overview){
        char db[24];
        const struct mixer_mix*m=s->master?&s->project->master.mix:all+s->primary;
        const char*name=s->master?s->project->master.name:s->project->track[s->primary].name;
        level_text(db,sizeof(db),m->level_db);
        const unsigned heading_size=19;
        rect(p,4,23,2,17,0xff000000u|(s->master?s->project->master.colour:s->project->track[s->primary].colour));
        if(s->message&&*s->message)track_title(p,s->message,10,20,120,24,12,AMBER,0,s->name_elapsed);
        else{
            track_title(p,name,10,20,group>1?93:120,24,heading_size,WHITE,0,s->name_elapsed);
            if(group>1){
                char count[]="Р В Р’В Р вЂ™Р’В Р В РІР‚в„ўР вЂ™Р’В Р В Р’В Р В РІР‚В Р В Р’В Р Р†Р вЂљРЎв„ўР В Р Р‹Р РЋРІвЂћСћР В Р’В Р вЂ™Р’В Р В Р’В Р Р†Р вЂљР’В Р В Р’В Р вЂ™Р’В Р В Р вЂ Р В РІР‚С™Р РЋРІвЂћСћР В Р’В Р В РІР‚В Р В Р’В Р Р†Р вЂљРЎв„ўР В Р Р‹Р РЋРЎв„ў0";count[sizeof(count)-2]=(char)('0'+group);
                rect(p,105,24,25,16,SELECTED);
                text(p,count,105,24,25,16,10,AMBER,1);
            }
        }
        text(p,db,133,20,73,24,heading_size,s->cursor==PARAM_LEVEL?AMBER:WHITE,1);
        rect(p,208,22,1,17,DARK);
    }
    if(s->page==MIXER_KNOB_FX&&s->fx_parameters){
        char db[24];
        level_text(db,sizeof(db),s->source_page?mixer_view_selected(s)->mix.level_db:s->master?s->project->master.mix.level_db:all[s->primary].level_db);
        text(p,s->master==2?"INPUT":"FADER",8,20,45,15,10,GREY,0);
        text(p,s->master==2?"Mic / USB / Rear":db,57,20,94,15,s->master==2?9:13,WHITE,0);
    }
    int x=overview?245:204,w=overview?71:112;
    text(p,"MSTR",overview?211:160,20,overview?33:40,15,11,s->master?AMBER:GREY,1);
    rect(p,x,22,w,11,BLACK);
    if(available(s,9))for(unsigned c=0;c<2;++c){
        float v=mixer_meter_dbfs(s->meter->peak[9][c]);
        int fill=isfinite(v)?(int)lroundf((fmaxf(-60,fminf(0,v))+60)*w/60):0;
        rect(p,x,22+(int)c*6,w,5,DARK);
        if(fill>0)rect(p,x,22+(int)c*6,fill,5,(s->meter->clip_mask&(1u<<9))?SEND:AMBER);
    }else text(p,"N/A",x,21,w,13,8,GREY,1);
    if(overview){
        /* FX lamp under MSTR, same as the Track cells: lit when the Master chain holds an effect. */
        const struct mixer_channel*master=&s->project->master;
        mixer_key(p,"fx",215,31,24,12,10,fx_ink(master),master->fx.count!=0);
        master_fader(s,p,x,w);
    }
#ifdef MPC_MULTI_INPUT_STAGE2
    if(s->synth_fx_channel||s->synth_fx_shared){
        rect(p,0,20,320,16,BLACK);
        char title[80];
        snprintf(title,sizeof title,"Synth %u  %s%s",s->synth_shortcut_row+1,s->synth_audition?"Keys  ":"",
                 s->synth_fx_shared?"Shared Input FX":s->synth_fx_channel->name);
        text(p,title,8,20,304,16,12,AMBER,0);
    }
#endif
}
static void knob_cell(const struct resample_painter*p,unsigned column,const char*label,
                      const char*value,int focused,unsigned alternate)
{
    uint32_t ink=focused?AMBER:*label?WHITE:GREY;
    am_ui_knob(p,column,label,value,alternate,focused?AM_UI_FOCUS:PANEL,
               focused?AMBER:LINE,focused?AMBER:GREY,ink);
    if(alternate)SHIFT_BADGE_COLOURED(p->rect,p->user,(int)column*106+94,200,
                                       alternate==2?0xffff4747u:WHITE);
}
static void knob_scale(const struct resample_painter*p,unsigned column,double value,int bipolar)
{
    int x=column==2?217:4+(int)column*106,w=column==2?99:98;
    int start=bipolar?w/2:0;
    double position=fmax(0,fmin(1,value));
    int end=(int)lround(position*w);
    rect(p,x,235,w,2,0xff3b3b3bu);
    if(end<start)rect(p,x+end,235,start-end,2,AMBER);
    if(end>start)rect(p,x+start,235,end-start,2,AMBER);
    if(bipolar)rect(p,x+start,234,1,4,WHITE);
}
/* HS author's charcoal knobs, light pointer and coloured value arc. The
 * normalized position comes from the same mapped parameter as its readout. */
static void hs_knob_cell(const struct resample_painter*p,unsigned column,const char*label,
                         const char*value,unsigned alternate,float position,uint32_t accent)
{
    int x=(int)column*106,w=column==2?108:106,cx=x+18,cy=220;
    rect(p,x+2,198,w-4,40,0xff1e1e1eu);
    rect(p,x+2,198,w-4,1,0xff47474bu);
    text(p,label,x+34,200,w-38-(alternate?10:0),12,strlen(label)>11?9:10,0xffc7c9ceu,0);
    if(alternate)SHIFT_BADGE_COLOURED(p->rect,p->user,x+94,200,WHITE);
    text(p,value,x+34,212,w-38,17,strlen(value)>9?10:13,WHITE,0);
    if(!*label)return;
    position=fmaxf(0,fminf(1,position));
    for(int i=0;i<34;++i){float a=2.3561945f+(float)i*4.712389f/33;
        rect(p,cx+(int)(cosf(a)*13),cy+(int)(sinf(a)*13),2,2,i<=(int)(position*33)?accent:0xff414146u);}
    for(int yy=-9;yy<=9;++yy){int dx=(int)sqrtf((float)(81-yy*yy));
        rect(p,cx-dx,cy+yy,dx*2+1,1,yy< -5?0xff434348u:0xff2b2b30u);}
    float angle=2.3561945f+position*4.712389f;
    for(int i=3;i<9;++i)rect(p,cx+(int)(cosf(angle)*i),cy+(int)(sinf(angle)*i),2,2,0xffe6e7ebu);
}
static void knob_steps(const struct resample_painter*p,unsigned column,int selected,
                       unsigned count,uint32_t ink)
{
    int x=column==2?217:4+(int)column*106,w=column==2?99:98;
    for(unsigned i=0;i<count;++i){
        int a=(int)i*w/(int)count,b=(int)(i+1)*w/(int)count;
        rect(p,x+a,235,b-a-1,2,(int)i==selected?ink:0xff3b3b3bu);
    }
}
static void input_route_rows(const struct mixer_view_state*,const struct resample_painter*);
static void rec_values(unsigned*point,unsigned*track,unsigned*wet);
static void route_row(const struct mixer_view_state*s,unsigned row,char*lab,unsigned labn,char*val,unsigned valn);
static int tuner_read(char*out,unsigned n,double*cents);
static void footer(const struct mixer_view_state*s,const struct resample_painter*p)
{
    rect(p,0,198,320,42,BLACK);
    struct mixer_mix resolved[8];
    resolve_display_mix(s,resolved);
    const struct mixer_mix*m=s->master?&s->project->master.mix:resolved+s->primary;
    char value[32];
    pan(value,sizeof(value),m->pan);
    knob_cell(p,0,"Pan",value,s->cursor==PARAM_PAN,0);
    knob_scale(p,0,(m->pan+1)*.5,1);
    if(s->master)knob_cell(p,1,"","",0,0);
    else if(s->shifted){
        unsigned destination=s->project->send_to[s->primary];
        if(destination)snprintf(value,sizeof(value),"Track %c",'A'+destination-1);
        else snprintf(value,sizeof(value),"Off");
        knob_cell(p,1,"Send To",value,s->cursor==PARAM_SEND,2);
        knob_steps(p,1,(int)mixer_routing_index(mixer_send_excluded(s->project,s->selected),destination),mixer_routing_choice_count(mixer_send_excluded(s->project,s->selected)),AMBER);
    }else{
        snprintf(value,sizeof(value),"%.0f%%",m->send*100.f);
        knob_cell(p,1,"Send",value,s->cursor==PARAM_SEND,1);
        knob_scale(p,1,m->send,0);
    }
    const char*name=s->master?"Green":mixer_colour_name(s->project->track[s->primary].colour);
    knob_cell(p,2,"Colour",name?name:"Custom",s->cursor==PARAM_COLOUR,0);
    if(!s->master){
        uint32_t colour=s->project->track[s->primary].colour;
        int index=mixer_colour_index(colour);
        if(index>=0)knob_steps(p,2,index,mixer_colour_count(),0xff000000u|colour);
        else rect(p,217,235,99,2,0xff000000u|colour);
    }
}
static void plot_sample(const struct resample_painter*p,int x,int y,int previous,uint32_t ink)
{
    int top=y<previous?y:previous;
    rect(p,x,top,2,abs(y-previous)+1,ink);
}
static void fx_spectrum(const struct resample_painter*p,const float*pcm,double rate,
                        int left,int top,int width,int height,uint32_t ink)
{
    float re[MIXER_FX_MONITOR_FRAMES],im[MIXER_FX_MONITOR_FRAMES]={0};
    for(unsigned i=0;i<MIXER_FX_MONITOR_FRAMES;++i){
        float w=.5f-.5f*(float)cos(6.283185307179586*i/(MIXER_FX_MONITOR_FRAMES-1));
        re[i]=pcm[i]*w;
    }
    spectrum_fft(re,im,MIXER_FX_MONITOR_FRAMES);
    int previous_y=-1;
    for(int x=0;x<width;++x){
        float db=spectrum_column(re,im,MIXER_FX_MONITOR_FRAMES,rate,x,width);
        spectrum_trace_column(p,left+x,top,height,db,&previous_y,ink);
    }
}
static void fx_stereo_spectrum(const struct resample_painter*p,const float*mono,const float*right,unsigned stereo,double rate,int left,int top,int width,int height,uint32_t ink){
    if(!stereo){fx_spectrum(p,mono,rate,left,top,width,height,ink);return;}
    float re[MIXER_FX_MONITOR_FRAMES],im[MIXER_FX_MONITOR_FRAMES],rr[MIXER_FX_MONITOR_FRAMES],ri[MIXER_FX_MONITOR_FRAMES];
    spectrum_stereo_power(mono,right,MIXER_FX_MONITOR_FRAMES,re,im,rr,ri);
    int previous_y=-1;
    for(int x=0;x<width;++x){float db=spectrum_column(re,im,MIXER_FX_MONITOR_FRAMES,rate,x,width);spectrum_trace_column(p,left+x,top,height,db,&previous_y,ink);}
}
static void fxv_dim_rect(void*,int,int,int,int,uint32_t);
static void fxv_dim_text(void*,const char*,int,int,int,int,unsigned,uint32_t,int);
static void eq_plot(const struct mixer_view_state*s,const struct resample_painter*p,const struct fx_eq_config*eq)
{
    const double rate=s->rate?s->rate:48000;
    const int left=31,top=80,width=280,height=91;
    const double span=log(1000.);
    const struct mixer_channel*channel=mixer_view_selected(s);
    int bypass=eq->bypass||channel->fx_bypass||(s->fx_slot<channel->fx.count&&channel->fx.stage[s->fx_slot].bypass);
    struct resample_painter dim={(void*)p,fxv_dim_rect,fxv_dim_text};
    if(bypass){
        p=&dim;
        rect(p,6,72,308,112,PANEL);
    }
    if(s->fx_signal){const struct mixer_fx_monitor*m=s->fx_signal;
        if(!bypass)fx_stereo_spectrum(p,m->pcm,m->output_right,m->stereo,rate,left,top,width,height,0xe05a4419u);
        fx_stereo_spectrum(p,m->input_pcm,m->input_right,m->stereo,rate,left,top,width,height,0xff386477u);
    }
    for(int db=-18;db<=18;db+=9){
        int y=top+(18-db)*height/36;
        char label[16];snprintf(label,sizeof(label),"%+d",db);
        rect(p,left,y,width,1,db?DARK:0xff666666u);
        text(p,label,7,y-6,23,13,10,GREY,1);
    }
    int previous=top+height/2;
    for(int x=0;x<width;++x){
        double hz=20*exp(span*x/(width-1));
        double db=fx_eq_response_db(eq,rate,fmin(hz,rate*.49));
        int y=top+(int)lround((18-fmax(-18,fmin(18,db)))*height/36);
        int start=x?(y<previous?y:previous):y;
        rect(p,left+x,start,1,x?abs(y-previous)+1:1,bypass?GREY:AMBER);
        previous=y;
    }
    for(unsigned i=0;i<eq->count;++i){
        const struct fx_eq_band*b=eq->band+i;
        int x=left+(int)lround((width-1)*fmax(0,fmin(1,log(b->hz/20)/span)));
        double db=fx_eq_response_db(eq,rate,b->hz);
        int y=top+(int)lround((18-fmax(-18,fmin(18,db)))*height/36);
        rect(p,x-2,y-2,5,5,i==s->parameter_page?WHITE:b->enabled?AMBER:GREY);
    }
    text(p,"20",left,176,30,10,10,GREY,0);
    int mid=left+(int)lround((width-1)*log(1000./20)/span);
    text(p,"1k",mid-15,176,30,10,10,GREY,1);
    text(p,"20k",left+width-21,176,21,10,10,GREY,0);
}
static int signal_width(float db)
{
    return isfinite(db)?(int)lroundf(228*fmaxf(0,fminf(1,(db+60)/60))):0;
}
static void signal_meter(const struct resample_painter*p,const char*label,float peak,int y,int height,
                         uint32_t ink,float threshold)
{
    rect(p,65,y,228,height,WELL);
    int width=signal_width(mixer_meter_dbfs(peak));
    if(width)rect(p,65,y,width,height,ink);
    for(int x=103;x<293;x+=38)rect(p,x,y,1,height,WELL);
    if(isfinite(threshold)){
        int marker=signal_width(threshold);
        rect(p,65+(marker<228?marker:227),y-2,1,height+4,WHITE);
    }
    text(p,label,15,y-3,48,12,10,WHITE,0);
}
static void effect_send_meter(const struct mixer_view_state*s,const struct resample_painter*p)
{
    unsigned track=s->primary;
    rect(p,10,186,288,12,BLACK);
    if(s->source_page||s->master||!available(s,track)||!(s->meter->return_mask&(1u<<track)))return;
    signal_meter(p,"Send In",s->meter->return_peak[track],189,5,SEND,NAN);
}
static void fx_trace(const struct resample_painter*p,const float*pcm,uint32_t ink,int envelope)
{
    const int left=16,width=288,centre=111;
    int previous=centre;
    for(int x=0;x<width;x+=2){
        unsigned start=(unsigned)x*MIXER_FX_MONITOR_FRAMES/width;
        float v=pcm[start];
        if(envelope){
            unsigned end=(unsigned)(x+2)*MIXER_FX_MONITOR_FRAMES/width;
            for(unsigned i=start;i<end;++i)v=fmaxf(fabsf(v),fabsf(pcm[i]));
        }
        int y=centre-(int)lroundf(19*fmaxf(-1,fminf(1,v)));
        plot_sample(p,left+x,y,x?previous:y,ink);
        previous=y;
    }
}
static void fx_dynamics(const struct resample_painter*p,const struct fx_catalog_entry*e,
                        const struct fx_stage*stage,const struct mixer_fx_monitor*m)
{
    char value[64];
    if(stage->kind==FX_STAGE_SIDECHAIN){
        unsigned source=(unsigned)fx_sidechain_value(0,stage->parameter[0]);
        float threshold=fx_sidechain_value(1,stage->parameter[1]);
        if(source)snprintf(value,sizeof(value),"Key %c (detector)  /  Threshold %.1f dBFS",'A'+source-1,threshold);
        else snprintf(value,sizeof(value),"Key off  /  Threshold %.1f dBFS",threshold);
        text(p,value,15,76,285,15,10,GREY,0);
        signal_meter(p,"Key",m?m->key_peak:0,94,8,KEY,threshold);
        signal_meter(p,"Input",m?m->input_peak:0,112,8,BLUE,NAN);
        signal_meter(p,"Output",m?m->output_peak:0,130,8,AMBER,NAN);
        float reduction=m?m->gain_reduction_db:0;
        int width=(int)lroundf(228*fminf(24,reduction)/24);
        rect(p,65,148,228,8,WELL);
        if(width)rect(p,293-width,148,width,8,0xffffa16cu);
        for(int tick=65;tick<293;tick+=57)rect(p,tick,148,1,8,LINE);
        text(p,"GR",15,145,48,12,10,WHITE,0);
        snprintf(value,sizeof(value),"-%.1f dB",reduction);
        text(p,m&&reduction>0?value:m?"0.0 dB":"--",65,158,228,12,10,GREY,1);
        return;
    }
    text(p,"Signal levels  Р В Р’В Р вЂ™Р’В Р В РІР‚в„ўР вЂ™Р’В Р В Р’В Р В РІР‚В Р В Р’В Р Р†Р вЂљРЎв„ўР В Р вЂ Р Р†Р вЂљРЎвЂєР РЋРЎвЂєР В Р’В Р вЂ™Р’В Р В Р вЂ Р В РІР‚С™Р Р†РІР‚С›РЎС›Р В Р’В Р Р†Р вЂљРІвЂћСћР В РІР‚в„ўР вЂ™Р’В·  dBFS",15,76,270,15,10,GREY,0);
    signal_meter(p,"Input",m?m->input_peak:0,103,9,BLUE,NAN);
    signal_meter(p,"Output",m?m->output_peak:0,124,9,AMBER,NAN);
    /* Native plug-ins provide normalized values through the Mixer backend. */
    for(unsigned i=0;i<e->count;++i){
        const char*label=e->parameter[i];
        if(strcmp(label,"Thresh")&&strcmp(label,"Threshold")&&strcmp(label,"Ceiling"))continue;
        int offset=(int)lroundf(227*stage->parameter[i]);
        rect(p,65,148,228,5,DARK);
        rect(p,65+offset,146,1,9,WHITE);
        snprintf(value,sizeof(value),"%s %.0f%%",!strcmp(label,"Ceiling")?"Ceiling":"Threshold",stage->parameter[i]*100.f);
        text(p,value,64,157,229,13,10,WHITE,0);
        break;
    }
}
static void eq_knob_bars(const struct mixer_view_state*s,const struct resample_painter*p,
                         const struct fx_eq_config*eq)
{
    const struct fx_eq_band*b=eq->band+(s->parameter_page<eq->count?s->parameter_page:0);
    double value[3]={log(b->hz/20)/log(1000.),(b->gain_db+18)/36.,0};
    if(s->shifted){
        value[0]=b->enabled;value[1]=log(b->q/.2)/log(80.);
        value[2]=(eq->output_db+24)/36.;
    }
    for(unsigned k=0;k<3;++k){
        int x=k==2?217:4+(int)k*106,w=k==2?99:98;
        if(k==2&&!s->shifted){
            for(unsigned type=0;type<6;++type){
                int a=(int)type*w/6,end=(int)(type+1)*w/6;
                rect(p,x+a,235,end-a-1,2,type==b->type?AMBER:0xff3b3b3bu);
            }
        }else{
            rect(p,x,235,w,2,0xff3b3b3bu);
            if(k!=1||s->shifted||b->type<FX_EQ_HIGH_PASS){
                int fill=(int)lround(w*fmax(0,fmin(1,value[k])));
                rect(p,x,235,fill,2,AMBER);
            }
        }
    }
}
#include "fx_visual.inc"
static void fx_signal_panel(const struct resample_painter*p,const float*pcm,int x,
                            const char*label,uint32_t ink)
{
    rect(p,x,51,109,19,0xff0a1014u);
    text(p,label,x+2,52,18,17,8,ink,0);
    rect(p,x+22,60,84,1,0xff30393fu);
    /* A short scope window keeps individual cycles readable rather than
     * collapsing the whole FFT snapshot into a solid envelope bar. */
    unsigned window=MIXER_FX_MONITOR_FRAMES<512?MIXER_FX_MONITOR_FRAMES:512;
    unsigned offset=MIXER_FX_MONITOR_FRAMES-window;
    for(unsigned col=0;col<84;++col){
        unsigned begin=offset+col*window/84,end=offset+(col+1)*window/84;
        float low=0,high=0;
        if(pcm&&begin<end){low=high=isfinite(pcm[begin])?pcm[begin]:0;
            for(unsigned i=begin+1;i<end;++i){float v=isfinite(pcm[i])?pcm[i]:0;if(v<low)low=v;if(v>high)high=v;}}
        low=fmaxf(-1,fminf(1,low));high=fmaxf(-1,fminf(1,high));
        int top=60-(int)lroundf(high*7),bottom=60-(int)lroundf(low*7);
        rect(p,x+22+(int)col,top,1,bottom-top+1,ink);
    }
}
static unsigned view_automation(const struct mixer_view_state*s,unsigned kind,uint64_t instance,
                                struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES])
{
    if(!s->automation_epoch||s->automation_tick<0||!pt_arr_auto_target_values)return 0;
    return pt_arr_auto_target_values(s->automation_epoch,kind,instance,s->automation_tick,values);
}

static void fx_format_value(const struct mixer_view_state*s,const struct fx_catalog_entry*e,
                            const struct fx_stage*stage,int index,char*out,size_t capacity)
{
            if(stage->kind==FX_STAGE_EXTERNAL){
                if(!am_external_ui_value_text||!am_external_ui_value_text(stage->external_state,(unsigned)index,out,capacity))
                    snprintf(out,capacity,"-");
            }
            else if(stage->kind==FX_STAGE_SIDECHAIN){
                float v=fx_sidechain_value((unsigned)index,stage->parameter[index]);
                const char*formats[]={"","%.1f dB","%.1f:1","%.1f ms","%.0f ms","%.0f%%"};
                if(index==0){
                    if(v)snprintf(out,capacity,"Track %c",'A'+(int)v-1);
                    else snprintf(out,capacity,"Off");
                }else snprintf(out,capacity,formats[index],v);
            }else if(e&&e->id==0x4143564au&&(index==0||index==5||index==13)){
                snprintf(out,capacity,index==13?"%d:1":"%+d dB",bus_setting(index,stage->parameter[index]));
            }else if(e&&e->id==FX_OWN_OPTO&&index>=0&&index<3){
                float v=stage->parameter[index];
                if(index==1)snprintf(out,capacity,"%.1f:1",1.+7.*v);
                else snprintf(out,capacity,"%+.1f dB",index==0?-48.+48.*v:-6.+12.*v);
            }else if(e&&e->id==FX_OWN_OPTO&&index==5)
                snprintf(out,capacity,"%.1f dB",12.*stage->parameter[5]);
            else if(e&&fx_advanced_is(e->id))
                fx_advanced_text(e->id,(unsigned)index,stage->parameter[index],out,capacity);
            else if(e&&fx_guitar_is(e->id))
                fx_guitar_text(e->id,(unsigned)index,stage->parameter[index],out,capacity);
            else if(e&&e->id==FX_OWN_DRUM_COLOR&&index==3)
                snprintf(out,capacity,"%.1f kHz",fmin(s->rate>0?s->rate/1000.:44.1,8.+36.1*stage->parameter[index]));
            else if(e&&e->id==FX_OWN_DRUM_COLOR&&index==5)
                snprintf(out,capacity,"%+.1f dB",24.*stage->parameter[index]-18.);
            else if(e&&e->id==FX_OWN_RADIO)
                fx_radio_text((unsigned)index,stage->parameter[index],out,capacity);
            else if(e&&e->id==0x6153436c&&index==0)
                snprintf(out,capacity,"%+.1f dB",80.f*stage->parameter[0]-40.f);
            else if(fx_catalog_choice_count(e,(unsigned)index))
                snprintf(out,capacity,"%s",fx_catalog_choice_name(e,(unsigned)index,fx_catalog_parameter_value(stage,(unsigned)index)));
            else if(e&&FX_ADDON_ID(e->id)&&fx_addon_value_text&&
                    fx_addon_value_text(e->id,(unsigned)index,fx_catalog_parameter_value(stage,(unsigned)index),out,capacity));
            else snprintf(out,capacity,"%.0f%%",fx_catalog_parameter_value(stage,(unsigned)index)*100.f);
}
static uint32_t fx_history_source(const struct mixer_view_state*s){
#ifdef MPC_MULTI_INPUT_STAGE2
    if(s->synth_fx_channel)return 0xe0000000u^(uint32_t)s->synth_fx_id^(uint32_t)(s->synth_fx_id>>32)^(uint32_t)s->synth_fx_epoch;
#endif
    return (s->source_page?10+s->source_page:s->master?7+s->master:s->primary)<<24;
}
/* Live Params page. The monitor already belongs to the selected insert.
 * No audio callbacks, PCM analysis or new timer are needed here. */
static void fx_level_graph(const struct mixer_view_state*s,const struct resample_painter*p,
                           const struct fx_stage*stage)
{
    if(!plugin_graphics_on()){text(p,"Graphics Off",10,110,300,30,15,GREY,1);return;}
    unsigned off=stage->bypass||mixer_view_selected(s)->fx_bypass;
    const struct mixer_fx_monitor*m=off?NULL:s->fx_signal;
    uint32_t id=stage->native_id;
    int gr=id!=0x4143564au&&id!=0x61464c6du;
    uint32_t identity=id^fx_history_source(s)^(s->fx_slot<<28)^(uint32_t)s->epoch^0x80000000u;
    fxv_history_bypass=off;
    fxv_history_push(identity,s->now_ms,m);
    fxv_history_bypass=0;
    char buf[40];
    for(unsigned i=0;i<2;++i){
        float db=m?mixer_meter_dbfs(i?m->output_peak:m->input_peak):NAN;
        const char*name=i?"OUT":"IN";
        if(isfinite(db))snprintf(buf,sizeof buf,"%s %+.1f dB",name,(double)db);
        else snprintf(buf,sizeof buf,"%s --",name);
        text(p,buf,10+101*i,73,100,15,12,i?AMBER:BLUE,1);
    }
    const uint32_t red=0xffff8269u;
    if(!m)snprintf(buf,sizeof buf,"%s",off?"Bypass":"No meter");
    else if(gr)snprintf(buf,sizeof buf,"GR %.1f dB",(double)m->gain_reduction_db);
    else snprintf(buf,sizeof buf,"Peak dBFS");
    text(p,buf,212,73,101,15,12,gr&&m?red:GREY,1);
    int curve=has_transfer(id);
    int edge=curve?208:310;
    int h=gr?66:92;
    rect(p,32,90,edge-32,94,WELL);
    for(int k=0;k<=3;++k){
        int y=90+k*h/3;
        rect(p,32,y,edge-32,1,0xff37444du);
        snprintf(buf,sizeof buf,"%d",-20*k);
        text(p,buf,2,y-5,28,11,9,GREY,1);
    }
    for(int k=1;k<=(curve?3:5);++k)rect(p,edge-50*k,91,1,h-1,DARK);
    if(gr)text(p,"GR",2,164,28,12,9,red,1);
    int prev[2]={-1,-1};
    for(int age=(edge-32)/2-1;age>=0;--age){
        if((unsigned)age>=fxv_hist.count)continue;
        unsigned i=(fxv_hist.head+FXV_HIST-1-(unsigned)age)%FXV_HIST;
        int x=edge-2-age*2;
        for(int ch=0;ch<2;++ch){
            int level=fxv_history_height(ch?fxv_hist.out[i]:fxv_hist.in[i],h);
            if(!level){prev[ch]=-1;continue;}
            int y=90+h-level;
            if(prev[ch]<0)prev[ch]=y;
            rect(p,x,y<prev[ch]?y:prev[ch],2,abs(y-prev[ch])+1,ch?AMBER:BLUE);
            prev[ch]=y;
        }
        if(gr){
            int drop=(int)lroundf(fminf(24,fmaxf(0,fxv_hist.gr[i])));
            if(drop)rect(p,x,159,2,drop,red);
        }
    }
    if(curve){
        struct fx_transfer c=transfer_settings(stage);
        int ty=90+h-(int)lroundf(h*(c.threshold+60)/60);
        for(int x=32;x<edge-3;x+=7)rect(p,x,ty,4,1,0xff65daceu);
        snprintf(buf,sizeof buf,"Thr %.1f dB   %.1f:1",(double)c.threshold,(double)c.ratio);
        text(p,"-3 s",39,186,34,11,9,GREY,1);
        text(p,buf,74,186,133,11,10,0xff65daceu,1);
        transfer_plot(p,stage,m!=NULL);
        return;
    }
    text(p,"-5 s",43,186,35,11,9,GREY,1);
    text(p,gr?"Reduction 0 to 24 dB":"Input / Output",84,186,160,11,9,GREY,1);
    text(p,"Now",275,186,35,11,9,GREY,1);
}
/* Peak meters use both channels, including signals that cancel in the mono scope. */
static void fx_header_levels(const struct resample_painter*p,const struct mixer_fx_monitor*m,int off){
    for(int k=0;k<2;k++){
        int x=115+61*k;
        uint32_t ink=k?AMBER:BLUE;
        text(p,k?"OUT":"IN",x,38,21,13,9,off?GREY:ink,1);
        rect(p,x+22,42,36,5,WELL);
        if(!m||off){
            if(!off)rect(p,x+36,44,8,1,GREY);
            continue;
        }
        float peak=k?m->output_peak:m->input_peak;
        int n=fxv_level_h(peak,36);
        if(n>0)rect(p,x+22,42,n,5,peak>=1.f?0xffff6554u:ink);
    }
}
static void fx_grid_row_begin(const struct resample_painter*p,int y,int h,int active){
    rect(p,5,y,310,h-2,active?0xff493421u:0xff20272bu);
    if(active)rect(p,5,y,3,h-2,AMBER);
}
static void fx_grid_cell(const struct resample_painter*p,int k,int y,int h,int active,const char*name,const char*value,float level){
    int x=8+102*k;
    if(k)rect(p,x,y+4,1,h-10,0xff495155u);
    text(p,name?name:"Parameter",x+2,y+1,98,13,11,active?0xffffe0b7u:0xffc2ccceu,1);
    text(p,value,x+2,y+14,98,h-20,h<40?13:15,active?AMBER:WHITE,1);
    int w=(int)lroundf(82*fminf(1,fmaxf(0,level)));
    rect(p,x+10,y+h-6,82,2,0xff485257u);
    if(w)rect(p,x+10,y+h-6,w,2,active?AMBER:0xff93adabu);
}
static void external_grid(const struct resample_painter*p,uint64_t ref,uint32_t id,unsigned page,int shift,int instrument){
    unsigned count=am_external_parameter_count?am_external_parameter_count(id):0;
    unsigned first=page*6;
    char info[32];snprintf(info,sizeof info,"%u / %u",page+1,count?(count+5)/6:1);
    text(p,info,236,51,72,17,12,AMBER,1);
    if(!count){text(p,"No parameters",10,106,300,20,13,GREY,1);return;}
    unsigned rows=count>first+3?2:1;
    for(unsigned row=0;row<rows;row++){
        int y=76+row*44,active=row==(unsigned)(shift&&(instrument||rows>1));
        fx_grid_row_begin(p,y,44,active);
        for(unsigned k=0;k<3;k++){
            unsigned i=first+row*3+k;if(i>=count)break;
            char value[64];
            if(!am_external_ui_value_text||!am_external_ui_value_text(ref,i,value,sizeof value))snprintf(value,sizeof value,"-");
            fx_grid_cell(p,k,y,44,active,am_external_parameter_name?am_external_parameter_name(id,i):NULL,
                         value,am_external_stage_value?am_external_stage_value(ref,i):0);
        }
    }
    text(p,rows>1?"K1 - K3   /   Shift + K1 - K3":"K1 - K3",6,166,308,16,11,GREY,1);
}
static void fx_grid_paint(const struct mixer_view_state*s,const struct resample_painter*p,
                          const struct fx_catalog_entry*e,const struct fx_stage*stage,const struct fx_grid_map*m)
{
    int available=fx_has_level_graph(e->id);
    int graph=available&&s->fx_grid_row==(m->count+2)/3;
    unsigned first=graph?(has_transfer(e->id)&&s->shifted?3u:0u):s->fx_grid_row/4*12;
    if(first>=m->count)first=0;
    unsigned rows=(m->count-first+2)/3;if(rows>4)rows=4;
    int compact=m->count<=6;
    int h=compact?35:42;
    int top=compact?240-h*(int)rows:72;
    char page[32];
    if(graph){
        snprintf(page,sizeof page,"%s",has_transfer(e->id)?"IN / OUT":"Graph");
        fx_level_graph(s,p,stage);
        rows=1;h=40;top=200;
    }else if(available)snprintf(page,sizeof page,"Graph >");
    else snprintf(page,sizeof page,"%u / %u",first/12+1,(m->count+11)/12);
    text(p,fx_catalog_stage_name(stage),12,51,222,18,15,WHITE,0);
    text(p,page,240,51,68,18,12,AMBER,1);

    rect(p,0,top,320,240-top,BLACK);
    for(unsigned j=0;j<rows;j++){
        int y=top+(int)j*h,active=graph||first/3+j==s->fx_grid_row;
        fx_grid_row_begin(p,y,h,active);
        for(unsigned k=0;k<3;k++){
            unsigned cell=first+3*j+k;
            if(cell>=m->count)continue;
            unsigned index=m->index[cell];
            char value[64]={0};fx_format_value(s,e,stage,(int)index,value,sizeof value);
            fx_grid_cell(p,k,y,h,active,fx_catalog_parameter_label(e,index),value,fx_catalog_parameter_value(stage,index));
        }
    }
}
static void effect_editor(const struct mixer_view_state*s,const struct resample_painter*p,const struct fx_stage*stage)
{
    pedal_shift=s->shifted&&!s->fx_grid;
    struct fx_stage automated;
    if(!s->source_page&&s->master!=2&&stage->kind!=FX_STAGE_EXTERNAL
#ifdef MPC_MULTI_INPUT_STAGE2
       &&!s->synth_fx_channel
#endif
    ){
        struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
        unsigned bus=s->master?9:s->primary+1;
        unsigned count=view_automation(s,AM_AUTO_BUILTIN_FX,
            am_auto_fx_address(bus,s->fx_slot,fx_auto_effect(stage)),values);
        if(count){
            automated=*stage;
            for(unsigned i=0;i<count;++i){
                unsigned index=values[i].parameter;
                if(!fx_auto_parameter(stage,index))continue;
                if(stage->kind==FX_STAGE_EQ)fx_auto_eq_set(&automated.eq,index,values[i].value,s->rate);
                else automated.parameter[index]=values[i].value;
            }
            stage=&automated;
        }
    }
    if(stage->kind==FX_STAGE_EXTERNAL&&am_external_ui_draw&&am_external_ui_draw(stage->external_state,p,s->now_ms,s->shifted))return;
    const struct fx_catalog_entry*e=fx_catalog_find(stage->kind==FX_STAGE_EQ?0:stage->native_id);
    const char*label[3]={"","",""};
    char value[3][64]={{0}},status[64];
    unsigned alternate[3]={0};
    int illustrated_drawn=0;
    const struct mixer_fx_monitor*illustrated_signal=NULL;
    const struct mixer_channel*ch=mixer_view_selected(s);
    rect(p,0,36,320,204,BLACK);
    uint32_t accent=0xff000000u|mixer_fx_slot_rgb(s->fx_slot);
    char slot[8];snprintf(slot,sizeof(slot),"FX %u",s->fx_slot+1);
    rect(p,6,37,308,34,PANEL);
    rect(p,6,37,2,34,accent);
    text(p,slot,13,39,37,12,10,accent,0);
    int is_eq_message=(stage->kind==FX_STAGE_EQ||s->fx_grid)&&s->message&&*s->message;
    char channel_name[40];track_title(p,channel_title(s,ch,channel_name),52,39,is_eq_message?94:61,12,10,GREY,0,s->name_elapsed);
    if(is_eq_message)text(p,s->message,148,39,158,12,10,AMBER,1);
    else if(stage->bypass||ch->fx_bypass)
        text(p,ch->fx_bypass?"CHAIN OFF":"BYPASS",237,39,69,12,10,SEND,1);
    if(!is_eq_message)fx_header_levels(p,s->fx_signal,stage->bypass||ch->fx_bypass);
    if(stage->kind==FX_STAGE_EXTERNAL){
        text(p,e?e->name:"Missing plugin",12,51,220,18,15,WHITE,0);
        external_grid(p,stage->external_state,stage->native_id,s->parameter_page,s->shifted,0);
        const char*error=am_external_ui_error?am_external_ui_error():"";
        text(p,error&&*error?error:"DATA: page",6,187,308,16,11,GREY,1);
        const struct mixer_fx_monitor*m=stage->bypass||ch->fx_bypass?NULL:s->fx_signal;
        signal_meter(p,"Input",m?m->input_peak:0,207,8,BLUE,NAN);
        signal_meter(p,"Output",m?m->output_peak:0,225,8,AMBER,NAN);
        return;
    }
    int is_eq=stage->kind==FX_STAGE_EQ;
    rect(p,6,72,308,112,PANEL);
    if(is_eq&&stage->eq.count){
        const struct fx_eq_config*eq=&stage->eq;
        unsigned index=s->parameter_page<eq->count?s->parameter_page:0;
        const struct fx_eq_band*b=eq->band+index;
        if(plugin_graphics_on())eq_plot(s,p,eq);else text(p,"Graphics Off",15,105,290,30,16,GREY,1);
        snprintf(status,sizeof(status),"Point %u/%u",index+1,eq->count);
        text(p,status,239,51,68,18,11,accent,1);
        static const char*types[]={"Bell","Low Shelf","High Shelf","High Pass","Low Pass","Notch"};
        for(unsigned k=0;k<3;++k)alternate[k]=s->shifted?2:1;
        if(s->shifted){
            label[0]="Point";label[1]="Q";label[2]="Output";
            snprintf(value[0],sizeof(value[0]),"%s",b->enabled?"On":"Off");
            snprintf(value[1],sizeof(value[1]),"%.2f",b->q);
            snprintf(value[2],sizeof(value[2]),"%+.1f dB",eq->output_db);
        }else{
            label[0]="Freq";label[1]="Gain";label[2]="Type";
            snprintf(value[0],sizeof(value[0]),"%.0f Hz",b->hz);
            if(b->type==FX_EQ_HIGH_PASS||b->type==FX_EQ_LOW_PASS||b->type==FX_EQ_NOTCH)
                snprintf(value[1],sizeof(value[1]),"--");
            else snprintf(value[1],sizeof(value[1]),"%+.1f dB",b->gain_db);
            snprintf(value[2],sizeof(value[2]),"%s",types[b->type]);
        }
    }else if(is_eq){
        eq_plot(s,p,&stage->eq);
        text(p,"0 points",239,51,68,18,11,accent,1);
        if(s->shifted){
            alternate[2]=2;label[2]="Output";
            snprintf(value[2],sizeof(value[2]),"%+.1f dB",stage->eq.output_db);
        }
    }else{
        if(s->fx_grid&&stage->kind==FX_STAGE_NATIVE&&e){
            struct fx_grid_map map;fx_grid_map_build(e,&map);
            if(map.count){
                if(map.count<=6&&s->fx_grid_row<(map.count+2)/3&&plugin_graphics_on()){
                    struct fx_stage st=*stage;st.bypass|=ch->fx_bypass;fxv_page=s->parameter_page;
                    fx_visual_paint(p,e,&st,st.bypass?NULL:s->fx_signal,s->rate?s->rate:48000,
                        e->id^(s->fx_slot<<28)^fx_history_source(s),s->now_ms);
                }
                fx_grid_paint(s,p,e,stage,&map);return;
            }
        }
        unsigned pages=fx_catalog_page_count(e);
        if(!pages)pages=1;
        if(pages>1){
            snprintf(status,sizeof(status),"%u / %u",s->parameter_page+1,pages);
            text(p,status,249,51,57,18,11,accent,1);
        }
        struct fx_stage visual_stage=*stage;visual_stage.bypass|=ch->fx_bypass;
        const struct mixer_fx_monitor*m=visual_stage.bypass?NULL:s->fx_signal;
        fxv_page=s->parameter_page;
        if(!plugin_graphics_on()){
            text(p,"Graphics Off",15,100,290,28,16,GREY,1);
            text(p,"Parameters remain active",15,132,290,18,11,GREY,1);
        }else if(s->fx_illustrated&&fx_visual_paint(p,e,&visual_stage,m,s->rate?s->rate:48000,
                (e?e->id:0)^(s->fx_slot<<28)^fx_history_source(s),s->now_ms)){
            illustrated_drawn=1;illustrated_signal=m;
        }else if(e&&!strcmp(e->category,"Dynamics")){
            fx_dynamics(p,e,stage,m);
        }else{
            int filter=e&&!strcmp(e->category,"Filter");
            int envelope=e&&(!strcmp(e->category,"Delay")||!strcmp(e->category,"Reverb"));
            text(p,filter?"Spectrum":envelope?"Envelope":"Waveform",15,74,142,12,10,GREY,0);
            text(p,"Input",202,74,48,12,10,BLUE,1);
            text(p,"Output",253,74,50,12,10,AMBER,1);
            rect(p,15,87,290,43,WELL);
            if(filter){
                double rate=s->rate?s->rate:48000;
                if(m){
                    fx_spectrum(p,m->input_pcm,rate,16,87,288,31,0xff386477u);
                    fx_spectrum(p,m->pcm,rate,16,87,288,31,AMBER);
                }
                text(p,"20 Hz",16,118,54,11,9,GREY,0);
                text(p,"1 kHz",154,118,50,11,9,GREY,1);
                text(p,"20 kHz",250,118,53,11,9,GREY,1);
            }else{
                rect(p,16,111,288,1,DARK);
                if(m){
                    fx_trace(p,m->input_pcm,BLUE,envelope);
                    fx_trace(p,m->pcm,AMBER,envelope);
                }
            }
            signal_meter(p,"Input",m?m->input_peak:0,138,8,BLUE,NAN);
            signal_meter(p,"Output",m?m->output_peak:0,155,8,AMBER,NAN);
        }
        int layer=s->shifted&&fx_catalog_shift_layer(e,s->parameter_page);
        for(unsigned knob=0;knob<3;++knob){
            unsigned position=s->parameter_page*6+knob;
            if(fx_catalog_parameter_index(e,position+3)>=0)alternate[knob]=layer?2:1;
            int index=fx_catalog_parameter_index(e,position+(layer?3:0));
            if(index<0)continue;
            label[knob]=fx_catalog_parameter_label(e,(unsigned)index);
            fx_format_value(s,e,stage,index,value[knob],sizeof value[knob]);
        }
        if(pages>1)snprintf(status,sizeof(status),"%s | DATA: page%s",fx_catalog_page_name(e,s->parameter_page),layer?" | Shift":"");
        else if(e&&pedal_guide_for(e->id)&&!layer)
            snprintf(status,sizeof status,"%s",pedal_guide_for(e->id)->hint);
        else snprintf(status,sizeof(status),"%s",layer?"Shift layer":fx_catalog_shift_layer(e,0)?"Hold Shift: more controls":"");
    }
    if(!is_eq)text(p,s->message&&*s->message?s->message:status,10,171,300,13,10,GREY,1);
    else if(s->shifted)text(p,"Shift+DATA: +",84,176,86,10,8,GREY,1);
    int hs=e&&FX_ADDON_ID(e->id)&&!strncmp(e->name,"HS ",3);
    for(unsigned i=0;i<3;++i){
        if(hs){int index=fx_catalog_parameter_index(e,s->parameter_page*6+(s->shifted&&fx_catalog_shift_layer(e,s->parameter_page)?3:0)+i);
            uint32_t accent=!strcmp(e->category,"Drive")?0xffffa31au:!strcmp(e->category,"EQ")?0xff77bcb0u:0xffe50b48u;
            hs_knob_cell(p,i,label[i],value[i],alternate[i],index>=0?fx_catalog_parameter_value(stage,(unsigned)index):0,accent);
        }else knob_cell(p,i,label[i],value[i],0,alternate[i]);
    }
    if(is_eq){
        if(stage->eq.count)eq_knob_bars(s,p,&stage->eq);
        else if(s->shifted)knob_scale(p,2,(stage->eq.output_db+24)/36,0);
    }else if(!hs)for(unsigned k=0;k<3;++k){
        int index=fx_catalog_parameter_index(e,s->parameter_page*6+(s->shifted&&fx_catalog_shift_layer(e,s->parameter_page)?3:0)+k);
        if(index<0)continue;
        if(stage->kind==FX_STAGE_SIDECHAIN&&index==0)
            knob_steps(p,k,(int)mixer_routing_index(s->master?0:1u<<s->primary,(unsigned)fx_sidechain_value(0,stage->parameter[0])),mixer_routing_choice_count(s->master?0:1u<<s->primary),AMBER);
        else if(fx_catalog_choice_count(e,(unsigned)index)){
            unsigned count=fx_catalog_choice_count(e,(unsigned)index);
            knob_steps(p,k,(int)lroundf(fx_catalog_parameter_value(stage,(unsigned)index)*(count-1)),count,AMBER);
        }else knob_scale(p,k,fx_catalog_parameter_value(stage,(unsigned)index),0);
    }
    if(illustrated_drawn&&e&&(fx_guitar_is(e->id)||e->id==FX_OWN_OPTO)){
        for(unsigned i=0;i<2;i++){
            char level[32];float db=illustrated_signal?mixer_meter_dbfs(i?illustrated_signal->output_peak:illustrated_signal->input_peak):NAN;
            if(isfinite(db))snprintf(level,sizeof level,"%s  %+.1f dB",i?"OUT":"IN",(double)db);
            else snprintf(level,sizeof level,"%s  --",i?"OUT":"IN");
            text(p,level,13+114*i,51,110,18,12,i?AMBER:BLUE,1);
        }
    }else if(illustrated_drawn&&e&&e->id==FX_OWN_MULTIBAND){
        text(p,e->name,13,50,229,20,16,WHITE,0);
    }else if(illustrated_drawn){
        /* The picture carries the effect name. Use the freed title row for
         * actual input/output PCM, retaining all specialized plots. */
        fx_signal_panel(p,illustrated_signal?illustrated_signal->input_pcm:NULL,13,"IN",0xff5b9da7u);
        fx_signal_panel(p,illustrated_signal?illustrated_signal->pcm:NULL,127,"OUT",0xffffbe60u);
    }else if(stage->native_id==0x61464153u&&fx_amp_model_index(stage)){
        char title[48];snprintf(title,sizeof title,"Amp Sim / %s",fx_amp_model_name(fx_amp_model_index(stage)));
        text(p,title,13,50,229,20,17,WHITE,0);
    }else text(p,fx_catalog_stage_name(stage),13,50,229,20,18,WHITE,0);
    if(plugin_graphics_on())mixer_view_meters(s,1u<<(s->master?8:s->primary),p);
}
static void fx_hint(const struct resample_painter*p,const char*label,const char*action,int y)
{
    text(p,label,110,y,67,15,10,AMBER,0);
    text(p,action,178,y,136,15,10,WHITE,0);
}
/* Parameter page of the pinned Sample compressor: the same settings as the Shift+Pad 5 screen. */
static void comp_editor(const struct mixer_view_state*s,const struct resample_painter*p)
{
    const struct mixer_sample_comp*k=&s->comp;
    const struct mixer_channel*ch=&s->project->master;
    rect(p,0,36,320,204,BLACK);
    rect(p,6,37,308,34,PANEL);rect(p,6,37,2,34,AMBER);
    text(p,"SAMPLE",13,39,45,12,10,AMBER,0);
    track_title(p,ch->name,60,39,53,12,10,GREY,0,s->name_elapsed);
    if(!k->available)text(p,"N/A",237,39,69,12,10,GREY,1);
    else if(k->bypass||ch->fx_bypass)text(p,"BYPASS",237,39,69,12,10,SEND,1);
    text(p,"Sample Comp",13,50,229,20,18,WHITE,0);
    text(p,k->type?"OptoCat":"Duck",249,51,57,18,11,AMBER,1);
    rect(p,6,72,308,112,PANEL);
    struct fx_stage st;memset(&st,0,sizeof(st));st.kind=FX_STAGE_NATIVE;st.native_id=FX_OWN_OPTO;
    st.parameter[0]=(k->threshold+48.f)/48.f;st.parameter[1]=(k->ratio-1.f)/7.f;st.parameter[2]=(k->gain+6.f)/12.f;
    st.parameter[3]=logf(fmaxf(1.f,k->attack))/logf(100.f);st.parameter[4]=logf(fmaxf(100.f,k->release)/100.f)/logf(40.f);
    st.parameter[5]=k->knee/12.f;st.parameter[6]=k->warm?1.f:0.f;
    struct mixer_fx_monitor m;memset(&m,0,sizeof(m));m.gain_reduction_db=k->bypass?0.f:k->reduction;
    m.input_peak=k->input_peak;m.output_peak=k->output_peak;
    fx_header_levels(p,k->available?&m:NULL,k->bypass||ch->fx_bypass);
    if(plugin_graphics_on()){
    struct comp_config cfg={k->threshold,k->ratio,k->gain,k->bypass||ch->fx_bypass||!k->available,k->attack,k->release,k->knee,k->warm};
    fxv_idle=!k->available||k->bypass||ch->fx_bypass;fxv_now=fxv_idle?0:s->now_ms;
    fxv_history_bypass=(unsigned)fxv_idle;
    if(fxv_idle){memset(&m,0,sizeof m);}
    fxv_history_push(0x5343u,s->now_ms,&m);
    {
        struct resample_painter dim={(void*)p,fxv_dim_rect,fxv_dim_text};
        const struct resample_painter*face=fxv_idle?&dim:p;
        if(!k->type&&fx_print_panel(face,32,"Duck",1)){
            fxv_strip(face,110,101,190,40,0,0,NAN);
            text(face,"IN",110,144,26,10,9,BLUE,0);
            text(face,"OUT",110,155,26,10,9,AMBER,0);
            for(int i=0;i<2;i++){
                rect(face,139,147+11*i,159,5,DARK);
                rect(face,139,147+11*i,fxv_level_h(i?m.output_peak:m.input_peak,159),5,i?AMBER:BLUE);
            }
        }else fxv_opto_draw(face,&cfg,fxv_idle?-60:k->level,m.gain_reduction_db);
    }
    fxv_idle=0;fxv_history_bypass=0;
    }else text(p,"Graphics Off",15,105,290,30,16,GREY,1);
    const char*label[3];char value[3][20];unsigned layer=s->shifted?2:1;
    if(s->shifted){
        label[0]="Attack";label[1]="Release";label[2]="Knee";
        snprintf(value[0],sizeof(value[0]),"%.0f ms",(double)k->attack);
        snprintf(value[1],sizeof(value[1]),"%.0f ms",(double)k->release);
        snprintf(value[2],sizeof(value[2]),"%.1f dB",(double)k->knee);
    }else{
        label[0]="Threshold";label[1]="Ratio";label[2]="Gain";
        snprintf(value[0],sizeof(value[0]),"%.1f dB",(double)k->threshold);
        snprintf(value[1],sizeof(value[1]),"%.1f:1",(double)k->ratio);
        snprintf(value[2],sizeof(value[2]),"%+.1f dB",(double)k->gain);
    }
    text(p,s->message&&*s->message?s->message:k->available?(s->shifted?(k->warm?"Shift+DATA: Warm On":"Shift+DATA: Warm Off"):"Hold Shift: Attack / Release / Knee"):"Open the compressor once (Shift+Pad 5)",10,171,300,13,10,GREY,1);
    for(unsigned i=0;i<3;++i)knob_cell(p,i,label[i],value[i],0,layer);
    for(unsigned i=0;i<3;++i){
        double v=st.parameter[s->shifted?3+i:i];
        knob_scale(p,i,fmax(0.0,fmin(1.0,v)),0);
    }
    if(plugin_graphics_on())mixer_view_meters(s,1u<<8,p);
}
extern int mixer_stock_icon(void*,unsigned,int,int,int) __attribute__((weak));
static void fx_stock_icon(const struct resample_painter*p,const struct fx_catalog_entry*e,int x,int y){
 if(!plugin_graphics_on()||!mixer_stock_icon||!p->user||!e)return;
 unsigned icon=3;
 if(!strcmp(e->category,"Modulation"))icon=4;
 else if(!strcmp(e->category,"Drive"))icon=5;
 else if(!strcmp(e->category,"Filter")||!strcmp(e->category,"EQ"))icon=6;
 else if(!strcmp(e->category,"Dynamics"))icon=7;
 else if(!strcmp(e->category,"Emulator"))icon=8;
 mixer_stock_icon(p->user,icon,x,y,18);
}
static void track_fx(const struct mixer_view_state*s,const struct resample_painter*p)
{
    const struct mixer_channel*ch=mixer_view_selected(s);
    const struct fx_stage*stage=s->fx_slot<ch->fx.count?ch->fx.stage+s->fx_slot:NULL;
    rect(p,0,198,320,42,BLACK);
    char counter[16];
    snprintf(counter,sizeof(counter),"%u / %u",ch->fx.count,MIXER_FX_SLOTS);
    rect(p,85,37,231,21,PANEL);
    {char title[24]="";const char*q=fx_mixer_search_get();
    if(s->fx_catalog&&*q)snprintf(title,sizeof(title),"Find: %.14s",q);
    text(p,s->fx_catalog?(*q?title:"Add Effect"):"FX Chain",92,37,143,21,15,WHITE,0);}
    if(s->fx_catalog)text(p,fx_mixer_category_name(s->catalog_filter),240,38,69,19,10,AMBER,1);
    else text(p,ch->fx_bypass?"CHAIN OFF":counter,240,38,69,19,10,ch->fx_bypass?SEND:GREY,1);
    if(s->fx_catalog){
        unsigned total=fx_mixer_filtered_count(s->catalog_filter);
        unsigned first=s->cursor>2?s->cursor-2:0;
        if(first+6>total)first=total>6?total-6:0;
        for(unsigned row=0;row<6&&first+row<total;++row){
            unsigned index=first+row;
            int y=61+(int)row*22;
            int selected=index==s->cursor;
            const struct fx_catalog_entry*entry=fx_mixer_catalog_at(fx_mixer_filtered_index(s->catalog_filter,index));
            am_ui_row(p,85,y,228,20,selected,0);
            fx_stock_icon(p,entry,92,y+1);
            text(p,entry->name,114,y,131,20,strlen(entry->name)>18?11:14,selected?AMBER:WHITE,0);
            const struct pedal_guide*guide=pedal_guide_for(entry->id);
            text(p,guide?guide->type:entry->category,247,y,63,20,9,guide&&selected?WHITE:GREY,1);
        }
        if(!total)text(p,"No effect found",92,99,212,24,14,GREY,1);
        if(total>6){
            int offset,thumb=ui_list_thumb((int)first,(int)total,6,130,&offset);
            rect(p,315,61,2,130,DARK);rect(p,315,61+offset,2,thumb,AMBER);
        }
        char position[32];snprintf(position,sizeof position,"%u / %u",total?s->cursor+1:0,total);
        knob_cell(p,0,"Effect",position,0,0);
        text(p,"DATA",109,202,100,14,10,GREY,1);
        text(p,total?"Press to add":"B2 Search",109,218,100,15,11,WHITE,1);
        knob_cell(p,2,"Filter",fx_mixer_category_name(s->catalog_filter),1,0);
        return;
    }
    const int input_route=s->master==2&&s->input_tab==2;
    if(input_route)input_route_rows(s,p);
    const int comp_row=s->master==1&&s->comp.visible;
    const int pitch=comp_row?22:27,row_h=pitch-3;
    for(unsigned i=0;i<MIXER_FX_SLOTS&&!input_route;++i){
        const struct fx_stage*effect=i<ch->fx.count&&ch->fx.stage[i].kind!=FX_STAGE_EMPTY?ch->fx.stage+i:NULL;
        int y=62+(int)i*pitch;
        int selected=i==s->fx_slot;
        uint32_t ink=0xff000000u|mixer_fx_slot_rgb(i);
        char number[2]={(char)('1'+i),0};
        int badge=(row_h-16)/2;
        rect(p,85,y,231,row_h,selected?SELECTED:PANEL);
        if(selected)rect(p,85,y,2,row_h,ink);
        rect(p,92,y+badge,19,16,WELL);
        text(p,number,92,y+badge,19,16,12,ink,1);
        const char*name=effect?fx_catalog_stage_name(effect):"Empty";
        int width=effect&&!effect->bypass?170:120;
        if(effect)fx_stock_icon(p,fx_catalog_find(effect->kind==FX_STAGE_EQ?0:effect->native_id),117,y+(row_h-18)/2);
        text(p,name,effect?140:117,y,width,row_h,strlen(name)>18&&width<160?11:14,effect?WHITE:GREY,0);
        if(effect&&effect->bypass)text(p,"BYPASS",263,y,48,row_h,9,SEND,1);
        else if(!effect)text(p,"+ ADD",263,y,48,row_h,9,ink,1);
    }
    if(comp_row){
        /* Pinned Master row: the Sample-mode compressor (the same one as Shift+Pad 5). */
        const struct mixer_sample_comp*k=&s->comp;
        int y=62+(int)MIXER_FX_SLOTS*pitch,selected=s->fx_slot==MIXER_COMP_SLOT;
        rect(p,85,y,231,row_h,selected?SELECTED:PANEL);
        if(selected)rect(p,85,y,2,row_h,AMBER);
        rect(p,92,y+(row_h-16)/2,19,16,WELL);
        text(p,"S",92,y+(row_h-16)/2,19,16,12,AMBER,1);
        text(p,"Sample Comp",117,y,110,row_h,14,k->available?WHITE:GREY,0);
        char tag[16];
        if(!k->available)snprintf(tag,sizeof(tag),"N/A");
        else if(k->bypass)snprintf(tag,sizeof(tag),"BYPASS");
        else snprintf(tag,sizeof(tag),"%s",k->type?"OPTO":"DUCK");
        text(p,tag,255,y,56,row_h,9,k->bypass||!k->available?(k->bypass?SEND:GREY):AMBER,1);
        if(k->available&&!k->bypass){char gr[16];snprintf(gr,sizeof(gr),"-%.1f",(double)k->reduction);text(p,gr,225,y,32,row_h,9,GREY,1);}
    }
    if(s->message&&*s->message)text(p,s->message,89,174,222,20,11,AMBER,0);
    else if(!(s->master==2&&s->input_tab==2))text(p,s->master==2?(input_fx_status?input_fx_status():"Input FX: Mic / USB / Rear"):s->master&&s->comp.visible?"S = Sample compressor (Shift+Pad 5)": "Pads 13-16: FX slots",89,174,222,20,10,GREY,0);
    if(s->master==2&&s->input_tab==2){
        int rear=rear_setting&&rear_native_source&&rear_native_source()==1;
        int kind=rear?1:(rear_native_source&&(rear_native_source()==5||rear_native_source()==6||rear_native_source()==7))?2:0;
        char sv[24],sl[24];route_row(s,5,sl,sizeof sl,sv,sizeof sv);
        int src=rear_native_source?rear_native_source():-1,idx=(input_fx_mode&&input_fx_mode()==2)?4:src==0?0:src==1?1:(src==5||src==6||src==7)?2:src==4?3:-1;
        { /* Every source, Rear included: K1 Pan, K2 Threshold, K3 Source */
            char pv[24],tv[24],tl[24];pan(pv,sizeof pv,s->project->input.mix.pan);
            knob_cell(p,0,"Pan",pv,0,0);knob_scale(p,0,(s->project->input.mix.pan+1)*.5,1);
            float db=-40.f;int have=rear_native_threshold&&rear_native_threshold(&db);
            route_row(s,7,tl,sizeof tl,tv,sizeof tv);
            knob_cell(p,1,"Threshold",tv,0,0);if(have)knob_scale(p,1,(db+60.)/60.,0);
        }
        knob_cell(p,2,"Source",sv,s->input_edit!=0&&s->cursor==0&&mixer_view_input_row(0,kind)!=0,0);
        if(idx>=0)knob_steps(p,2,idx,5,AMBER);
        return;
    }
    char balance[20];pan(balance,sizeof balance,ch->mix.pan);
    knob_cell(p,0,"Pan",balance,0,0);
    rect(p,107,202,209,32,PANEL);
    if(s->shifted){
        fx_hint(p,"SHIFT + DATA","Turn move / Press insert",202);
    }else{
        fx_hint(p,"DATA",stage||s->fx_slot==MIXER_COMP_SLOT?"Turn select / Press open":"Turn select / Press add",202);
    }
    if(stage)fx_hint(p,"ERASE","Remove effect",217);
}
static void route_connections(const struct mixer_view_state*s,const struct resample_painter*p)
{
    rect(p,0,36,320,204,BLACK);
    const struct mixer_channel *ch=mixer_view_selected(s);
    char label[64],value[32];
    int sends=s->route_tab==MIXER_ROUTE_SENDS;
    text(p,sends?"Routing / Sends":"Routing / Sidechain",8,38,193,22,17,WHITE,0);
    text(p,ch->name,204,39,108,20,12,AMBER,1);
    if(sends){
        text(p,"FROM",8,59,101,12,10,GREY,0);
        text(p,"TO",153,59,96,12,10,GREY,0);
        text(p,"SEND",262,59,50,12,10,GREY,1);
        for(unsigned i=0;i<MIXER_TRACKS;++i){
            int y=73+(int)i*14,active=!s->master&&i==s->primary;
            unsigned to=s->project->send_to[i];
            float amount=s->project->track[i].mix.send;
            uint32_t ink=to&&amount>0?SEND:GREY;
            rect(p,4,y,312,13,active?SELECTED:PANEL);
            rect(p,6,y+2,2,9,0xff000000u|s->project->track[i].colour);
            snprintf(label,sizeof(label),"%c  %s",'A'+i,s->project->track[i].name);
            track_title(p,label,12,y,96,13,11,active?AMBER:WHITE,0,s->name_elapsed);
            rect(p,113,y+6,29,1,ink);
            text(p,">",139,y,10,13,11,ink,1);
            if(to)snprintf(label,sizeof(label),"%c  %s",'A'+to-1,s->project->track[to-1].name);
            else snprintf(label,sizeof(label),"Off");
            track_title(p,label,154,y,100,13,11,to?WHITE:GREY,0,s->name_elapsed);
            snprintf(value,sizeof(value),"%.0f%%",amount*100);
            text(p,value,263,y,49,13,11,to?WHITE:GREY,1);
        }
        char from[12],to[12],amount[16];
        snprintf(from,sizeof(from),s->master?"Master":"Track %c",'A'+s->primary);
        unsigned destination=s->project->send_to[s->primary];
        if(s->master)snprintf(to,sizeof(to),"--");
        else if(destination)snprintf(to,sizeof(to),"Track %c",'A'+destination-1);
        else snprintf(to,sizeof(to),"Off");
        if(s->master)snprintf(amount,sizeof(amount),"--");
        else snprintf(amount,sizeof(amount),"%.0f%%",ch->mix.send*100);
        knob_cell(p,0,"From",from,s->route_focus==0,0);
        knob_cell(p,1,"To",to,s->route_focus==1,0);
        knob_cell(p,2,"Send",amount,s->route_focus==2,0);
        knob_steps(p,0,s->master?8:(int)s->primary,9,AMBER);
        knob_steps(p,1,s->master?-1:(int)mixer_routing_index(mixer_send_excluded(s->project,1u<<s->primary),destination),mixer_routing_choice_count(mixer_send_excluded(s->project,1u<<s->primary)),AMBER);
        knob_scale(p,2,s->master?0:ch->mix.send,0);
    }else{
        text(p,"KEY SOURCE",8,61,96,12,10,KEY,0);
        text(p,"TARGET FX SLOT",136,61,176,12,10,GREY,0);
        for(unsigned slot=0;slot<MIXER_FX_SLOTS;++slot){
            int y=77+(int)slot*26,active=slot==s->fx_slot;
            const struct fx_stage *stage=slot<ch->fx.count?ch->fx.stage+slot:NULL;
            int sidechain=stage&&stage->kind==FX_STAGE_SIDECHAIN;
            unsigned key=sidechain?(unsigned)fx_sidechain_value(0,stage->parameter[0]):0;
            uint32_t ink=sidechain&&key?KEY:GREY;
            rect(p,4,y,312,24,active?SELECTED:PANEL);
            if(active)rect(p,4,y,2,24,AMBER);
            if(key)snprintf(label,sizeof(label),"%c  %s",'A'+key-1,s->project->track[key-1].name);
            else snprintf(label,sizeof(label),sidechain?"Off":"--");
            track_title(p,label,11,y,96,24,12,ink,0,s->name_elapsed);
            for(int x=112;x<137;x+=6)rect(p,x,y+11,3,1,ink);
            text(p,">",137,y,10,24,12,ink,1);
            snprintf(label,sizeof(label),"%u  %s",slot+1,sidechain?"Sidechain":stage?fx_catalog_stage_name(stage):"Empty");
            text(p,label,152,y,158,13,12,stage?WHITE:GREY,0);
            if(sidechain)snprintf(label,sizeof(label),stage->bypass||ch->fx_bypass?"Bypassed":"Threshold %.1f dB",fx_sidechain_value(1,stage->parameter[1]));
            else snprintf(label,sizeof(label),stage?"No external key input":"Press DATA: add sidechain");
            text(p,label,152,y+13,158,11,9,sidechain&&(stage->bypass||ch->fx_bypass)?SEND:GREY,0);
        }
        const struct fx_stage *stage=s->fx_slot<ch->fx.count?ch->fx.stage+s->fx_slot:NULL;
        int sidechain=stage&&stage->kind==FX_STAGE_SIDECHAIN;
        unsigned key=sidechain?(unsigned)fx_sidechain_value(0,stage->parameter[0]):0;
        if(!sidechain)snprintf(value,sizeof(value),"--");
        else if(key)snprintf(value,sizeof(value),"Track %c",'A'+key-1);
        else snprintf(value,sizeof(value),"Off");
        knob_cell(p,0,"Key",value,0,0);
        snprintf(value,sizeof(value),"Slot %u",s->fx_slot+1);knob_cell(p,1,"FX",value,1,0);
        snprintf(value,sizeof(value),s->master?"Master":"Track %c",'A'+s->primary);
        knob_cell(p,2,"To",value,0,0);
        knob_steps(p,0,sidechain?(int)mixer_routing_index(s->master?0:1u<<s->primary,key):-1,mixer_routing_choice_count(s->master?0:1u<<s->primary),KEY);
        knob_steps(p,1,(int)s->fx_slot,4,AMBER);
        knob_steps(p,2,s->master?8:(int)s->primary,9,AMBER);
    }
    text(p,s->message&&*s->message?s->message:sends?
         "Turn DATA: change / Press: focus":"DATA: FX slot / Press: add or edit",
         8,185,304,12,10,s->message&&*s->message?AMBER:GREY,0);
}
extern unsigned music_rec_get(unsigned field) __attribute__((weak));
extern unsigned sample_record_ui_record_tap(void) __attribute__((weak));
extern int sample_record_mix_snapshot(struct mixer_project*,int*) __attribute__((weak));
static void rec_values(unsigned*point,unsigned*track,unsigned*wet)
{
    *point=music_rec_get?music_rec_get(0):0;*track=music_rec_get?music_rec_get(1):0;*wet=music_rec_get?music_rec_get(2):1;
    if(*point>2){*point=2;}
    if(*track>7){*track=0;}
    if(*wet>1){*wet=1;}
}
extern int rear_native_monitor(void) __attribute__((weak));
extern int input_fx_pitch(float*hz) __attribute__((weak));
/* Tuner text "A4 +3c" for the detected input pitch; 0 when there is none. */
static int tuner_read(char*out,unsigned n,double*cents)
{
    static const char*const note[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    float hz=0;
    *cents=0;
    if(!input_fx_pitch||!input_fx_pitch(&hz)||hz<20.f){snprintf(out,n,"--");return 0;}
    double m=69+12*log2((double)hz/440.0);
    long r=lround(m);
    double c=(m-(double)r)*100;
    int index=(int)(((r%12)+12)%12),octave=(int)(r>=0?r/12:-1)-1;
    snprintf(out,n,"%s%d %+.0fc",note[index],octave,c);
    *cents=c;return 1;
}
static void route_row(const struct mixer_view_state*s,unsigned row,char*lab,unsigned labn,char*val,unsigned valn)
{
    (void)s;
    static const char*const via[]={"Input","Track","Master"};
    static const char*const modes[]={"Stereo","Rear L","Rear R","L+R Split","L+R Mix"};
    unsigned point,track,wet;rec_values(&point,&track,&wet);
    switch(row){
    case 9:case 10:case 11:case 12:case 13:case 14:{
        unsigned ch=(row-9)/3,field=(row-9)%3;
        unsigned v=rear_setting?rear_setting(ch,field==0?REAR_LEVEL:field==1?REAR_PAN:REAR_MONITOR):0;
        snprintf(lab,labn,"Rear %c %s",ch?'R':'L',field==0?"level":field==1?"pan":"monitor");
        if(field==0)snprintf(val,valn,"%u %%",v);
        else if(field==2)snprintf(val,valn,"%s",v?"On":"Off");
        else if(v==50)snprintf(val,valn,"Centre");
        else snprintf(val,valn,"%c %u",v<50?'L':'R',v<50?50-v:v-50);
        break;}
    case 0:{double cents;snprintf(lab,labn,"Tuner >");tuner_read(val,valn,&cents);break;}
    case 1:{int m=rear_native_monitor?rear_native_monitor():0;
        snprintf(lab,labn,"Monitor");snprintf(val,valn,"%s",m==2?"On":m==1?"Auto":"Off");break;}
    case 2:snprintf(lab,labn,"Record via");snprintf(val,valn,"%s",via[point]);break;
    case 3:snprintf(lab,labn,"Record track");
        if(point==1)snprintf(val,valn,"Track %c",'A'+track);else snprintf(val,valn,"-");break;
    case 4:
#ifdef MPC_MULTI_INPUT_STAGE3
        {static const char*names[]={"Dry","Source FX","Track FX"};unsigned tap=sample_record_ui_record_tap?sample_record_ui_record_tap():1;snprintf(lab,labn,"Record tap");snprintf(val,valn,"%s",names[tap<3?tap:1]);break;}
#else
        snprintf(lab,labn,"Record FX");snprintf(val,valn,"%s",wet?"Wet":"Dry");break;
#endif
    case 15:case 5:{unsigned m=input_fx_mode?input_fx_mode():1;int src=rear_native_source?rear_native_source():-1;snprintf(lab,labn,"Input");
        snprintf(val,valn,"%s",m==2?"Synth":src==0?"Mic":src==1?"Rear":(src==5||src==6||src==7)?"USB":src==4?"Resample":"?");if(m!=2&&src!=0&&src!=1&&src!=5&&src!=4&&src!=6&&src!=7)snprintf(val,valn,"Src #%d",src);break;}
    case 8:snprintf(lab,labn,"MIDI In >");val[0]=0;break;
    case 7:{float db;snprintf(lab,labn,"Threshold");if(rear_native_threshold&&rear_native_threshold(&db))snprintf(val,valn,db<=-96?"Off":"%.0f dB",(double)db);else snprintf(val,valn,"--");break;}
    default:{
#ifdef MPC_MULTI_INPUT_STAGE3
        struct mixer_project p;int wait=0;static const char*names[]={"Stereo","L+R Split","L+R Mix"};unsigned common_mode=0;
        if(sample_record_mix_snapshot&&sample_record_mix_snapshot(&p,&wait))common_mode=p.source_split?(rear_setting&&rear_setting(0,REAR_MODE)==REAR_MIX?2:1):0;
        snprintf(lab,labn,"Input mode");snprintf(val,valn,"%s",names[common_mode]);break;
#endif
        int us=rear_native_source?rear_native_source():-1;
        if(us==5||us==6||us==7){snprintf(lab,labn,"USB mode");snprintf(val,valn,"%s",us==6?"Left":us==7?"Right":"Stereo");break;}
        unsigned mode=rear_setting?rear_setting(0,REAR_MODE):0;if(mode>REAR_MIX)mode=0;
        snprintf(lab,labn,"Rear mode");snprintf(val,valn,"%s",modes[mode]);}
    }
}
void mixer_view_route_text(unsigned id,char*lab,unsigned labn,char*val,unsigned valn){route_row(NULL,id,lab,labn,val,valn);}
static void input_route_rows(const struct mixer_view_state*s,const struct resample_painter*p)
{
    int rear=rear_native_source&&rear_native_source()==1;
    rect(p,85,37,231,21,PANEL);
    unsigned point,track,wet;rec_values(&point,&track,&wet);
    if(s->message&&*s->message)text(p,s->message,92,37,220,21,11,AMBER,0);
    else{
        text(p,"Input routing",92,37,152,21,15,WHITE,0);
        
    }
    int kind=rear?1:(rear_native_source&&(rear_native_source()==5||rear_native_source()==6||rear_native_source()==7))?2:0;
    if(input_fx_mode&&input_fx_mode()==2)kind=0;
    unsigned rows=mixer_view_input_rows(kind);
    const unsigned vis=6;const int pitch=23,rh=22;
    unsigned top=0;
    if(rows>vis){int t=(int)s->cursor-(int)vis/2;if(t<0)t=0;if(t>(int)(rows-vis))t=(int)(rows-vis);top=(unsigned)t;}
    unsigned shown_rows=rows<vis?rows:vis;
    int rw=rows>vis?224:231;
    for(unsigned n=0;n<shown_rows;++n){
        unsigned i=top+n;
        char lab[24],val[24];
        unsigned id=mixer_view_input_row(i,kind);
        route_row(s,id,lab,sizeof lab,val,sizeof val);
        int y=60+(int)n*pitch,on=i==s->cursor,edit=on&&s->input_edit,locked=id==3&&point!=1;
        am_ui_row(p,85,y,rw,rh,on,edit);
        text(p,lab,92,y,100,rh,13,locked?GREY:on?AMBER:WHITE,0);
        text(p,val,196+(edit?10:0),y,rw-111-(edit?20:0),rh,13,locked?GREY:on?AMBER:WHITE,1);
        if(edit&&!locked){int current=0,maximum=0;
            if(id==1){current=rear_native_monitor?rear_native_monitor():0;maximum=2;}
            else if(id>=2&&id<=4){current=id==2?(int)point:id==3?(int)track:(int)wet;maximum=id==2?2:id==3?7:1;}
            else if(id==5||id==15){int src=rear_native_source?rear_native_source():0;current=input_fx_mode&&input_fx_mode()==2?4:src==1?1:src==5||src==6||src==7?2:src==4?3:0;maximum=4;
#ifdef MPC_MULTI_INPUT_STAGE3
                if(id==5){current=(int)source_input_menu_choice(src,input_fx_mode&&input_fx_mode()==2);maximum=3;}
#endif
            }
            else if(id==6){int src=rear_native_source?rear_native_source():0;current=kind==2?(src==6?1:src==7?2:0):(int)(rear_setting?rear_setting(0,REAR_MODE):0);maximum=kind==2?2:4;}
#ifdef MPC_MULTI_INPUT_STAGE3
            if(id==6){struct mixer_project p;int wait=0;current=0;if(sample_record_mix_snapshot&&sample_record_mix_snapshot(&p,&wait))current=p.source_split?(rear_setting&&rear_setting(0,REAR_MODE)==REAR_MIX?2:1):0;maximum=2;}
            if(id==4){current=sample_record_ui_record_tap?(int)sample_record_ui_record_tap():1;maximum=2;}
#endif
            else if(id==7){float db=-60;if(rear_native_threshold)rear_native_threshold(&db);current=(int)lroundf(db)+60;maximum=60;
#ifdef MPC_MULTI_INPUT_STAGE3
                current=db<=-96?0:(int)lroundf(fmaxf(0,fminf(60,db+60)))+1;maximum=61;
#endif
            }
            else if(id>=9&&id<=14){unsigned field=(id-9)%3;current=(int)(rear_setting?rear_setting((id-9)/3,field==0?REAR_LEVEL:field==1?REAR_PAN:REAR_MONITOR):0);maximum=field==2?1:100;}
            ui_choice_arrows(p,196,y,rw-111,rh,ui_choice_directions(current,0,maximum),AMBER);
        }
    }
    if(rows>vis){ /* scroll bar */
        int th=(int)shown_rows*pitch-1,ty=60;
        rect(p,312,ty,4,th,0xff262626u);
        int bh=th*(int)vis/(int)rows;if(bh<8)bh=8;
        int by=ty+(th-bh)*(int)top/(int)(rows-vis);
        rect(p,312,by,4,bh,AMBER);
    }
}
void mixer_view_context(const struct mixer_view_state*s,const struct resample_painter*p)
{
    if(s->page==MIXER_INSPECT&&s->route_tab){route_connections(s,p);return;}
    rect(p,80,36,240,162,BLACK);
    if(s->page==MIXER_ASSIGN||s->page==MIXER_INSPECT){
        unsigned target=s->master?0:s->primary+1;
        int inspect=s->page==MIXER_INSPECT;
        const struct mixer_channel*ch=mixer_view_selected(s);
        uint32_t hue=0xff000000u|ch->colour;
        rect(p,85,37,231,21,PANEL);
        text(p,inspect?"Pad Routing":"Assign Pads",92,37,152,21,15,WHITE,0);
        text(p,inspect?"VIEW ONLY":"PAD FX",245,38,64,19,10,GREY,1);
        for(unsigned bank=0;bank<8;++bank){
            unsigned count=0;
            for(unsigned pad=0;pad<16;++pad){
                unsigned sound=bank*16+pad;
                if((s->present[sound/64]&(UINT64_C(1)<<(sound%64)))&&s->project->output[sound]==target)++count;
            }
            int x=85+(int)bank*29;
            char letter[2]={(char)('A'+bank),0};
            rect(p,x,62,27,17,bank==s->bank?SELECTED:PANEL);
            if(bank==s->bank)rect(p,x,62,27,1,AMBER);
            text(p,letter,x,63,27,15,11,bank==s->bank?AMBER:count?WHITE:GREY,1);
            if(count)rect(p,x+20,74,3,2,hue);
        }
        for(unsigned pad=0;pad<16;++pad){
            unsigned sound=s->bank*16+pad;
            int loaded=(s->present[sound/64]&(UINT64_C(1)<<(sound%64)))!=0;
            int routed=loaded&&s->project->output[sound]==target;
            int x=85+(int)(pad%4)*58,y=84+(3-(int)(pad/4))*22;
            rect(p,x,y,55,20,routed?SELECTED:loaded?PANEL:WELL);
            if(routed)rect(p,x,y,2,20,hue);
            if(sound==s->sound)border(p,x,y,55,20,WHITE);
            char number[4];snprintf(number,sizeof(number),"%u",pad+1);
            text(p,number,x+3,y,49,20,12,routed?WHITE:GREY,1);
        }
        rect(p,85,175,3,8,hue);
        text(p,"Routed here",92,173,92,13,10,GREY,0);
        text(p,inspect?"+/-: bank":"PAD BANK: bank",192,173,122,13,10,GREY,1);
        text(p,s->message&&*s->message?s->message:inspect?"PAD BANK: track  /  DATA: pad":"+/-: track   /   Press pad: assign",
             86,187,230,11,10,s->message&&*s->message?AMBER:GREY,0);
        rect(p,0,198,320,42,BLACK);
        if(!inspect)footer(s,p);else{char bank[2]={(char)(65+s->bank),0};knob_cell(p,2,"Bank",bank,0,0);}
    }else if(s->fx_editing){
        track_fx(s,p);
    }else{
        text(p,"Track FX",90,70,220,22,16,WHITE,0);
        text(p,"Coming later",90,100,220,20,13,GREY,0);
        rect(p,0,198,320,42,BLACK);
    }
}
void mixer_view_meters(const struct mixer_view_state*s,unsigned mask,const struct resample_painter*p)
{
    if(!s||!s->project||!p||!p->rect||!p->text)return;

#ifdef MPC_MULTI_INPUT_STAGE2
    if(s->synth_shortcuts||s->synth_page||s->source_page)return;
    if(s->synth_fx_channel){
        if(!s->fx_parameters&&!s->fx_delete&&!s->name_edit)synth_meter(s->synth_fx_peak,46,106,14,86,p);
        return;
    }
#endif
    if(s->page==MIXER_INSPECT&&s->route_tab)return;
    if(s->page==MIXER_OVERVIEW){
        for(unsigned i=0;i<8;++i)if(mask&(1u<<i)){
            int x=(int)(i%4)*80,y=i<4?121:44;
            vmeter(s,i,x+34,y+18,12,77-24,p);
            send_meter(s,i,x+22,y+20,77-26,p);
        }
    }else{
        unsigned track=s->master?8:s->primary;
        if((mask&(1u<<track))||(s->master==2&&!s->fx_parameters&&!s->fx_catalog)){
            if(s->page==MIXER_KNOB_FX&&s->fx_parameters){
                if(!s->fx_grid)effect_send_meter(s,p);
            }else{
                if(s->master!=2)vmeter(s,track==8?9:track,46,106,14,86,p);
                else input_meter(46,106,14,86,p);
                if(track<MIXER_TRACKS)send_meter(s,track,32,106,86,p);
            }
        }
    }
}
static void fx_delete_confirm(const struct mixer_view_state*s,const struct resample_painter*p)
{
    const struct mixer_channel*ch=mixer_view_selected(s);
    rect(p,0,0,320,36,PANEL);
    rect(p,0,36,320,204,BLACK);
    mixer_key(p,"Cancel",2,1,102,18,14,WHITE,0);
    mixer_key(p,"Delete",215,1,103,18,14,SEND,1);
    int point=s->fx_delete==MIXER_DELETE_POINT;
    text(p,point?"Graphic EQ":"FX Chain",108,1,104,17,12,GREY,1);
    rect(p,0,35,320,1,LINE);
    rect(p,36,68,248,104,PANEL);
    rect(p,36,68,248,2,SEND);
    text(p,point?"Remove EQ point?":"Remove effect?",44,83,232,29,20,WHITE,1);
    if(point&&s->fx_slot<ch->fx.count){
        const struct fx_eq_config *eq=&ch->fx.stage[s->fx_slot].eq;
        if(s->parameter_page<eq->count){
            char detail[40];
            snprintf(detail,sizeof(detail),"Point %u  /  %.0f Hz",
                s->parameter_page+1,eq->band[s->parameter_page].hz);
            text(p,detail,44,122,232,24,16,GREY,1);
        }
    }else if(s->fx_slot<ch->fx.count)
        text(p,fx_catalog_stage_name(ch->fx.stage+s->fx_slot),44,122,232,24,16,GREY,1);
}


void mixer_view_tuner_ex(const struct resample_painter*p,const char*tag,int have,float hz,const char*idle,const char*hint)
{
    static const char*const names[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    static long last_note=-1000;
    static double shown;
    int ok=have&&hz>=20.f;
    long note=0;
    double cents=0;
    char line[48];
    const int cx=160;
    const uint32_t TUNE_CYAN=0xff00c8ffu,TUNE_GREEN=0xff1fd8a0u;
    if(ok){
        double m=69+12*log2((double)hz/440.0);
        note=lround(m);
        cents=(m-(double)note)*100;
        if(note!=last_note){last_note=note;shown=cents;}
        else shown+=(cents-shown)*.45;
    }else last_note=-1000;
    rect(p,0,0,320,240,BLACK);
    am_ui_buttons(p,0);
    text(p,"Back",2,2,102,25,13,WHITE,1);
#ifdef MPC_SAMPLE_LIVE_TUNER
    text(p,"Key",108,2,102,25,13,AMBER,1);
#else
    text(p,"Tuner",108,2,102,25,13,AMBER,1);
#endif
    int index=ok?(int)(((note%12)+12)%12):-1;
    for(int i=0;i<12;++i){
        int x=10+i*25;
        if(i==index){
            text(p,names[i],x-6,36,37,40,30,TUNE_CYAN,1);
            rect(p,x+2,78,21,2,TUNE_CYAN);
        }else text(p,names[i],x-2,46,29,26,16,GREY,1);
    }
    /* Straight scale: 2.8 px per cent, 0 in the middle. */
    rect(p,20,142,281,1,GREY);
    for(int c=-50;c<=50;c+=5){
        int x=cx+(int)lround(c*2.8),h=c==0?44:c%10==0?18:9;
        rect(p,x,142-h,1,h,c==0?TUNE_CYAN:c%50==0?WHITE:GREY);
    }
    text(p,"-50 c",8,150,60,16,11,GREY,0);
    text(p,"0",cx-20,150,40,16,11,GREY,1);
    text(p,"+50 c",252,150,60,16,11,GREY,0);
    if(ok){
        double v=shown<-50?-50:shown>50?50:shown;
        int x=cx+(int)lround(v*2.8);
        uint32_t ink=fabs(cents)<=5.0?TUNE_GREEN:AMBER;
        rect(p,x-1,92,3,56,ink);
        snprintf(line,sizeof line,"%.1f Hz",(double)hz);
        text(p,line,12,176,130,28,20,WHITE,0);
        snprintf(line,sizeof line,"%s%ld",names[index],(note>=0?note/12:-1)-1);
        text(p,line,150,170,70,36,28,TUNE_CYAN,1);
        snprintf(line,sizeof line,"%+.0f c",cents);
        text(p,line,228,176,80,28,20,ink,0);
    }else{
        text(p,idle,12,178,296,26,17,GREY,1);
    }
    if(hint&&*hint){text(p,hint,214,2,105,25,13,WHITE,1);}
    text(p,tag,180,214,132,16,12,GREY,1);
}
void mixer_view_sample_key(const struct resample_painter*p,const char*tag,int key,unsigned frames)
{
    static const char*const names[]={"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
    char result[32];int ready=key>=0&&key<24;
    rect(p,0,0,320,240,BLACK);am_ui_buttons(p,0);
    text(p,"Back",2,2,102,25,13,WHITE,1);
    text(p,"Note",108,2,102,25,13,AMBER,1);
    text(p,"Reset",214,2,104,25,13,WHITE,1);
    text(p,"KEY ESTIMATE",8,44,304,18,13,GREY,1);
    if(ready)snprintf(result,sizeof result,"%s %s",names[key%12],key<12?"major":"minor");
    else snprintf(result,sizeof result,"%s",key==-2?"Ambiguous":frames?"Listening...":"Play a phrase");
    text(p,result,6,69,308,46,ready?34:24,ready?0xff1fd8a0u:WHITE,1);
    unsigned scale=key<12?0xab5u:0x5adu;
    for(int i=0;i<12;++i){
        int root=ready&&i==key%12,member=ready&&(scale&(1u<<((i+12-key%12)%12)));
        int x=10+i*25;
        rect(p,x,126,23,26,root?AMBER:member?0xff175347u:0xff202020u);
        text(p,names[i],x,126,23,26,12,root?BLACK:member?WHITE:GREY,1);
    }
    text(p,ready?"Estimated key":"Play a phrase with several notes",4,166,312,24,14,WHITE,1);
    text(p,tag,8,207,304,22,14,GREY,1);
}
void mixer_view_tuner_mode(const struct resample_painter*p,unsigned mode)
{
    float hz=0;
    int have=input_fx_pitch&&input_fx_pitch(&hz);
#ifdef MPC_SAMPLE_LIVE_TUNER
    if(mode>1){
        unsigned frames=0;
        int key=input_key_estimate(mode,have?hz:0,&frames);
        mixer_view_sample_key(p,"Input",key,frames);
        return;
    }
#else
    (void)mode;
#endif
    mixer_view_tuner_ex(p,"Input",have,hz,"Play or sing a note","");
}
void mixer_view_tuner(const struct resample_painter*p){
    mixer_view_tuner_mode(p,1);
}
extern unsigned am_synth_param_get(unsigned) __attribute__((weak));
#pragma weak am_synth_peek
#pragma weak am_synth_instance_peek
#pragma weak am_synth_scope_read
extern unsigned workflow_synth_live_slot(void) __attribute__((weak));
extern uint64_t am_synth_pad_info(unsigned,unsigned*) __attribute__((weak));
extern void music_get_key(int*,int*) __attribute__((weak));
extern unsigned music_light_colour_count(void) __attribute__((weak));
extern unsigned music_light_colour_choice(unsigned) __attribute__((weak));
extern unsigned music_light_colour_index(unsigned) __attribute__((weak));
extern const char *music_light_colour_name(unsigned) __attribute__((weak));
/* UI slot id -> engine parameter (0-9 direct, 17-27 = 11-21), -1 for the 16 Levels key settings */
static int synth_pidx(int id){return id>=0&&id<10?id:id>=17&&id<=41?id-6:-1;}

static unsigned synth_view_value(const struct mixer_view_state*s,unsigned index,unsigned fallback)
{
    struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
    unsigned count=view_automation(s,s->synth_instrument?AM_AUTO_SYNTH_INSTANCE:AM_AUTO_SYNTH,s->synth_instrument?s->synth_instrument:1,values);
    for(unsigned i=0;i<count;++i)if(values[i].parameter==index)
        return (unsigned)lroundf(values[i].value*am_synth_parameter_max(index));
    if(s->synth_instrument&&index<AM_SYNTH_PARAMS)return s->synth_parameters[index];
    return am_synth_param_get?am_synth_param_get(index):fallback;
}

static unsigned synth_pv(const struct mixer_view_state*s,int id)
{
    int index=synth_pidx(id);
    return index<0?0:synth_view_value(s,(unsigned)index,0);
}
const char *mixer_view_synth_name(int id)
{
    static const char*const names[42]={"Wave","Cutoff","Attack","Decay","Sustain","Release","Level","MIDI channel","Mic","Fader","Layout","Tonic","Scale","Octave","Transpose16","Colour","Role","Filter","Resonance","Env > Cutoff","LFO Rate","LFO Depth","LFO Target","Unison","Detune","Spread","Glide","Velocity","Osc2 Wave","Osc2 Mix","Osc2 Semi","Sub","Noise","Drive","Osc2 Fine","Bend range","F.Attack","F.Decay","F.Sustain","F.Release","Key track","LFO Shape"};
    return id>=0&&id<42?names[id]:"";
}
static void synth_text(const struct mixer_view_state*s,int id,char*name,size_t nn,char*val,size_t vn)
{
    static const char*const rolen[4][5]={{"Original","","","",""},{"Original","","","",""},{"Tonic","Scale","Other","Original",""},{"I","Key notes","IV","V","Original"}};
    static const char*const waves[4]={"Sine","Saw","Square","Triangle"};
    static const char*const lay[4]={"Monochrome","Piano","Scale","Degrees"};
    static const char*const root[13]={"Project","C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    static const char*const scl[9]={"Project","Major","Natural Minor","Dorian","Phrygian","Lydian","Mixolydian","Locrian","Chromatic"};
    if(id<0||(id>41&&id!=50&&id!=51)){name[0]=val[0]=0;return;}
    snprintf(name,nn,"%s",mixer_view_synth_name(id));
    unsigned v=synth_pv(s,id);
    switch(id){
        case 0:snprintf(val,vn,"%s",waves[v%4]);break;
        case 7:snprintf(val,vn,"%u",v+1);break;
        case 8:snprintf(val,vn,"%s",v?"On":"Off");break;
        case 9:snprintf(val,vn,"%s",v==1?"Mod":v==2?"Pitch":"Off");break;
        case 10:snprintf(val,vn,"%s",music_performance&&music_performance(1,2)?"Chords":lay[s->synth_layout%4]);break;
        case 11:if(s->synth_root%13==0){int pt=0,ps=0;if(music_get_key)music_get_key(&pt,&ps);static const char*const nn[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};snprintf(val,vn,"%s (P)",nn[(unsigned)(pt<0||pt>11?0:pt)]);}else snprintf(val,vn,"%s",root[s->synth_root%13]);break;
        case 12:if(s->synth_scale%9==0){int pt=0,ps=0;if(music_get_key)music_get_key(&pt,&ps);snprintf(val,vn,"%s (P)",scl[(unsigned)(ps<0||ps>7?0:ps)+1u]);}else snprintf(val,vn,"%s",scl[s->synth_scale%9]);break;
        case 13:snprintf(val,vn,"%u",s->synth_octave);break;
        case 14:if(music_levels_k1_octave&&music_levels_k1_octave()){snprintf(name,nn,"Octave");snprintf(val,vn,"%+d",((int)s->synth_transpose-24)/(s->synth_layout==3?7:12));break;}snprintf(val,vn,s->synth_layout==3?"%+d steps":"%+d st",(int)s->synth_transpose-24);break;
        case 15:snprintf(val,vn,"%s",music_light_colour_name?music_light_colour_name(s->synth_cols[mixer_view_synth_field(s->synth_layout,s->synth_role)]):"-");break;
        case 16:snprintf(val,vn,"%s",rolen[s->synth_layout%4][s->synth_role%5]);break;
        case 50:snprintf(name,nn,"Arp");snprintf(val,vn,"%s",music_performance&&music_performance(1,0)?"On":"Off");break;
        case 51:{static const char*const patterns[]={"Up","Down","Up-Down","Up-Down+","Random","As Played","Chord"};unsigned pattern=music_performance?music_performance(1,1):1;snprintf(name,nn,"Pattern");snprintf(val,vn,"%s",patterns[pattern>=1&&pattern<=7?pattern-1:0]);break;}
        case 17:snprintf(val,vn,"%s",v%3==0?"Low pass":v%3==1?"High pass":"Band pass");break;
        case 20:snprintf(val,vn,"%.1f Hz",0.1*pow(200.0,v/127.0));break;
        case 22:snprintf(val,vn,"%s",v%3==0?"Pitch":v%3==1?"Filter":"Amp");break;
        case 23:snprintf(val,vn,"%u voice%s",v%4+1,v%4?"s":"");break;
        case 24:snprintf(val,vn,"%u ct",v*50/127);break;
        case 26:if(v)snprintf(val,vn,"%.0f ms",5.0*pow(200.0,v/127.0));else snprintf(val,vn,"Off");break;
        case 28:snprintf(val,vn,"%s",waves[v%4]);break;
        case 30:snprintf(val,vn,"%+d st",((int)v*24+63)/127-12);break;
        case 34:snprintf(val,vn,"%+d ct",((int)v-64)*50/64);break;
        case 35:snprintf(val,vn,"%u st",(v*12u+63u)/127u);break;
        case 41:snprintf(val,vn,"%s",v%4==0?"Sine":v%4==1?"Triangle":v%4==2?"Square":"Saw");break;
        case 19:case 21:case 29:case 31:case 32:case 33:case 40:if(!v){snprintf(val,vn,"Off");break;}
            /* fallthrough */
        case 18:case 25:case 27:snprintf(val,vn,"%u%%",v*100/127);break;
        default:snprintf(val,vn,"%u",v);
    }
}
/* Synth keyboard settings as the Sample Record K panels show them: id 10 Layout, 11 Key, 12 Scale, 13 Octave, 15 Colour, 16 Role. */
void mixer_view_synth_cfg_text(unsigned id,unsigned layout,unsigned root,unsigned scale,unsigned transpose,unsigned role,const unsigned char*cols,char*lab,unsigned labn,char*val,unsigned valn){
    struct mixer_view_state s;memset(&s,0,sizeof s);s.synth_layout=layout;s.synth_root=root;s.synth_scale=scale;s.synth_transpose=transpose;s.synth_role=role;if(cols)memcpy(s.synth_cols,cols,6);
    synth_text(&s,(int)id,lab,labn,val,valn);
}
static float synth_wave_at(unsigned w,float ph)
{
    return w==0?sinf(6.2831853f*ph):w==1?2.0f*ph-1.0f:w==2?(ph<0.5f?1.0f:-1.0f):(ph<0.5f?4.0f*ph-1.0f:3.0f-4.0f*ph);
}
float mixer_view_synth_frac(const struct mixer_view_state*s,int id);
static float synth_frac(const struct mixer_view_state*s,int id)
{
    unsigned v=synth_pv(s,id);
    switch(id){
        case 17:case 22:return (float)(v%3)/2.0f;
        case 28:case 41:return (float)(v%4)/3.0f;
        case 30:return (float)(((int)v*24+63)/127)/24.0f;
        case 35:return (float)((v*12u+63u)/127u)/12.0f;
        case 23:return (float)(v%4)/3.0f;
        case 0:return (float)(v%4)/3.0f;
        case 7:return (float)v/15.0f;
        case 8:return v?1.0f:0.0f;
        case 9:return (float)(v%3)/2.0f;
        case 10:return music_performance?(music_performance(1,2)?1.f:(float)(s->synth_layout%4)/4.f):(float)(s->synth_layout%4)/3.f;
        case 11:return (float)(s->synth_root%13)/12.0f;
        case 12:return (float)(s->synth_scale%9)/8.0f;
        case 13:return (float)(s->synth_octave%8)/7.0f;
        case 14:return music_levels_k1_octave&&music_levels_k1_octave()?fmaxf(0,fminf(1,(((int)s->synth_transpose-24)/(s->synth_layout==3?7.f:12.f)+2.f)/4.f)):(float)(s->synth_transpose%49)/48.0f;
        case 50:return music_performance?(float)music_performance(1,0):0;
        case 51:return music_performance?(music_performance(1,1)-1)/6.f:0;
        case 15:{unsigned n=music_light_colour_count?music_light_colour_count():2;return n>1&&music_light_colour_index?(float)music_light_colour_index(s->synth_cols[mixer_view_synth_field(s->synth_layout,s->synth_role)])/(float)(n-1):0.0f;}
        case 16:return mixer_view_synth_roles(s->synth_layout)>1?(float)(s->synth_role%5)/(float)(mixer_view_synth_roles(s->synth_layout)-1):0.0f;
        default:return id<0?0.0f:(float)v/127.0f;
    }
}
float mixer_view_synth_frac(const struct mixer_view_state*s,int id){return synth_frac(s,id);}
static void synth_line(const struct resample_painter*p,int x,int y0,int y1,uint32_t col){int a=y0<y1?y0:y1,b=y0<y1?y1:y0;rect(p,x,a,2,b-a+2,col);} /* connected 2 px line segment */
/* Synth module art: the same painter draws the big module (top left) and the thumbnails (right). */
static void synth_art_tone(const struct mixer_view_state*s,const struct resample_painter*p,int x,int y,int w,int h,const struct am_synth_state*live,int playing,int on,const struct am_synth_scope*scope)
{
    unsigned wv=synth_view_value(s,0,0),cut=synth_view_value(s,1,100);
    float amp=0.15f+0.85f*(live->peak*5.0f>1.0f?1.0f:live->peak*5.0f);
    float phase=(float)(s->now_ms%1000u)/1000.0f*(1.0f+live->bend*0.5f);
    float wob=live->mod*0.05f*sinf((float)(s->now_ms%1000u)/1000.0f*6.2831853f*5.5f);
    int mid=y+h/2,cols=w/4;if(cols<8)cols=8;int cw=w/cols;if(cw<1)cw=1;
    rect(p,x+2,mid,w-4,1,0xff303030u);
    int prev=mid;
    for(int i=0;i<cols;++i){
        float ph=(float)i/(float)cols*2.0f+phase+wob;ph-=(float)(int)ph;if(ph<0.0f)ph+=1.0f;
        float v=scope&&scope->count?scope->sample[(unsigned)i*(scope->count-1)/(unsigned)(cols-1)]*4.0f:playing?0:synth_wave_at(wv,ph);if(v>1)v=1;if(v< -1)v=-1;
        int yy=mid-(int)(v*(float)(h/2-3)*(scope?1.f:amp*(0.35f+0.65f*(float)cut/127.0f)));
        synth_line(p,x+2+i*cw,i?prev:yy,yy,on?(playing?AMBER:0xff806018u):0xff604810u);prev=yy;
    }
}
static void synth_art_env(const struct mixer_view_state*s,const struct resample_painter*p,int x,int y,int w,int h,int on,unsigned first) /* first engine param of Attack, Decay, Sustain, Release */
{
    unsigned a=synth_view_value(s,first,0),d=synth_view_value(s,first+1,0),su=synth_view_value(s,first+2,0),r=synth_view_value(s,first+3,0);
    float wa=4.0f+(float)a/127.0f*14.0f,wd=4.0f+(float)d/127.0f*14.0f,ws=14.0f,wr=4.0f+(float)r/127.0f*14.0f,tot=wa+wd+ws+wr,sus=(float)su/127.0f;
    int iw=w-6,ih=h-6;
    int prev=y+3+ih;
    for(int i=0;i<iw;++i){
        float t=(float)i/(float)iw*tot,v;
        if(t<wa)v=t/wa;else if(t<wa+wd)v=1.0f-(1.0f-sus)*(t-wa)/wd;else if(t<wa+wd+ws)v=sus;else v=sus*(1.0f-(t-wa-wd-ws)/wr);
        int yy=y+3+ih-(int)(v*(float)ih);
        synth_line(p,x+3+i,i?prev:yy,yy,on?AMBER:0xff604810u);prev=yy;
    }
}
static void synth_art_filter(const struct mixer_view_state*s,const struct resample_painter*p,int x,int y,int w,int h,int on,int big)
{
    unsigned type=synth_pv(s,17)%3,cut=synth_view_value(s,1,100),res=synth_pv(s,18),depth=synth_pv(s,21);
    float fc=0.08f+0.84f*(float)cut/127.0f,q=0.6f+(float)res/127.0f*5.0f;
    int ch=big?h*2/3:h-4,iw=w-6;
    int prev=y+2+ch;
    for(int i=0;i<iw;++i){
        float f=0.02f+0.98f*(float)i/(float)iw,r=f/fc,r2=r*r;
        float den=sqrtf((1.0f-r2)*(1.0f-r2)+r2/(q*q));if(den<0.05f)den=0.05f;
        float m=type==0?1.0f/den:type==2?r2/den:r/(q*den);
        m*=0.55f;if(m>1.0f)m=1.0f;
        int yy=y+2+ch-(int)(m*(float)(ch-2));
        synth_line(p,x+3+i,i?prev:yy,yy,on?AMBER:0xff604810u);prev=yy;
    }
    if(big){ /* LFO strip */
        float rate=(float)synth_pv(s,20)/127.0f*4.0f+0.3f,ph0=(float)(s->now_ms%4000u)/1000.0f*rate;
        int base=y+ch+4,lh=h-ch-6;
        rect(p,x+3,base+lh/2,iw,1,0xff303030u);
        int lp=base+lh/2;
        for(int i=0;i<iw;++i){
            float v=sinf(6.2831853f*(ph0+(float)i/(float)iw*rate*1.5f))*(float)depth/127.0f;
            int yy=base+lh/2-(int)(v*(float)(lh/2));synth_line(p,x+3+i,i?lp:yy,yy,on?0xffd0a040u:0xff604810u);lp=yy;
        }
    }
}
static void synth_art_voices(const struct mixer_view_state*s,const struct resample_painter*p,int x,int y,int w,int h,int on)
{
    unsigned n=synth_pv(s,23)%4+1,det=synth_pv(s,24),spr=synth_pv(s,25);
    int cx=x+w/2,mid=y+h/2;
    for(unsigned u=0;u<n;++u){
        float pos=n>1?((float)u/(float)(n-1)-0.5f):0.0f;
        int px=cx+(int)(pos*(float)spr/127.0f*(float)(w-14));
        int hh=(int)((float)(h-8)*(0.55f+0.45f*(1.0f-(float)det/127.0f*(float)((u*37)%5)/4.0f)));
        rect(p,px-2,mid-hh/2,5,hh,on?AMBER:0xff604810u);
    }
}
static void synth_art_keys(const struct resample_painter*p,int x,int y,int w,int h,const struct am_synth_state*live,int playing,int big)
{
    static const char*const nm[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    int cw=(w-10)/4,chh=(h-10)/4;
    for(unsigned row=0;row<4;++row)for(unsigned col=0;col<4;++col){
        unsigned pad=(3-row)*4+col,note=pad;uint64_t lt=am_synth_pad_info?am_synth_pad_info(pad,&note):0;
        int cx=x+2+(int)col*(cw+2),cy=y+2+(int)row*(chh+2);
        int on=playing&&((live->notes[note>>5]>>(note&31))&1u);
        float br;{uint32_t bb=(uint32_t)(lt>>32);memcpy(&br,&bb,sizeof br);}
        br=br*1.4f+0.05f;if(br>1.0f)br=1.0f;
        uint32_t rc=(uint32_t)lt,lr=(unsigned)((rc>>16)&255u)*br,lg=(unsigned)((rc>>8)&255u)*br,lb=(unsigned)(rc&255u)*br;
        rect(p,cx,cy,cw,chh,on?AMBER:(0xff000000u|lr<<16|lg<<8|lb));
        if(big){char n[16];snprintf(n,sizeof n,"%s%d",nm[note%12],(int)(note/12)-1);text(p,n,cx,cy,cw,chh-1,11,on?BLACK:WHITE,1);}
    }
}
static void synth_art(const struct mixer_view_state*s,const struct resample_painter*p,unsigned pg,int x,int y,int w,int h,const struct am_synth_state*live,int playing,int on,int big,const struct am_synth_scope*scope)
{
    if(pg==0)synth_art_tone(s,p,x,y,w,h,live,playing,on,scope);
    else if(pg==1)synth_art_env(s,p,x,y,w,h,on,2);
    else if(pg==5)synth_art_env(s,p,x,y,w,h,on,30);
    else if(pg==2)synth_art_keys(p,x,y,w,h,live,playing,big);
    else if(pg==3)synth_art_filter(s,p,x,y,w,h,on,big);
    else synth_art_voices(s,p,x,y,w,h,on);
}
extern void music_global_sync(int) __attribute__((weak));
static const char*synth_editor_back_label(const struct mixer_view_state*s){
    const char*back="Back";
    if(s->project&&s->synth_instrument)for(unsigned k=0;k<3;++k)
        if(s->project->synth_shortcut[k].instrument==s->synth_instrument)back=k==0?"< Synth 1":k==1?"< Synth 2":"< Synth 3";
    return back;
}
static int external_instrument_view(const struct mixer_view_state*s,const struct resample_painter*p){
    if(s->synth_plugin_browser){
        rect(p,0,0,320,240,BLACK);am_ui_buttons(p,0);text(p,synth_editor_back_label(s),2,2,102,25,13,WHITE,1);
        text(p,"Choose instrument",6,32,308,22,16,AMBER,1);
        unsigned count=am_external_instrument_count?am_external_instrument_count():0,selected=s->synth_plugin_index;
        unsigned first=selected>3?selected-3:0;
        for(unsigned row=0;row<6&&first+row<=count;++row){unsigned i=first+row;const struct fx_catalog_entry*e=i&&am_external_instrument_at?am_external_instrument_at(i-1):NULL;
            int y=57+(int)row*24;am_ui_row(p,6,y,308,23,i==selected,0);
            text(p,i?(e?e->name:"Unavailable"):"AM Synth",12,y+2,296,19,13,i==selected?AMBER:WHITE,0);}
        text(p,am_external_scan_status&&am_external_scan_status()==1?"Scanning VST2 Plugins...":"DATA: choose / press: load",6,208,308,22,12,GREY,1);return 1;
    }
    if(!s->synth_external||s->synth_keys_setup)return 0;
    rect(p,0,0,320,240,BLACK);
    int painted=am_external_ui_draw&&am_external_ui_draw(s->synth_external,p,s->now_ms,s->synth_shift);
    if(!painted){
        uint32_t id=am_external_snapshot_id?am_external_snapshot_id(s->synth_external):0;
        const struct fx_catalog_entry*e=am_external_catalog_find?am_external_catalog_find(id):NULL;
        text(p,e?e->name:"Missing instrument",12,49,220,21,15,WHITE,0);
        external_grid(p,s->synth_external,id,s->parameter_page,s->synth_shift,1);
        const char*error=am_external_ui_error?am_external_ui_error():"";
        text(p,error&&*error?error:"DATA: pages / Shift+DATA: instrument",6,190,308,20,10,GREY,1);
        if(am_external_stage_available&&!am_external_stage_available(s->synth_external))text(p,"Missing plugin: state retained",6,214,308,20,12,SEND,1);
    }
    rect(p,0,0,320,22,BLACK);for(unsigned i=0;i<3;++i)rect(p,am_ui_x(i)+2,1,am_ui_w(i)-4,20,AM_UI_PANEL);
    text(p,synth_editor_back_label(s),2,1,102,20,12,WHITE,1);text(p,s->synth_shift?(am_synth_record_mode_get&&am_synth_record_mode_get()?"Use MIDI":"Use Audio"):"Key setup",108,1,102,20,12,WHITE,1);
    text(p,s->synth_shift?(plugin_graphics_on()?"Skin / Params":"Graphics Off"):s->synth_instrument?(s->synth_solo?"Solo On":"Solo"):s->synth_hold?"Release hold":"Hold note",214,1,104,20,12,(s->synth_hold||(s->synth_solo&&!s->synth_shift))?AMBER:WHITE,1);return 1;
}
void mixer_view_synth(const struct mixer_view_state*s,const struct resample_painter*p)
{
    if(music_global_sync)music_global_sync(0);
    if(external_instrument_view(s,p))return;
    unsigned page=s->synth_cursor%MIXER_SYNTH_PAGES,mod=mixer_view_synth_module(page);
    rect(p,0,0,320,240,BLACK);
    am_ui_buttons(p,(s->synth_keys_setup?2u:0u)|((s->synth_hold||(s->synth_solo&&!s->synth_shift))?4u:0u));
    text(p,synth_editor_back_label(s),2,2,102,25,13,WHITE,1);
    text(p,s->synth_shift?(am_synth_record_mode_get&&am_synth_record_mode_get()?"Use MIDI":"Use Audio"):s->synth_keys_setup?"Hide setup":"Key setup",108,2,102,25,13,s->synth_keys||s->synth_shift?AMBER:WHITE,1);
    {char hold[16]="Hold note";
    if(s->synth_hold){static const char*const nn[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        unsigned n=s->synth_hold_note;snprintf(hold,sizeof(hold),"Hold %s%d",nn[n%12],(int)(n/12)-1);}
    text(p,s->synth_instrument&&!s->synth_shift?(s->synth_solo?"Solo On":"Solo"):hold,214,2,104,25,13,(s->synth_hold||(s->synth_solo&&!s->synth_shift))?AMBER:WHITE,1);}
    unsigned live_slot=workflow_synth_live_slot?workflow_synth_live_slot():0;
    struct am_synth_state live;int playing=live_slot?(am_synth_instance_peek&&am_synth_instance_peek(live_slot,&live)):(am_synth_peek&&am_synth_peek(&live));if(!playing)memset(&live,0,sizeof live);
    struct am_synth_scope scope;const struct am_synth_scope*signal=plugin_graphics_on()&&playing&&am_synth_scope_read&&am_synth_scope_read(live_slot,&scope)?&scope:NULL;
    if(s->synth_external&&s->synth_keys_setup){
        /* Shared keyboard layout is not an AM Synth parameter page. */
        uint32_t id=am_external_snapshot_id?am_external_snapshot_id(s->synth_external):0;
        const struct fx_catalog_entry*entry=am_external_catalog_find?am_external_catalog_find(id):NULL;
        text(p,entry?entry->name:"Instrument",8,32,304,22,16,AMBER,1);
        text(p,"16 Levels / Key setup",8,57,304,20,13,WHITE,1);
        synth_art_keys(p,8,82,304,84,&live,playing,1);
        text(p,"B2: return to instrument",8,175,304,16,11,GREY,1);
    }else{
    /* top left: the open module, expanded (graphs, pads); top right: thumbnails in pad order (Loop + pad opens one) */
    static const char*const mods[5]={"Tone","Envelope","Keys","Filter + LFO","Voices"};
    static const char*const pages[MIXER_SYNTH_PAGES]={"Oscillators","Mix","Amp","Filter","16 Levels","Filter","LFO","Voices","Controller"};
    static const unsigned char big_art[MIXER_SYNTH_PAGES]={0,0,1,5,2,3,3,4,4};
    rect(p,4,32,132,108,0xff141414u);
    if(plugin_graphics_on())synth_art(s,p,big_art[page],4,32,132,108,&live,playing,1,1,signal);
    else text(p,"Graphics Off",8,75,124,28,12,GREY,1);
    {char t[48];unsigned two=mixer_view_synth_sibling(page)!=page;
     snprintf(t,sizeof t,"%s: %s%s",mods[mod],pages[page],two?(page==mixer_view_synth_first_page(mod)?" 1/2":" 2/2"):"");text(p,t,8,33,124,11,10,GREY,0);
     if(page==0){char info[24];snprintf(info,sizeof info,"Voices %u",live.voices);text(p,info,84,127,48,11,10,GREY,1);}}
    /* thumbnails mirror the pads: top row = pads 13-16 (Tone, Envelope, Keys, Filter), Voices below the first (pad 9) */
    for(unsigned m=0;m<5;++m){
        unsigned col=m==4?0u:m,row=m==4?1u:0u;
        int cx=140+(int)col*44,cy=32+(int)row*56;int sel=m==mod;
        rect(p,cx,cy,42,54,sel?0xff4a3a10u:0xff1c1c1cu);
        if(plugin_graphics_on())synth_art(s,p,m,cx,cy,42,40,&live,playing,sel,0,signal);
        if(sel)rect(p,cx,cy,42,2,AMBER);
        static const char*const shortn[5]={"Tone","Env","Keys","Filter","Voices"};
        char t[24];snprintf(t,sizeof t,"%u %s",m+1,shortn[m]);
        text(p,t,cx+1,cy+41,40,12,10,sel?AMBER:WHITE,0);
    }
    text(p,"Loop+pad or +/-: module",8,150,214,12,10,GREY,0);
    unsigned pad;uint64_t instrument;
    char target[20];
    const char *label=am_synth_record_mode_get&&am_synth_record_mode_get()?"REC: Audio":"REC: MIDI";
    if(workflow_synth_seq_target&&workflow_synth_seq_target(&pad,&instrument)&&instrument==s->synth_instrument){
        snprintf(target,sizeof target,"MIDI > %c%02u",'A'+pad/16,1+pad%16);label=target;
    }
    text(p,label,226,148,86,16,12,AMBER,1);
    text(p,"DATA: pages / Shift+DATA: synth",8,164,240,12,10,GREY,0);
    {char number[24];snprintf(number,sizeof number,"%u/%u",page+1,MIXER_SYNTH_PAGES);text(p,number,256,162,56,16,12,AMBER,1);}
    text(p,s->message&&*s->message?s->message:am_synth_record_mode_get&&am_synth_record_mode_get()?"Record Audio / Shift+B2: MIDI":"Record MIDI / Shift+B2: Audio",8,178,304,12,10,s->message&&*s->message?AMBER:GREY,0);
    }
    /* bottom: one row of K panels as everywhere; Shift shows the hidden parameter of each knob */
    for(unsigned k=0;k<3;++k){
        int x=(int)k*106,w=k==2?108:106;
        int idd=mixer_view_synth_slot(mixer_view_synth_knob_page(s),k,0),ids=mixer_view_synth_slot(mixer_view_synth_knob_page(s),k,1);
        int id=s->synth_shift?ids:idd;
        char nn[24],vv[16];synth_text(s,id,nn,sizeof nn,vv,sizeof vv);
        am_ui_knob(p,k,id>=0&&nn[0]?nn:"",id>=0?vv:"-",ids>=0,
                   s->synth_keys_setup?AM_UI_FOCUS:PANEL,s->synth_shift&&ids>=0?0xffff4747u:LINE,GREY,id>=0?AMBER:GREY);
        if(ids>=0)SHIFT_BADGE_COLOURED(p->rect,p->user,x+94,200,s->synth_shift?0xffff4747u:WHITE);
        rect(p,x+8,236,w-16,2,0xff383838u);
        int fw=(int)(synth_frac(s,id)*(float)(w-16));if(fw>0&&id>=0)rect(p,x+8,236,fw,2,AMBER);
    }
}
#ifdef MPC_MULTI_INPUT_STAGE1
static void source_channel_view(const struct mixer_view_state*s,const struct resample_painter*p){
#ifdef MPC_MULTI_INPUT_STAGE2
    unsigned id=source_channel_page(s->source_page,s->project->source_split!=0);
#else
    unsigned mode=rear_setting?rear_setting(0,REAR_MODE):REAR_STEREO;
    unsigned id=source_channel_page(s->source_page,mode!=REAR_STEREO&&mode!=REAR_MIX);
#endif
    char source_name[40];snprintf(source_name,sizeof source_name,id==SOURCE_SYNTH?"Synth":"%s %s",source_input_name(rear_native_source?rear_native_source():-1),id==SOURCE_REAR_STEREO?"Stereo":id==SOURCE_REAR_L?"L":"R");
    const char*name=source_name;
#ifdef MPC_MULTI_INPUT_STAGE2
    unsigned monitor=s->project->source_monitor[id],mute=s->project->source[id].mix.mute;
    const char*monitor_name=id!=SOURCE_SYNTH&&rear_native_monitor&&rear_native_monitor()==1?"Auto":monitor?"On":"Off";
    int pan=(int)lroundf(s->project->source[id].mix.pan*100);char value[40];
#else
    unsigned monitor=source_channel_get(id,SOURCE_MONITOR),mute=source_channel_get(id,SOURCE_MUTE);
    float level=((float)source_channel_get(id,SOURCE_LEVEL)-600.f)/10.f;
    int pan=(int)source_channel_get(id,SOURCE_PAN)-100;char value[40];
#endif
    rect(p,0,0,320,240,BLACK);
#ifdef MPC_MULTI_INPUT_STAGE2
    const char*tab[3]={"Back",id==SOURCE_SYNTH?(s->shifted?"Instrument":"Open"):"Route",s->shifted?"Clear Solo":"Solo"};
#else
    const char*tab[3]={"Back",id==SOURCE_SYNTH?"Instrument":id==SOURCE_REAR_STEREO?"Split":"Stereo",monitor?"Monitor On":"Monitor Off"};
#endif
    am_ui_buttons(p,0);
    for(unsigned i=0;i<3;++i)text(p,tab[i],am_ui_x(i),3,am_ui_w(i),24,13,i==2&&s->project->source[id].mix.solo?(0xff000000u|MIXER_SOLO_RGB):WHITE,1);
#ifdef MPC_MULTI_INPUT_STAGE2
    text(p,name,s->source_tab==2?12:88,41,s->source_tab==2?220:146,26,21,WHITE,0);
#else
    text(p,name,12,41,220,26,21,WHITE,0);
#endif
    text(p,id>=SOURCE_REAR_L?"MONO":"STEREO",239,46,69,17,11,GREY,1);
#ifdef MPC_MULTI_INPUT_STAGE2
    if(s->source_tab==2){unsigned rows=s->source_page==1?2:6;
        for(unsigned row=0;row<rows;++row){unsigned field=mixer_view_source_route_row(row,s->source_page==1);int h=rows>2?18:23,y=77+(int)row*h;am_ui_row(p,10,y,300,h-1,row==s->cursor,s->input_edit);
            const char*label=field==0?"Output":field==1&&rows>2?"Input mode":field==3?"Input":field==4?"Threshold":field==5?"Record tap":"Monitor";
            unsigned editing=s->input_edit&&row==s->cursor;
            if(field==0){unsigned dest=editing?s->input_value:s->project->source_output[id];if(dest)snprintf(value,sizeof value,"Track %c",'A'+dest-1);else snprintf(value,sizeof value,"Master");}
            else if(rows>2&&field==1){static const char*const modes[]={"Stereo","L+R Split","L+R Mix"};unsigned mode=editing?s->input_value:!s->project->source_split?0:rear_setting(0,REAR_MODE)==REAR_MIX?2:1;snprintf(value,sizeof value,"%s",modes[mode<3?mode:0]);}
            else if(field==3)snprintf(value,sizeof value,"%s",source_input_menu_name(editing?s->input_value:source_input_menu_choice(rear_native_source?rear_native_source():-1,input_fx_mode&&input_fx_mode()==2)));
            else if(field==4){float db=-96;unsigned choice=editing?s->input_value:rear_native_threshold&&rear_native_threshold(&db)&&db> -96?(unsigned)lroundf(fmaxf(0,fminf(60,db+60)))+1:0;if(choice)snprintf(value,sizeof value,"%d dB",(int)choice-61);else snprintf(value,sizeof value,"Off");}
            else if(field==5){static const char*const taps[]={"Dry","Source FX","Track FX"};unsigned tap=editing?s->input_value:sample_record_ui_record_tap?sample_record_ui_record_tap():1;snprintf(value,sizeof value,"%s",taps[tap<3?tap:1]);}
            else if(editing)snprintf(value,sizeof value,"%s",s->source_page==1?(s->input_value?"On":"Off"):s->input_value==2?"On":s->input_value?"Auto":"Off");else snprintf(value,sizeof value,"%s",monitor_name);
            text(p,label,17,y+1,135,h-2,12,WHITE,0);text(p,value,157+(editing?10:0),y+1,145-(editing?20:0),h-2,12,editing?AMBER:WHITE,1);
            if(editing)ui_choice_arrows(p,157,y+1,145,h-2,ui_choice_directions((int)s->input_value,0,(int)mixer_view_source_route_max(row,s->source_page==1)),AMBER);
        }
    }else {
#endif
    /* Reuse the complete FX Chain strip, including its fader geometry. */
#ifdef MPC_MULTI_INPUT_STAGE2
    mixer_view_channel_strip(s,0,0,80,p);
#else
    rect(p,3,75,74,122,PANEL);level_text(value,sizeof value,level);text(p,value,5,77,70,15,12,WHITE,1);
    pan_bar(pan/100.f,8,96,64,p);fader_rail(level,1,0,30,106,86,18,p);
#endif
    float peak[2];source_channel_peaks(id,peak);
    int available=id==SOURCE_SYNTH||(rear_native_source&&source_input_external(rear_native_source()));
    for(unsigned c=0;c<2;++c){int y=86+(int)c*30;float db=peak[c]>0?20.f*log10f(peak[c]):-60.f;
        int width=available?(int)lroundf(fmaxf(0,fminf(1,(db+60)/60))*156):0;
        text(p,c?"R":"L",88,y,17,15,12,GREY,0);rect(p,111,y+2,156,12,DARK);
        if(width)rect(p,111,y+2,width,12,db>=0?SEND:AMBER);
        if(available)snprintf(value,sizeof value,"%.0f",db);else snprintf(value,sizeof value,"--");text(p,value,273,y,34,16,11,WHITE,1);
    }
    text(p,"-60",111,143,30,12,10,GREY,0);text(p,"-24",191,143,30,12,10,GREY,0);text(p,"0 dBFS",243,143,64,12,10,GREY,1);
#ifdef MPC_MULTI_INPUT_STAGE2
    }
    unsigned dest=s->project->source_output[id];if(dest)snprintf(value,sizeof value,"Output: Track %c",'A'+dest-1);else snprintf(value,sizeof value,"Output: Master");
    text(p,mute?"Muted":!monitor?"Monitor off":value,s->source_tab==2?12:88,174,s->source_tab==2?296:220,17,12,mute?SEND:GREY,0);
#else
    text(p,mute?"Muted":!monitor?"Monitor off":!available?"Select Rear in Input settings":"Output: Master",12,168,296,20,13,mute?SEND:GREY,0);
#endif
    if(s->message&&*s->message)text(p,s->message,s->source_tab==2?12:88,187,s->source_tab==2?296:220,15,10,AMBER,0);
    else if(s->source_tab==2)text(p,s->input_edit?"DATA: choose / click: apply / B1: cancel":"DATA: select / click: edit",12,187,296,15,10,GREY,0);
#ifdef MPC_MULTI_INPUT_STAGE2
    if(!pan)snprintf(value,sizeof value,"Centre");else snprintf(value,sizeof value,"%c%d",pan<0?'L':'R',pan<0?-pan:pan);
    knob_cell(p,0,id>=SOURCE_REAR_L?"Pan":"Balance",value,0,0);
    if(dest)snprintf(value,sizeof value,"Track %c",'A'+dest-1);else snprintf(value,sizeof value,"Master");
    knob_cell(p,1,"Output",value,0,0);
    if(s->source_tab==2&&s->shifted&&s->source_page!=1)knob_cell(p,2,"Input mode",!s->project->source_split?"Stereo":rear_setting(0,REAR_MODE)==REAR_MIX?"L+R Mix":"L+R Split",0,2);
    else knob_cell(p,2,"Monitor",monitor_name,0,0);
#else
    level_text(value,sizeof value,level);knob_cell(p,0,"Level",value,0,0);
    if(!pan)snprintf(value,sizeof value,"Centre");else snprintf(value,sizeof value,"%c%d",pan<0?'L':'R',pan<0?-pan:pan);
    knob_cell(p,1,id>=SOURCE_REAR_L?"Pan":"Balance",value,0,0);knob_cell(p,2,"Monitor",monitor?"On":"Off",0,0);
#endif
}
#endif
static void quick_fx_paint(const struct mixer_view_state*s,const struct resample_painter*p){
    const struct mixer_quick_view*q=&s->quick;
    if(!am_repeat_toolbar_visible()){
    rect(p,0,0,320,31,BLACK);am_ui_buttons(p,q->step?2u:0u);
    text(p,"Back",2,2,102,25,13,WHITE,1);
    text(p,q->step?(q->step==3?"Set":q->step==4?"Choose":"Next"):"Assign",108,2,102,25,13,WHITE,1);
    if(!q->step||q->step==4){
        char clear[24];snprintf(clear,sizeof clear,"Clear %sK%u",q->slot>=3?"Shift+":"",q->slot%3+1);
        text(p,clear,214,2,104,25,11,WHITE,1);
    }
    }
    if(q->step){
        /* Assignment uses the same stacked list language as Automation.
         * Keep y31..75 visible on the underlying Sample/Seq/Arrange owner. */
        rect(p,0,76,320,164,BLACK);rect(p,0,76,320,1,LINE);
        char title[104],position[24];
        if(q->step==4)snprintf(title,sizeof title,"%s",q->list_title);
        else snprintf(title,sizeof title,"%sK%u / %.70s",q->slot>=3?"Shift+":"",1+q->slot%3,q->list_title);
        text(p,title,6,80,308,17,12,AMBER,0);
        unsigned rows=q->list_count>6?6:q->list_count;
        for(unsigned i=0;i<rows;++i){
            unsigned index=q->list_first+i,selected=q->step==4?index==q->slot:index==q->pick;
            int y=101+(int)i*(q->step==4?18:26),height=q->step==4?17:24;
            am_ui_row(p,5,y,310,height,selected,0);
            if(q->step==4){
                char control[16];snprintf(control,sizeof control,index>=3?"Shift+K%u":"K%u",1+index%3);
                text(p,control,10,y+1,61,height-2,11,selected?AMBER:GREY,0);
                text(p,q->list[i],74,y+1,236,height-2,11,selected?AMBER:WHITE,0);
            }else text(p,q->list[i],11,y+2,299,height-4,12,selected?AMBER:WHITE,0);
        }
        if(!rows)text(p,"No available parameters",10,112,300,24,12,GREY,0);
        snprintf(position,sizeof position,"%u/%u",q->count?(q->step==4?q->slot:q->pick)+1:0,q->count);
        text(p,position,269,214,44,15,10,GREY,1);
        text(p,q->step==4?"DATA or K: choose control / click: open":"DATA: browse / click: choose / B1: back",6,214,260,15,10,GREY,0);
        if(s->message&&*s->message)text(p,s->message,6,231,308,9,8,AMBER,0);
        return;
    }
    int top=128;
    rect(p,0,top,320,240-top,BLACK);
    rect(p,0,top,320,1,LINE);
    text(p,s->shifted?"KNOB FX  /  SHIFT":"KNOB FX  /  MAIN",5,top+3,161,16,12,AMBER,0);
    if(s->automation_armed)text(p,"Automation armed",180,top+3,135,16,10,AMBER,1);
    for(unsigned i=0;i<MIXER_QUICK_SLOTS;++i){
        int x=am_ui_x(i%3)+2,w=am_ui_w(i%3)-4,y=top+22+(int)(i/3)*40;
        unsigned active=(i>=3)==s->shifted;
        int focus=i==q->slot;
        rect(p,x,y,w,38,focus?AMBER:active?AM_UI_FOCUS:DARK);
        rect(p,x,y,w,active?3:1,active?AMBER:AM_UI_RULE);
        char name[16];snprintf(name,sizeof name,i>=3?"Shift+K%u":"K%u",1+i%3);
        text(p,name,x+3,y+3,57,11,10,focus?BLACK:active?AMBER:GREY,0);
        text(p,q->value[i],x+60,y+3,w-63,11,9,focus?BLACK:active?AMBER:GREY,1);
        text(p,q->label[i],x+3,y+17,w-6,17,10,focus?BLACK:active?WHITE:GREY,0);
    }
    if(s->message&&*s->message)text(p,s->message,6,232,308,8,8,AMBER,0);

}
#ifdef MPC_MULTI_INPUT_STAGE2
static void synth_shortcuts_paint(const struct mixer_view_state*s,const struct resample_painter*p)
{
    rect(p,0,0,320,240,BLACK);
    am_ui_buttons(p,0);
    text(p,s->synth_shortcut_midi||s->synth_shortcut_assign?"Cancel":"Back",2,2,102,25,13,WHITE,1);
    text(p,s->synth_shortcut_assign?"Confirm":s->synth_shortcut_midi||s->synth_shortcut_fx?"":s->shifted?(s->synth_slots_fixed?"Info":"Assign"):"Edit",108,2,102,25,13,WHITE,1);
    text(p,s->synth_shortcut_fx?"":s->synth_shortcut_midi?"Save":s->synth_shortcut_assign?(s->synth_shortcut_copy?"Own copy":"New synth"):s->shifted?"MIDI":"FX",214,2,104,25,13,WHITE,1);
    unsigned row=s->synth_shortcut_row;
    if(s->synth_shortcut_midi){
        char title[48],channel[24]="Off";
        snprintf(title,sizeof title,"Synth %u MIDI input",row+1);
        if(s->synth_shortcut_channel)snprintf(channel,sizeof channel,"Channel %u",s->synth_shortcut_channel);
        text(p,title,10,53,300,26,15,WHITE,0);
        rect(p,10,84,300,40,SELECTED);
        text(p,channel,20,89,280,30,18,AMBER,1);
        text(p,"USB and MIDI In",10,136,300,20,12,GREY,1);
        if(s->message&&*s->message)text(p,s->message,10,171,300,20,11,AMBER,1);
        text(p,"DATA: MIDI channel",10,212,300,20,12,GREY,1);
        return;
    }
    if(s->synth_shortcut_assign){
        char title[32];
        snprintf(title,sizeof title,"Assign Synth %u",row+1);
        text(p,title,10,53,300,26,15,WHITE,0);
        rect(p,10,84,300,40,SELECTED);
        text(p,s->synth_shortcut_choice,20,89,280,30,18,AMBER,1);
        text(p,s->synth_shortcut_copy?"Copy keeps existing parts unchanged":"New synth adds its own Arrange track",10,150,300,20,11,GREY,1);
        if(s->message&&*s->message)text(p,s->message,10,176,300,20,10,AMBER,1);
        text(p,"DATA: choose instrument",10,212,300,20,12,GREY,1);
        return;
    }
    if(s->synth_shortcut_fx){
        text(p,s->synth_strip[row].name,12,35,296,22,14,GREY,0);
        if(!s->synth_shortcut_fx_count)text(p,"No insert effects",12,65,296,24,15,WHITE,0);
        for(unsigned i=0;i<s->synth_shortcut_fx_count;++i){
            int y=62+(int)i*23;
            rect(p,10,y,300,21,PANEL);
            text(p,s->synth_shortcut_fx_names[i],17,y+1,286,19,13,
                 s->synth_shortcut_fx_bypass?GREY:WHITE,0);
        }
        text(p,"Instrument inserts",10,212,300,20,12,GREY,0);
        return;
    }
    for(unsigned i=0;i<MIXER_SYNTH_SHORTCUTS;++i){
        int x=5+(int)i*105;
        char slot[16];
        snprintf(slot,sizeof slot,"Synth %u%s",i+1,s->synth_audition&&i==row?" Keys":"");
        int selected=i==row;
        rect(p,x,34,100,163,selected?SELECTED:PANEL);
        if(selected)border(p,x,34,100,163,AMBER);
        rect(p,x+2,36,96,2,0xffc293ffu);
        text(p,slot,x+3,39,94,17,13,selected?AMBER:WHITE,1);
        track_title(p,s->synth_strip[i].name,x+4,56,92,17,12,WHITE,1,s->name_elapsed);
        if(!s->synth_strip[i].available)continue;
        float level=s->synth_strip[i].level;
        char db[16],info[32],midi[12]="Off";
        level_text(db,sizeof db,level);
        text(p,db,x+4,74,92,14,11,WHITE,1);
        pan_bar(s->synth_strip[i].pan,x+12,89,76,p);
        fader_rail(level,selected,0,x+24,102,71,18,p);
        synth_meter(s->synth_strip[i].peak,x+45,102,14,71,p);
        unsigned solo=s->synth_strip[i].solo,mute=s->synth_strip[i].mute,fx=s->synth_strip[i].inserts;
        mixer_key(p,"S",x+69,104,20,15,10,solo?(0xff000000u|MIXER_SOLO_RGB):GREY,solo);
        mixer_key(p,"M",x+69,122,20,15,10,mute?(0xff000000u|MIXER_MUTE_RGB):GREY,mute);
        mixer_key(p,"fx",x+69,140,20,15,10,!fx?GREY:s->synth_strip[i].bypass?SEND:AMBER,fx!=0);
        text(p,s->synth_strip[i].shared_meter?"Shared":"Own",x+61,157,36,15,9,GREY,1);
        if(s->synth_strip[i].midi_channel)snprintf(midi,sizeof midi,"%u",s->synth_strip[i].midi_channel);
        snprintf(info,sizeof info,"Ch %s / Out %c",midi,s->synth_strip[i].output?'A'+s->synth_strip[i].output-1:'M');
        text(p,info,x+2,176,96,16,10,GREY,1);
    }
    char pan[16]="Centre",dest[16]="Master",db[16]="";
    int n=(int)lroundf(s->synth_strip[row].pan*100.f);
    if(n)snprintf(pan,sizeof pan,"%c%d",n<0?'L':'R',abs(n));
    if(s->synth_strip[row].output)snprintf(dest,sizeof dest,"Mixer %c",'A'+s->synth_strip[row].output-1);
    level_text(db,sizeof db,s->synth_strip[row].level);
    int available=s->synth_strip[row].available;
    if(!s->shifted&&available){
        knob_cell(p,0,"Pan",pan,0,0);
        knob_cell(p,1,"Out",dest,0,0);
        /* Level belongs to the fader. Keep the unbound K3 position distinct. */
        text(p,"Fader",218,200,96,13,11,GREY,1);
        text(p,db,218,214,96,18,14,WHITE,1);
    }else{
        text(p,available?"DATA: select Synth":"No instrument",6,207,308,22,12,GREY,1);
    }
    if(s->message&&*s->message){
        rect(p,0,56,320,20,BLACK);
        text(p,s->message,4,56,312,20,10,AMBER,1);
    }
}
#endif
static void mixer_view_paint_base(const struct mixer_view_state*s,const struct resample_painter*p)
{
    if(!s||!s->project||!p||!p->rect||!p->text||s->primary>=8||s->bank>=8||s->page>MIXER_INSPECT)return;
#ifdef MPC_MULTI_INPUT_STAGE2
    if(s->synth_shortcuts){synth_shortcuts_paint(s,p);return;}
#endif
    if(s->plugin_buttons){
        struct mixer_view_state background=*s;background.plugin_buttons=0;mixer_view_paint_base(&background,p);
        if(s->plugin_buttons==2){
            rect(p,0,22,320,218,BLACK);
            text(p,"Release LOOP to return",8,25,304,15,12,WHITE,1);
            char title[80];const struct fx_catalog_entry*e=fx_catalog_find((uint32_t)s->plugin_button_ref);
            unsigned pages=(s->builtin_count+15)/16;
            if(pages>1)snprintf(title,sizeof title,"%s    DATA  %u / %u",e?e->name:"FX",s->plugin_button_page+1,pages);
            else snprintf(title,sizeof title,"%s",e?e->name:"FX");
            text(p,title,8,40,304,14,11,AMBER,1);
            for(unsigned k=0;k<16;k++){
                int x=8+(int)(k%4)*76,y=56+(3-(int)(k/4))*40;
                unsigned held=(s->plugin_button_held>>k)&1,on=(s->builtin_active>>k)&1;
                rect(p,x,y,73,37,held?AMBER:on?0xff285943u:PANEL);
                if(!s->builtin_label[k])continue;
                text(p,s->builtin_group[k],x+1,y+2,71,12,9,held?BLACK:GREY,1);
                text(p,s->builtin_label[k],x+1,y+14,71,19,12,held?BLACK:WHITE,1);
                if(on)rect(p,x+4,y+34,65,2,0xff69e4a4u);
            }
            if(s->message&&*s->message)text(p,s->message,8,218,304,15,10,AMBER,1);
        }else if(am_external_ui_buttons_draw&&am_external_ui_buttons_draw(s->plugin_button_ref,p,s->plugin_button_page,s->plugin_button_held)){
            if(s->message&&*s->message)text(p,s->message,8,218,304,14,9,0xffffc247,1);
        }else{rect(p,0,0,320,240,BLACK);text(p,"Plugin buttons unavailable",8,80,304,24,16,WHITE,1);text(p,"Release LOOP to return",8,120,304,20,12,GREY,1);}
        return;
    }
#ifdef MPC_MULTI_INPUT_STAGE1
    if(s->source_page
#ifdef MPC_MULTI_INPUT_STAGE2
       &&s->source_tab!=1
#endif
    ){source_channel_view(s,p);return;}
#endif
    if(s->synth_page){mixer_view_synth(s,p);return;}
    if(s->master==2&&s->page==MIXER_KNOB_FX&&s->input_tuner){mixer_view_tuner_mode(p,s->input_tuner);return;}
    if(s->page==MIXER_KNOB_FX&&s->fx_delete){
        fx_delete_confirm(s,p);
        return;
    }
    header(s,p);
    if(s->name_edit){
        rect(p,0,36,320,204,BLACK);
        rect(p,12,48,296,125,PANEL);
        rect(p,12,48,296,2,0xff000000u|(s->master?s->project->master.colour:s->project->track[s->primary].colour));
        text(p,s->name_title?s->name_title:"Track name",22,57,276,25,19,WHITE,0);
        rect(p,22,91,276,47,WELL);
        text(p,s->name_edit,30,94,260,39,19,AMBER,0);
        text(p,s->name_pads?"Pads type   DATA moves":"DATA edits   Press to advance",22,145,276,19,13,GREY,0);
        if(s->message&&*s->message)text(p,s->message,12,176,296,17,11,AMBER,0);
        knob_cell(p,0,"Input",s->name_pads?"Pads":"Encoder",0,0);
        return;
    }
    if(s->page==MIXER_KNOB_FX&&s->fx_parameters){
        const struct mixer_channel*ch=mixer_view_selected(s);
        if(s->master&&s->fx_slot==MIXER_COMP_SLOT&&s->comp.visible){comp_editor(s,p);return;}
        if(s->fx_slot<ch->fx.count){effect_editor(s,p,ch->fx.stage+s->fx_slot);return;}
    }
    if(s->page==MIXER_ASSIGN||s->page==MIXER_INSPECT||s->page==MIXER_KNOB_FX){
        if(s->page!=MIXER_INSPECT||!s->route_tab)mixer_view_channel_strip(s,s->master?8:s->primary,0,80,p);
        mixer_view_context(s,p);}
    else {mixer_view_overview(s,p);footer(s,p);}
}

void mixer_view_quick_overlay(const struct mixer_view_state*s,const struct resample_painter*p)
{
    if(s&&s->quick.open&&p&&p->rect&&p->text){quick_fx_paint(s,p);am_repeat_toolbar_paint_height(p,s->shifted,31);}
}
void mixer_view_paint(const struct mixer_view_state*s,const struct resample_painter*p)
{
    mixer_view_paint_base(s,p);
    if(s&&s->quick.open&&p&&p->rect&&p->text){quick_fx_paint(s,p);am_repeat_toolbar_paint_height(p,s->shifted,31);}
    if(!s||!p||!p->rect||!p->text||!s->project)return;
    /* B1-B3 are intercepted upstream. Paint their owner last, above badges,
     * without replacing either the six Knob FX cells or a held key layout. */
    if(!s->name_edit&&am_repeat_toolbar_visible()){
        if(!s->quick.open)am_repeat_toolbar_paint(p,s->synth_page?s->synth_shift:s->shifted);
        return;
    }
    if(!s->automation_armed)return;
    int x=s->sequence_muted?273:300;
    rect(p,x,1,19,18,BLACK);
    text(p,"A",x,2,19,15,12,(s->now_ms/300)&1u?0xffff4747u:0xff613333u,1);
}
