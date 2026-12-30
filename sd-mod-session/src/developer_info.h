#ifndef AM_DEVELOPER_INFO_H
#define AM_DEVELOPER_INFO_H
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define AM_DEV_CPUS 17u
struct am_dev_cpu {uint64_t total,idle,irq;double percent,irq_percent;unsigned valid;};
struct am_dev_info {struct am_dev_cpu cpu[AM_DEV_CPUS];unsigned count;uint64_t rss_kib,available_kib;uint64_t audio_blocks,audio_ns,audio_at,late,late_delta,peak_permille,max_ns,budget_ns;double audio_percent;unsigned audio_valid;};
/* UI/control owner only. Never called by rendering or native audio callbacks. */
static inline void am_dev_parse_cpu(struct am_dev_info*s,FILE*f){
 char line[512];unsigned count=0,seen=0;
 for(unsigned i=0;i<AM_DEV_CPUS;++i)s->cpu[i].valid=0;
 while(f&&fgets(line,sizeof line,f)){
  char name[16];unsigned long long v[8]={0};
  int n=sscanf(line,"%15s %llu %llu %llu %llu %llu %llu %llu %llu",name,v,v+1,v+2,v+3,v+4,v+5,v+6,v+7);
  if(n<5||strncmp(name,"cpu",3))continue;
  unsigned index=0;if(strcmp(name,"cpu")){unsigned core;char tail;if(sscanf(name,"cpu%u%c",&core,&tail)!=1||core>=AM_DEV_CPUS-1)continue;index=core+1;}
  uint64_t total=0;for(int i=0;i<8;++i)total+=v[i];uint64_t idle=v[3]+v[4];struct am_dev_cpu*c=s->cpu+index;
  c->valid=c->total&&total>c->total&&idle>=c->idle&&idle-c->idle<=total-c->total;
  uint64_t irq=v[5]+v[6];c->irq_percent=c->valid&&irq>=c->irq?100.*(double)(irq-c->irq)/(double)(total-c->total):0.;c->irq=irq;
  c->percent=c->valid?100.*(1.-(double)(idle-c->idle)/(double)(total-c->total)):0.;c->total=total;c->idle=idle;
  seen|=1u<<index;if(index+1>count)count=index+1;
 }
 for(unsigned i=0;i<AM_DEV_CPUS;++i)if(!(seen&(1u<<i)))s->cpu[i].total=0;
 s->count=count;
}
static inline void am_dev_read_memory(FILE*f,const char*key,uint64_t*out){
 char line[256];*out=0;while(f&&fgets(line,sizeof line,f)){unsigned long long value;if(!strncmp(line,key,strlen(key))&&sscanf(line+strlen(key),"%llu",&value)==1){*out=value;break;}}
}
static inline void am_dev_audio(struct am_dev_info*s,const uint64_t v[8],uint64_t now){
 uint64_t previous_at=s->audio_at;
 s->audio_valid=s->audio_at&&now>s->audio_at&&v[0]>s->audio_blocks&&v[1]>=s->audio_ns;
 s->audio_percent=s->audio_valid?100.*(double)(v[1]-s->audio_ns)/(double)(now-s->audio_at):0.;
 s->audio_blocks=v[0];s->audio_ns=v[1];s->audio_at=now;s->late_delta=previous_at&&v[3]>=s->late?v[3]-s->late:0;s->late=v[3];s->peak_permille=v[5];s->max_ns=v[2];s->budget_ns=v[4];
}
static inline void am_dev_sample(struct am_dev_info*s){
 FILE*f=fopen("/proc/stat","r");if(f){am_dev_parse_cpu(s,f);fclose(f);}else{s->count=0;}
 f=fopen("/proc/self/status","r");am_dev_read_memory(f,"VmRSS:",&s->rss_kib);if(f)fclose(f);
 f=fopen("/proc/meminfo","r");am_dev_read_memory(f,"MemAvailable:",&s->available_kib);if(f)fclose(f);
}
#endif
