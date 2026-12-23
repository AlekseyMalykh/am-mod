/* Descriptor-relative deletion. Preparation is read-only; Confirm must
 * reopen the same storage and selected directory identities. No symlink is
 * traversed and no child on another filesystem is removed. */
#include <fcntl.h>
#include <limits.h>
#include <errno.h>
#include <stdlib.h>
struct folder_delete_target {char root[PATH_MAX],path[PATH_MAX];dev_t device;ino_t root_inode,inode;};
static int folder_delete_prepare(struct folder_delete_target*out,const char*root,const char*path){
 if(!out||!root||!path||root[0]!='/'||path[0]!='/')return 0;
 size_t n=strlen(root),size=strlen(path);if(n<2||n>=PATH_MAX||size>=PATH_MAX||size<=n+1||strncmp(path,root,n)||path[n]!='/')return 0;
 char canonical[PATH_MAX];struct stat r,s;
 if(!realpath(root,canonical)||strcmp(canonical,root)||lstat(root,&r)||!S_ISDIR(r.st_mode))return 0;
 if(!realpath(path,canonical)||strcmp(canonical,path)||lstat(path,&s)||!S_ISDIR(s.st_mode)||s.st_dev!=r.st_dev)return 0;
 struct folder_delete_target t={0};memcpy(t.root,root,n+1);memcpy(t.path,path,size+1);t.device=s.st_dev;t.root_inode=r.st_ino;t.inode=s.st_ino;*out=t;return 1;
}
static int folder_delete_parent(const struct folder_delete_target*t,char leaf[NAME_MAX+1]){
 int fd=open(t->root,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;
 if(fd<0)return -1;
 if(fstat(fd,&st)||st.st_dev!=t->device||st.st_ino!=t->root_inode){close(fd);errno=ESTALE;return -1;}
 const char*p=t->path+strlen(t->root)+1;
 while(*p){const char*slash=strchr(p,'/');size_t n=slash?(size_t)(slash-p):strlen(p);
  if(!n||n>NAME_MAX||(n==1&&p[0]=='.')||(n==2&&p[0]=='.'&&p[1]=='.')){close(fd);errno=EINVAL;return -1;}
  memcpy(leaf,p,n);leaf[n]=0;if(!slash)return fd;
  int next=openat(fd,leaf,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
  if(next<0||fstat(next,&st)||st.st_dev!=t->device){if(next>=0)close(next);close(fd);errno=ESTALE;return -1;}
  close(fd);fd=next;p=slash+1;
 }close(fd);errno=EINVAL;return -1;
}
static int folder_delete_walk(int fd,dev_t device,unsigned depth,unsigned*budget,int remove){
 if(depth>64){errno=ELOOP;return 0;}int copy=openat(fd,".",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(copy<0)return 0;DIR*d=fdopendir(copy);if(!d){close(copy);return 0;}
 int ok=1;struct dirent*entry;
 for(;;){errno=0;entry=readdir(d);if(!entry){if(errno)ok=0;break;}
  const char*n=entry->d_name;if(!strcmp(n,".")||!strcmp(n,".."))continue;
  if(!*budget){errno=EOVERFLOW;ok=0;break;}--*budget;
  struct stat st,opened;if(fstatat(fd,n,&st,AT_SYMLINK_NOFOLLOW)||st.st_dev!=device){ok=0;break;}
  if(S_ISDIR(st.st_mode)){
   int child=openat(fd,n,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
   if(child<0){ok=0;break;}
   ok=!fstat(child,&opened)&&opened.st_dev==st.st_dev&&opened.st_ino==st.st_ino&&folder_delete_walk(child,device,depth+1,budget,remove);close(child);
   if(!ok)break;
   if(remove&&(fstatat(fd,n,&opened,AT_SYMLINK_NOFOLLOW)||opened.st_dev!=st.st_dev||opened.st_ino!=st.st_ino||unlinkat(fd,n,AT_REMOVEDIR))){ok=0;break;}
  }else if(S_ISREG(st.st_mode)||S_ISLNK(st.st_mode)){
   if(remove&&unlinkat(fd,n,0)){ok=0;break;}
  }else{errno=EPERM;ok=0;break;}
 }
 int saved=errno;closedir(d);errno=saved;return ok;
}
static int folder_delete_confirmed(const struct folder_delete_target*t){
 if(!t||!t->root[0]||!t->path[0])return 0;
 char leaf[NAME_MAX+1];int parent=folder_delete_parent(t,leaf);if(parent<0)return 0;
 int fd=openat(parent,leaf,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;unsigned budget=200000;
 int ok=fd>=0&&!fstat(fd,&st)&&st.st_dev==t->device&&st.st_ino==t->inode;
 if(ok)ok=folder_delete_walk(fd,t->device,0,&budget,0); // refuse unsupported trees before mutation
 budget=200000;if(ok)ok=folder_delete_walk(fd,t->device,0,&budget,1);
 if(fd>=0)close(fd);
 if(ok)ok=!fstatat(parent,leaf,&st,AT_SYMLINK_NOFOLLOW)&&st.st_dev==t->device&&st.st_ino==t->inode&&!unlinkat(parent,leaf,AT_REMOVEDIR);
 if(ok)ok=!fsync(parent);
 close(parent);return ok;
}
