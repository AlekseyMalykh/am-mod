#define _DEFAULT_SOURCE 1
#define main legacy_sample_record_main
#define sample_record_native_start legacy_native_start
#define sample_record_native_cancel legacy_native_cancel
#define rear_native_stop legacy_native_stop
#include "check_sample_record_ui.c"
#undef main
#undef sample_record_native_start
#undef sample_record_native_cancel
#undef rear_native_stop
#include <unistd.h>

static unsigned engine,stops,mode_auto,mode_button,start_grey,start_white,stop_red;
static unsigned synth_audio_labels;
static const char*engine_directory;
static float threshold_db=-120.f;
int rear_native_threshold(float*db){*db=threshold_db;return 1;}
int rear_native_threshold_set(float db){threshold_db=db;return 1;}
int sample_record_native_start(const struct sample_record_config*c,unsigned mask){
 if(engine){if(!sample_record_begin(engine_directory,c))return 0;}
 return legacy_native_start(c,mask);
}
void sample_record_native_cancel(void){if(engine)sample_record_cancel();legacy_native_cancel();}
void rear_native_stop(void){++stops;if(engine)sample_record_stop();else legacy_native_stop();}
static void mode_text(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre){
 t(u,s,x,y,w,h,size,colour,centre);
 if(!strcmp(s,"Synth Audio"))++synth_audio_labels;
 if(x==212&&y==3){start_grey+=!strcmp(s,"Arm")&&colour==0xffffffffu;start_white+=!strcmp(s,"Start")&&colour==0xffffffffu;stop_red+=!strcmp(s,"Stop")&&colour==0xffff4040u;}
 if(x==216&&y==214){mode_auto+=!strcmp(s,"Auto");mode_button+=!strcmp(s,"Button");}
}
static void wait_record(unsigned state){for(unsigned n=0;n<2000;++n){if(sample_record_state()==state)return;usleep(1000);}assert(!"recorder timeout");}
static void finish_handoff(void){
 wait_record(SAMPLE_RECORD_READY);sample_record_release(0);native_busy=0;done=1;sample_record_ui_tick(1);wait_record(SAMPLE_RECORD_WAITING);
}
static void audio(float peak){float l[64]={0},rr[64]={0};for(unsigned i=16;i<64;++i)l[i]=rr[i]=peak;assert(sample_record_audio_begin(64,44100));for(unsigned i=0;i<3;++i)if(started.row[i].enabled)sample_record_audio_source(started.row[i].source,SAMPLE_RECORD_SOURCE_FX,l,rr,1,1);sample_record_audio_commit(1,1,123);}
static void save_take(void){wait_record(SAMPLE_RECORD_READY);sample_record_release(0);native_busy=0;done=1;sample_record_ui_tick(1);}
int record_count_in_set(unsigned);
int main(int argc,char**argv){
 record_count_in_set(0); /* fixtures start without Count-in; default is 1 bar */
 assert(argc==2);engine_directory=argv[1];mixer_defaults(&model);engine=1;occupied=1u<<3;pending=1;
 struct resample_painter painter={NULL,r,mode_text};sample_record_ui_tick(1);sample_record_ui_paint(&painter);assert(mode_auto&&start_grey&&!starts);
 pending=0;sample_record_ui_tick(1);assert(!starts&&!native_busy);/* Entry waits for explicit Arm or pad selection. */
 uint64_t colour;for(unsigned i=0;i<16;++i){assert(sample_record_ui_light(i,&colour));assert((uint32_t)colour!=0x00c8ffu&&(uint32_t)colour!=0x1fd8a0u);}
 sample_record_ui_control(0x10,0,0);assert(sample_record_ui_reset(0,0)&&model.source[1].mix.level_db==0);sample_record_ui_control(0x14,0,0);assert(sample_record_ui_reset(3,0)&&model.source[1].mix.level_db==0);
 sample_record_ui_pad(4,1);sample_record_ui_tick(1);assert(starts==1&&started.row[1].pad==4&&started.threshold>0&&!overwrite);wait_record(SAMPLE_RECORD_WAITING);
 audio(0);audio(.000001f);assert(sample_record_state()==SAMPLE_RECORD_WAITING&&!sample_record_frames());audio(.01f);assert(sample_record_state()==SAMPLE_RECORD_RUNNING&&sample_record_frames()==48);
 uint64_t red_first,red_second;sample_record_ui_tick(1);assert(sample_record_ui_light(4,&red_first));red_second=red_first;
 for(unsigned i=0;i<25&&red_second==red_first;++i){usleep(25000);sample_record_ui_tick(1);assert(sample_record_ui_light(4,&red_second));}
 assert(red_first!=red_second&&(uint32_t)red_first==0xff0000u&&(uint32_t)red_second==0xff0000u);
 sample_record_ui_pad(3,1);assert(!stops&&sample_record_state()==SAMPLE_RECORD_RUNNING); /* occupied old cursor is not an implicit target */
 sample_record_ui_pad(5,1);assert(stops==1);sample_record_ui_pad(6,1);finish_handoff();assert(starts==2&&started.row[1].pad==6&&started.threshold>0);
 audio(0);audio(.000001f);assert(sample_record_state()==SAMPLE_RECORD_WAITING&&!sample_record_frames());audio(.01f);assert(sample_record_state()==SAMPLE_RECORD_RUNNING&&sample_record_frames()==48);
 sample_record_ui_paint(&painter);assert(stop_red);button(0x0e);save_take();assert(starts==2);
 /* Explicit Threshold is retained across another selected pad, including after a handoff. */
 sample_record_ui_control(0x12,127,0);button(0x0c);choose_setting("Threshold");button(0x6f);sample_record_ui_control(0x64,41,0);button(0x6f);button(0x0c);
 sample_record_ui_reset(2,0);sample_record_ui_tick(1);assert(starts==2);sample_record_ui_pad(7,1);sample_record_ui_tick(1);wait_record(SAMPLE_RECORD_WAITING);assert(starts==3&&fabsf(started.threshold-.1f)<.00001f);
 audio(.01f);assert(sample_record_state()==SAMPLE_RECORD_WAITING&&!sample_record_frames());audio(.2f);sample_record_ui_pad(8,1);finish_handoff();assert(starts==4&&fabsf(started.threshold-.1f)<.00001f&&started.row[1].pad==8);
 audio(0);audio(.01f);assert(sample_record_state()==SAMPLE_RECORD_WAITING&&!sample_record_frames());audio(.2f);button(0x0e);save_take();
 /* Button intentionally captures silence, but also supports a manually chosen destination. */
 sample_record_ui_control(0x12,127,0);sample_record_ui_tick(0);sample_record_ui_tick(1);unsigned before=starts;assert(!native_busy);
 sample_record_ui_pad(9,1);sample_record_ui_paint(&painter);assert(mode_button&&start_white);button(0x0e);assert(starts==before+1&&started.threshold==0);wait_record(SAMPLE_RECORD_WAITING);audio(0);assert(sample_record_state()==SAMPLE_RECORD_RUNNING&&sample_record_frames()==64);button(0x0e);save_take();
 /* Three sources: choose every destination before Auto can arm. */
 button(0x0c);choose_setting("Input mode");button(0x6f);sample_record_ui_control(0x64,1,0);button(0x6f);sample_record_ui_tick(1);assert(model.source_split);
 sample_record_ui_control(0x64,1,0);button(0x6f);sample_record_ui_control(0x64,1,0);button(0x6f);button(0x0c);assert(sample_record_ui_synth_enabled());
 sample_record_ui_tick(0);sample_record_ui_tick(1);sample_record_ui_reset(2,0);before=starts;sample_record_ui_tick(1);assert(starts==before);
 sample_record_ui_pad(10,1);sample_record_ui_tick(1);assert(starts==before);sample_record_ui_pad(11,1);sample_record_ui_tick(1);assert(starts==before);sample_record_ui_pad(12,1);sample_record_ui_tick(1);assert(starts==before+1&&started.row[0].pad==10&&started.row[1].pad==11&&started.row[2].pad==12);wait_record(SAMPLE_RECORD_WAITING);
 audio(0);assert(sample_record_state()==SAMPLE_RECORD_WAITING&&!sample_record_frames());audio(.2f);button(0x0e);save_take();
 sample_record_ui_tick(0);sample_record_ui_tick(1);before=starts;sample_record_ui_tick(1);assert(starts==before&&!native_busy); /* occupied cursor/previous multi-source destinations cleared */
 assert(record_count_in_set(1)&&record_count_in_meter_set(2));before=starts;
 sample_record_ui_pad(13,1);sample_record_ui_tick(1);sample_record_ui_pad(14,1);sample_record_ui_tick(1);sample_record_ui_pad(15,1);sample_record_ui_tick(1);
 assert(starts==before&&!native_busy&&record_count_in_active()==RCI_SAMPLE&&record_count_in_left()==3);
 button(0x51);assert(!record_count_in_active()&&starts==before);button(0x0e);sample_record_ui_tick(1);assert(record_count_in_active()==RCI_SAMPLE&&starts==before);
 test_count_now+=1500;sample_record_ui_tick(1);assert(starts==before+1&&!record_count_in_active());wait_record(SAMPLE_RECORD_WAITING);audio(.2f);button(0x0e);save_take();assert(record_count_in_set(0)&&record_count_in_meter_set(0));
 puts("PASS Sample audio count-in: shared 3/4 meter, no backend/WAV before count end, Stop cancels, resume starts once and records audio");
 /* Regression: an Arrange/Seq MIDI preference must not hide Synth Audio. */
 synth_record_mode=0;sample_record_ui_tick(0);sample_record_ui_tick(1);sample_record_ui_paint(&painter);assert(synth_audio_labels);
 button(0x0c);choose_setting("Synth audio");button(0x6f);sample_record_ui_control(0x64,127,0);button(0x6f);button(0x0c);
 for(unsigned i=0;i<4;++i)sample_record_ui_control(0x64,127,0);
 button(0x6f);sample_record_ui_tick(1);assert(synth_record_mode==0&&sample_record_ui_synth_enabled());
 sample_record_ui_control(0x12,127,0);sample_record_ui_pad(13,1);button(0x0e);wait_record(SAMPLE_RECORD_WAITING);
 assert(started.row[0].enabled&&!started.row[1].enabled&&!started.row[2].enabled&&started.row[0].source==0);
 audio(.2f);button(0x0e);wait_record(SAMPLE_RECORD_READY);
 FILE*wav=fopen(sample_record_file(0),"rb");assert(wav);unsigned char pcm[44+64*6];assert(fread(pcm,1,sizeof pcm,wav)==sizeof pcm&&!memcmp(pcm,"RIFF",4)&&pcm[34]==24);fclose(wav);
 const unsigned char*frame=pcm+44+16*6;unsigned recorded=frame[0]|((unsigned)frame[1]<<8)|((unsigned)frame[2]<<16);assert(fabsf(recorded/8388607.f-.2f)<.00001f);save_take();
 puts("PASS Sample Synth Audio: source stays visible after MIDI preference, DATA enables Audio, real source-0 PCM in its own WAV with physical inputs disabled");
 puts("PASS Sample Start modes: entry has no selected pads or overwrite, manual selection and explicit Arm are supported, Auto waits for signal even with native Threshold Off, silence and subthreshold input remain WAITING after first selection and handoff, configured threshold survives handoff, Button captures silence, blinking red pad and default resets");return 0;
}
