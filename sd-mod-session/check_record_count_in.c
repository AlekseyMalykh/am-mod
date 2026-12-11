#include "src/record_count_in.h"
#include "src/native_meter.h"
#include "src/arrange_record_preroll.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static uint64_t now=1000;
uint64_t record_count_in_now_ms(void){return now;}
static unsigned meter_ok=1,meter_n=4,meter_unit=960;
int record_count_in_meter(unsigned*n,unsigned*u){*n=meter_n;*u=meter_unit;return meter_ok;}
static struct am_meter_bbt mixed_position(void*map,int64_t t){(void)map;struct am_meter_bbt p;if(t<5760){p.bar=(int)(t/2880);p.beat=(int)(t%2880/960);p.tick=(int)(t%960);}else{t-=5760;p.bar=2+(int)(t/3360);p.beat=(int)(t%3360/480);p.tick=(int)(t%480);}return p;}
static float left[1024],right[1024];
static uint64_t count_frame,click_frames[64];static unsigned clicks,accents;
static void frame_click(void*u,unsigned offset,unsigned accent){(void)u;assert(clicks<64);click_frames[clicks++]=count_frame+offset;accents+=accent;}
static void check_audio_count(void){
 unsigned beats,ticks,per_bar;assert(record_count_in_arrange_set(2));
 assert(record_count_in_meter_set(6)); /* 7/8 */
 assert(record_count_in_audio_prepare(RCI_ARRANGE,&beats,&ticks,&per_bar)==1&&beats==14&&ticks==480&&per_bar==7);
 assert(record_count_in_left()==14);now+=900000;assert(record_count_in_left()==14&&!record_count_in_due(RCI_ARRANGE));
 assert(!record_count_in_arrange_set(0)&&record_count_in_audio_prepare(RCI_ARRANGE,&beats,&ticks,&per_bar)==-1);
 struct am_arrange_record_preroll p;assert(am_arrange_record_preroll_begin(&p,14,480,7,137,44100));
 count_frame=0;clicks=accents=0;
 for(unsigned i=0;;++i){unsigned frames=i&1?37:128;
  if(!am_arrange_record_preroll_process(&p,frames,frame_click,NULL))break;
  count_frame+=frames;record_count_in_audio_progress(RCI_ARRANGE,am_arrange_record_preroll_left(&p));
 }
 assert(clicks==14&&accents==2&&record_count_in_due(RCI_ARRANGE));
 for(unsigned i=0;i<14;++i)assert(click_frames[i]==(uint64_t)ceill(i*44100.L*30/137-1e-9L));
 assert(count_frame>=p.end&&count_frame-p.end<128);
 record_count_in_finish(RCI_ARRANGE);assert(!record_count_in_active());
 record_count_in_audio_progress(RCI_ARRANGE,9);assert(!record_count_in_left());
 assert(record_count_in_meter_set(0)&&record_count_in_arrange_set(0));
 assert(!record_count_in_audio_prepare(RCI_ARRANGE,&beats,&ticks,&per_bar)&&!beats&&!record_count_in_active());
 assert(!am_arrange_record_preroll_begin(&p,4,960,4,NAN,44100));
 assert(!am_arrange_record_preroll_begin(&p,65,960,4,120,44100));
 puts("PASS PCM count-in: 2 bars 7/8 at 137 BPM, exact click sample positions and accents, variable buffers, wall time cannot advance it, cancel/reservation, no UI-timer start");
}
static float render(float gain){memset(left,0,sizeof left);memset(right,0,sizeof right);int produced=record_count_in_render(left,right,1024,44100,gain);float peak=0;for(unsigned i=0;i<1024;++i){assert(left[i]==right[i]&&isfinite(left[i]));if(fabsf(left[i])>peak)peak=fabsf(left[i]);}assert(produced==(peak>0));return peak;}
int main(void){
 check_audio_count();now=1000;assert(record_count_in_arrange_set(1));
 assert(record_count_in_arrange_get()==1&&record_count_in_arrange_set(0)&&!record_count_in_arrange_get()&&record_count_in_arrange_set(1)); /* Arrange: 1 bar by default; Sample/Seq: Off */
 assert(!record_count_in_get()&&!record_count_in_wait(RCI_SAMPLE,120));assert(!record_count_in_active());
 assert(record_count_in_set(1)&&record_count_in_wait(RCI_SAMPLE,120)==1&&record_count_in_left()==4);
 assert(render(1)>.05f);assert(!record_count_in_set(2));now=2999;assert(!record_count_in_due(RCI_SAMPLE)&&record_count_in_left()==1);
 now=3000;assert(record_count_in_due(RCI_SAMPLE)&&!record_count_in_wait(RCI_SAMPLE,120));assert(record_count_in_wait(RCI_NATIVE_PLAY,120)==1);
 record_count_in_finish(RCI_SAMPLE);assert(!record_count_in_active()&&render(1)>.05f);
 for(unsigned tag=RCI_SAMPLE;tag<=RCI_NATIVE_RECORD;++tag){now+=1000;assert(record_count_in_wait(tag,120)==1);now+=2000;assert(record_count_in_due(tag));record_count_in_finish(tag);assert(!record_count_in_active());}
 assert(record_count_in_arrange_set(2));now+=1000;assert(record_count_in_wait(RCI_ARRANGE,120)==1&&record_count_in_left()==8);assert(render(0)==0);record_count_in_cancel();assert(!record_count_in_active()&&!record_count_in_left()&&render(1)==0);
 unsigned n,u;assert(am_meter_read((void*)1,mixed_position,100,&n,&u)&&n==3&&u==960);assert(am_meter_read((void*)1,mixed_position,5760,&n,&u)&&n==7&&u==480);assert(am_meter_read((void*)1,mixed_position,8000,&n,&u)&&n==7&&u==480);
 assert(record_count_in_arrange_set(1));meter_n=7;meter_unit=480;now+=1000;assert(record_count_in_wait(RCI_ARRANGE,120)==1&&record_count_in_left()==7);now+=1749;assert(!record_count_in_due(RCI_ARRANGE));++now;assert(record_count_in_due(RCI_ARRANGE));record_count_in_finish(RCI_ARRANGE);
 meter_ok=0;assert(record_count_in_wait(RCI_ARRANGE,120)==-1&&!record_count_in_active());assert(record_count_in_meter_set(2));assert(record_count_in_wait(RCI_SAMPLE,120)==1&&record_count_in_left()==3);now+=1500;assert(record_count_in_due(RCI_SAMPLE));record_count_in_finish(RCI_SAMPLE);assert(record_count_in_meter_set(0));meter_ok=1;
 assert(!record_count_in_set(3));assert(record_count_in_wait(RCI_SAMPLE,NAN)==-1&&!record_count_in_active());assert(record_count_in_set(0));
 puts("PASS shared count-in: all MIDI/audio/native/Arrange tags, Off/one/two bars, native 3/4 to 7/8 changes, manual/conflicting meters, BPM timing, single start, cancel, audible stereo output-only click and master mute");
}
