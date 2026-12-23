#ifndef AM_RECORD_MEMORY_H
#define AM_RECORD_MEMORY_H
/* Bounded diagnostics on preparation/control owners only. Never call from
 * audio callbacks. Missing procfs fields are reported as -1, never as zero. */
#include <atomic>
#include <cstdio>
#include <cstring>
#include <ctime>
static inline void record_memory_trace(const char*stage,unsigned detail,unsigned count){
 static std::atomic<unsigned> lines{0};
 if(lines.fetch_add(1,std::memory_order_relaxed)>=192)return;
 long rss=-1,anon=-1,size=-1;char line[160];
 FILE*f=std::fopen("/proc/self/status","r");
 if(f){while(std::fgets(line,sizeof line,f)){
  if(!std::strncmp(line,"VmRSS:",6))std::sscanf(line+6,"%ld",&rss);
  else if(!std::strncmp(line,"RssAnon:",8))std::sscanf(line+8,"%ld",&anon);
  else if(!std::strncmp(line,"VmSize:",7))std::sscanf(line+7,"%ld",&size);
 }std::fclose(f);}
 timespec now{};clock_gettime(CLOCK_MONOTONIC,&now);
 std::fprintf(stderr,"RECORD_MEMORY stage=%s mono=%lld.%03ld detail=%u count=%u rss_kib=%ld anon_kib=%ld vm_kib=%ld\n",
  stage,(long long)now.tv_sec,now.tv_nsec/1000000,detail,count,rss,anon,size);
}
#endif
