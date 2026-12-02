#ifndef AM_TRANSPORT_STRIP_H
#define AM_TRANSPORT_STRIP_H
#include <stdint.h>
#include <stdio.h>
#include "step_native.h"
enum {TRANSPORT_STRIP_HEIGHT=3,TRANSPORT_STRIP_NATIVE_HEIGHT=5};
struct transport_strip {uint32_t background,foreground;char playing[72],editing[24];};
static inline int transport_strip_width(int64_t position,int64_t duration){
    if(position<0||duration<=0)return -1;
    if(position>=duration)return 320;
    return (int)(((__int128)position*320+duration/2)/duration);
}
/* Value-only presentation: never derives playback from the editor selection. */
static inline void transport_strip_format(struct transport_strip*out,const struct step_transport_view*v,int arrange,int editing,int audio_recording){
    int running=(v->state&3u)==3u;
    int recording=audio_recording||(running&&(v->state&4u));
    char source[28],position[24]="";
    if(arrange)snprintf(source,sizeof source,"Arrange");
    else if(v->song&&running)snprintf(source,sizeof source,"Song");
    else if(running&&v->sequence>=0&&v->sequence<127)snprintf(source,sizeof source,"Seq %02d",v->sequence+1);
    else if(!running&&editing>=0&&editing<127)snprintf(source,sizeof source,"Seq %02d",editing+1);
    else snprintf(source,sizeof source,"Playback");
    if(running&&v->bar>=0&&v->beat>=0)snprintf(position,sizeof position," %d.%d",v->bar+1,v->beat+1);
    out->background=recording?0xffff4747u:running?(arrange||v->song?0xffffc247u:0xff42ce88u):0xff242930u;
    out->foreground=recording||running?0xff000000u:0xffb9c1cbu;
    if(audio_recording&&!arrange)snprintf(out->playing,sizeof out->playing,"REC Input%s%s",running?" / ":"",running?source:"");
    else snprintf(out->playing,sizeof out->playing,"%s %s%s",recording?"REC":running?"PLAY":v->state&4u?"ARM":"STOP",source,position);
    if(editing>=0&&editing<127)snprintf(out->editing,sizeof out->editing,"Edit Seq %02d",editing+1);
    else snprintf(out->editing,sizeof out->editing,"Edit --");
}
#endif
