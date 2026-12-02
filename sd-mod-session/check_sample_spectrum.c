#include "src/pad_eq.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static FILE *trace;
static unsigned segments;
static int previous_x,previous_y;
static void rect(void *user,int x,int y,int w,int h,uint32_t colour)
{
    (void)user;
    assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240);
    if(colour==0xff5a4419u){
        assert(w==1);
        if(!segments||x!=previous_x+1)assert(h==1);
        else assert(y<=previous_y&&y+h>previous_y);
        /* The endpoint of this segment becomes the next column's anchor. */
        if(h==1)previous_y=y;
        else previous_y=y==previous_y?y+h-1:y;
        previous_x=x;++segments;
    }
    if(trace)fprintf(trace,"R %d %d %d %d %08x\n",x,y,w,h,colour);
}
static void text(void *user,const char *s,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre)
{
    (void)user;
    if(trace)fprintf(trace,"T %d %d %d %d %u %08x %d %s\n",x,y,w,h,size,colour,centre,s);
}
int main(int argc,char **argv)
{
    float left[4096],right[4096],*channels[]={left,right};
    struct resample_painter painter={NULL,rect,text};
    for(unsigned i=0;i<4096;++i)left[i]=right[i]=.3f*sinf(i*.05f)+.12f*sinf(i*.37f);
    pad_eq_spectrum_watch(0);
    pad_eq_spectrum_capture(0,channels,2,4096,48000);
    if(argc>1){trace=fopen(argv[1],"w");assert(trace);}
    pad_eq_paint(pad_eq_default(),0,0,0,0,&painter);
    if(trace){fclose(trace);trace=NULL;}
    assert(segments>10);
    for(unsigned i=0;i<100;++i){segments=0;pad_eq_spectrum_paint(0,0,15,94,289,94,0xff5a4419u,&painter);}
    assert(!segments&&!pad_eq_spectrum_dirty());
    segments=0;pad_eq_spectrum_paint(1,0,15,94,289,94,0xff5a4419u,&painter);
    assert(!segments&&pad_eq_spectrum_wanted(1));
    puts("PASS Sample spectrum: real PCM FFT draws a connected line, silence decays, pad switch clears history");
}
