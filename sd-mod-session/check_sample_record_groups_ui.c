#define _DEFAULT_SOURCE 1
#define main legacy_ui_main
#define sample_record_native_start legacy_start
#define sample_record_native_cancel legacy_cancel
#define sample_record_native_result legacy_result
#define rear_native_stop legacy_stop
#include "check_sample_record_ui.c"
#undef main
#undef sample_record_native_start
#undef sample_record_native_cancel
#undef sample_record_native_result
#undef rear_native_stop
#include <unistd.h>
static const char*directory;
static unsigned count_groups,finishing,receipts,group_pad[3],group_rows[3],stop_calls,resumes;
static struct sample_record_config takes[3];
static void context(unsigned g){sample_record_context(g+1);}
unsigned sample_record_native_group_count(void){return count_groups;}
unsigned sample_record_native_group_pad(unsigned g){assert(g<count_groups);return group_pad[g];}
unsigned sample_record_native_group_rows(unsigned g){assert(g<count_groups);return group_rows[g];}
unsigned sample_record_native_group_state(unsigned g){assert(g<count_groups);context(g);unsigned state=sample_record_state();sample_record_context(0);return state;}
uint64_t sample_record_native_frames(void){uint64_t result=0;for(unsigned g=0;g<count_groups;++g){context(g);uint64_t n=sample_record_frames();if(n>result)result=n;}sample_record_context(0);return result;}
unsigned sample_record_native_state(void){unsigned result=SAMPLE_RECORD_IDLE;for(unsigned g=0;g<count_groups;++g){unsigned state=sample_record_native_group_state(g);if(state==SAMPLE_RECORD_RUNNING)return state;if(state==SAMPLE_RECORD_WAITING||result!=SAMPLE_RECORD_WAITING)result=state;}return result;}
int sample_record_native_start(const struct sample_record_config*c,unsigned mask){return legacy_start(c,mask);}
int sample_record_native_start_independent(const struct sample_record_config*c,unsigned mask){
 assert(!count_groups);unsigned pads[3];count_groups=sample_record_groups(c,pads);assert(count_groups);finishing=receipts=0;memset(group_rows,0,sizeof group_rows);legacy_start(c,mask);
 for(unsigned g=0;g<count_groups;++g){takes[g]=*c;group_pad[g]=pads[g];for(unsigned i=0;i<3;++i){takes[g].row[i].enabled=c->row[i].enabled&&c->row[i].pad==pads[g];if(takes[g].row[i].enabled)group_rows[g]|=1u<<i;}context(g);assert(sample_record_begin(directory,&takes[g]));}sample_record_context(0);return 1;
}
int sample_record_native_stop_group(unsigned g){assert(g<count_groups);++stop_calls;context(g);if(!sample_record_frames())sample_record_cancel();else sample_record_stop();sample_record_context(0);return 1;}
void rear_native_stop(void){finishing=1;for(unsigned g=0;g<count_groups;++g)sample_record_native_stop_group(g);}
void sample_record_native_cancel(void){++cancelled;for(unsigned g=0;g<count_groups;++g){context(g);sample_record_cancel();}sample_record_context(0);finishing=1;}
int sample_record_native_resume_group(unsigned g,unsigned pad,float threshold){assert(g<count_groups&&pad<16&&!((occupied>>pad)&1u));context(g);assert(sample_record_state()==SAMPLE_RECORD_IDLE);group_pad[g]=pad;for(unsigned i=0;i<3;++i)takes[g].row[i].pad=pad;takes[g].threshold=threshold;int ok=sample_record_begin(directory,&takes[g]);sample_record_context(0);++resumes;native_busy=1;return ok;}
int sample_record_native_result(unsigned pads[3],unsigned*count,int64_t*tick,uintptr_t*seq,unsigned*to_seq){for(unsigned g=0;g<count_groups;++g)if(receipts&(1u<<g)){receipts&=~(1u<<g);pads[0]=group_pad[g];*count=1;*tick=123;*seq=takes[g].sequence;*to_seq=takes[g].to_seq;return 1;}return 0;}
static void pump(int visible){
 native_busy=0;
 for(unsigned g=0;g<count_groups;++g){context(g);unsigned state=sample_record_state();if(state==SAMPLE_RECORD_READY){occupied|=1u<<group_pad[g];receipts|=1u<<g;sample_record_release(1);}else if(state==SAMPLE_RECORD_IDLE)sample_record_release(0);else native_busy=1;}
 sample_record_context(0);if(finishing&&!native_busy&&!receipts){count_groups=finishing=0;}sample_record_ui_tick(visible);
}
static void wait_state(unsigned g,unsigned expected){for(unsigned n=0;n<2000;++n){pump(1);if(g<count_groups&&sample_record_native_group_state(g)==expected)return;usleep(1000);}assert(!"group timeout");}
static void feed(float a,float b,float c){float aa[64],bb[64],cc[64];for(unsigned n=0;n<64;++n){aa[n]=a;bb[n]=b;cc[n]=c;}assert(sample_record_audio_begin(64,44100));sample_record_audio_source(0,SAMPLE_RECORD_SOURCE_FX,aa,aa,1,1);sample_record_audio_source(2,SAMPLE_RECORD_SOURCE_FX,bb,bb,1,1);sample_record_audio_source(3,SAMPLE_RECORD_SOURCE_FX,cc,cc,1,1);sample_record_audio_source(1,SAMPLE_RECORD_SOURCE_FX,bb,cc,1,1);sample_record_audio_commit(1,1,123);}
static uint64_t frames(unsigned g){context(g);uint64_t result=sample_record_frames();sample_record_context(0);return result;}
static void finish_all(int visible){for(unsigned n=0;n<2000&&count_groups;++n){pump(visible);usleep(1000);}assert(!count_groups&&!native_busy&&!cancelled);}
int record_count_in_set(unsigned);
int main(int argc,char**argv){
 record_count_in_set(0); /* fixtures start without Count-in; default is 1 bar */
 assert(argc==2);directory=argv[1];mixer_defaults(&model);sample_record_ui_tick(1);assert(!starts);
 /* Enable split Input and Synth through the real settings controls. */
 button(0x0c);sample_record_ui_control(0x64,1,0);button(0x6f);sample_record_ui_control(0x64,1,0);button(0x6f);pump(1);
 sample_record_ui_control(0x64,1,0);button(0x6f);sample_record_ui_control(0x64,1,0);button(0x6f);button(0x0c);assert(model.source_split&&sample_record_ui_synth_enabled());
 sample_record_ui_pad(4,1);sample_record_ui_pad(5,1);sample_record_ui_pad(4,1);pump(1);wait_state(0,SAMPLE_RECORD_WAITING);wait_state(1,SAMPLE_RECORD_WAITING);assert(count_groups==2&&group_rows[0]==5);
 feed(0,0,0);assert(!frames(0)&&!frames(1));feed(.1f,.2f,.15f);pump(1);assert(frames(0)==64&&frames(1)==64);
 sample_record_ui_pad(4,1);assert(stop_calls==1);wait_state(0,SAMPLE_RECORD_IDLE);assert((occupied&(1u<<4))&&sample_record_native_group_state(1)==SAMPLE_RECORD_RUNNING);
 uint64_t colour;assert(sample_record_ui_light(4,&colour)&&(uint32_t)colour!=0xff0000u);feed(0,.2f,0);assert(frames(1)==128);
 sample_record_ui_pad(6,1);pump(1);wait_state(0,SAMPLE_RECORD_WAITING);assert(resumes==1&&group_pad[0]==6);feed(0,.2f,0);assert(!frames(0)&&frames(1)==192);feed(.1f,.2f,.1f);assert(frames(0)==64&&frames(1)==256);
 /* Different pad finishes only the selected source group, then waits for signal. */
 sample_record_ui_pad(7,1);wait_state(0,SAMPLE_RECORD_WAITING);assert(group_pad[0]==7&&resumes==2&&(occupied&(1u<<6)));feed(0,.2f,0);assert(!frames(0)&&frames(1)==320);feed(.1f,.2f,.1f);
 assert(sample_record_ui_owns(2,0x49));button(0x49);finish_all(1);assert((occupied&(1u<<5))&&(occupied&(1u<<7)));unsigned before=starts;pump(1);assert(starts==before); /* no inherited cursor/restart */
 /* Hidden window also finishes/saves, never calls destructive Cancel. */
 sample_record_ui_pad(8,1);sample_record_ui_pad(9,1);sample_record_ui_pad(8,1);pump(1);wait_state(0,SAMPLE_RECORD_WAITING);wait_state(1,SAMPLE_RECORD_WAITING);feed(.2f,.2f,.2f);sample_record_native_stop_group(0);sample_record_native_stop_group(1);
 for(unsigned n=0;n<2000&&(sample_record_native_group_state(0)!=SAMPLE_RECORD_READY||sample_record_native_group_state(1)!=SAMPLE_RECORD_READY);++n)usleep(1000);
 assert(sample_record_native_group_state(0)==SAMPLE_RECORD_READY&&sample_record_native_group_state(1)==SAMPLE_RECORD_READY);sample_record_ui_tick(0);finish_all(0);assert((occupied&(1u<<8))&&(occupied&(1u<<9)));
 /* Button finish during empty Auto waiting has no WAV assignment. */
 sample_record_ui_tick(1);sample_record_ui_pad(10,1);sample_record_ui_pad(11,1);sample_record_ui_pad(10,1);pump(1);wait_state(0,SAMPLE_RECORD_WAITING);wait_state(1,SAMPLE_RECORD_WAITING);button(0x49);finish_all(1);assert(!(occupied&(1u<<10))&&!(occupied&(1u<<11)));
 /* A pending handoff must never cross the project generation boundary. */
 sample_record_ui_pad(12,1);sample_record_ui_pad(13,1);sample_record_ui_pad(12,1);pump(1);wait_state(0,SAMPLE_RECORD_WAITING);wait_state(1,SAMPLE_RECORD_WAITING);feed(.2f,.2f,.2f);
 sample_record_ui_pad(14,1);unsigned old_resumes=resumes;++generation;pump(1);finish_all(1);assert(resumes==old_resumes&&!(occupied&(1u<<14)));
 sample_record_ui_pad(14,1);sample_record_ui_pad(15,1);sample_record_ui_pad(14,1);pump(1);wait_state(0,SAMPLE_RECORD_WAITING);wait_state(1,SAMPLE_RECORD_WAITING);assert(resumes==old_resumes);button(0x49);finish_all(1);
 /* Button mode also reaches the independent backend and records silence only after B3. */
 sample_record_ui_control(0x12,127,0);unsigned before_button=starts;sample_record_ui_pad(14,1);sample_record_ui_pad(15,1);sample_record_ui_pad(14,1);pump(1);assert(starts==before_button&&!count_groups);
 button(0x0e);wait_state(0,SAMPLE_RECORD_WAITING);wait_state(1,SAMPLE_RECORD_WAITING);assert(!takes[0].threshold&&!takes[1].threshold);feed(0,0,0);assert(frames(0)==64&&frames(1)==64);button(0x49);finish_all(1);assert((occupied&(1u<<14))&&(occupied&(1u<<15)));
 puts("PASS Sample UI independent destinations: same pad saves only itself, shared sources stop together, next pad and handoff wait for input, others write uninterrupted, Sample Record and window exit save all, empty waiting stops safely");return 0;
}
