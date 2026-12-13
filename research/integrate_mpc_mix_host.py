from pathlib import Path
R=Path(__file__).resolve().parents[1];S=R/'sd-mod-session/src'
def edit(p,old,new):
 t=p.read_text();assert t.count(old)==1,(p.name,old[:70],t.count(old));p.write_text(t.replace(old,new))
edit(S/'music_settings.h','unsigned music_usb_audio(void);','unsigned music_mpc_mix(void);\nint music_set_mpc_mix(unsigned on);\nunsigned music_usb_audio(void);')
edit(S/'music_settings.c','static _Atomic unsigned usb_audio_saved;','static _Atomic unsigned usb_audio_saved;\nstatic _Atomic unsigned mpc_mix_saved;\nunsigned music_mpc_mix(void){return atomic_load(&mpc_mix_saved);}')
edit(S/'music_settings.c',' {unsigned mode=0;int uf=openat(dir,".am-mod-usb-audio",',''' {unsigned on=0;int mf=openat(dir,".am-mod-mpc-mix",O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
  if(mf>=0){char t[13]={0};struct stat st;ssize_t n=read(mf,t,sizeof(t));
   if(!fstat(mf,&st)&&S_ISREG(st.st_mode)&&n==12&&!memcmp(t,"AM_MPCMIX ",10)&&(t[10]=='0'||t[10]=='1')&&t[11]=='\\n')on=(unsigned)(t[10]-'0');
   close(mf);}atomic_store(&mpc_mix_saved,on);}
 {unsigned mode=0;int uf=openat(dir,".am-mod-usb-audio",''')
edit(S/'music_settings.c','int music_set_usb_audio(unsigned mode){\n if(mode>1)return 0;','''int music_set_mpc_mix(unsigned on){
 if(on>1||lighting_directory<0||(on&&music_usb_audio()))return 0;
 char text[13];snprintf(text,sizeof(text),"AM_MPCMIX %u\\n",on);
 if(!save_preference(".am-mod-mpc-mix",text,12))return 0;
 atomic_store(&mpc_mix_saved,on);return 1;
}
int music_set_usb_audio(unsigned mode){
 if(mode>1||(mode&&music_mpc_mix()))return 0;''')
