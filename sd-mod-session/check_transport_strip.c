#define main header_main
#include "check_headers.c"
#undef main
static unsigned char edit_context[0x1d0],edit_sequence[0x490];
void *note_native_context(void){return edit_context;}
static struct step_transport_view native_view;
static int arranging;
static int progress_valid;static int64_t progress_position,progress_duration;
int step_native_transport_progress(int64_t*p,int64_t*d){*p=progress_position;*d=progress_duration;return progress_valid;}
int song_ui_arrange_progress(int64_t*p,int64_t*d){return step_native_transport_progress(p,d);}
void step_native_transport_view(struct step_transport_view*out){*out=native_view;}
int song_ui_arrange_playback(void){return arranging;}
static unsigned strip_boxes,strip_labels,repaints;
static uint32_t strip_colour;
static int fill_width=-1;
static uint32_t strip_pixels[TRANSPORT_STRIP_NATIVE_HEIGHT][320];
static char playing_text[96],editing_text[96];
static FILE *trace;
static void strip_rect(void*g,int x,int y,int w,int h){
    (void)g;assert(x==0&&((y==0&&w==320&&(h==TRANSPORT_STRIP_NATIVE_HEIGHT||h==TRANSPORT_STRIP_HEIGHT||h==1))||(y==1&&w>0&&w<=320&&h==2)));++strip_boxes;strip_colour=last_ink;
    for(int row=y;row<y+h;++row)for(int col=0;col<w;++col)strip_pixels[row][col]=last_ink;
    if(y==1)fill_width=w;
    if(trace)fprintf(trace,"R %d %d %d %d %08x\n",x,y,w,h,last_ink);
}
static void strip_label(void*g,const uint64_t*s,int x,int y,int w,int h,int flags,int lines,float scale){
    (void)g;(void)flags;(void)lines;(void)scale;assert(y==0&&h==TRANSPORT_STRIP_HEIGHT&&x>=0&&x+w<=320);
    char *dest=x<200?playing_text:editing_text;snprintf(dest,96,"%s",(const char*)(uintptr_t)*s);++strip_labels;
    if(trace)fprintf(trace,"T %d %d %d %d %08x 8 @24 %s\n",x,y,w,h,last_ink,dest);
}
static void strip_repaint(void*p,uint64_t xy,uint64_t wh){(void)p;assert(!xy&&wh==((uint64_t)TRANSPORT_STRIP_NATIVE_HEIGHT<<32|320u));++repaints;}
int main(int argc,char**argv){
    assert(argc==2);trace=fopen(argv[1],"w");assert(trace);
    void *memory=mmap(NULL,0x1200000,7,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(memory!=MAP_FAILED);base=(uintptr_t)memory;
    stub(0x102d5e0,ink);stub(0xf535c0,string_make);stub(0xf0a290,discard);
    stub(0x1082810,font_make);stub(0x102dca0,font_use);stub(0x1070d60,discard);
    stub(0x102e000,strip_rect);stub(0x10817b0,strip_label);stub(0x1149880,strip_repaint);
    static unsigned char display[0x100];FIELD(display,0,uintptr_t)=base+0x6e17160;FIELD(display,0x28,int)=320;FIELD(display,0x2c,int)=240;
    FIELD(edit_context,0x1c8,void*)=edit_sequence;FIELD(edit_sequence,0x480,int)=1;
    native_view=(struct step_transport_view){3,1,127,8,2,32640};arranging=1;
    for(int row=0;row<TRANSPORT_STRIP_NATIVE_HEIGHT;++row)for(int col=0;col<320;++col)strip_pixels[row][col]=0xff42ce88u;
    transport_paint(display,(void*)1);assert(strip_boxes==2&&strip_labels==0&&strip_colour==0xffffc247u);
    for(int row=3;row<TRANSPORT_STRIP_NATIVE_HEIGHT;++row)for(int col=0;col<320;++col)assert(strip_pixels[row][col]==0xff242930u);
    assert(TRANSPORT_STRIP_HEIGHT==3);
    FIELD(edit_sequence,0x480,int)=6;transport_paint(display,(void*)1);
    assert(strip_colour==0xffffc247u&&strip_labels==0);
    arranging=0;native_view.song=0;native_view.sequence=2;transport_paint(display,(void*)1);
    assert(strip_colour==0xff42ce88u);
    native_view.state=7;transport_paint(display,(void*)1);assert(strip_colour==0xffff4747u);
    native_view.state=2;transport_paint(display,(void*)1);assert(strip_colour==0xff242930u);
    FIELD(edit_sequence,0x480,int)=127;transport_paint(display,(void*)1);assert(!strstr(playing_text,"128")&&!strstr(editing_text,"128"));
    struct transport_strip v;transport_strip_format(&v,&native_view,0,1,1);assert(v.background==0xffff4747u&&!strcmp(v.playing,"REC Input"));
    music_ui_transport_tick();assert(repaints==1);transport_display=NULL;music_ui_transport_tick();assert(repaints==1);
    unsigned boxes_before=strip_boxes;FIELD(display,0x28,int)=640;transport_paint(display,(void*)1);assert(strip_boxes==boxes_before);
    FIELD(display,0x28,int)=320;native_view.state=3;progress_valid=1;progress_duration=9600;
    progress_position=4800;fill_width=-1;transport_paint(display,(void*)1);assert(fill_width==160&&strip_colour==0xff42ce88u);
    FIELD(edit_sequence,0x480,int)=42;transport_paint(display,(void*)1);assert(fill_width==160);
    progress_position=0;fill_width=-1;transport_paint(display,(void*)1);assert(fill_width==-1&&strip_colour==0xff42ce88u);
    arranging=1;progress_position=7200;transport_paint(display,(void*)1);assert(fill_width==240&&strip_colour==0xffffc247u);
    for(int row=0;row<TRANSPORT_STRIP_NATIVE_HEIGHT;++row)for(int col=0;col<320;++col)assert(strip_pixels[row][col]!=0xff42ce88u);
    native_view.state=7;progress_position=9600;transport_paint(display,(void*)1);assert(fill_width==320&&strip_colour==0xffff4747u);
    progress_position=10000;transport_paint(display,(void*)1);assert(fill_width==320);
    native_view.state=2;fill_width=-1;transport_paint(display,(void*)1);assert(fill_width==-1&&strip_colour==0xff242930u);
    assert(transport_strip_width(-1,9600)==-1&&transport_strip_width(0,0)==-1&&transport_strip_width(INT64_MAX/2,INT64_MAX)==160);
    assert(strip_labels==0);fclose(trace);puts("PASS transport strip: native source independent of editor, Arrange/Seq/Song/record/stopped colours, no service number, bounded shared-display paint, clock repaint and invalid geometry");return 0;
}
