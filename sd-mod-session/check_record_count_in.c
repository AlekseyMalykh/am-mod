#include "src/record_count_in.h"
#include "src/native_meter.h"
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
static float render(float gain){memset(left,0,sizeof left);memset(right,0,sizeof right);int produced=record_count_in_render(left,right,1024,44100,gain);float peak=0;for(unsigned i=0;i<1024;++i){assert(left[i]==right[i]&&isfinite(left[i]));if(fabsf(left[i])>peak)peak=fabsf(left[i]);}assert(produced==(peak>0));return peak;}
int main(void){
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
