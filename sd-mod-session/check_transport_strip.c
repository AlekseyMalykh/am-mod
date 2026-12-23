#define MPC_MULTI_INPUT_STAGE3 1
#define main header_main
#include "check_headers.c"
#undef main
static unsigned char edit_context[0x1d0],edit_sequence[0x490];
void *note_native_context(void){return edit_context;}
static struct step_transport_view native_view;
static int arranging,independent;
static struct am_arrange_transport_view arrange_view;
int song_ui_arrange_transport_read(struct am_arrange_transport_view*out){if(!independent){memset(out,0,sizeof *out);out->flags=native_view.state&3u;out->recording=(native_view.state&4u)!=0;out->position=(int64_t)native_view.bar*3840+native_view.beat*960;return (native_view.state&3u)==3u;}*out=arrange_view;return (out->flags&3u)==3u;}
static int edit_valid;static int64_t edit_tick_mock,edit_length_mock=7680;static uint64_t edit_serial_mock;
int step_native_edit_progress(int64_t*p,int64_t*d,uint64_t*s){*p=edit_tick_mock;*d=edit_length_mock;*s=edit_serial_mock;return edit_valid;}
static int progress_valid;static int64_t progress_position,progress_duration;
int step_native_transport_progress(int64_t*p,int64_t*d){*p=progress_position;*d=progress_duration;return progress_valid;}
int song_ui_arrange_progress(int64_t*p,int64_t*d){return step_native_transport_progress(p,d);}
void step_native_transport_view(struct step_transport_view*out){*out=native_view;}
int song_ui_arrange_playback(void){return arranging;}
static unsigned strip_boxes,strip_labels,repaints,status_boxes,status_labels;
static char status_values[3][32];
static uint32_t strip_colour;
static int fill_width=-1;
static uint32_t strip_pixels[TRANSPORT_STRIP_NATIVE_HEIGHT][320];
static char playing_text[96],editing_text[96];
static FILE *trace;
static unsigned count_active,count_left,recorder_state;
unsigned record_count_in_active(void){return count_active;}
unsigned record_count_in_left(void){return count_left;}
unsigned sample_record_state(void){return recorder_state;}
static char count_title[96],count_hint[96];
static void strip_rect(void*g,int x,int y,int w,int h){
    if(y==32){assert(h==14&&((x==0&&w==320)||(x==106&&w==1)||(x==213&&w==1)));++status_boxes;return;}
    if(y==74){assert(x==80&&w==160&&h==79);return;}
    (void)g;assert(x==0&&((y==0&&w==320&&(h==TRANSPORT_STRIP_NATIVE_HEIGHT||h==TRANSPORT_STRIP_HEIGHT||h==1))||(y==1&&w>0&&w<=320&&h==2)));++strip_boxes;strip_colour=last_ink;
    for(int row=y;row<y+h;++row)for(int col=0;col<w;++col)strip_pixels[row][col]=last_ink;
    if(y==1)fill_width=w;
    if(trace)fprintf(trace,"R %d %d %d %d %08x\n",x,y,w,h,last_ink);
}
static void strip_label(void*g,const uint64_t*s,int x,int y,int w,int h,int flags,int lines,float scale){
    if(y==32){assert(h==14&&w==102&&x>=2&&x<=216);snprintf(status_values[(unsigned)x/107],32,"%s",(const char*)(uintptr_t)*s);++status_labels;return;}
    if(y>=77){
        assert(x==84&&w==152);
        if(y==77)snprintf(count_title,sizeof count_title,"%s",(const char*)(uintptr_t)*s);
        if(y==132)snprintf(count_hint,sizeof count_hint,"%s",(const char*)(uintptr_t)*s);
        return;
    }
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
    native_view.state=2;fill_width=-1;transport_paint(display,(void*)1);assert(fill_width==320&&strip_colour==0xffffc247u);
    independent=1;native_view.state=2;native_view.sequence=2;arrange_view=(struct am_arrange_transport_view){.flags=3,.position=7200};
    progress_position=7200;fill_width=-1;transport_paint(display,(void*)1);assert(fill_width==240&&strip_colour==0xffffc247u);
    arrange_view.recording=1;transport_paint(display,(void*)1);assert(strip_colour==0xffff4747u&&fill_width==240);
    arrange_view.flags=2;arrange_view.recording=0;fill_width=-1;transport_paint(display,(void*)1);assert(fill_width==240&&strip_colour==0xffffc247u);
    arranging=0;native_view.state=3;progress_position=4800;transport_paint(display,(void*)1);assert(fill_width==160&&strip_colour==0xff42ce88u);
    native_view.state=2;fill_width=-1;transport_paint(display,(void*)1);assert(fill_width==160&&strip_colour==0xff42ce88u);
    assert(transport_strip_width(-1,9600)==-1&&transport_strip_width(0,0)==-1&&transport_strip_width(INT64_MAX/2,INT64_MAX)==160);
    edit_valid=1;edit_tick_mock=240;edit_serial_mock=1;native_view.state=3;progress_position=4800;transport_paint(display,(void*)1);assert(fill_width==160);
    native_view.state=2;edit_tick_mock=0;fill_width=-1;transport_paint(display,(void*)1);assert(fill_width==160&&strip_colour==0xff42ce88u);
    edit_serial_mock=2;edit_tick_mock=960;transport_paint(display,(void*)1);assert(fill_width==40&&strip_colour==0xff42ce88u);
    edit_serial_mock=3;edit_tick_mock=1920;transport_paint(display,(void*)1);assert(fill_width==80&&strip_colour==0xff42ce88u);
    edit_valid=0;transport_paint(display,(void*)1);assert(fill_width==80); 
    char pref[]="/tmp/step-preview-ui-XXXXXX";assert(mkdtemp(pref)&&music_lighting_preferences_open(pref));mod_tab=3;mod_row=2;
    assert(mod_rows()==3&&steppreview_row(mod_row)&&!mod_value()&&!row_disabled(mod_row));mod_change(127,0);assert(mod_value()==1&&music_step_preview());mod_change(0,0);assert(!mod_value());
    assert(!music_status_overlay()&&music_set_status_overlay(1)&&music_status_overlay());
    developer_metrics.count=1;developer_metrics.cpu[0].valid=1;developer_metrics.cpu[0].percent=37;
    developer_metrics.audio_valid=1;developer_metrics.audio_percent=21;developer_metrics.rss_kib=512*1024;
    transport_paint(display,(void*)1);assert(status_boxes==3&&status_labels==3);
    assert(!strcmp(status_values[0],"CPU 37%")&&!strcmp(status_values[1],"AUD 21%")&&!strcmp(status_values[2],"RAM 512M"));
    assert(music_lighting_preferences_open(pref)&&music_status_overlay());
    assert(music_set_status_overlay(0)&&!music_status_overlay());transport_paint(display,(void*)1);assert(status_boxes==3&&status_labels==3);
    assert(!music_set_status_overlay(2));
    assert(music_app_trace()&&music_app_trace_active()&&music_set_app_trace(0)&&!music_app_trace()&&music_app_trace_active());
    assert(music_lighting_preferences_open(pref)&&!music_app_trace());assert(!music_set_app_trace(2));
    assert(music_set_app_trace(1)&&music_app_trace()&&music_app_trace_active()==music_app_trace());
    {char log_path[512];snprintf(log_path,sizeof log_path,"%s/.am-mod-app-trace",pref);assert(!unlink(log_path));}

    char path[512];snprintf(path,sizeof path,"%s/.am-mod-step-preview",pref);assert(!unlink(path));snprintf(path,sizeof path,"%s/.am-mod-status-overlay",pref);assert(!unlink(path)&&!rmdir(pref));
    assert(strip_labels==0);
    count_active=RCI_ARRANGE;count_left=0;arranging=independent=1;arrange_view.flags=3;
    recorder_state=SAMPLE_RECORD_WAITING;transport_paint(display,(void*)1);
    assert(!strcmp(count_title,"Waiting for input")&&!strcmp(count_hint,"Check source / Stop: cancel"));
    count_left=4;transport_paint(display,(void*)1);assert(!strcmp(count_title,"Count-in"));
    count_left=0;arrange_view.flags=2;transport_paint(display,(void*)1);assert(!strcmp(count_title,"Starting..."));
    count_active=0;fclose(trace);puts("PASS transport strip: native source independent of editor, Arrange/Seq/Song/record/stopped colours, no service number, bounded shared-display paint, clock repaint and invalid geometry; count-in versus running transport waiting for input");return 0;
}
