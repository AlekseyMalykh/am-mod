#define _GNU_SOURCE
#include "src/developer_threads.h"
#include <assert.h>
#include <math.h>
static void record(char*out,size_t size,unsigned tid,uint64_t ticks,uint64_t start,int core){
 int at=snprintf(out,size,"%u (rt (mix) thread)",tid);
 for(unsigned field=3;field<=39;++field){unsigned long long v=field==14?ticks:field==22?start:field==39?(unsigned)core:0;at+=snprintf(out+at,size-(size_t)at,field==3?" R":" %llu",v);}
}
int main(void){char text[2048];struct am_dev_thread t;record(text,sizeof text,42,100,123,3);assert(am_dev_thread_parse(text,&t)&&t.tid==42&&t.core==3&&t.ticks==100&&t.start==123&&!strcmp(t.name,"rt (mix) thread"));
 struct am_dev_threads old={0};old.count=1;old.at=1000000000;old.rows[0]=t;
 record(text,sizeof text,42,125,123,2);assert(am_dev_thread_parse(text,&t));am_dev_thread_delta(&t,&old,1500000000,100);assert(t.valid&&fabs(t.percent-50)<.001&&t.core==2);
 t.start++;am_dev_thread_delta(&t,&old,2000000000,100);assert(!t.valid);t.start--;t.ticks=99;am_dev_thread_delta(&t,&old,2000000000,100);assert(!t.valid);
 assert(!am_dev_thread_parse("42 broken",&t));assert(!am_dev_thread_parse("42 (short) R 1 2",&t));
 struct am_dev_threads ranking={0};ranking.count=8;for(unsigned i=0;i<8;++i){ranking.rows[i].valid=1;ranking.rows[i].percent=i*10;}unsigned top[5];assert(am_dev_threads_top(&ranking,top)==5&&top[0]==7&&top[4]==3);
 struct am_dev_threads live={0};assert(am_dev_threads_sample(&live,1000000000)&&live.count>0);assert(am_dev_threads_sample(&live,2000000000)&&live.count>0);
 puts("PASS thread stat fields/nested names/core, interval CPU, TID reuse/counter rollback, malformed input, top five, live task sampling");}
