#ifndef AM_DEVELOPER_THREADS_H
#define AM_DEVELOPER_THREADS_H
#include <dirent.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#define AM_DEV_THREADS 128u
struct am_dev_thread {unsigned tid;int core;uint64_t ticks,start;char name[32];double percent;unsigned valid;};
struct am_dev_threads {struct am_dev_thread rows[AM_DEV_THREADS];unsigned count,truncated;uint64_t at;};
static inline int am_dev_thread_parse(const char*line,struct am_dev_thread*out){
 const char*first=strchr(line,'('),*last=strrchr(line,')');if(!first||!last||last<=first||last[1]!=' ')return 0;
 char*end;unsigned long tid=strtoul(line,&end,10);if(!tid||tid>2147483647UL||end>first)return 0;
 struct am_dev_thread v={0};v.tid=(unsigned)tid;v.core=-1;size_t len=(size_t)(last-first-1);if(len>=sizeof v.name)len=sizeof v.name-1;memcpy(v.name,first+1,len);
 char fields[2048];size_t n=strlen(last+2);if(n>=sizeof fields)return 0;memcpy(fields,last+2,n+1);
 uint64_t user=0,system=0;unsigned found=0;char*save=NULL;
 for(char*t=strtok_r(fields," \n",&save);t;t=strtok_r(NULL," \n",&save),++found){
  if(found==11||found==12||found==19||found==36){
   if(*t=='-')return 0;
   unsigned long long value=strtoull(t,&end,10);if(end==t||*end)return 0;
   if(found==11)user=value;else if(found==12)system=value;else if(found==19)v.start=value;else{if(value>2147483647UL)return 0;v.core=(int)value;}
  }
 }
 if(found<37||UINT64_MAX-user<system)return 0;
 v.ticks=user+system;*out=v;return 1;
}
static inline void am_dev_thread_delta(struct am_dev_thread*next,const struct am_dev_threads*old,uint64_t now,long hz){
 next->valid=0;next->percent=0;if(!old->at||now<=old->at||hz<=0)return;
 for(unsigned i=0;i<old->count;++i){const struct am_dev_thread*p=old->rows+i;
  if(p->tid==next->tid&&p->start==next->start&&next->ticks>=p->ticks){next->valid=1;next->percent=100.*(double)(next->ticks-p->ticks)*1e9/((double)hz*(double)(now-old->at));break;}}
}
/* UI owner, once per second only while the thread page is visible. */
static inline int am_dev_threads_sample(struct am_dev_threads*s,uint64_t now){
 DIR*d=opendir("/proc/self/task");if(!d){s->count=0;s->at=0;return 0;}
 struct am_dev_threads next={0};next.at=now;long hz=sysconf(_SC_CLK_TCK);struct dirent*entry;
 while((entry=readdir(d))){char*end;unsigned long id=strtoul(entry->d_name,&end,10);if(!id||*end||id>2147483647UL)continue;
  if(next.count>=AM_DEV_THREADS){next.truncated=1;break;}
  char path[80],line[2048];snprintf(path,sizeof path,"/proc/self/task/%lu/stat",id);FILE*f=fopen(path,"r");if(!f)continue;
  char*read=fgets(line,sizeof line,f);fclose(f);if(!read||!am_dev_thread_parse(line,next.rows+next.count))continue;
  am_dev_thread_delta(next.rows+next.count,s,now,hz);++next.count;
 }
 closedir(d);*s=next;return 1;
}
static inline unsigned am_dev_threads_top(const struct am_dev_threads*s,unsigned out[5]){
 unsigned count=0;for(unsigned i=0;i<s->count;++i){if(!s->rows[i].valid)continue;unsigned at=0;
  while(at<count&&s->rows[out[at]].percent>=s->rows[i].percent)++at;
  if(at>=5)continue;
  if(count<5)++count;
  for(unsigned j=count-1;j>at;--j)out[j]=out[j-1];
  out[at]=i;
 }return count;
}
#endif
