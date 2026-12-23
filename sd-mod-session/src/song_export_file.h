#ifndef AM_SONG_EXPORT_FILE_H
#define AM_SONG_EXPORT_FILE_H
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cerrno>
#include <climits>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
static inline int song_export_reserve_at(const char*root,const char*name,char*out,size_t size){
 if(!root||!*root)return 0;
 char folder[PATH_MAX];
 if(!name||!*name||!out||!size||strnlen(name,64)>=64)return 0;
 size_t n=std::strlen(name);if(name[0]=='.'||name[n-1]=='.'||name[n-1]==' ')return 0;
 for(const unsigned char*p=(const unsigned char*)name;*p;++p)if(*p<32||*p==127||std::strchr("/\\:*?\"<>|",*p))return 0;
 char canonical[PATH_MAX];if(!realpath(root,canonical))return 0;
 if(std::snprintf(folder,sizeof folder,"%s/Samples",canonical)>=(int)sizeof folder)return 0;
 struct stat st;struct statvfs fs;
 if(lstat(folder,&st)||!S_ISDIR(st.st_mode)||statvfs(folder,&fs)||(fs.f_flag&ST_RDONLY))return 0;
 const char*parts[]={"/User","/Export"};
 for(const char*part:parts){
  if(std::strlen(folder)+std::strlen(part)>=sizeof folder)return 0;
  std::strcat(folder,part);
  if(lstat(folder,&st)){if(errno!=ENOENT||mkdir(folder,0777)||lstat(folder,&st))return 0;}
  if(!S_ISDIR(st.st_mode))return 0; // Includes a refusal of symlinks.
 }
 for(unsigned attempt=0;attempt<1000;++attempt){char file[PATH_MAX],stem[PATH_MAX];
  int len=attempt?std::snprintf(stem,sizeof stem,"%s/%s-%03u",folder,name,attempt):std::snprintf(stem,sizeof stem,"%s/%s",folder,name);
  if(len<0||len>=(int)sizeof stem||std::snprintf(file,sizeof file,"%s.wav",stem)>=(int)sizeof file||std::strlen(file)>=size)return 0;
  if(!lstat(stem,&st))continue;
  if(errno!=ENOENT)return 0;
  int fd=open(file,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0666);
  if(fd<0){if(errno==EEXIST)continue;return 0;}
  if(close(fd)){unlink(file);return 0;}std::snprintf(out,size,"%s",file);return 1;
 }
 return 0;
}
#endif
