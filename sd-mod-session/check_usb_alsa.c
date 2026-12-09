#include "src/usb_audio.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

/* AM_ALSA_DIAG_TEST */
static void diag_expect(
    unsigned index,uint64_t expected)
{
    uint64_t d[AM_USB_ALSA_DIAG_COUNT];

    usb_audio_alsa_diag_read(d);

    if(d[index]!=expected)
        fprintf(stderr,
            "ALSA counter %u: actual=%llu expected=%llu\n",
            index,
            (unsigned long long)d[index],
            (unsigned long long)expected);

    assert(d[index]==expected);
}

struct pcm;struct params{unsigned channels;};
extern int snd_pcm_open(struct pcm**,const char*,int,int),snd_pcm_close(struct pcm*),snd_pcm_drop(struct pcm*);
extern int snd_pcm_hw_params_any(struct pcm*,struct params*),snd_pcm_hw_params_set_channels(struct pcm*,struct params*,unsigned);
extern int snd_pcm_hw_params_get_channels(const struct params*,unsigned*),snd_pcm_hw_params_set_format(struct pcm*,struct params*,int),snd_pcm_hw_params(struct pcm*,struct params*);
extern int snd_pcm_hw_params_get_channels_max(const struct params*,unsigned*),snd_pcm_hw_params_set_channels_near(struct pcm*,struct params*,unsigned*);
extern long snd_pcm_writei(struct pcm*,const void*,unsigned long),snd_pcm_writen(struct pcm*,void**,unsigned long);
extern unsigned fake_channels,fake_frames,fake_device_channels;extern long fake_result;extern unsigned char fake_data[];
static float source[18][16],peek[18*16];static const float*tap[18];
/* Actual pinned native path3f3ee10: any -> format -> channels_max ->
 * channels_near -> apply; after both directions open it reads channels. */
static void setup(struct pcm*p,struct params*a,int f){unsigned channels=0;assert(!snd_pcm_hw_params_any(p,a));assert(!snd_pcm_hw_params_set_format(p,a,f));assert(!snd_pcm_hw_params_get_channels_max(a,&channels));assert(channels==2);assert(!snd_pcm_hw_params_set_channels_near(p,a,&channels));assert(channels==2);assert(!snd_pcm_hw_params(p,a));assert(!snd_pcm_hw_params_get_channels(a,&channels));assert(channels==2);}
static void fresh(void){usb_audio_capture(tap,16);usb_audio_peek(peek,16);usb_audio_capture(tap,16);}
int main(int argc,char**argv){assert(argc==2);unlink(argv[1]);
 for(unsigned c=0;c<18;++c){tap[c]=source[c];for(unsigned f=0;f<16;++f)source[c][f]=(float)(c+1)/32.f+f/1024.f;}
 struct pcm*p;struct params a;int32_t stock[32]={0};
 assert(!snd_pcm_open(&p,"hw:UAC2Gadget",0,0));setup(p,&a,10);assert(a.channels==2);assert(snd_pcm_writei(p,stock,16)==16);assert(fake_channels==2);snd_pcm_close(p);
 FILE*flag=fopen(argv[1],"w");assert(flag);fclose(flag);
 assert(!snd_pcm_open(&p,"hw:UAC2Gadget",1,0));setup(p,&a,10);assert(a.channels==2);snd_pcm_close(p);
 assert(!snd_pcm_open(&p,"hw:Other",0,0));setup(p,&a,10);assert(a.channels==2);snd_pcm_close(p);
 for(unsigned i=0;i<AM_USB_ALSA_DIAG_COUNT;++i)
     diag_expect(i,0);

 fake_device_channels=18;
 assert(!snd_pcm_open(&p,"hw:UAC2Gadget",0,0));setup(p,&a,10);assert(a.channels==18);fresh();
 fake_result=-EAGAIN;
 assert(snd_pcm_writei(p,stock,16)==-EAGAIN);
 assert(usb_audio_peek(peek,16)==16);

 diag_expect(1,1);
 diag_expect(2,16);
 diag_expect(5,0);
 diag_expect(8,1);

 fake_result=-EPIPE;
 assert(snd_pcm_writei(p,stock,16)==-EPIPE);
 assert(usb_audio_peek(peek,16)==16);

 diag_expect(1,2);
 diag_expect(2,32);
 diag_expect(5,0);
 diag_expect(7,1);

 fake_result=-EIO;
 assert(snd_pcm_writei(p,stock,16)==-EIO);
 assert(usb_audio_peek(peek,16)==16);

 diag_expect(1,3);
 diag_expect(2,48);
 diag_expect(5,0);
 diag_expect(9,1);

 fake_result=7;assert(snd_pcm_writei(p,stock,16)==7);assert(fake_channels==18);assert(usb_audio_peek(peek,16)==9);

 diag_expect(1,4);
 diag_expect(2,64);
 diag_expect(5,7);
 diag_expect(6,1);
 diag_expect(10,0);
 for(unsigned f=0;f<16;++f)for(unsigned c=0;c<18;++c){int32_t v;memcpy(&v,fake_data+(f*18+c)*4,4);assert(v==(int32_t)(source[c][f]*2147483648.));}
 fake_result=1000000;assert(snd_pcm_writei(p,stock,9)==9);assert(!usb_audio_peek(peek,16));

 diag_expect(1,5);
 diag_expect(2,73);
 diag_expect(5,16);
 diag_expect(3,0);
 diag_expect(4,0);
 assert(!snd_pcm_drop(p));assert(snd_pcm_writei(p,stock,16)==16);for(unsigned i=0;i<16*18*4;++i)assert(fake_data[i]==0);
 diag_expect(1,6);
 diag_expect(2,89);
 diag_expect(3,1);
 diag_expect(4,16);
 diag_expect(5,32);
 diag_expect(10,16);

 setup(p,&a,14);fresh();void*planes[2]={source[0],source[1]};assert(snd_pcm_writen(p,planes,16)==16);
 for(unsigned f=0;f<16;++f)for(unsigned c=0;c<18;++c){float v;memcpy(&v,fake_data+(f*18+c)*4,4);assert(v==source[c][f]);}
 diag_expect(1,7);
 diag_expect(2,105);
 diag_expect(5,48);

 /* Invalid writes must never reach ALSA. */
 assert(snd_pcm_writei(p,stock,0)==-EINVAL);
 diag_expect(0,1);
 diag_expect(1,7);

 /* Missing PCM and partial acceptance of fallback frames. */
 fake_result=5;
 assert(snd_pcm_writei(p,stock,16)==5);

 diag_expect(1,8);
 diag_expect(2,121);
 diag_expect(3,2);
 diag_expect(4,32);
 diag_expect(5,53);
 diag_expect(6,2);
 diag_expect(10,21);

 /* EAGAIN during underrun: requested missing frames increase,
  * but accepted fallback frames remain unchanged. */
 fake_result=-EAGAIN;
 assert(snd_pcm_writei(p,stock,16)==-EAGAIN);

 diag_expect(1,9);
 diag_expect(2,137);
 diag_expect(3,3);
 diag_expect(4,48);
 diag_expect(5,53);
 diag_expect(6,2);
 diag_expect(7,1);
 diag_expect(8,2);
 diag_expect(9,1);
 diag_expect(10,21);

 puts("PASS ALSA diagnostics: exact counters, EPIPE, EAGAIN, EIO, partial writes and accepted fallback frames");

 snd_pcm_close(p);unlink(argv[1]);puts("PASS actual ALSA interposition: stereo bypass, capture bypass, 18 real / 2 native channels, S32/float, planar/interleaved, EAGAIN, short writes and reset");
}
