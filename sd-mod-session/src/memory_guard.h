#ifndef AM_MEMORY_GUARD_H
#define AM_MEMORY_GUARD_H
#include <stdint.h>
#include <errno.h>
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
 if(s->blocked&&used<=limit-152*AM_MEMORY_MIB&&(!available||available>=192*AM_MEMORY_MIB))s->blocked=0;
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
/* Only clean inactive cache can offset pressure. Always leave at least
 * 64 MiB uncharged and 128 MiB including reclaimable cache. */
static inline uint64_t am_memory_cache_credit(FILE*f,uint64_t used,uint64_t available){
 if(!f||available<256*AM_MEMORY_MIB)return 0;
 char line[256];unsigned long long inactive=0,dirty=0,writing=0;unsigned seen=0;
 while(fgets(line,sizeof line,f)){
  if(sscanf(line,"inactive_file %llu",&inactive)==1)seen|=1;
  if(sscanf(line,"file_dirty %llu",&dirty)==1)seen|=2;
  if(sscanf(line,"file_writeback %llu",&writing)==1)seen|=4;
 }
 if(seen!=7||inactive>used||dirty>=inactive||writing>=inactive-dirty)return 0;
 uint64_t clean=inactive-dirty-writing;
 return clean>64*AM_MEMORY_MIB?64*AM_MEMORY_MIB:clean;
}
static inline void am_memory_read(uint64_t*used,uint64_t*limit,uint64_t*available,int discount){
 char root[1040]={0},path[1100],line[256];FILE*f=fopen("/proc/self/cgroup","r");
 int found=am_memory_cgroup_path(f,root,sizeof root);if(f)fclose(f);
 *used=*limit=*available=0;
 if(found){snprintf(path,sizeof path,"%s/memory.current",root);*used=am_memory_number(path);
  snprintf(path,sizeof path,"%s/memory.max",root);*limit=am_memory_number(path);}
 if(!*used||!*limit){
  found=0;*used=0;*limit=1024*AM_MEMORY_MIB;f=fopen("/proc/self/status","r");
  while(f&&fgets(line,sizeof line,f)){unsigned long long v;if(sscanf(line,"VmRSS: %llu",&v)==1){*used=v*1024;break;}}
  if(f)fclose(f);
 }
 f=fopen("/proc/meminfo","r");while(f&&fgets(line,sizeof line,f)){unsigned long long v;if(sscanf(line,"MemAvailable: %llu",&v)==1){*available=v*1024;break;}}
 if(f)fclose(f);
 if(found&&discount&&*limit>=256*AM_MEMORY_MIB&&*used>=*limit-152*AM_MEMORY_MIB){
  snprintf(path,sizeof path,"%s/memory.stat",root);f=fopen(path,"r");
  *used-=am_memory_cache_credit(f,*used,*available);if(f)fclose(f);
 }
}
static inline void am_memory_guard_sample(uint64_t*used,uint64_t*limit,uint64_t*available){
 am_memory_read(used,limit,available,1);
}
/* Control/worker only. Separate charged file cache from resident anonymous
 * memory at save boundaries. shmem is included in file. */
static inline void am_memory_snapshot(const char*phase){
 int saved_errno=errno;
 uint64_t used,limit,available;
 am_memory_read(&used,&limit,&available,0);
 char root[1040]={0},path[1100],line[256];
 FILE*f=fopen("/proc/self/cgroup","r");
 int found=am_memory_cgroup_path(f,root,sizeof root);if(f)fclose(f);
 unsigned long long anon=0,file=0,shmem=0;
 if(found){
  snprintf(path,sizeof path,"%s/memory.stat",root);
  f=fopen(path,"r");
  while(f&&fgets(line,sizeof line,f)){
   if(sscanf(line,"anon %llu",&anon)==1)continue;
   if(sscanf(line,"file %llu",&file)==1)continue;
   if(sscanf(line,"shmem %llu",&shmem)==1)continue;
  }
  if(f)fclose(f);
 }
 fprintf(stderr,"AM_MEMORY phase=%s used=%llu limit=%llu available=%llu anon=%llu file=%llu shmem=%llu\n",
  phase,(unsigned long long)used,(unsigned long long)limit,(unsigned long long)available,anon,file,shmem);
 errno=saved_errno;
}
#endif
