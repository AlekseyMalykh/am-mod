#include "src/spectrum_trace.h"
#include <assert.h>
#include <stdio.h>

static int calls,got_y,got_height;
static void capture(void *user,int x,int y,int width,int height,uint32_t ink)
{
    (void)user;
    assert(x>=20&&x<40&&width==1&&y>=10&&y+height<=30&&height>0);
    assert(ink==0xff5a4419u);
    ++calls;got_y=y;got_height=height;
}
int main(void)
{
    struct resample_painter painter={NULL,capture,NULL};
    int previous=-1;
    spectrum_trace_column(&painter,20,10,20,-36,&previous,0xff5a4419u);
    assert(calls==1&&got_y==20&&got_height==1);
    spectrum_trace_column(&painter,21,10,20,-18,&previous,0xff5a4419u);
    assert(calls==2&&got_y==15&&got_height==6); /* connected, no floor fill */
    spectrum_trace_column(&painter,22,10,20,-18,&previous,0xff5a4419u);
    assert(calls==3&&got_height==1); /* flat spectrum remains a thin line */
    spectrum_trace_column(&painter,23,10,20,-96,&previous,0xff5a4419u);
    assert(calls==3&&previous==-1);
    spectrum_trace_column(&painter,24,10,20,-6,&previous,0xff5a4419u);
    assert(calls==4&&got_height==1); /* no bridge across silence */
    const float silent[]={-72,-100,NAN,INFINITY,-INFINITY};
    for(unsigned i=0;i<sizeof(silent)/sizeof(silent[0]);++i)
        spectrum_trace_column(&painter,25+(int)i,10,20,silent[i],&previous,0xff5a4419u);
    assert(calls==4&&previous==-1);
    spectrum_trace_column(&painter,30,10,20,12,&previous,0xff5a4419u);
    assert(calls==5&&got_y==10&&got_height==1);
    previous=500;
    spectrum_trace_column(&painter,31,10,20,-36,&previous,0xff5a4419u);
    assert(calls==6&&got_y==20&&got_height==1);
    previous=-1;
    spectrum_trace_column(&painter,32,10,1,0,&previous,0xff5a4419u);
    assert(calls==7&&got_y==10&&got_height==1);
    spectrum_trace_column(&painter,33,10,0,0,&previous,0xff5a4419u);
    assert(calls==7&&previous==-1);
    puts("PASS connected spectrum line: no fill, gaps, silence, clipping and bounds");
}
