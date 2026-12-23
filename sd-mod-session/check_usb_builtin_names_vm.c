/* Research kernel only. Reuses RAM-only VM setup helpers, never runs on MPC. */
#define main legacy_module_test_main
#include "check_usb_names_vm.c"
#undef main

static void native_names(unsigned channels)
{
 unsigned char b[4096];char path[256];int fd=usb_device(path,sizeof(path));
 require(fd>=0,"native USB device");
 int n=getdesc(fd,2,0,b,sizeof(b));require(n>9,"native configuration");
 unsigned mask=(channels==2||channels==18)?0:(1u<<channels)-1;
 unsigned cls=0,sub=0,iface=0,base=0,itbase=0,pc_streams=0,pc_terms=0,returns=0;
 for(unsigned p=0;p+2<=(unsigned)n;){
  unsigned len=b[p],kind=b[p+1];require(len>=2&&p+len<=(unsigned)n,"native descriptor boundary");
  if(kind==4&&len>=9){iface=b[p+2];cls=b[p+5];sub=b[p+6];}
  if(kind==0x24&&cls==1&&sub==1&&len>=17&&b[p+2]==2){
   if(b[p+3]==2){
    require(b[p+8]==channels,"MPC terminal channel count");itbase=b[p+13];
    require(b[p+9]==mask&&!b[p+10]&&!b[p+11]&&!b[p+12],"native source mask");++pc_terms;
   }else if(b[p+3]==1){require(b[p+8]==2,"return terminal stereo");++returns;}
  }
  if(kind==0x24&&cls==1&&sub==2&&len>=16&&b[p+2]==1){
   if(iface==2){
    require(b[p+10]==channels,"MPC stream channel count");base=b[p+15];
    require(b[p+11]==mask&&!b[p+12]&&!b[p+13]&&!b[p+14],"native stream mask");++pc_streams;
   }else if(iface==1){require(b[p+10]==2,"return stream stereo");++returns;}
  }
  p+=len;
 }
 require(pc_terms==1&&pc_streams==1&&returns==2,"native source/return topology");
 if(channels!=2&&channels!=18){
  require(!base&&!itbase,"unrelated layouts keep original descriptors");
  close(fd);logline("PASS native unrelated %u-channel layout preserved",channels);return;
 }
 require(base&&base==itbase,"native terminal/stream name indices");
 for(unsigned i=0;i<channels;++i){
  char expected[64],actual[128];
  if(i<2)snprintf(expected,sizeof(expected),"Master - %c",i?'R':'L');
  else snprintf(expected,sizeof(expected),"Track %c - %c",'A'+(i-2)/2,i%2?'R':'L');
  int size=getdesc(fd,3,base+i,b,sizeof(b));require(size>=2&&b[1]==3,"native channel string");
  unsigned count=(b[0]-2)/2;require(b[0]<=(unsigned)size&&count<sizeof(actual),"native string bounds");
  for(unsigned j=0;j<count;++j){require(!b[3+2*j],"native ASCII string");actual[j]=(char)b[2+2*j];}
  actual[count]=0;require(!strcmp(actual,expected),expected);
 }
 close(fd);logline("PASS native UAC2 %u names, terminal/stream, stereo return",channels);
}

static void native_profile(unsigned channels)
{
 char p[512],target[512],mask[32];snprintf(target,sizeof(target),"%s/functions/uac2.audio",root);directory(target);
 snprintf(mask,sizeof(mask),"%u",(1u<<channels)-1);relative("functions/uac2.audio/p_chmask",mask);
 relative("functions/uac2.audio/c_chmask","3");
 relative("functions/uac2.audio/p_srate","44100");relative("functions/uac2.audio/c_srate","44100");
 relative("functions/uac2.audio/p_ssize","4");relative("functions/uac2.audio/c_ssize","4");
 relative("functions/uac2.audio/shared_clock","1");
 relative("functions/uac2.audio/p_mute_present","0");relative("functions/uac2.audio/c_mute_present","0");
 relative("functions/uac2.audio/p_volume_present","0");relative("functions/uac2.audio/c_volume_present","0");
 snprintf(p,sizeof(p),"%s/configs/c.1/audio",root);require(!symlink(target,p),"native link");
 relative("UDC","dummy_udc.0");native_names(channels);
 relative("UDC","\n");require(!unlink(p),"native unlink");require(!rmdir(target),"native remove");
}

int main(void)
{
 if(getpid()!=1)return 2;
 mkdir("/proc",0755);mkdir("/sys",0755);mkdir("/dev",0755);
 require(!mount("proc","/proc","proc",0,NULL),"proc");
 require(!mount("sysfs","/sys","sysfs",0,NULL),"sysfs");
 require(!mount("devtmpfs","/dev","devtmpfs",0,NULL),"devtmpfs");
 FILE*f=fopen("/proc/device-tree/compatible","r");char compatible[128]={0};
 if(f){size_t n=fread(compatible,1,sizeof(compatible)-1,f);compatible[n]=0;fclose(f);}
 if(strcmp(compatible,"linux,dummy-virt")){reboot(RB_POWER_OFF);return 3;}
 if(load("/am_vm_console.ko")){reboot(RB_POWER_OFF);return 4;}
 kmsg=open("/dev/kmsg",O_WRONLY);require(kmsg>=0,"kmsg");
 logline("INIT native built-in UAC2, OEM config, research kernel");
 require(number("/proc/sys/kernel/loadpin/enforce")==1,"LoadPin enforcing before test");
 require(!load("/dummy_hcd.ko"),"VM-only dummy UDC");
 directory("/sys/kernel/config");require(!mount("configfs","/sys/kernel/config","configfs",0,NULL),"configfs");
 directory(root);relative("idVendor","0x09e8");relative("idProduct","0x205c");
 char p[512];snprintf(p,sizeof(p),"%s/strings/0x409",root);directory(p);
 relative("strings/0x409/manufacturer","Akai");relative("strings/0x409/product","MPC Sample");
 relative("strings/0x409/serialnumber","NATIVE-VM-ONLY");
 snprintf(p,sizeof(p),"%s/configs/c.1",root);directory(p);
 const unsigned profiles[]={2,18,4,2,18,2};
 for(unsigned i=0;i<sizeof(profiles)/sizeof(profiles[0]);++i)native_profile(profiles[i]);
 require(access("/sys/module/am_usb_names14",F_OK)<0,"names module never loaded");
 directory("/denied");require(!mount("tmpfs","/denied","tmpfs",0,NULL),"separate RAM superblock");
 int in=open("/am_usb_names14.ko",O_RDONLY),out=open("/denied/am_usb_names14.ko",O_WRONLY|O_CREAT,0400);
 require(in>=0&&out>=0,"denied module copy");char bytes[4096];ssize_t n;
 while((n=read(in,bytes,sizeof(bytes)))>0)require(write(out,bytes,(size_t)n)==n,"denied module bytes");
 require(n==0,"denied module EOF");close(in);close(out);
 errno=0;require(load("/denied/am_usb_names14.ko")<0&&errno==EPERM,"LoadPin still rejects RAM module");
 require(number("/proc/sys/kernel/loadpin/enforce")==1,"LoadPin enforcing after test");
 logline("PASS native names without names module; LoadPin enforcing and RAM denial preserved");
 finish(1);return 0;
}
