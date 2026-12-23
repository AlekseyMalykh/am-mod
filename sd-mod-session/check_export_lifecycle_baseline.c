#define _GNU_SOURCE
#define MPC_ARRANGE_PCM_TRIAL 1
#include "/mnt/c/Users/Алексей/.codex/worktrees/r32e1-starting-stepedit-fixes/am-mod/out/r33c-voices1/source/sd-mod-session/src/mixer_stems.c"
#include <assert.h>
const float *mixer_live_out_l,*mixer_live_out_r;
unsigned mixer_live_out_frames;
static float pcm_l[8192],pcm_r[8192];
static unsigned rendered,closed,destroyed;static int produce=1;
int step_native_arrange_audio_export(void){return 1;}
void mixer_live_rebind(struct mixer_live*s,void*e,void*p){(void)s;(void)e;(void)p;}
void mixer_live_destroy(struct mixer_live*s){assert(s==(void*)1);++destroyed;}
int mixer_live_render_offline_at(struct mixer_live*s,void*e,void*c,unsigned n,uintptr_t v,const void*p){
 (void)s;(void)e;(void)c;(void)v;(void)p;++rendered;
 mixer_live_out_l=pcm_l;mixer_live_out_r=pcm_r;mixer_live_out_frames=produce?n:0;return produce;
}
int mixer_live_render_offline(struct mixer_live*s,void*e,void*c,unsigned n,uintptr_t v){return mixer_live_render_offline_at(s,e,c,n,v,NULL);}
int mixer_live_bus_view(const struct mixer_live*s,unsigned b,struct mixer_pcm_view*v){(void)s;(void)b;(void)v;return 0;}
static void native_close(void*p){++closed;memset((char*)p+0xe0,0,8);}
static _Alignas(16) unsigned char context[0xb00],writer[0x200];
static void open_job(int seq){
 memset(context,0,sizeof context);memset(writer,0,sizeof writer);
 double bpm=120;memcpy(context+8,&bpm,8);
 job=calloc(1,sizeof *job);assert(job);job->live=(void*)1;job->context=context;
 job->native_writer=writer;job->rate=44100;job->resample=1;job->seq=seq;
 song_context=context;atomic_store(&job_open,1);atomic_store(&resample_mixed,0);produce=1;
 native_writer_close=native_close;
}
static void remaining(uint64_t n){memcpy(context+0x9f8,&n,8);}
static void position(uint64_t n){memcpy(writer+0xe0,&n,8);}
static uint32_t u32(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int main(int argc,char**argv){
 assert(argc==2);snprintf(resample_mix_file,sizeof resample_mix_file,"%s/actual-pcm24.wav",argv[1]);
 for(unsigned i=0;i<8192;++i){pcm_l[i]=.25f;pcm_r[i]=-.5f;}
 /* Two blocks, short final block: verify actual PCM24 output and RIFF sizes. */
 open_job(0);remaining(7);assert(mixer_stems_offline_block((void*)1,NULL,4,1));remaining(3);assert(mixer_stems_offline_block((void*)1,NULL,4,1));
 remaining(0);position(7);writer_close(writer);assert(mixer_resample_mixed()&&!job&&!atomic_load(&job_open));
 FILE*f=fopen(resample_mix_file,"rb");assert(f);unsigned char wav[86];assert(fread(wav,1,sizeof wav,f)==sizeof wav&&fgetc(f)==EOF);fclose(f);
 assert(!memcmp(wav,"RIFF",4)&&!memcmp(wav+8,"WAVE",4)&&u32(wav+4)==78&&u32(wav+40)==42);
 assert(wav[22]==2&&wav[34]==24&&u32(wav+24)==44100);
 for(unsigned i=0;i<7;++i){assert(wav[44+i*6+2]==0x20);assert(wav[44+i*6+5]==0xc0);}
 /* Native close resets its progress; success uses the pre-close snapshot. */
 assert(closed==1&&destroyed==1);
 for(unsigned scenario=0;scenario<5;++scenario){
  open_job(1);remaining(4);assert(mixer_stems_offline_block((void*)1,NULL,4,1));remaining(0);position(4);
  if(scenario==0)context[0xa18]=1;
  if(scenario==1)remaining(1);
  if(scenario==2)position(3);
  if(scenario==3)job->missing_blocks=1;
  if(scenario==4)job->failed=1;
  unsigned failures=mixer_stems_failed();writer_close(writer);
  assert(!mixer_resample_mixed()&&mixer_stems_failed()==failures+1&&!job&&!atomic_load(&job_open));
 }
 open_job(1);produce=0;remaining(4);assert(mixer_stems_offline_block((void*)1,NULL,4,1));
 assert(job->failed&&job->missing_blocks==1&&context[0xa18]);remaining(0);position(4);writer_close(writer);assert(!mixer_resample_mixed());
 open_job(1);unsigned before=rendered;remaining(4);assert(mixer_stems_offline_block((void*)1,NULL,8193,1));
 assert(rendered==before&&job->failed&&context[0xa18]);writer_close(writer);assert(!mixer_resample_mixed());
 /* Buffered disk failures are discovered on flush, and all resources close. */
 open_job(0);job->writer[8].file=fopen("/dev/full","wb");assert(job->writer[8].file);remaining(4);
 assert(mixer_stems_offline_block((void*)1,NULL,4,1));remaining(0);position(4);writer_close(writer);assert(!mixer_resample_mixed());
 open_job(1);remaining(4);assert(mixer_stems_offline_block((void*)1,NULL,4,1));remaining(0);position(4);writer_close(writer);
 assert(mixer_resample_mixed()&&closed==10&&destroyed==10);
 puts("PASS offline lifecycle: actual stereo PCM24 WAV, short final block, cancellation, incomplete writer, missing PCM, render failure, oversized buffer, disk full, cleanup and retry");
 return 0;
}
