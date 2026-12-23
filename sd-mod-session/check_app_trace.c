#define _GNU_SOURCE
#include "src/app_trace.h"
#include <assert.h>
#include <stdio.h>
#include <sys/wait.h>
int main(void){for(unsigned enabled=0;enabled<2;++enabled){FILE*f=tmpfile();assert(f);fflush(NULL);pid_t child=fork();assert(child>=0);
 if(!child){assert(dup2(fileno(f),1)>=0&&dup2(fileno(f),2)>=0);assert(am_app_trace_startup(enabled));assert(write(1,"stdout",6)==6&&write(2,"stderr",6)==6);_exit(0);}
 int status;assert(waitpid(child,&status,0)==child&&WIFEXITED(status)&&WEXITSTATUS(status)==0);assert(fseek(f,0,SEEK_END)==0&&ftell(f)==(enabled?12:0));fclose(f);}
 puts("PASS app trace startup On preserves stdout/stderr; Off suppresses both; parent descriptors unchanged");}
