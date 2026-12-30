#define _GNU_SOURCE
#include "temp_workspace_store.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/wait.h>
static int directory(int parent,const char*name){
 if(mkdirat(parent,name,0700)&&errno!=EEXIST)return -1;
 return openat(parent,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
}
/* Only called inside a fresh stage. exFAT may fold .WAV and .wav. */
static int identical_sample(int source,int parent,const char*name){
 int other=openat(parent,name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
 if(other<0)return 0;
 struct stat a,b;int equal=!fstat(source,&a)&&!fstat(other,&b)&&S_ISREG(a.st_mode)&&S_ISREG(b.st_mode)&&a.st_size==b.st_size;
 char x[8192],y[8192];
 for(off_t at=0;equal&&at<a.st_size;){
  size_t n=a.st_size-at>(off_t)sizeof x?sizeof x:(size_t)(a.st_size-at);
  equal=pread(source,x,n,at)==(ssize_t)n&&pread(other,y,n,at)==(ssize_t)n&&!memcmp(x,y,n);
  at+=(off_t)n;
 }
 close(other);return equal;
}
/* Only pay decompression cost for conflicting native WAV names. */
static char *project_paths(int seed){
 int fd=openat(seed,"Temp-Project.xpj",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
 if(fd<0)return NULL;
 struct stat st;int p[2];
 if(fstat(fd,&st)||!S_ISREG(st.st_mode)||pipe2(p,O_CLOEXEC)){close(fd);return NULL;}
 pid_t pid=fork();
 if(!pid){
  if(dup2(fd,0)<0||dup2(p[1],1)<0)_exit(126);
  execl("/usr/bin/gzip","gzip","-dc",(char*)NULL);_exit(127);
 }
 close(fd);close(p[1]);
 if(pid<0){close(p[0]);return NULL;}
 size_t size=0,limit=32u<<20;char *text=malloc(limit+1);int complete=0;
 while(text&&size<limit){
  ssize_t n=read(p[0],text+size,limit-size);
  if(n<0&&errno==EINTR)continue;
  if(n<=0){complete=n==0;break;}
  size+=(size_t)n;
 }
 close(p[0]);int status=0;pid_t done;
 do{done=waitpid(pid,&status,0);}while(done<0&&errno==EINTR);
 if(!complete||done!=pid||!WIFEXITED(status)||WEXITSTATUS(status)||memchr(text,0,size)){
  free(text);return NULL;
 }
 text[size]=0;
 if(strncmp(text,"ACVS\n1.4.",9)||!strstr(text,"\nSerialisableProjectData\njson\nLinux\n{")){
  free(text);return NULL;
 }
 return text;
}
struct project_copy {int seed;char *paths;unsigned pairs;};
static int select_wave(struct project_copy *ctx,int from,int source,const char *name,const struct stat *st){
 size_t len=strlen(name);
 if(len<5||len>255)return 0;
 const char *ext=name+len-4;
 if(strcmp(ext,".wav")&&strcmp(ext,".WAV"))return 0;
 char other[256];memcpy(other,name,len-4);
 strcpy(other+len-4,ext[1]=='w'?".WAV":".wav");
 struct stat alt;
 if(fstatat(from,other,&alt,AT_SYMLINK_NOFOLLOW))return errno==ENOENT?0:-1;
 if(!S_ISREG(alt.st_mode)){errno=EINVAL;return -1;}
 if(alt.st_dev==st->st_dev&&alt.st_ino==st->st_ino)return 0;
 if(identical_sample(source,from,other))return 0;
 if(++ctx->pairs>128||strpbrk(name,"\\\"\r\n"))goto conflict;
 if(!ctx->paths)ctx->paths=project_paths(ctx->seed);
 if(!ctx->paths)goto conflict;
 /* Accept only the native 1.4 writer's literal path field. */
 char a[280],b[280];
 snprintf(a,sizeof a,"\n\"path\": \"%s\"",name);
 snprintf(b,sizeof b,"\n\"path\": \"%s\"",other);
 int here=strstr(ctx->paths,a)!=NULL,there=strstr(ctx->paths,b)!=NULL;
 if(here==there)goto conflict;
 if(there)fprintf(stderr,"TEMP_SD resolved WAV case from stock XPJ\n");
 return there;
conflict:
 fprintf(stderr,"TEMP_SD ambiguous WAV case, preserving previous workspace\n");
 errno=EEXIST;return -1;
}
static int copy_tree(int from,int to,unsigned depth,unsigned*count,struct project_copy *ctx,int audio){
 if(depth>8){errno=ELOOP;return -1;}
 int dupfd=openat(from,".",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(dupfd<0)return -1;
 DIR*dir=fdopendir(dupfd);if(!dir){close(dupfd);return -1;}
 int result=0;struct dirent*entry;
 while((errno=0,entry=readdir(dir))){
  const char*name=entry->d_name;if(!strcmp(name,".")||!strcmp(name,".."))continue;
  if(++*count>10000){errno=E2BIG;result=-1;break;}
  struct stat st;if(fstatat(from,name,&st,AT_SYMLINK_NOFOLLOW)){result=-1;break;}
  if(!S_ISREG(st.st_mode)&&!S_ISDIR(st.st_mode)){errno=EINVAL;result=-1;break;}
  int source=openat(from,name,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|(S_ISDIR(st.st_mode)?O_DIRECTORY:0));
  if(source<0){result=-1;break;}
  if(audio&&S_ISREG(st.st_mode)){
   int skip=select_wave(ctx,from,source,name,&st);
   if(skip){int err=errno;close(source);if(skip>0)continue;errno=err;result=-1;break;}
  }
  int destination=S_ISDIR(st.st_mode)?directory(to,name):openat(to,name,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
  if(destination<0){
   int saved=errno;
   if(saved==EEXIST&&S_ISREG(st.st_mode)&&identical_sample(source,to,name)){close(source);continue;}
   close(source);errno=saved;result=-1;break;
  }
  if(S_ISDIR(st.st_mode))result=copy_tree(source,destination,depth+1,count,ctx,!depth&&!strcmp(name,"Temp-Project_[ProjectData]"));
  else{
   char buffer[65536];ssize_t bytes;
   for(;;){
    bytes=read(source,buffer,sizeof(buffer));if(bytes<0&&errno==EINTR)continue;
    if(bytes<=0){if(bytes<0)result=-1;break;}
    for(ssize_t offset=0;offset<bytes;){ssize_t written=write(destination,buffer+offset,(size_t)(bytes-offset));
     if(written<0&&errno==EINTR)continue;
     if(written<=0){if(!written)errno=EIO;result=-1;break;}offset+=written;}
    if(result)break;
   }
  }
  int error=errno;if(!result&&fsync(destination)){result=-1;error=errno;}
  if(close(destination)&&!result){result=-1;error=errno;}close(source);errno=error;
  if(result)break;
 }
 int error=errno;if(!result&&error)result=-1;
 if(result)fprintf(stderr,"TEMP_SD copy failed depth=%u entry=%u errno=%d\n",depth,*count,error);
 closedir(dir);errno=error;return result;
}
/* Native TempProjects is read-only here. Detect a stock save independently
 * of SD clocks and of the date of any named XPJ. */
static int stamp(int seed,char out[160]){
 if(seed<0)return 0;
 int fd=openat(seed,"Temp-Project.xpj",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
 if(fd<0)return errno==ENOENT?0:-1;
 struct stat st;unsigned char buf[32768];
 if(fstat(fd,&st)||!S_ISREG(st.st_mode)){close(fd);return -1;}
 /* Compare content, not stock shutdown timestamps. This is a cache
  * fingerprint only, never an integrity or authorization decision. */
 unsigned long long fingerprint=14695981039346656037ULL;
 off_t total=0;
 for(;;){
  ssize_t n=read(fd,buf,sizeof buf);
  if(n<0&&errno==EINTR)continue;
  if(n<0){close(fd);return -1;}
  if(!n)break;
  total+=n;
  for(ssize_t i=0;i<n;++i)fingerprint=(fingerprint^buf[i])*1099511628211ULL;
 }
 close(fd);
 if(total!=st.st_size)return -1;
 if(!total)return 0;
 return snprintf(out,160,"v1 %lld %016llx\n",(long long)total,fingerprint);
}
static int matches(int dir,const char*name,const char*id,int n){
 char buf[160];struct stat st;
 int fd=openat(dir,name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
 if(fd<0)return 0;
 int ok=!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_size==n&&
        read(fd,buf,sizeof buf)==n&&!memcmp(buf,id,n);
 close(fd);return ok;
}
static int mark(int stage,const char*id,int n){
 int fd=openat(stage,".am-stock-pending",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
 if(fd<0)return -1;
 int bad=write(fd,id,n)!=n||fsync(fd);
 return close(fd)||bad?-1:0;
}
static int publish(int parent,int seed,int ready,const char*id,int n){
 const char*final="temp-projects-v1";
 char staging[80];int stage=-1;
 for(unsigned i=0;i<100;++i){
  snprintf(staging,sizeof staging,".seed-%ld-%u",(long)getpid(),i);
  if(!mkdirat(parent,staging,0700)){stage=openat(parent,staging,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);break;}
  if(errno!=EEXIST)break;
 }
 if(stage<0)return -1;
 unsigned count=0;char after[160];
 struct project_copy ctx={.seed=seed};
 int failed=seed>=0&&copy_tree(seed,stage,0,&count,&ctx,0);
 free(ctx.paths);
 if(failed||stamp(stage,after)!=n||
    (n&&memcmp(after,id,n))||stamp(seed,after)!=n||
    (n&&(memcmp(after,id,n)||mark(stage,id,n)))||fsync(stage))goto fail;
 /* FAT lacks RENAME_EXCHANGE. Reserve a unique backup directory first.
  * Even after power loss the previous cache remains independently recoverable. */
 int backup=-1;
 if(ready>=0){
  char name[96];
  for(unsigned i=0;i<10000;++i){
   snprintf(name,sizeof name,"previous-%ld-%u",(long)getpid(),i);
   if(!mkdirat(parent,name,0700)){
    backup=openat(parent,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);break;
   }
   if(errno!=EEXIST)break;
  }
  if(backup<0)goto fail;
  if(renameat(parent,final,backup,final)){close(backup);goto fail;}
  fprintf(stderr,"TEMP_SD previous=%s\n",name);
 }
 if((backup>=0&&fsync(backup))||fsync(parent)||renameat(parent,staging,parent,final)){
  if(backup>=0){
   if(renameat(backup,final,parent,final))fprintf(stderr,"TEMP_SD rollback failed\n");
   close(backup);
  }
  goto fail;
 }
 if(backup>=0)close(backup);
 if(fsync(parent))goto fail;
 return stage;
fail:
 close(stage);return -1;
}
int temp_workspace_store(int samples,int seed){
 int parent=directory(samples,".am-mod-workspace");if(parent<0)return -1;
 int ready=openat(parent,"temp-projects-v1",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
 if(ready<0&&errno!=ENOENT){close(parent);return -1;}
 char id[160];int n=stamp(seed,id);
 if(n<0||n>=(int)sizeof id){close(parent);return ready;}
 if(ready>=0&&(!n||matches(ready,".am-stock-loaded",id,n)||matches(ready,".am-stock-pending",id,n))){
  close(parent);return ready;
 }
 int result=publish(parent,seed,ready,id,n);
 close(parent);
 if(result<0&&ready>=0){
  fprintf(stderr,"TEMP_SD stock refresh failed, retaining previous workspace\n");
  return ready;
 }
 if(ready>=0)close(ready);
 return result;
}