edit(S/'music_ui.c','#include "music_settings.h"','#include "music_settings.h"\n#include "mpc_mix.h"')
edit(S/'music_ui.c','static int metrovolume_row(unsigned row){return mod_tab==0&&row==6;}','''static int metrovolume_row(unsigned row){return mod_tab==0&&row==6;}
static int mpcmix_row(unsigned row){return mod_tab==0&&row==7;}
static const char *mpcmix_note(void){
 int status=am_mpc_mix_status?am_mpc_mix_status():0;
 int applied=am_mpc_mix_active&&am_mpc_mix_active();
 if((int)music_mpc_mix()!=applied)return status==4?"Bridge error: restart in USB Stereo":"Restart the application to apply";
 return status==4?"Bridge unavailable":status==3?"MPC Mix connected":status==2?"Waiting for MPC Mix on iPhone / iPad":status==1?"Waiting for USB network":"MPC Mix is off";
}''')
edit(S/'music_ui.c','mod_tab==0?7:3;','mod_tab==0?8:3;')
edit(S/'music_ui.c','static unsigned mod_value(void){','static unsigned mod_value(void){if(mpcmix_row(mod_row))return music_mpc_mix();')
edit(S/'music_ui.c','if(steppreview_row(mod_row)||hidecursor_row(mod_row)','if(mpcmix_row(mod_row)||steppreview_row(mod_row)||hidecursor_row(mod_row)')
edit(S/'music_ui.c',' if(metrovolume_row(mod_row)){lighting_save_error=',' if(mpcmix_row(mod_row)){lighting_save_error=!music_set_mpc_mix((unsigned)choice(value,(int)music_mpc_mix(),0,1,relative));repaint(project);return;}\n if(metrovolume_row(mod_row)){lighting_save_error=')
edit(S/'music_ui.c','const char*label=metrovolume_row(i)?','const char*label=mpcmix_row(i)?"MPC Mix":metrovolume_row(i)?')
edit(S/'music_ui.c','unsigned value=metrovolume_row(i)?','unsigned value=mpcmix_row(i)?music_mpc_mix():metrovolume_row(i)?')
edit(S/'music_ui.c','const char*name=metrovolume_row(i)?','const char*name=mpcmix_row(i)?(value?"On":"Off"):metrovolume_row(i)?')
edit(S/'music_ui.c','text_aligned(g,metrovolume_row(mod_row)?','text_aligned(g,mpcmix_row(mod_row)?mpcmix_note():metrovolume_row(mod_row)?')
edit(S/'music_ui.c','text_aligned(g,lighting_save_error?"Could not change setting":','text_aligned(g,lighting_save_error?(mpcmix_row(mod_row)?"Requires saved USB Stereo and an available SD":"Could not change setting"):mpcmix_row(mod_row)?"Saved on card; USB Stereo required":')
edit(S/'music_ui.c','text(g,AM_MOD_REPO_URL,5,154,310,23,12);','text(g,AM_MOD_REPO_URL,5,154,310,23,12);\n  colour(g,0xffa0a0a0);text(g,"MPC Mix bridge: orrpunk-art",5,179,310,16,11);\n  text(g,"github.com/orrpunk-art",5,195,310,16,11);')
edit(S/'phone_native.c','#include "phone_hooks.h"','#include "phone_hooks.h"\n#include "mpc_mix.h"')
edit(S/'phone_native.c','    ORIG(H_SAMPLE_PAINT,void(*)(void*,void*))(p,g);','    ORIG(H_SAMPLE_PAINT,void(*)(void*,void*))(p,g);\n    if(am_mpc_mix_paint)am_mpc_mix_paint(p,g);')
edit(S/'phone_native.c','static void controller(void *event)\n{','static void controller(void *event)\n{\n    if(FIELD(event,8,unsigned char)==0x13&&am_mpc_mix_volume)am_mpc_mix_volume(FIELD(event,9,unsigned char));')
edit(S/'phone_native.c','    note("SAMPLE_LOAD_TRACE READY bounded_native_copy_observer_no_retry");','''    if(am_mpc_mix_init){
        extern int mixer_live_mpc_mix_route(void*,void*,void*,const void*,unsigned);
        if(!am_mpc_mix_init(base,(void*)mixer_live_mpc_mix_route))note("MPC_MIX NOT_READY");
    }
    note("SAMPLE_LOAD_TRACE READY bounded_native_copy_observer_no_retry");''')
edit(S/'mixer_live_native.c','#include "mixer_live.h"','#include "mixer_live.h"\n#include "mpc_mix.h"')
edit(S/'mixer_live_native.c',' return mixer_route_sum(&ops.route,i,s,d,r,n);',''' if(clock_scope&&caller==image+0x286bf48&&am_mpc_mix_active&&am_mpc_mix_active())
  return am_mpc_mix_sum(i,s,d,r,n);
 return mixer_route_sum(&ops.route,i,s,d,r,n);''')
edit(S/'mixer_live_native.c','static void stage(void*p,','''int mixer_live_mpc_mix_route(void*i,void*s,void*d,const void*r,unsigned n){return mixer_route_sum(&ops.route,i,s,d,r,n);}
static void stage(void*p,''')
edit(S/'mixer_live_native.c','void mixer_live_native_invalidate(void)\n{','void mixer_live_native_invalidate(void)\n{\n    if(am_mpc_mix_invalidate)am_mpc_mix_invalidate();')
edit(S/'usb_audio_alsa.c','#include "usb_audio.h"','#include "usb_audio.h"\n#include "mpc_mix.h"')
edit(S/'usb_audio_alsa.c',' if(!real_writei)return -ENOSYS;\n return ours(p)?',' if(!real_writei)return -ENOSYS;\n if(am_mpc_mix_active&&am_mpc_mix_active()&&!ours(p))return am_mpc_mix_write(p,data,n);\n return ours(p)?')
print('Applied AM menu, durable preference, audio and UI adapters')
