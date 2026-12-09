#include "arrange_frame_shadow.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static uint64_t scope;
static struct am_frame_snapshot snap(void){struct am_frame_snapshot s;assert(am_arrange_shadow_read(&s));return s;}
static void audio(uint64_t epoch,uint64_t binding,double rate,unsigned frames){am_arrange_shadow_audio(++scope,0,epoch,binding,rate,frames);}
static void ui(uint64_t epoch,int64_t at,double bpm,uint64_t now){am_arrange_shadow_ui(epoch,600000,608640,600960,at,bpm,1,now);}
int main(void){
 /* No valid live rate yet: no command or advancement. */
 ui(7,601001,120,0);assert(!snap().acknowledged);
 am_arrange_shadow_audio(0,0,7,9,48000,128);ui(7,601001,120,1);assert(!snap().acknowledged);
 audio(7,9,48000,128);ui(7,601001,120,2);assert(!snap().running);
 audio(7,9,48000,128);struct am_frame_snapshot s=snap();
 assert(s.running&&s.valid&&s.accepted&&s.acknowledged==1&&fabs(s.position-601006.12)<1e-8);
 /* Offline, nested, and duplicate callbacks never advance the live clock. */
 am_arrange_shadow_audio(0,0,99,77,44100,8192);
 am_arrange_shadow_audio(scope+1,scope,99,77,44100,8192);
 am_arrange_shadow_audio(scope,0,7,9,48000,128);
 assert(snap().position==s.position&&snap().serial==s.serial);
 for(unsigned i=0;i<2000;++i)audio(7,9,48000,8192);
 double expected=600000+fmod(1001+(128+2000.*8192)*.04,8640);
 assert(fabs(snap().position-expected)<1e-7);
 /* Native observations after Start cannot re-anchor the independent position. */
 ui(7,600010,120,1000);assert(fabs(snap().position-expected)<1e-7);
 ui(7,600020,150,1001);audio(7,9,48000,128);
 assert(snap().acknowledged==2&&fabs(snap().position-(expected+6.4))<1e-7);
 am_arrange_shadow_stop();audio(7,9,48000,128);s=snap();assert(!s.running&&s.acknowledged==3&&s.accepted);
 audio(7,9,48000,128);assert(snap().position==s.position);
 /* Project change rejects a queued stale start. */
 ui(7,600010,120,1002);audio(8,9,48000,128);s=snap();assert(!s.running&&!s.valid&&!s.accepted&&s.epoch==8);
 am_arrange_shadow_stop();audio(8,9,48000,128);ui(8,600010,120,1003);audio(8,9,48000,128);assert(snap().running);
 /* Binding change, even at the same rate, invalidates the current plan. */
 audio(8,10,48000,128);assert(!snap().running&&!snap().valid);
 audio(8,10,48000,128);ui(8,600020,120,2003);audio(8,10,48000,128);assert(!snap().running);
 am_arrange_shadow_stop();audio(8,10,48000,128);ui(8,600020,120,2004);audio(8,10,48000,128);assert(snap().running);
 audio(8,10,44100,128);assert(!snap().running&&!snap().valid&&snap().fault==AM_FRAME_RATE);
 am_arrange_shadow_stop();audio(8,10,44100,128);
 /* Cancel a start before the next audio callback; never advance it. */
 ui(8,600020,120,2005);am_arrange_shadow_stop();audio(8,10,44100,128);assert(!snap().running);
 /* Linear playback stops at the exact end, even inside a hardware buffer. */
 am_arrange_shadow_ui(8,700000,700001,700000,700000,120,0,2006);
 audio(8,10,44100,128);s=snap();assert(s.valid&&s.accepted&&!s.running&&s.position==700001);
 am_arrange_shadow_stop();audio(8,10,44100,128);
 /* Invalid rate cannot arm an independent plan. */
 audio(8,10,44100.5,128);s=snap();ui(8,600020,120,2007);assert(!snap().running&&snap().acknowledged==s.acknowledged);
 puts("PASS shadow transport: live-only callbacks, initial anchor, independent loops, tempo, Stop, project/binding/rate invalidation, pending start cancellation");
 return 0;
}
