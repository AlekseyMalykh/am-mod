#define MIXER_LIVE_PROOF_MAIN previous_source_native_main
#include "check_mixer_live_native.c"
#include "src/source_channel.h"
#include "src/sample_record.h"
static unsigned own_capture_mode;static uint64_t own_capture_frame;
int64_t step_native_clock_ticks(uint64_t*serial,unsigned*running){assert(!own_capture_mode);if(serial)*serial=0;if(running)*running=0;return -1;}
int am_arrange_playback_capture_clock(unsigned frames,unsigned rate,struct am_arrange_capture_span*out){
 if(!own_capture_mode)return 0;
 assert(frames==N&&rate==48000);memset(out,0,sizeof *out);out->rate=rate;
 if(own_capture_mode==2)return 1;
 static const struct am_arrange_tempo_segment tempo={0,0,120,0};
 out->epoch=11;out->frame=own_capture_frame;own_capture_frame+=frames;out->frames=frames;out->from=960;out->to=1920;
 out->begin_seconds=.5L;out->end_seconds=1;out->tempo=(struct am_arrange_tempo_prepared){&tempo,1};return 1;
}
static void wait_record(unsigned state){for(unsigned i=0;i<2000;++i){if(sample_record_state()==state)return;usleep(1000);}fprintf(stderr,"record state=%u expected=%u error=%s\n",sample_record_state(),state,sample_record_error());assert(0);}
static float wav_sample(const char*path,unsigned frame,unsigned channel){FILE*f=fopen(path,"rb");assert(f);assert(!fseek(f,44+(long)(frame*2+channel)*3,SEEK_SET));unsigned char b[3];assert(fread(b,1,3,f)==3);fclose(f);unsigned bits=b[0]|(unsigned)b[1]<<8|(unsigned)b[2]<<16;int value=bits&0x800000?(int)bits-0x1000000:(int)bits;return value/8388607.f;}
static unsigned silent_input_calls;
static int allow_input_guard(void*p){(void)p;return 1;}
static void release_input_guard(void*p){(void)p;}
static void render_silent_input(void*owner,void*position,void*buffer){
 (void)owner;(void)position;assert(F(buffer,0x128,unsigned char)&1);float**pcm=F(buffer,0x10,float**);for(unsigned ch=0;ch<2;++ch)for(unsigned n=0;n<N;++n)assert(pcm[ch][n]==0);++silent_input_calls;run_live();
}
int main(int argc,char**argv){
 assert(argc==3);setbuf(stdout,NULL);struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};sigaction(SIGSEGV,&sa,NULL);sigaction(SIGILL,&sa,NULL);sigaction(SIGABRT,&sa,NULL);
 load(argv[1]);phase="record through native live engine";assert(mixer_live_native_install(base));ops=mixer_live_native_ops()->route;collection_checks();
 service(0x220a4a0,reset_engine);service(0x2226d10,events);service(0x18c6990,render_list);service(0x221ee10,voice_chunk);service(0x2760ae0,native_source);assert(pad_eq_native_install(base));use_voice_pcm=1;live_fixture();pad_eq_native_program(program);
 struct mixer_project p;mixer_defaults(&p);p.source_split=1;p.output[0]=1;p.output[1]=2;p.source_output[0]=p.source_output[2]=1;p.source_output[3]=2;p.source[2].mix.pan=-1;p.source[3].mix.pan=1;
 p.source[0].mix.level_db=-6.0206f;p.source[0].mix.mute=1;p.source_monitor[0]=0;p.source[0].fx.count=1;p.source[0].fx.stage[0].kind=FX_STAGE_EQ;p.source[0].fx.stage[0].eq.output_db=6.0206;p.track[0].mix.level_db=-6.0206f;
 enum mixer_bus_result error;struct mixer_live*s=mixer_live_prepare(&p,0,48000,N,11,engine_owner,program,mixer_live_native_ops(),NULL,&error);assert(s&&mixer_live_native_attach(s));live_fixture();run_live();
 float synth[2][N],rear[2][N];for(unsigned n=0;n<N;++n){synth[0][n]=.04f;synth[1][n]=.08f;rear[0][n]=.12f;rear[1][n]=-.1f;}
 struct sample_record_config cfg={.row={{1,0,1,0},{1,2,1,0},{1,3,2,1}},.rate=48000,.limit=64};
 for(unsigned tap=0;tap<=2;++tap){cfg.tap=tap;assert(sample_record_begin(argv[2],&cfg));wait_record(SAMPLE_RECORD_WAITING);
  assert(source_monitor_begin(N));source_monitor_accumulate(0,synth[0],synth[1],N,48000);source_monitor_accumulate(1,rear[0],rear[1],N,48000);live_fixture();run_live();assert(source_monitor_end());wait_record(SAMPLE_RECORD_READY);
  assert(sample_record_frames()==64);if(tap!=SAMPLE_RECORD_TRACK_FX){float expected=tap==SAMPLE_RECORD_DRY?.14f:.16f;assert(fabsf(wav_sample(sample_record_file(0),63,0)-expected)<2e-6f);assert(fabsf(wav_sample(sample_record_file(0),63,1)-(tap==SAMPLE_RECORD_DRY?.04f:.08f))<2e-6f);assert(fabsf(wav_sample(sample_record_file(1),63,1)+.1f)<2e-6f);}
  else{for(unsigned g=0;g<2;++g){struct mixer_pcm_view v;assert(mixer_live_bus_view(s,g,&v));for(unsigned ch=0;ch<2;++ch)assert(fabsf(wav_sample(sample_record_file(g),63,ch)-v.channel[ch][63])<2e-6f);}}
  sample_record_release(0);
 }
 /* Three independently armed rows, three distinct files. Mic Off gates only
  * the live external monitor; the selected record sources remain intact. */
 live_fixture();run_live();float track_baseline[2][2];for(unsigned g=0;g<2;++g){struct mixer_pcm_view v;assert(mixer_live_bus_view(s,g,&v));for(unsigned ch=0;ch<2;++ch)track_baseline[g][ch]=v.channel[ch][N-1];}
 cfg.tap=SAMPLE_RECORD_SOURCE_FX;cfg.row[0].pad=10;cfg.row[1].pad=11;cfg.row[2].pad=12;
 assert(sample_record_begin(argv[2],&cfg));wait_record(SAMPLE_RECORD_WAITING);assert(source_monitor_begin(N));source_monitor_external_monitor(0);source_monitor_accumulate(0,synth[0],synth[1],N,48000);source_monitor_accumulate(1,rear[0],rear[1],N,48000);live_fixture();run_live();assert(source_monitor_end());wait_record(SAMPLE_RECORD_READY);
 assert(strcmp(sample_record_file(0),sample_record_file(1))&&strcmp(sample_record_file(1),sample_record_file(2)));
 assert(fabsf(wav_sample(sample_record_file(0),63,0)-.04f)<2e-6f&&fabsf(wav_sample(sample_record_file(0),63,1)-.08f)<2e-6f);
 assert(fabsf(wav_sample(sample_record_file(1),63,0)-.12f)<2e-6f&&fabsf(wav_sample(sample_record_file(1),63,1))<2e-6f);
 assert(fabsf(wav_sample(sample_record_file(2),63,0))<2e-6f&&fabsf(wav_sample(sample_record_file(2),63,1)+.1f)<2e-6f);
 for(unsigned g=0;g<2;++g){struct mixer_pcm_view v;assert(mixer_live_bus_view(s,g,&v));for(unsigned ch=0;ch<2;++ch)assert(fabsf(v.channel[ch][N-1]-track_baseline[g][ch])<2e-6f);}
 sample_record_release(0);
 /* Exercise the production Mixer commit branch with the native clock forbidden,
  * first during silent pre-roll, then while an Arrange source take runs. */
 cfg.to_seq=cfg.to_arrange=1;own_capture_mode=2;own_capture_frame=0;
 assert(sample_record_begin(argv[2],&cfg));wait_record(SAMPLE_RECORD_WAITING);
 assert(source_monitor_begin(N));source_monitor_accumulate(0,synth[0],synth[1],N,48000);source_monitor_accumulate(1,rear[0],rear[1],N,48000);live_fixture();run_live();assert(source_monitor_end());
 assert(!sample_record_frames()&&sample_record_state()==SAMPLE_RECORD_WAITING);
 own_capture_mode=1;assert(source_monitor_begin(N));source_monitor_accumulate(0,synth[0],synth[1],N,48000);source_monitor_accumulate(1,rear[0],rear[1],N,48000);live_fixture();run_live();assert(source_monitor_end());wait_record(SAMPLE_RECORD_READY);
 assert(sample_record_frames()==64&&sample_record_start_tick()==0&&sample_record_end_tick()==3);sample_record_release(0);own_capture_mode=0;
 puts("PASS production Mixer own-clock capture: owned pre-roll stays silent, Arrange PCM source files use supplied frame span, native clock fallback forbidden");
 /* The real native processor adapter must still invoke the live engine for
  * a silent ADC buffer. Only its lock/service shell is a fixture. */
 service(0xf40e60,allow_input_guard);service(0xf40e90,release_input_guard);
 unsigned char adapter[0x70]={0},input_buffer[0x130]={0};void*input_vtable[4]={NULL,NULL,NULL,render_silent_input};void*input_client[2]={input_vtable,NULL};float zero_input[2][N]={{0}},*zero_channels[2]={zero_input[0],zero_input[1]};
 F(adapter,8,void*)=input_client;F(adapter,0x10,unsigned)=0;F(input_buffer,0,int)=2;F(input_buffer,4,int)=N;F(input_buffer,0x10,float**)=zero_channels;F(input_buffer,0x128,unsigned char)=1;
 assert(source_monitor_begin(N));source_monitor_accumulate(0,synth[0],synth[1],N,48000);source_monitor_accumulate(1,rear[0],rear[1],N,48000);live_fixture();
 ((void(*)(void*,void*,void*))(base+0x18d7060))(adapter,NULL,input_buffer);assert(source_monitor_end()&&silent_input_calls==1);
 {struct mixer_pcm_view v;assert(mixer_live_bus_view(s,0,&v)&&fabsf(v.channel[0][N-1]-track_baseline[0][0]-.06f)<2e-6f);}
 puts("PASS actual native processor adapter renders retained mixer sources with a silent ADC input");
 assert(mixer_live_native_attach(NULL));assert(mixer_live_native_take_retired()==s);mixer_live_destroy(s);release_collections();
 puts("PASS installed native live engine -> synchronized WAV: Dry vs Source EQ/fader independent of Monitor/Mute, split pan, shared-pad mix, complete Track FX tap deduplicated per pad, no render allocation");return 0;
}
