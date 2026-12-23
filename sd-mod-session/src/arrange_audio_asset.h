#ifndef AM_ARRANGE_AUDIO_ASSET_H
#define AM_ARRANGE_AUDIO_ASSET_H
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "arrange_audio_store.h"
/* Overridable by isolated UI fixtures. */
#ifndef AM_ARRANGE_AUDIO_DIRECTORY
#define AM_ARRANGE_AUDIO_DIRECTORY "/data/TempProjects/Temp-Project_[ProjectData]"
#endif
/* Control/UI owner only. Invalid names and I/O errors are not missing audio. */
static inline int arrange_audio_asset_missing(const char *directory,const char *name){
 char path[512];struct stat st;
 if(!directory||!name||!*name||strlen(name)>127||name[0]=='/'||strstr(name,"..")||strchr(name,'\\'))return 0;
 if(am_arrange_audio_resolve)return am_arrange_audio_resolve(directory,name,path,sizeof path)==0;
 int n=snprintf(path,sizeof path,"%s/%s",directory,name);
 if(n<0||(unsigned)n>=sizeof path)return 0;
 return stat(path,&st)!=0&&(errno==ENOENT||errno==ENOTDIR);
}
#endif
