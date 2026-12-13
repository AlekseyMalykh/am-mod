/* Only pass a USB-bound TCP listener into the clone; keep PrivateNetwork=yes. */
#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <arpa/inet.h>
#include <signal.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <stddef.h>
int main(int argc,char **argv){
 if(argc!=2||strlen(argv[1])>=sizeof(((struct sockaddr_un*)0)->sun_path))return 2;
 umask(077);signal(SIGPIPE,SIG_IGN);
 struct stat st;if(!lstat(argv[1],&st)){if(!S_ISSOCK(st.st_mode)||st.st_uid!=getuid())return 3;if(unlink(argv[1]))return 3;}
 int control=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0);if(control<0)return 4;
 struct sockaddr_un un={.sun_family=AF_UNIX};strcpy(un.sun_path,argv[1]);
 if(bind(control,(void*)&un,sizeof(un))||listen(control,4))return 5;
 int tcp=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0);if(tcp<0)return 6;
 int yes=1;setsockopt(tcp,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
 struct sockaddr_in addr={.sin_family=AF_INET,.sin_port=htons(8787)};inet_pton(AF_INET,"192.168.155.1",&addr.sin_addr);
 int waiting=0;
 while(bind(tcp,(void*)&addr,sizeof(addr))){if(errno!=EADDRNOTAVAIL){perror("MPC Mix bind");return 7;}if(!waiting++){fprintf(stderr,"MPC_MIX WAIT_USB_ADDRESS 192.168.155.1\n");}sleep(1);}
 if(listen(tcp,32))return 8;
 fprintf(stderr,"MPC_MIX LISTENING 192.168.155.1:8787\n");
 for(;;){
  int client=accept4(control,NULL,NULL,SOCK_CLOEXEC);if(client<0){if(errno==EINTR)continue;return 9;}
  char tag='M';struct iovec io={&tag,1};
  union {struct cmsghdr align;char bytes[CMSG_SPACE(sizeof(int))];} c={0};
  struct msghdr msg={.msg_iov=&io,.msg_iovlen=1,.msg_control=c.bytes,.msg_controllen=sizeof(c.bytes)};
  struct cmsghdr *header=CMSG_FIRSTHDR(&msg);header->cmsg_level=SOL_SOCKET;header->cmsg_type=SCM_RIGHTS;header->cmsg_len=CMSG_LEN(sizeof(int));
  memcpy(CMSG_DATA(header),&tcp,sizeof(tcp));
  if(sendmsg(client,&msg,MSG_NOSIGNAL)!=1)perror("MPC Mix pass listener");
  fprintf(stderr,"MPC_MIX LISTENER_REQUEST\n");
  close(client);
 }
}
