#define MPC_PATTERN_TOOLS_TRIAL 1
#define MPC_MULTI_INPUT_STAGE4 1
#define SONG_UI_PROOF_MAIN sequential_main
#include "check_song_ui.c"
#include "src/mixer_model.h"
static unsigned tr=2,busy_record,occupied,complete_record;static int64_t tick_record;
static const char*take_directory;static struct sample_record_config captured;static struct sample_record_take_info finished;
static struct mixer_project record_mix;
unsigned step_native_transport_state(void){return tr;}
unsigned step_native_transport_playing(void){return tr==3;}
int64_t step_native_clock_ticks(uint64_t*s,unsigned*r){if(s)*s=1;if(r)*r=tr==3;return tick_record;}
void step_native_set_render_from(int64_t from){(void)from;}
void step_native_set_render_range(int64_t from,int64_t to){assert(from>=0&&to==0);}
static unsigned play_injections,render_calls,prepare_pending,missing_record_audio;
unsigned arrange_audio_cache_missing(void){return missing_record_audio;}
void phone_native_inject_button(unsigned code,unsigned down){if(down&&code==0x52){++play_injections;tr=3;}if(down&&code==0x51)tr=2;}
extern int am_arrange_render(const char*,const int*,int,struct step_event*,unsigned,unsigned*,int64_t*);
int step_native_render_arrangement_slot(void*q,int slot,int confirm,char*msg,unsigned size){assert(q==sequencer_obj&&slot==127&&confirm);if(prepare_pending){snprintf(msg,size,"Preparing fixture ranges");return -3;}int map[128];for(int i=0;i<128;++i)map[i]=i;struct step_event out[32];unsigned count;int64_t length;assert(am_arrange_render("program",map,0,out,32,&count,&length)==1);++render_calls;snprintf(msg,size,"fixture native write");return (int)count;}
int sample_record_mix_snapshot(struct mixer_project*p,int*wait){*p=record_mix;*wait=0;return 1;}
uint64_t sample_record_mix_generation(void){return pt_epoch();}
int sample_record_mix_set(unsigned i,unsigned f,float v){if(f==3)record_mix.source_split=(unsigned)v;else if(f==0)record_mix.source[i].mix.level_db=v;else if(f==1)record_mix.source[i].mix.pan=v;else record_mix.source_output[i]=(unsigned char)v;return 1;}
int rear_native_source(void){return 1;}int rear_native_source_set(int x){return x>=0;}
int rear_native_busy(void){return busy_record!=0;}unsigned rear_native_status(void){return 0;}const char*rear_native_message(void){return "fixture";}
unsigned rear_native_bank_occupied(unsigned bank){return bank?0:occupied;}
uintptr_t rear_native_current_sequence(void){return 0;}
int step_native_browser_bank(int bank){(void)bank;return 0;}
void rear_native_stop(void){sample_record_stop();}
void sample_record_native_cancel(void){sample_record_cancel();busy_record=0;}
int sample_record_native_start(const struct sample_record_config*c,unsigned mask){assert(!mask&&c->to_arrange&&c->to_seq&&!c->sequence);captured=*c;busy_record=sample_record_begin(take_directory,c);return busy_record;}
int sample_record_native_result(unsigned pads[3],unsigned*count,int64_t*tick,uintptr_t*seq,unsigned*to_seq){
 if(!complete_record)return 0;
 complete_record=0;*count=sample_record_groups(&captured,pads);finished.count=*count;finished.start=sample_record_start_tick();finished.end=sample_record_end_tick();finished.frames=sample_record_frames();finished.rate=captured.rate;finished.tap=captured.tap;
 for(unsigned g=0;g<*count;++g){finished.pads[g]=pads[g];for(unsigned i=0;i<3;++i)if(captured.row[i].enabled&&captured.row[i].pad==pads[g])finished.sources[g]|=1u<<captured.row[i].source;snprintf(finished.assets[g],128,"RecordInputs-ui/Take-%u.wav",g);occupied|=1u<<pads[g];}
 *tick=finished.start;*seq=0;*to_seq=0;sample_record_release(0);busy_record=0;return 1;
}
int sample_record_native_take_info(struct sample_record_take_info*out){*out=finished;return 1;}
int step_native_insert_pad_note_at(unsigned pad,int64_t tick,uintptr_t seq){(void)pad;(void)tick;(void)seq;assert(0);return 0;}
void source_channel_peaks(unsigned id,float out[2]){assert(id<4);out[0]=.1f;out[1]=.2f;}
uint32_t music_led_correct(uint32_t x){return x;}int music_pad_colour(unsigned x){(void)x;return 0;}
static FILE*preview_trace;static uint32_t preview_ink;static float preview_font;static unsigned preview_meters,preview_clips;
static void preview_colour(void*g,uint32_t ink){(void)g;preview_ink=ink;}
static void preview_rect(void*g,int x,int y,int w,int h){(void)g;assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=240);if(h==1&&w&&preview_ink==0xff1fd8a0u)++preview_meters;if(preview_ink==0xff542626u)++preview_clips;if(preview_trace&&w&&h)fprintf(preview_trace,"R %d %d %d %d %08x\n",x,y,w,h,preview_ink);}
static void preview_make_font(uint64_t*f,int face,float size){(void)face;*f=0;preview_font=size;}
static void preview_label(void*g,const uint64_t*s,int x,int y,int w,int h,int align,int lines,float scale){(void)g;(void)s;(void)lines;(void)scale;assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=240);if(preview_trace)fprintf(preview_trace,"T %d %d %d %d %u %08x %d %s\n",x,y,w,h,(unsigned)preview_font,preview_ink,align==0x24,drawn);}
static void press_record(unsigned code,int shifted){unsigned char e[16]={0};e[8]=(unsigned char)code;e[9]=1;assert(song_ui_owns(PHONE_BUTTON,code,shifted,1));assert(song_ui_button(e,shifted));e[9]=0;assert(song_ui_button(e,shifted));assert(!song_ui_owns(PHONE_BUTTON,code,0,0));}
static void record_insert(void**ctx,void*song,long step,int seq,int rep){FIELD(controller_obj,0x292,unsigned char)=1;FIELD(controller_obj,0x294,int)=(int)step;op_insert(ctx,song,step,seq,rep);}
static void wait_state(unsigned state){for(unsigned i=0;i<2000;++i){if(sample_record_state()==state)return;usleep(1000);}assert(0);}
int main(int argc,char**argv){assert(argc==3);take_directory=argv[2];assert(!sequential_main(2,argv));screen=screen_obj;atomic_store(&shown,1);pt_init(elf_image);pt_reset();stub(0x19a2d20,record_insert);mixer_defaults(&record_mix);pt_expect_epoch(pt_epoch());uint64_t backing;assert(pt_arr_new_pattern(0,0,0,7680,&backing));arrange_open();arrange_span=7680;arrange_cursor=2880;
 sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);assert(sample_record_ui_owns(2,B3));
 sample_record_ui_arrange_visible(0);assert(!sample_record_ui_owns(2,B3)&&!sample_record_ui_owns(1,0x10)&&!sample_record_ui_pad_owns()&&!sample_record_ui_reset(0,0));
 sample_record_ui_arrange_visible(1);assert(sample_record_ui_owns(2,B3));sample_record_ui_arrange(0,0,0);sample_record_ui_tick(0);
 press_record(0x50,0);assert(sample_record_ui_arranging()&&sample_record_ui_active()&&!song_ui_arrange_lane());
 assert(sample_record_ui_armed());press_record(0x52,1);assert(busy_record&&arrange_record_take&&arrange_play_state==1&&!play_injections);wait_state(SAMPLE_RECORD_WAITING);arrange_play_ready_at=0;arrange_play_tick();assert(tr==3&&play_injections&&render_calls==1);
 float l[1024],r[1024];for(unsigned i=0;i<1024;++i){l[i]=.1f;r[i]=.2f;}
 for(unsigned b=0;b<30;++b){assert(sample_record_audio_begin(1024,44100));sample_record_audio_source(1,SAMPLE_RECORD_SOURCE_FX,l,r,1,1);sample_record_audio_timing(120,(double)b*1024*2/44100);sample_record_audio_commit(1,1,0);}
 press_record(B3,0);assert(sample_record_ui_minimized()&&sample_record_state()==SAMPLE_RECORD_RUNNING);struct sample_record_arrange_preview preview;sample_record_ui_preview(&preview);assert(preview.count==1&&preview.frames==30720&&preview.start==0&&preview.end==1337&&preview.group[0].sources==2&&fabsf(preview.group[0].peak[0]-.1f)<.00001f);uint64_t unchanged=pt_serial();arrange_tick();assert(song_ui_pattern_pads());song_ui_pattern_pad(5,0,song_ui_ticket());assert(pt_serial()==unchanged);char preview_path[4096];snprintf(preview_path,sizeof preview_path,"%s/minimized.trace",argv[2]);preview_trace=fopen(preview_path,"w");assert(preview_trace);stub(0x102d5e0,preview_colour);stub(0x102e000,preview_rect);stub(0x1082810,preview_make_font);stub(0x10817b0,preview_label);paint(screen_obj,(void*)0x10);fclose(preview_trace);preview_trace=NULL;assert(preview_meters==2&&preview_clips==1);assert(sample_record_state()==SAMPLE_RECORD_RUNNING);
 press_record(B2,0);assert(!arrange_follow);press_record(B3,0);assert(!sample_record_ui_minimized()&&sample_record_state()==SAMPLE_RECORD_RUNNING);press_record(B1,1);assert(sample_record_ui_minimized());press_record(0x51,0);wait_state(SAMPLE_RECORD_READY);complete_record=1;arrange_tick();struct pt_arrangement a;assert(pt_arr_info(&a)&&a.clips==2&&a.tracks==2);struct pt_arr_clip c;assert(pt_arr_clip_by_id(arrange_selected,&c)&&c.audio&&c.start==2880&&c.length==1337);assert(!arrange_record_take&&arrange_play_state==2&&tr==3);tr=2;arrange_play_tick();assert(!arrange_play_state);
 press_record(B1,0);assert(!sample_record_ui_arranging()&&!sample_record_ui_active());
 arrange_selected=c.id;arrange_row=1;arrange_cursor=c.start;arrange_edit_pattern();assert(arrange_editing&&arrange_draft.audio);arrange_control(0x11,64,0);assert(arrange_draft.offset>0);press_record(B3,0);assert(!arrange_editing&&pt_arr_clip_by_id(c.id,&c)&&c.offset>0&&c.length<c.audio_ticks);assert(pt_history(-1));
 prepare_pending=1;arrange_play_start(0);assert(arrange_play_state==4&&atomic_load(&arrange_audio_preparing));press_record(0x51,0);assert(!arrange_play_state&&!atomic_load(&arrange_audio_preparing));
 arrange_play_start(0);assert(arrange_play_state==4);prepare_pending=0;arrange_play_tick();assert(arrange_play_state==1&&atomic_load(&arrange_audio_preparing));press_record(0x51,0);assert(!arrange_play_state&&!atomic_load(&arrange_audio_preparing));
 prepare_pending=1;assert(!arrange_export_begin()&&arrange_play_state==4&&arrange_prepare_export);unsigned before_export=render_calls;prepare_pending=0;arrange_play_tick();assert(arrange_export_pending&&!arrange_play_state&&render_calls==before_export+1);arrange_song_restore();arrange_export_pending=0;
 atomic_store(&export_menu_active,0);arrange_open();missing_record_audio=1;assert(!arrange_export_begin()&&!arrange_export_pending&&!arrange_play_state&&arrange_saved_count==-1);unsigned old_pad=finished.pads[0];occupied&=~(1u<<old_pad);arrange_cursor=5760;arrange_row=1;arrange_play_forward_until=0;press_record(0x50,0);assert(sample_record_ui_armed());press_record(0x52,1);assert(busy_record);for(unsigned i=0;i<3;++i)if(captured.row[i].enabled)assert(captured.row[i].pad!=old_pad);sample_record_native_cancel();for(unsigned i=0;i<2000&&sample_record_state()!=SAMPLE_RECORD_ERROR;++i)usleep(1000);sample_record_release(0);arrange_play_stop(0);arrange_record_take=0;
 assert(step_count>0);puts("PASS Arrange Record production Song/UI -> real WAV -> audio clip: minimize/expand preserves capture, real group meters/growing clip over existing structure, no Store writes while recording, Follow/Stop ownership; Record opens same window, Seq Rec arms, Shift+Play prepares Seq128, recording waits for ready, PPQ plus cursor placement, frame-derived tick length, Stop ends take while playback continues; transport Stop restores Song, Shift+B1 closes; native model/transport/assignment boundary fixtures");return 0;
}
