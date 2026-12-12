#define _GNU_SOURCE
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
int main(int argc,char**argv){
 if(argc!=4||strcmp(argv[1],"--hold"))return 2;
 int fd=open(argv[2],O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0)return 1;
 char b[80];int n=snprintf(b,sizeof b,"%ld 123\n",(long)getpid());
 if(write(fd,b,n)!=n||close(fd))return 1;
 while(access(argv[3],F_OK))usleep(50000);
 return 0;
}
