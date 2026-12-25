#ifndef AM_MEMORY_GUARD_H
#define AM_MEMORY_GUARD_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define AM_MEMORY_MIB (1024ull*1024ull)
struct am_memory_guard { unsigned blocked; uint64_t used,limit; };
/* UI owner only. Stop with room for recorder finalisation, painting and Save.
 * Hysteresis prevents repeated stops when a small allocation is released. */
static inline int am_memory_guard_update(struct am_memory_guard*s,uint64_t used,uint64_t limit,uint64_t available){
 s->used=used;s->limit=limit;
 if(!used||limit<256*AM_MEMORY_MIB)return 0;
 int low=used>=limit-128*AM_MEMORY_MIB||(available&&available<128*AM_MEMORY_MIB);
 if(!s->blocked&&low){s->blocked=1;return 1;}
 if(s->blocked&&used<=limit-192*AM_MEMORY_MIB&&(!available||available>=192*AM_MEMORY_MIB))s->blocked=0;
 return 0;
}
static inline uint64_t am_memory_number(const char*path){
 unsigned long long value=0;FILE*f=fopen(path,"r");if(!f)return 0;
 if(fscanf(f,"%llu",&value)!=1)value=0;
 fclose(f);return (uint64_t)value;
}
/* cgroup v2 accounts for the complete service, including its charged cache.
 * RSS alone misses that cache. All I/O stays on the UI timer, never audio. */
static inline int am_memory_cgroup_path(FILE*f,char*out,unsigned cap){
 char line[1024];while(f&&fgets(line,sizeof line,f))if(!strncmp(line,"0::/",4)){
  char*p=line+3;p[strcspn(p,"\r\n")]=0;
  if(strstr(p,"..")||strlen(p)+16>=cap)return 0;
  snprintf(out,cap,"/sys/fs/cgroup%s",strcmp(p,"/")?p:"");return 1;
 }return 0;
}
static inline void am_memory_guard_sample(uint64_t*used,uint64_t*limit,uint64_t*available){
 char root[1040]={0},path[1100],line[256];FILE*f=fopen("/proc/self/cgroup","r");
 int found=am_memory_cgroup_path(f,root,sizeof root);if(f)fclose(f);
 *used=*limit=*available=0;
 if(found){snprintf(path,sizeof path,"%s/memory.current",root);*used=am_memory_number(path);
  snprintf(path,sizeof path,"%s/memory.max",root);*limit=am_memory_number(path);}
 if(!*used||!*limit){
  *used=0;*limit=1024*AM_MEMORY_MIB;f=fopen("/proc/self/status","r");
  while(f&&fgets(line,sizeof line,f)){unsigned long long v;if(sscanf(line,"VmRSS: %llu",&v)==1){*used=v*1024;break;}}
  if(f)fclose(f);
 }
 f=fopen("/proc/meminfo","r");while(f&&fgets(line,sizeof line,f)){unsigned long long v;if(sscanf(line,"MemAvailable: %llu",&v)==1){*available=v*1024;break;}}
 if(f)fclose(f);
}
#endif
