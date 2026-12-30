#include <stdlib.h>
static void arrange_edit_pattern(void);
static void arrange_inline_open(const struct pt_arr_clip*);
static struct pt_arr_clip arrange_stack_clips[512];static unsigned arrange_stack_lane[512],arrange_stack_count,arrange_stack_lanes,arrange_stack_visible,arrange_stack_first;
static uint64_t arrange_stack_track,arrange_stack_serial,arrange_stack_epoch;
static struct pt_arr_clip arrange_stack_preview;
static int arrange_stack_compare(const void*left,const void*right){const struct pt_arr_clip*a=left,*b=right;if(a->start!=b->start)return a->start<b->start?-1:1;return a->id<b->id?-1:a->id>b->id;}
static void arrange_stack_prepare(uint64_t track,int height,const struct pt_arr_clip *preview,uint64_t selected){
 uint64_t preview_id=preview&&preview->track==track?preview->id:0;
 if(arrange_stack_track!=track||arrange_stack_serial!=pt_serial()||arrange_stack_epoch!=pt_epoch()||
    arrange_stack_preview.id!=preview_id||(preview_id&&(arrange_stack_preview.start!=preview->start||
        arrange_stack_preview.length!=preview->length))){
  arrange_stack_preview=preview_id?*preview:(struct pt_arr_clip){0};
  arrange_stack_track=track;arrange_stack_serial=pt_serial();arrange_stack_epoch=pt_epoch();arrange_stack_count=arrange_stack_lanes=0;struct pt_arrangement a;pt_arr_info(&a);
  for(unsigned n=0;n<a.clips&&arrange_stack_count<512;++n){struct pt_arr_clip c;if(pt_arr_clip_at(n,&c)&&c.track==track)arrange_stack_clips[arrange_stack_count++]=c.id==preview_id?*preview:c;}
  qsort(arrange_stack_clips,arrange_stack_count,sizeof *arrange_stack_clips,arrange_stack_compare);int64_t ends[512]={0};
  for(unsigned n=0;n<arrange_stack_count;++n){unsigned lane=0;while(lane<arrange_stack_lanes&&ends[lane]>arrange_stack_clips[n].start)++lane;if(lane==arrange_stack_lanes)++arrange_stack_lanes;ends[lane]=arrange_stack_clips[n].start+arrange_stack_clips[n].length;arrange_stack_lane[n]=lane;}
 }
 unsigned maximum=height>5?(unsigned)(height-5)/10:1;if(!maximum)maximum=1;arrange_stack_visible=arrange_stack_lanes<maximum?arrange_stack_lanes:maximum;if(!arrange_stack_visible)arrange_stack_visible=1;arrange_stack_first=0;
 for(unsigned n=0;n<arrange_stack_count;++n)if(arrange_stack_clips[n].id==selected)arrange_stack_first=arrange_stack_lane[n]/arrange_stack_visible*arrange_stack_visible;
}
static int arrange_stack_slot(uint64_t clip){for(unsigned n=0;n<arrange_stack_count;++n)if(arrange_stack_clips[n].id==clip){unsigned lane=arrange_stack_lane[n];return lane>=arrange_stack_first&&lane<arrange_stack_first+arrange_stack_visible?(int)(lane-arrange_stack_first):-1;}return 0;}
static uint64_t arrange_overlap_ids[512],arrange_overlap_original;static unsigned arrange_overlap_count,arrange_overlap_pick,arrange_overlap_inline;
static int arrange_overlap_open(uint64_t selected){
 struct pt_arrangement a;struct pt_arr_track t;arrange_overlap_count=arrange_overlap_pick=arrange_overlap_inline=0;if(!pt_arr_info(&a)||!pt_arr_track_at((unsigned)arrange_row,&t))return 0;
 for(unsigned n=0;n<a.clips&&arrange_overlap_count<512;++n){struct pt_arr_clip c;if(pt_arr_clip_at(n,&c)&&c.track==t.id&&c.start<=arrange_cursor&&c.start+c.length>arrange_cursor){if(c.id==selected)arrange_overlap_pick=arrange_overlap_count;arrange_overlap_inline|=c.audio;arrange_overlap_ids[arrange_overlap_count++]=c.id;}}
 if(arrange_overlap_count<2)return 0;
 arrange_overlap_original=selected;arrange_menu=21;atomic_store(&arrange_audio_modal,21);say("Overlapping blocks: DATA chooses / B3 select / B2 edit");return 1;
}
static int arrange_overlap_button(unsigned code,int shifted){
 if(arrange_menu!=21)return 0;
 if(code==B1){arrange_selected=arrange_overlap_original;arrange_menu=0;atomic_store(&arrange_audio_modal,0);}
 else if(code==B3||code==B2||code==0x6f){arrange_selected=arrange_overlap_ids[arrange_overlap_pick];
  if(code==B3&&shifted){unsigned i=0;while(i<arrange_multi_count&&arrange_multi[i]!=arrange_selected)++i;if(i<arrange_multi_count){memmove(arrange_multi+i,arrange_multi+i+1,(arrange_multi_count-i-1)*sizeof *arrange_multi);--arrange_multi_count;}else if(arrange_multi_count<512)arrange_multi[arrange_multi_count++]=arrange_selected;}else arrange_multi_count=0;arrange_menu=0;atomic_store(&arrange_audio_modal,0);if(code==B2){
   struct pt_arr_clip clip;
   if(arrange_overlap_inline&&arrange_clip(arrange_selected,&clip)&&clip.audio)arrange_inline_open(&clip);
   else arrange_edit_pattern();
  }}
 else if(code==PLUS&&arrange_overlap_pick+1<arrange_overlap_count)++arrange_overlap_pick;
 else if(code==MINUS&&arrange_overlap_pick)--arrange_overlap_pick;
 repaint(screen);return 1;
}
static int arrange_overlap_control(unsigned cc,unsigned value){
 if(arrange_menu!=21)return 0;
 if(cc==DATA_ENCODER){int n=(int)arrange_overlap_pick+(value==64?0:value>64?(int)value-128:(int)value);arrange_overlap_pick=(unsigned)(n<0?0:n>=(int)arrange_overlap_count?(int)arrange_overlap_count-1:n);}
 else if(cc==K1)arrange_overlap_pick=value*arrange_overlap_count/128;
 repaint(screen);return 1;
}
static void arrange_overlap_paint(void*g){
 colour(g,0xff111820u);rect(g,0,0,320,240);colour(g,0xffffffffu);AM_UI_NATIVE_BUTTONS(g);text(g,"Cancel",0,4,106,25,13);text(g,"Edit",107,4,106,25,13);text(g,"Select",214,4,106,25,13);
 char line[128];snprintf(line,sizeof line,"Blocks at cursor: %u / %u",arrange_overlap_pick+1,arrange_overlap_count);text(g,line,6,36,308,22,15);
 unsigned first=arrange_overlap_pick/5*5;
 for(unsigned n=first;n<arrange_overlap_count&&n<first+5;++n){struct pt_arr_clip c;if(!arrange_clip(arrange_overlap_ids[n],&c))continue;int y=66+(int)(n-first)*31;AM_UI_NATIVE_ROW(g,4,y,312,30,n==arrange_overlap_pick,0);colour(g,n==arrange_overlap_pick?AM_UI_ACCENT:0xffffffffu);char asset[128],from[24],to[24];arrange_bbt(c.start,from,sizeof from);arrange_bbt(c.start+c.length,to,sizeof to);
  if(c.audio&&pt_arr_clip_asset(c.id,asset,sizeof asset)){const char*name=strrchr(asset,'/');snprintf(line,sizeof line,"%u %.110s",n+1,name?name+1:asset);}else{struct pt_entry e;int p=pt_pattern_index(c.pattern);snprintf(line,sizeof line,"%u %s",n+1,p>=0&&pt_info((unsigned)p,&e)?e.name:"MIDI");}text(g,line,8,y,304,16,12);snprintf(line,sizeof line,"%s to %s%s",from,to,c.muted?" / Mute":"");text(g,line,8,y+16,304,12,10);
 }
}
// Show actual pair-crossfade shapes over the visible clip, with separate
// lanes keeping both sides visible. MIDI blocks never acquire audio fades.
static void arrange_crossfade_paint(void*g,const struct pt_arr_clip*c,int x,int end,int y,int height,
        uint64_t draft_id,const struct pt_audio_edit *draft){
 if(!c->audio||height<5)return;
 struct pt_audio_edit a={0};
 if(c->id==draft_id)a=*draft;
 else if(!pt_arr_audio_parameters(c->id,&a))return;
 if(a.crossfade==3||(c->frozen==2&&!a.crossfade))return;
 for(unsigned n=0;n<arrange_stack_count;++n){const struct pt_arr_clip*b=arrange_stack_clips+n;if(b->id==c->id||!b->audio)continue;struct pt_audio_edit e={0};
  if(b->id==draft_id)e=*draft;
  else if(!pt_arr_audio_parameters(b->id,&e))continue;
  if(e.crossfade==3||(b->frozen==2&&!e.crossfade))continue;
  const struct pt_arr_clip*left=c,*right=b;if(right->start<left->start||(right->start==left->start&&right->id<left->id)){left=b;right=c;}
  int64_t lo=right->start,hi=left->start+left->length<right->start+right->length?left->start+left->length:right->start+right->length;if(hi<=lo)continue;
  int first=arrange_x(lo),last=arrange_x(hi);if(first<x)first=x;if(last>end)last=end;if(first>=last)continue;
  colour(g,0xff765427u);rect(g,first,y,last-first,1);rect(g,first,y+height-1,last-first,1);
  int contained=right->start+right->length<left->start+left->length;double mid=(lo+(double)hi)*.5;
  for(int px=first;px<last;++px){double t=arrange_left+(px-72)*arrange_span/240.;double v;
   if(contained){v=t<mid?(t-lo)/(mid-lo):(hi-t)/(hi-mid);if(c==left)v=1-v;}else{v=(t-lo)/(hi-lo);if(c==left)v=1-v;}
   if(v<0)v=0;
   if(v>1)v=1;
   if(a.crossfade!=1&&e.crossfade!=1)v=sin(v*1.5707963267948966);
   int h=(int)(v*(height-1));colour(g,0xffffc247u);rect(g,px,y+height-1-h,1,1);
  }
 }
}
