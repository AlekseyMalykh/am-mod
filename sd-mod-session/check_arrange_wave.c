#define _GNU_SOURCE 1
#include "src/pattern_tools.h"
#include "src/arrange_audio_store.h"
#include <assert.h>
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static uint64_t epoch=1;
static char asset[128]="Freeze3/Freeze-WaveFixture.wav";
uint64_t pt_epoch(void){return epoch;}
static unsigned draws;static int height_min=10000,height_max;
static int arrange_x(int64_t tick){return (int)tick;}
static void colour(void*g,uint32_t rgb){(void)g;(void)rgb;}
static void rect(void*g,int x,int y,int width,int height){(void)g;(void)x;(void)y;assert(width==1);++draws;if(height<height_min)height_min=height;if(height>height_max)height_max=height;}
#include "wave-production.inc"
int pt_arr_clip_asset(uint64_t id,char*out,size_t size){(void)id;if(strlen(asset)>=size)return 0;strcpy(out,asset);return 1;}
static void directory(const char*path){assert(!mkdir(path,0755)||errno==EEXIST);}
static void le(FILE*f,unsigned n,unsigned bytes){for(unsigned i=0;i<bytes;++i)assert(fputc((int)((n>>(i*8))&255),f)!=EOF);}
static void wav(const char*path,int swapped){FILE*f=fopen(path,"wb");assert(f);assert(fwrite("RIFF",1,4,f)==4);le(f,36+4096*6,4);assert(fwrite("WAVEfmt ",1,8,f)==8);le(f,16,4);le(f,1,2);le(f,2,2);le(f,44100,4);le(f,264600,4);le(f,6,2);le(f,24,2);assert(fwrite("data",1,4,f)==4);le(f,4096*6,4);for(unsigned i=0;i<4096;++i){unsigned n=((i<2048)^swapped)?1048576:4194304;le(f,n,3);le(f,(0x1000000-n)&0xffffff,3);}assert(!fclose(f));}
static const unsigned char*ready(void){const unsigned char*p=NULL;for(unsigned i=0;i<500&&!p;++i){p=arrange_wave_for(1);if(!p)usleep(2000);}return p;}
int main(int argc,char**argv){assert(argc==2);char cache[4096],path[4096];directory("card");directory("card/Samples");directory("card/Projects");FILE*meta=fopen("storage-meta","w");assert(meta);char root[4096];assert(getcwd(root,sizeof root));assert(fprintf(meta,"%s/card\n",root)>0&&!fclose(meta));assert(!chmod("card",0555));assert(am_arrange_freeze_directory(cache,sizeof cache));assert(snprintf(path,sizeof path,"%s/%s",cache,asset)>0);wav(path,0);
 const unsigned char*p=ready();if(!p){fprintf(stderr,"PERSISTENT_WAVE_MISSING\n");return 2;}
 assert(p[10]>=62&&p[10]<=64&&p[200]==255);
 struct pt_arr_clip clip={0};clip.id=1;clip.length=256;clip.audio_ticks=256;arrange_draw_wave(NULL,&clip,0,256,0,40,0x6699cc);assert(draws==256&&height_max>height_min&&height_min>0);
 // Equal asset names in another project must not reuse the previous peaks.
 directory("card/Projects/B_[ProjectData]");directory("card/Projects/B_[ProjectData]/Freeze3");wav("card/Projects/B_[ProjectData]/Freeze3/Freeze-WaveFixture.wav",1);am_arrange_audio_loaded("card/Projects/B.xpj");++epoch;p=ready();assert(p&&p[10]==255&&p[200]>=62&&p[200]<=64);
 clip.offset=128;clip.length=64;draws=0;height_min=10000;height_max=0;arrange_draw_wave(NULL,&clip,0,64,0,40,0x6699cc);assert(draws==64&&height_max==height_min);
 // Ordinary recorded audio retains the original Temp directory route.
 strcpy(asset,"legacy.wav");directory("legacy-temp");wav("legacy-temp/legacy.wav",0);p=ready();assert(p&&p[10]>=62&&p[10]<=64&&p[200]==255);
 (void)argv;puts("PASS Arrange waveform: persistent Freeze without Temp, real PCM24 stereo peaks and raster, project-owned WAV/epoch invalidation, trim and legacy recorded audio");return 0;
}
