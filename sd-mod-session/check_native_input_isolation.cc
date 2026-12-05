/* Production callback, retained source mixer and real WAV writer. The stock
 * monitor deliberately remains ON in this fixture: safety must not depend
 * on the UI/native monitor property observer delivering an update. */
#include "src/rear_native.cc"
#include "src/source_mixer.h"
#include <cassert>
#include <vector>
#include <chrono>
#include <thread>
static unsigned mod=1,mode=1,mic_muted=1,calls;
static bool throw_render;
static unsigned arrange_prepared;
extern "C" int song_ui_arrange_audio_monitoring(void){return arrange_prepared!=0;}
static float adc[4][512];
static source_mixer*rack;
static mixer_buses*destination;
static Session fixture_session;
extern "C" unsigned music_fx_mode_active(void){return mod;}
extern "C" unsigned input_fx_mode(void){return mode;}
extern "C" int input_fx_audio(void*,unsigned){return 1;}
extern "C" int am_synth_mic_muted(void){return (int)mic_muted;}
extern "C" void am_synth_render_add(float*l,float*r,unsigned frames){for(unsigned n=0;n<frames;++n){l[n]+=.125f;r[n]+=.25f;}}
extern "C" unsigned rear_setting(unsigned,unsigned field){return field==REAR_ENABLED?1:0;}
extern "C" unsigned rear_record_state(void){return REAR_IDLE;}
extern "C" void rear_audio_process_prepared(const float*,const float*,float*,float*,unsigned,unsigned,int,int){}
extern "C" void rear_mix_prepare(const float*,const float*,float*,float*,unsigned,unsigned){}
static void wait_state(unsigned state){for(unsigned n=0;n<2000;++n){if(sample_record_state()==state)return;std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(false);}
static float wav(const char*path,unsigned frame,unsigned ch){FILE*f=fopen(path,"rb");assert(f&&!fseek(f,44+(long)(frame*2+ch)*3,SEEK_SET));unsigned char b[3];assert(fread(b,1,3,f)==3);fclose(f);unsigned v=b[0]|(unsigned)b[1]<<8|(unsigned)b[2]<<16;return (v&0x800000?(int)v-0x1000000:(int)v)/8388607.f;}
static void*stock_monitor(void*,void*,void*buffer){
 ++calls;int channels=FIELD(buffer,0,int);unsigned frames=(unsigned)FIELD(buffer,4,int);auto**p=FIELD(buffer,0x10,float**);
 assert(FIELD(buffer,0x128,unsigned char)&1);if(mode==1)assert(FIELD(buffer,0x128,unsigned char)&0x80);
 float dry[2][512]{};
 for(int ch=0;ch<channels;++ch)for(unsigned n=0;n<frames;++n){dry[ch%2][n]+=p[ch][n];assert(p[ch][n]==0);}
 if(throw_render)throw 1;
 const float*l,*r;assert(source_monitor_input(0,frames,&l,&r)&&l[0]==.125f&&r[0]==.25f);
 assert(source_monitor_input(1,frames,&l,&r));unsigned first=fixture_session.source.load()>=5?2:0;assert(l[0]==.25f*(first+1));assert(r[0]==(channels>(int)first+1?-.25f*(first+2):0));
 assert(mixer_buses_begin(destination,frames)==MIXER_BUS_OK&&source_mixer_render(rack,destination,frames,1)&&mixer_buses_finish(destination,nullptr,0)==MIXER_BUS_OK);
 sample_record_audio_commit(1,0,-1);assert(source_monitor_complete(frames));mixer_pcm_view v;assert(mixer_buses_view(destination,9,&v));
 /* A stuck native monitor would add every ADC pair here. */
 for(unsigned ch=0;ch<2&&ch<(unsigned)channels;++ch)for(unsigned n=0;n<frames;++n)p[ch][n]=v.channel[ch][n]+dry[ch][n];
 FIELD(buffer,0x128,unsigned char)&=(unsigned char)~1u;return buffer;
}
static void*dry_only(void*,void*,void*buffer){auto**p=FIELD(buffer,0x10,float**);for(int ch=0;ch<FIELD(buffer,0,int);++ch)for(int n=0;n<FIELD(buffer,4,int);++n)assert(p[ch][n]==0);return buffer;}
static void*legacy(void*,void*,void*buffer){auto**p=FIELD(buffer,0x10,float**);assert(p[0][0]==.25f);return buffer;}
static void fill(void*buffer,unsigned channels){for(unsigned ch=0;ch<4;++ch)for(unsigned n=0;n<512;++n)adc[ch][n]=(ch%2?-1:1)*.25f*(ch+1);FIELD(buffer,0,int)=(int)channels;FIELD(buffer,4,int)=512;FIELD(buffer,0x128,unsigned char)=0x80;}
int main(int argc,char**argv){
 assert(argc==2);session.store(&fixture_session);alignas(16) unsigned char buffer[0x130]{};float*pcm[4]={adc[0],adc[1],adc[2],adc[3]};FIELD(buffer,0x10,float**)=pcm;
 for(int source:{0,1,5})for(unsigned selected_mode:{1u,2u})for(unsigned monitor:{0u,1u}){
  mode=selected_mode;mic_muted=1;fixture_session.source.store(source);input_active.store(source==1);unsigned channels=source==5?4:2;fill(buffer,channels);
  mixer_project project;mixer_defaults(&project);project.source_monitor[1]=(unsigned char)monitor;enum mixer_bus_result error;rack=source_mixer_prepare(&project,44100,512,nullptr,&error);destination=mixer_buses_prepare(&project,0,44100,512,nullptr,&error);assert(rack&&destination);
  sample_record_config c{};c.rate=44100;c.tap=SAMPLE_RECORD_SOURCE_FX;c.limit=128;c.row[0]={1,0,0,0};c.row[1]={1,1,0,1};c.row[2]={0,3,0,2};assert(sample_record_begin(argv[1],&c));wait_state(SAMPLE_RECORD_WAITING);
  assert(rear_native_process(nullptr,nullptr,buffer,stock_monitor)==buffer);wait_state(SAMPLE_RECORD_READY);
  float expected=.125f+((source!=0&&monitor)?.25f*(source==5?3:1):0);assert(std::fabs(pcm[0][511]-expected)<1e-6f);assert(std::fabs(wav(sample_record_file(0),127,0)-.125f)<2e-7f);assert(std::fabs(wav(sample_record_file(1),127,0)-.25f*(source==5?3:1))<2e-7f);sample_record_release(0);
  if(source==0&&monitor){mic_muted=0;fill(buffer,channels);rear_native_process(nullptr,nullptr,buffer,stock_monitor);assert(std::fabs(pcm[0][511]-.375f)<1e-6f);
   for(unsigned mode=0;mode<3;++mode)for(unsigned prepared=0;prepared<2;++prepared){
    arrange_prepared=prepared;external_monitor_audible.store(external_monitor_allowed((int)mode,0));
    fill(buffer,channels);rear_native_process(nullptr,nullptr,buffer,stock_monitor);
    float expected=(mode==2||(mode==1&&prepared))?.375f:.125f;assert(std::fabs(pcm[0][511]-expected)<1e-6f);
   }
   arrange_prepared=0;
   external_monitor_audible.store(0);fill(buffer,channels);rear_native_process(nullptr,nullptr,buffer,stock_monitor);assert(std::fabs(pcm[0][511]-.125f)<1e-6f);
   external_monitor_audible.store(1);fill(buffer,channels);rear_native_process(nullptr,nullptr,buffer,stock_monitor);assert(std::fabs(pcm[0][511]-.375f)<1e-6f);
  }
  mixer_buses_destroy(destination);source_mixer_destroy(rack);
 }
 assert(source_monitor_begin(512));fill(buffer,4);assert(rear_native_process(nullptr,nullptr,buffer,dry_only)==buffer);assert(!source_monitor_end());
 mixer_project project;mixer_defaults(&project);enum mixer_bus_result error;rack=source_mixer_prepare(&project,44100,512,nullptr,&error);destination=mixer_buses_prepare(&project,0,44100,512,nullptr,&error);assert(rack&&destination);fixture_session.source.store(0);throw_render=true;fill(buffer,2);try{rear_native_process(nullptr,nullptr,buffer,stock_monitor);assert(false);}catch(int e){assert(e==1);}assert(source_monitor_begin(16));assert(!source_monitor_end());mixer_buses_destroy(destination);source_mixer_destroy(rack);
 mod=0;mode=1;input_active.store(0);fill(buffer,2);assert(rear_native_process(nullptr,nullptr,buffer,legacy)==buffer);
 puts("PASS production input callback: stuck native monitor receives zero on all ADC pairs; Mic Off/On and per-input Monitor act once; Synth and armed Mic/Rear/USB WAV remain independent; nested refusal/exception cleanup; stock mode unchanged");return 0;
}
