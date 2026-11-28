#include "sample_record_ui.h"
#include "sample_record_native.h"
#include "rear_native.h"
#include "source_channel.h"
#include "source_input.h"
#include "step_native.h"
#include "pad_workflow_colour.h"
#include <stdatomic.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
extern int step_native_insert_pad_note_at(unsigned,int64_t,uintptr_t);
extern unsigned step_native_transport_playing(void);
extern int am_synth_keys_get(void) __attribute__((weak));
static _Atomic unsigned active,held[112];
static _Atomic uint64_t lights[16];
static struct sample_record_config config;
static struct mixer_project mix;
static unsigned initialized,settings,row,setting_row,confirm,replace_mask;
static unsigned last_busy;
static uint64_t project_generation;
static int ready,pending;
static char notice[96];
static unsigned rows(void){return mix.source_split?3:2;}
static unsigned source(unsigned i){return i==0?0:i==1?(mix.source_split?2:1):3;}
static int busy(void){return rear_native_busy();}
static void pad_name(char*s,unsigned pad){snprintf(s,8,"%c%02u",'A'+pad/16,pad%16+1);}
static const char*tap_name(unsigned tap){static const char*names[]={"Dry","Source FX","Track FX"};return names[tap<3?tap:1];}
static void hint(const char*s){snprintf(notice,sizeof notice,"%s",s);}
static struct sample_record_config plan(void){struct sample_record_config result=config;result.sequence=rear_native_current_sequence();for(unsigned i=0;i<3;++i){result.row[i].source=source(i);result.row[i].output=mix.source_output[source(i)];if(i>=rows())result.row[i].enabled=0;}return result;}
static void start(unsigned overwrite){
 if(!ready){hint("Mixer input is not ready");return;}if(pending){hint("Wait for mixer settings");return;}
 struct sample_record_config take=plan();unsigned pads[3];unsigned count=sample_record_groups(&take,pads);if(!count){hint(take.to_seq&&!take.sequence?"Choose a sequence for To Seq":"Enable at least one input");return;}
 if(!overwrite){unsigned used=0;for(unsigned g=0;g<count;++g)if(rear_native_bank_occupied(pads[g]/16)&(1u<<(pads[g]%16)))used|=1u<<g;if(used){replace_mask=used;confirm=1;return;}}
 confirm=0;if(sample_record_native_start(&take,overwrite)){notice[0]=0;last_busy=1;}else hint("Recorder unavailable; stop other recording");
}
void sample_record_ui_tick(int visible){
 unsigned previous=atomic_exchange(&active,visible!=0);
 if(previous&&!visible&&busy()&&sample_record_state()<=SAMPLE_RECORD_RUNNING)sample_record_native_cancel();
 if(last_busy&&!busy()&&rear_native_status()==3)hint(rear_native_message());
 last_busy=busy()!=0;
 unsigned pads[3],count,to_seq;int64_t tick;uintptr_t sequence;
 if(sample_record_native_result(pads,&count,&tick,&sequence,&to_seq)){
  if(to_seq){unsigned failed=0;if(sequence!=rear_native_current_sequence()||tick<0)failed=count;else for(unsigned g=0;g<count;++g)if(step_native_insert_pad_note_at(pads[g],tick,sequence)<=0)++failed;
   if(failed)hint("Pads saved; To Seq could not add all notes");else hint("Pads saved + added to sequence");
  }else hint("Recorded pads saved");
 }
 if(!visible)return;
 uint64_t generation=sample_record_mix_generation();if(generation!=project_generation){project_generation=generation;confirm=0;notice[0]=0;}
 if(!initialized){mixer_defaults(&mix);memset(&config,0,sizeof config);config.rate=44100;config.tap=SAMPLE_RECORD_SOURCE_FX;for(unsigned i=0;i<3;++i){config.row[i].enabled=1;config.row[i].pad=i;}initialized=1;}
 struct mixer_project snapshot;int wait=0;ready=sample_record_mix_snapshot(&snapshot,&wait);if(ready){mix=snapshot;pending=wait;}if(row>=rows())row=rows()-1;
 int bank=step_native_browser_bank(-1);if(bank<0||bank>7)bank=0;unsigned occupied=rear_native_bank_occupied((unsigned)bank);
 for(unsigned i=0;i<16;++i){unsigned target=(unsigned)bank*16+i;uint64_t colour=pad_target_colour(target,(occupied&(1u<<i))!=0,0,0,0);
  for(unsigned source_row=0;source_row<rows();++source_row)if(config.row[source_row].enabled&&config.row[source_row].pad==target)colour=pad_light(0x1fd8a0,.60f);
  if(config.row[row].pad==target)colour=pad_light(0x00c8ff,1.f);
  atomic_store(&lights[i],colour);
 }
}
int sample_record_ui_active(void){return atomic_load(&active)!=0;}
int sample_record_ui_pad_owns(void){return sample_record_ui_active()&&!(am_synth_keys_get&&am_synth_keys_get());}
unsigned sample_record_ui_to_seq(void){return config.to_seq;}
int sample_record_ui_owns(unsigned kind,unsigned code){
 if(kind==2&&code<112&&atomic_load(&held[code]))return 1;
 if(!sample_record_ui_active())return 0;
 if(kind==1)return (code>=0x10&&code<=0x12)||code==0x14||code==0x64;
 if(kind!=2)return 0;
 return (code>=0x0c&&code<=0x0e)||(code>=0x6b&&code<=0x6d)||code==0x6f||code==0x50||(code==0x51&&busy());
}
int sample_record_ui_button(unsigned code,int down){return sample_record_ui_button_at(code,down,0);}
int sample_record_ui_button_at(unsigned code,int down,unsigned shift){
 if(!sample_record_ui_owns(2,code))return 0;
 if(!down){atomic_store(&held[code],0);return 1;}
 if(atomic_exchange(&held[code],1))return 1;
 unsigned button=code>=0x6b&&code<=0x6d?code-0x6b:code>=0x0c&&code<=0x0e?code-0x0c:3;
 if(confirm){if(button==0)confirm=0;else if(button==2)start(replace_mask);return 1;}
 if(code==0x51||code==0x50||button==2){if(busy())rear_native_stop();else if(code!=0x51)start(0);return 1;}
 if(button==0){settings^=1;return 1;}
 if(button==1){if(!busy())config.to_seq^=1;return 1;}
 if(code==0x6f&&!busy()){
  if(!settings){if(shift){config.row[row].enabled^=1;notice[0]=0;}}
  else if(setting_row==0){unsigned choice=(source_input_choice(rear_native_source())+1)%3;if(!rear_native_source_set(source_input_id(choice)))hint("Stop recording to change input");}
  else if(setting_row==1)sample_record_mix_set(0,3,(float)!mix.source_split);
  else if(setting_row==2)config.tap=(config.tap+1)%3;
  else config.threshold=config.threshold>0?0:.01f;
 }
 return 1;
}
int sample_record_ui_control(unsigned cc,unsigned value,unsigned shift){
 if(!sample_record_ui_owns(1,cc))return 0;
 if(confirm)return 1;
 if(cc==0x64){int delta=value>64?(int)value-128:(int)value;if(delta){int current=(int)(settings?setting_row:row)+(delta>0?1:-1),last=settings?3:(int)rows()-1;unsigned next=(unsigned)(current<0?0:current>last?last:current);if(settings)setting_row=next;else row=next;}return 1;}
 if(settings){if(busy())return 1;if(cc==0x10){if(!rear_native_source_set(source_input_id(value*3/128)))hint("Input source unavailable");}
  else if(cc==0x11)config.threshold=value?powf(10.f,(-60.f+value*60.f/127.f)/20.f):0;
  else if(cc==0x12)config.tap=value*3/128;
 }else if(cc==0x10||cc==0x14){if(shift){if(!busy())sample_record_mix_set(source(row),2,(float)(value*9/128));}
  else{float db=value<=103?-60.f+value*60.f/103.f:(value-103)*.25f;sample_record_mix_set(source(row),0,db);}}
 else if(cc==0x11)sample_record_mix_set(source(row),1,value==64?0:((float)value-64)/(value<64?64:63));
 else if(cc==0x12&&!busy()){config.row[row].pad=value;notice[0]=0;}
 return 1;
}
int sample_record_ui_reset(unsigned column,unsigned shift){if(!sample_record_ui_active()||column>2)return 0;if(!settings){if(column==0&&(!shift||!busy()))sample_record_mix_set(source(row),shift?2:0,0);else if(column==1)sample_record_mix_set(source(row),1,0);}return 1;}
void sample_record_ui_pad(unsigned pad,int down){if(!down||pad>=16||!sample_record_ui_pad_owns()||busy()||confirm)return;int bank=step_native_browser_bank(-1);if(bank>=0&&bank<8){config.row[row].pad=(unsigned)bank*16+pad;notice[0]=0;}}
int sample_record_ui_light(unsigned pad,uint64_t*out){if(pad>=16||!out||!sample_record_ui_pad_owns())return 0;*out=atomic_load(&lights[pad]);return 1;}
#define WHITE 0xffffffffu
#define GREY 0xff9ba5b0u
#define AMBER 0xffffc247u
#define RED 0xffff4040u
static void text(const struct resample_painter*p,const char*s,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre){p->text(p->user,s,x,y,w,h,size,colour,centre);}
static void rect(const struct resample_painter*p,int x,int y,int w,int h,uint32_t colour){if(w>0&&h>0)p->rect(p->user,x,y,w,h,colour);}
static void knob(const struct resample_painter*p,unsigned i,const char*label,const char*value){int x=(int)i*106,w=i==2?108:106;rect(p,x+2,198,w-4,40,0xff202020u);text(p,label,x+4,200,w-8,12,11,GREY,1);text(p,value,x+4,214,w-8,20,16,WHITE,1);}
void sample_record_ui_paint(const struct resample_painter*p){
 if(!p||!p->rect||!p->text)return;
 rect(p,0,0,320,240,0xff000000u);
 if(confirm){text(p,"Cancel",0,4,106,25,14,WHITE,1);text(p,"Replace",213,4,107,25,14,RED,1);rect(p,8,57,304,122,0xff242424u);text(p,"Replace occupied pads?",18,70,284,26,18,WHITE,1);
  struct sample_record_config take=plan();unsigned pads[3],count=sample_record_groups(&take,pads);char names[48]="";for(unsigned g=0;g<count;++g)if(replace_mask&(1u<<g)){char name[8];pad_name(name,pads[g]);if(*names)strcat(names,"  ");strcat(names,name);}text(p,names,18,109,284,26,17,AMBER,1);text(p,"All files start and stop together",18,144,284,20,11,GREY,1);return;
 }
 unsigned state=sample_record_state();char value[64];
 text(p,settings?"Sources":"Settings",0,3,106,25,14,WHITE,1);text(p,"To Seq",106,3,106,25,14,config.to_seq?AMBER:GREY,1);text(p,busy()?"Stop":"Start",212,3,108,25,14,busy()?RED:WHITE,1);rect(p,0,31,320,1,0xff36424du);
 text(p,"Sample Record",10,35,177,22,17,WHITE,0);snprintf(value,sizeof value,"%s %.1fs",state==SAMPLE_RECORD_RUNNING?"REC":"",(double)sample_record_frames()/44100);text(p,value,190,35,120,22,13,state==SAMPLE_RECORD_RUNNING?RED:GREY,1);
 if(settings){const char*labels[]={"Input (L+R)","Input mode","Record tap","Threshold"};for(unsigned i=0;i<4;++i){int y=61+(int)i*26;rect(p,8,y,304,24,i==setting_row?0xff283440u:0xff141b21u);text(p,labels[i],15,y+2,140,20,13,WHITE,0);
   if(i==0)snprintf(value,sizeof value,"%s",source_input_name(rear_native_source()));else if(i==1)snprintf(value,sizeof value,mix.source_split?"L+R Split":"Stereo");else if(i==2)snprintf(value,sizeof value,"%s",tap_name(config.tap));else if(config.threshold>0)snprintf(value,sizeof value,"%.0f dB",20*log10f(config.threshold));else snprintf(value,sizeof value,"Off");text(p,value,158,y+2,145,20,13,WHITE,1);
  }
  knob(p,0,"Input",source_input_name(rear_native_source()));if(config.threshold>0)snprintf(value,sizeof value,"%.0f dB",20*log10f(config.threshold));else snprintf(value,sizeof value,"Off");knob(p,1,"Threshold",value);knob(p,2,"Record tap",tap_name(config.tap));
 }else{
  for(unsigned i=0;i<rows();++i){unsigned id=source(i);int y=61+(int)i*36;rect(p,8,y,304,33,i==row?0xff283440u:0xff141b21u);
   rect(p,13,y+5,6,6,config.row[i].enabled?0xff1fd8a0u:0xff555555u);if(!i)snprintf(value,sizeof value,"Synth");else snprintf(value,sizeof value,"%s %s",source_input_name(rear_native_source()),mix.source_split?(i==1?"L":"R"):"ST");text(p,value,23,y+1,79,18,12,WHITE,0);
   unsigned output=mix.source_output[id];if(output)snprintf(value,sizeof value,"%c",'A'+output-1);else snprintf(value,sizeof value,"M");text(p,value,102,y+1,21,18,12,AMBER,1);text(p,">",124,y+1,12,18,12,GREY,1);pad_name(value,config.row[i].pad);text(p,value,138,y+1,45,18,12,WHITE,1);
   float db=mix.source[id].mix.level_db,pan=mix.source[id].mix.pan;if(isfinite(db))snprintf(value,sizeof value,"%+.1f",db);else snprintf(value,sizeof value,"Off");text(p,value,187,y+1,64,18,12,WHITE,1);if(fabsf(pan)<.005f)snprintf(value,sizeof value,"C");else snprintf(value,sizeof value,"%c%.0f",pan<0?'L':'R',fabsf(pan)*100);text(p,value,254,y+1,48,18,12,GREY,1);
   float peaks[2];source_channel_peaks(id,peaks);for(unsigned ch=0;ch<2;++ch){float dbfs=peaks[ch]>0?20*log10f(peaks[ch]):-60;int width=(int)lroundf(fmaxf(0,fminf(1,(dbfs+60)/60))*286);rect(p,14,y+22+(int)ch*4,286,3,0xff343434u);rect(p,14,y+22+(int)ch*4,width,3,dbfs>=0?RED:0xff1fd8a0u);}
  }
  unsigned id=source(row);float db=mix.source[id].mix.level_db,pan=mix.source[id].mix.pan;if(isfinite(db))snprintf(value,sizeof value,"%+.1f dB",db);else snprintf(value,sizeof value,"Off");knob(p,0,"Level / Out",value);if(fabsf(pan)<.005f)snprintf(value,sizeof value,"Centre");else snprintf(value,sizeof value,"%c%.0f",pan<0?'L':'R',fabsf(pan)*100);knob(p,1,"Pan / Balance",value);pad_name(value,config.row[row].pad);knob(p,2,"Pad",value);
 }
 char summary[96];struct sample_record_config take=plan();take.to_seq=0;unsigned pads[3],groups=sample_record_groups(&take,pads),inputs=0;for(unsigned i=0;i<rows();++i)inputs+=take.row[i].enabled!=0;
 snprintf(summary,sizeof summary,"%u inputs > %u pads  Shift+DATA: On/Off",inputs,groups);
 const char*status=notice;if(!*status)status=!ready?"Mixer input is not ready":pending?"Applying mixer settings":state==SAMPLE_RECORD_WAITING?(config.to_seq&&!(step_native_transport_playing())?"Waiting for Play":"Waiting for signal"):state==SAMPLE_RECORD_FINISHING?"Saving WAV files":summary;
 text(p,status,10,174,300,19,11,GREY,0);
}
