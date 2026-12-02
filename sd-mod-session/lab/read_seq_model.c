#define _XOPEN_SOURCE 700
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
static int fd;
static uint64_t q(uint64_t a){uint64_t v=0;if(!a||pread(fd,&v,8,(off_t)a)!=8){fprintf(stderr,"read %lx errno=%d\n",(unsigned long)a,errno);return 0;}return v;}
static int idx(uint64_t seq){return seq?(int)(uint32_t)q(seq+0x480):-1;}
int main(int argc,char**argv){if(argc!=3)return 1;char path[80];snprintf(path,sizeof path,"/proc/%d/mem",atoi(argv[1]));fd=open(path,O_RDONLY);if(fd<0){perror("open");return 2;}uint64_t base=strtoull(argv[2],0,0),app=q(base+0x71e3dc8),audio=q(app+0xd8),core=q(audio+0x148),tempo=q(core+0x588),model=q(tempo+0x28),controller=q(core+0x678),things=q(controller+0x248);printf("app=%lx core=%lx tempo=%lx model=%lx controller=%lx things=%lx\n",app,core,tempo,model,controller,things);printf("model.vt=%lx seq=%lx index=%d\n",q(model)-base,q(model+0x1c8),idx(q(model+0x1c8)));printf("things.vt=%lx seq=%lx index=%d source710=%lx\n",q(things)-base,q(things+0x1c8),idx(q(things+0x1c8)),q(things+0x710));return 0;}
