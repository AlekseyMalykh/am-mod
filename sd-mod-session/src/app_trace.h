#ifndef AM_APP_TRACE_H
#define AM_APP_TRACE_H
#include <fcntl.h>
#include <unistd.h>
/* Process startup only, before live audio. Not a runtime log-level filter. */
static inline int am_app_trace_startup(unsigned enabled){
 if(enabled)return 1;
 int sink=open("/dev/null",O_WRONLY|O_CLOEXEC),out=dup(STDOUT_FILENO),err=dup(STDERR_FILENO),ok=0;
 if(sink>=0&&out>=0&&err>=0){ok=dup2(sink,STDOUT_FILENO)>=0&&dup2(sink,STDERR_FILENO)>=0;
  if(!ok){(void)dup2(out,STDOUT_FILENO);(void)dup2(err,STDERR_FILENO);}}
 if(sink>=0)close(sink);
 if(out>=0)close(out);
 if(err>=0)close(err);
 return ok;
}
#endif
