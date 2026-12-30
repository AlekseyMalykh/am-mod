#include "control_takeover.h"
#pragma weak pt_arr_audio_parameters
#pragma weak pt_arr_set_audio_parameters
#pragma weak pt_arr_set_audio_placement
static const unsigned char*arrange_wave_for(uint64_t);
static float arrange_audio_envelope(const struct pt_audio_edit*,double,double);
static struct pt_audio_edit audio_edit_draft;
static struct pt_arr_clip audio_edit_clip;
static uint64_t audio_edit_revision,audio_edit_epoch;
static int64_t audio_edit_start,audio_edit_offset,audio_edit_length,audio_edit_song_length;
static unsigned audio_edit_pick,audio_edit_column,audio_edit_changed;
static double audio_edit_bpm;
static struct pt_audio_edit audio_edit_saved;
static int64_t audio_saved_offset,audio_saved_length;
static unsigned audio_edit_tab,audio_preview_active,audio_preview_loop,audio_preview_restart,audio_pending_action,audio_preview_resume;
static uint64_t audio_view_first,audio_view_count,audio_feedback_until,audio_restart_at,audio_auto_at;
static unsigned audio_feedback_kind;
static unsigned audio_knob_seen[3],audio_knob_layer[3],audio_knob_last[3];
static char audio_feedback[96];
static struct am_control_takeover audio_takeover[3];
enum { AUDIO_POSITION_TAB=5, AUDIO_POSITION=13, AUDIO_SLIP=14 };
static const char*const audio_tabs[]={"Trim","Fades","Tune","Region","Process","Position"};
/* Negative entries are viewport controls; ordinary values are pt_audio_edit fields. */
static const int audio_knobs[][3]={{0,1,6},{2,3,8},{5,4,6},{10,11,7},{12,9,6},{AUDIO_POSITION,AUDIO_SLIP,11}};
static const int audio_shift_knobs[][3]={{-1,-2,-3},{2,3,7},{5,9,7},{-1,-2,-3},{12,9,6},{AUDIO_POSITION,AUDIO_SLIP,11}};
static void audio_editor_feedback(const char*message,unsigned kind){snprintf(audio_feedback,sizeof audio_feedback,"%.95s",message);audio_feedback_kind=kind;audio_feedback_until=now_ms()+2400;repaint(screen);}
static void audio_editor_stop(void){if(audio_preview_active&&am_arrange_playback_stop){am_arrange_playback_stop();if(arrange_own)arrange_play_state=3;}}
static void audio_editor_save_baseline(void){audio_edit_saved=audio_edit_draft;audio_saved_offset=audio_edit_offset;audio_saved_length=audio_edit_length;audio_edit_changed=0;}
static void audio_editor_dirty(void){audio_edit_changed=audio_edit_start!=audio_edit_clip.start||!am_audio_edit_equal(&audio_edit_draft,&audio_edit_saved)||audio_edit_offset!=audio_saved_offset||audio_edit_length!=audio_saved_length;}
static void audio_editor_adjusted(void){
 audio_editor_dirty();audio_auto_at=audio_edit_changed?now_ms()+180:0;
 if(audio_preview_active){audio_editor_stop();audio_preview_restart=1;}
 if(audio_preview_restart)audio_restart_at=now_ms()+180;
}
static const char*const audio_edit_labels[]={"Start","End","Fade In","Fade Out","Warp","Pitch","Gain","Crossfade","Fade curve","Reverse","View In","Length","Normalize","Position","Slip"};
static void audio_editor_open_at(const struct pt_arr_clip*c,int inline_editor){
 struct pt_arrangement a;
 if(!c||!c->audio||!pt_arr_info(&a)||a.read_only||!pt_arr_audio_parameters||!pt_arr_set_audio_parameters){say("Audio editor unavailable");return;}
 if(arrange_play_state||(arrange_transport_state()&5u)){say("Stop playback before editing audio");return;}
 if(!pt_arr_audio_parameters(c->id,&audio_edit_draft)||!c->audio_rate){say("Audio source unavailable");return;}
 if(!pt_arr_tempo_at(c->start,&audio_edit_bpm)){float bpm=0;if(!arrange_bpm(&bpm)){say("Audio edit tempo unavailable");return;}audio_edit_bpm=bpm;}
 audio_edit_clip=*c;audio_edit_revision=a.revision;audio_edit_epoch=pt_epoch();
 audio_edit_start=c->start;audio_edit_offset=c->offset;audio_edit_length=c->length;audio_edit_song_length=a.length;
 /* A legacy chopped view opens on its own source region. No Store edit is
  * made until an actual adjustment is confirmed. Edited views retain their
  * canonical transform so simply opening them cannot restart Warp or fades. */
 if(!inline_editor&&!audio_edit_draft.first&&audio_edit_draft.end==c->audio_frames&&!audio_edit_draft.pitch&&!audio_edit_draft.warp&&!audio_edit_draft.reverse&&!audio_edit_draft.fade_in&&!audio_edit_draft.fade_out&&!audio_edit_draft.normalize){
  audio_edit_draft.first=(uint64_t)((__int128)c->offset*c->audio_frames/c->audio_ticks);
  audio_edit_draft.end=(uint64_t)((__int128)(c->offset+c->length)*c->audio_frames/c->audio_ticks);
  audio_edit_draft.span=c->length;audio_edit_offset=0;
 }
 audio_edit_pick=audio_edit_column=audio_edit_changed=0;arrange_selected=c->id;arrange_menu=19;
 atomic_store(&arrange_audio_modal,19);
 audio_auto_at=0;audio_edit_tab=audio_pending_action=audio_preview_restart=audio_preview_active=audio_preview_loop=0;
 audio_view_first=0;audio_view_count=c->audio_frames;audio_feedback_until=0;audio_editor_save_baseline();
 memset(audio_knob_seen,0,sizeof audio_knob_seen);memset(audio_takeover,0,sizeof audio_takeover);
 say("B1/B2 tabs / DATA click selects / auto save");repaint(screen);
}
static void audio_editor_open(const struct pt_arr_clip*c){audio_editor_open_at(c,0);}
static void audio_edit_retime(void){
 int full=audio_edit_length==audio_edit_draft.span-audio_edit_offset;
 if(!audio_edit_draft.warp){double ratio=exp2(audio_edit_draft.pitch/1200.);
  double ticks=(audio_edit_draft.end-audio_edit_draft.first)*audio_edit_bpm*16/(audio_edit_clip.audio_rate*ratio);
  if(ticks>0&&ticks<3840.*128*128)audio_edit_draft.span=(int64_t)llround(ticks);
  if(audio_edit_draft.span<1)audio_edit_draft.span=1;
 }
 if(audio_edit_offset>=audio_edit_draft.span)audio_edit_offset=0;
 if(full||audio_edit_length>audio_edit_draft.span-audio_edit_offset||audio_edit_length<=0)audio_edit_length=audio_edit_draft.span-audio_edit_offset;
}
static int64_t audio_edit_get(unsigned pick){
 const struct pt_audio_edit*e=&audio_edit_draft;
 switch(pick){case 0:return (int64_t)e->first;case 1:return (int64_t)e->end;case 2:return e->fade_in;case 3:return e->fade_out;case 4:return e->warp;case 5:return e->pitch;case 6:return e->gain;case 7:return e->crossfade;case 8:return e->curve;case 9:return e->reverse;case 10:return audio_edit_offset;case 12:return e->normalize;case AUDIO_POSITION:return audio_edit_start;case AUDIO_SLIP:return audio_edit_offset;default:return audio_edit_length;}
}
static void audio_edit_bounds(unsigned pick,int64_t*lo,int64_t*hi){
 *lo=0;switch(pick){case 0:*hi=(int64_t)audio_edit_draft.end-1;break;case 1:*lo=(int64_t)audio_edit_draft.first+1;*hi=(int64_t)audio_edit_clip.audio_frames;break;
 case 2:case 3:*hi=441000;break;case 4:case 9:case 12:*hi=1;break;case 5:*lo=-2400;*hi=2400;break;case 6:*lo=-600;*hi=120;break;case 7:*hi=3;break;case 8:*hi=2;break;case 10:*hi=audio_edit_draft.span-1;break;
 case AUDIO_POSITION:*hi=audio_edit_song_length-audio_edit_length;if(*hi<audio_edit_start)*hi=audio_edit_start;break;
 case AUDIO_SLIP:*hi=audio_edit_draft.span-audio_edit_length;break;
 default:*lo=1;*hi=audio_edit_draft.span-audio_edit_offset;break;}
}
static void audio_edit_set(unsigned pick,int64_t value){
 int64_t lo,hi;audio_edit_bounds(pick,&lo,&hi);if(value<lo)value=lo;if(value>hi)value=hi;
 if(value==audio_edit_get(pick))return;
 struct pt_audio_edit*e=&audio_edit_draft;
 switch(pick){case 0:e->first=(uint64_t)value;break;case 1:e->end=(uint64_t)value;break;case 2:e->fade_in=(uint32_t)value;break;case 3:e->fade_out=(uint32_t)value;break;case 4:e->warp=(unsigned)value;break;case 5:e->pitch=(int)value;break;case 6:e->gain=(int)value;break;case 7:e->crossfade=(unsigned)value;break;case 8:e->curve=(unsigned)value;break;case 9:e->reverse=(unsigned)value;break;case 10:audio_edit_offset=value;break;case 12:e->normalize=(unsigned)value;break;
 case AUDIO_POSITION:
  audio_edit_start=arrange_cursor=value;
  if(value<arrange_left)arrange_left=value;
  if(value>=arrange_left+arrange_span)arrange_left=value-arrange_span/2;
  break;
 case AUDIO_SLIP:audio_edit_offset=value;break;
 default:audio_edit_length=value;break;}
 if(pick==0||pick==1||pick==4||pick==5)audio_edit_retime();
 if(audio_edit_length>e->span-audio_edit_offset)audio_edit_length=e->span-audio_edit_offset;
 audio_editor_adjusted();
}
static void audio_edit_text(unsigned pick,char*out,size_t size){
 int64_t v=audio_edit_get(pick);
 if(pick<2)snprintf(out,size,"%.3f s / %lld",(double)v/audio_edit_clip.audio_rate,(long long)v);
 else if(pick<4)snprintf(out,size,"%.3f s",v/44100.);
 else if(pick==4||pick==9||pick==12)snprintf(out,size,"%s",v?"On":"Off");
 else if(pick==5)snprintf(out,size,"%+.2f st",v/100.);
 else if(pick==6)snprintf(out,size,"%+.1f dB",v/10.);
 else if(pick==7){const char*labels[]={"Auto","Linear","Equal power","Off"};snprintf(out,size,"%s",labels[v]);}
 else if(pick==8){const char*labels[]={"Linear","Equal power","Smooth"};snprintf(out,size,"%s",labels[v]);}
 else if(pick==AUDIO_POSITION){char bbt[24];arrange_bbt(v,bbt,sizeof bbt);snprintf(out,size,"%s",bbt);}
 else snprintf(out,size,"%.3f beats",v/960.);
}
#include "arrange_audio_editor_controls.inc"
