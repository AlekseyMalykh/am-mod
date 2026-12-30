static const char *const arrange_lfo_shapes[]={"Sine","Triangle","Square","Saw up","Saw down"};
static const unsigned arrange_lfo_periods[]={240,480,960,1920,3840,7680,15360};
static const char *const arrange_lfo_rates[]={"1/16","1/8","1/4","1/2","1 bar","2 bars","4 bars"};
enum { ARRANGE_LFO_NEW_LANE=AM_AUTO_MIX_LANES+AM_AUTO_PLUGIN_LANES };
static struct {
    int active,return_menu,configured;
    unsigned lane,index;
    uint64_t epoch,receipt;
    int64_t cursor,length,first,end;
    struct am_auto_plugin_target target;
    struct am_auto_region region;
    const char *status;
} arrange_lfo;
static struct am_auto_point arrange_lfo_points[AM_AUTO_POINT_LIMIT];

static void arrange_targets_open_lfo(unsigned lane);

static int arrange_lfo_busy(void)
{
    if(pt_arr_auto_armed&&pt_arr_auto_armed())return 1;
    if(!arrange_play_state&&(arrange_transport_state()&1u))return 1;
    return !arrange_tempo_allowed();
}

static void arrange_lfo_open(unsigned lane)
{
    struct pt_arrangement song;
    const int editor=arrange_menu==ARRANGE_AUTO_MENU;
    if(arrange_lfo_busy()){say("Stop and disarm automation first");return;}
    if(editor&&!arrange_auto_commit())return;
    if(!pt_arr_info(&song)||song.read_only||song.length<=0){say("Automation unavailable");return;}
    arrange_lfo.active=1;
    arrange_lfo.return_menu=arrange_menu;
    arrange_lfo.configured=0;
    arrange_lfo.epoch=pt_epoch();
    arrange_lfo.receipt=pt_serial();
    arrange_lfo.length=song.length;
    arrange_lfo.cursor=arrange_auto_limit(editor?arrange_auto_editor.cursor:arrange_cursor,0,song.length-1);
    struct arrange_curve_range range=editor?arrange_auto_editor.range:
        arrange_curve_timeline_lane==lane+1?arrange_curve_timeline:(struct arrange_curve_range){0};
    arrange_lfo.first=range.active?arrange_curve_first(range):arrange_lfo.cursor;
    arrange_lfo.first=arrange_auto_limit(arrange_lfo.first,0,song.length-1);
    int64_t end=range.active?arrange_curve_last(range)+1:arrange_lfo.first+3840;
    arrange_lfo.end=arrange_auto_limit(end,arrange_lfo.first+1,song.length);
    arrange_lfo.status=NULL;
    arrange_targets_open_lfo(lane);
}

static int arrange_lfo_same_target(const struct am_auto_plugin_target *a,const struct am_auto_plugin_target *b)
{
    return a->instance==b->instance&&a->kind==b->kind&&a->parameter==b->parameter;
}

static unsigned arrange_lfo_target_lane(const struct am_auto_plugin_target *target)
{
    if(!target->instance)return target->parameter;
    unsigned end=arrange_auto_lane_count();
    for(unsigned lane=AM_AUTO_MIX_LANES;lane<end;++lane){
        struct am_auto_plugin_target info={0};
        if(pt_arr_auto_plugin_info&&pt_arr_auto_plugin_info(lane-AM_AUTO_MIX_LANES,&info)&&
           arrange_lfo_same_target(&info,target))return lane;
    }
    return ARRANGE_LFO_NEW_LANE;
}

static void arrange_lfo_pick(const struct am_auto_plugin_target *target)
{
    if(pt_epoch()!=arrange_lfo.epoch||pt_serial()!=arrange_lfo.receipt){
        arrange_lfo.status="Project changed / reopen LFO";
        return;
    }
    if(arrange_lfo.configured&&arrange_lfo_same_target(&arrange_lfo.target,target)){
        arrange_menu=ARRANGE_AUTO_MENU;
        arrange_lfo.status=NULL;
        return;
    }
    unsigned lane=arrange_lfo_target_lane(target);
    unsigned count=0;
    if(lane<ARRANGE_LFO_NEW_LANE&&(!pt_arr_auto_regions||
        !pt_arr_auto_regions(lane,arrange_auto_view_regions,&count,arrange_lfo.epoch,arrange_lfo.receipt))){
        arrange_lfo.status="Parameter unavailable";
        return;
    }
    unsigned i=arrange_region_at(arrange_auto_view_regions,count,arrange_lfo.cursor);
    arrange_lfo.index=count;
    if(i<count&&arrange_auto_view_regions[i].kind==AM_AUTO_REGION_LFO){
        arrange_lfo.index=i;
        arrange_lfo.region=arrange_auto_view_regions[i];
        arrange_lfo.region.end=arrange_auto_limit(arrange_lfo.region.end,arrange_lfo.region.start+1,arrange_lfo.length);
    }else if(!arrange_lfo.configured){
        arrange_lfo.region=(struct am_auto_region){arrange_lfo.first,arrange_lfo.end,AM_AUTO_REGION_LFO,
            AM_AUTO_SINE,960,0,0,64,64,0};
    }else if(arrange_lfo.region.start!=arrange_lfo.first){
        int64_t duration=arrange_lfo.region.end-arrange_lfo.region.start;
        arrange_lfo.region.start=arrange_lfo.first;
        arrange_lfo.region.end=arrange_auto_limit(arrange_lfo.first+duration,arrange_lfo.first+1,arrange_lfo.length);
        arrange_lfo.region.offset=0;
    }
    arrange_lfo.lane=lane;
    arrange_lfo.target=*target;
    arrange_lfo.configured=1;
    arrange_lfo.status=NULL;
    arrange_menu=ARRANGE_AUTO_MENU;
}

static int arrange_curve_boundary(const struct am_auto_point *points,unsigned count,int64_t tick,
    struct am_auto_point *out)
{
    unsigned next=arrange_curve_lower(points,count,tick);
    if(next<count&&points[next].tick==tick){*out=points[next];return 1;}
    if(!next)return 0;
    struct am_auto_point previous=points[next-1];
    if(previous.curve==AM_AUTO_RELEASE)return 0;
    out->tick=tick;out->curve=previous.curve;
    out->value=next<count?am_auto_value(previous,points[next],tick):previous.value;
    return 1;
}

static int arrange_lfo_flatten(struct am_auto_region *r,struct am_auto_point *points,
    unsigned *count,unsigned lane,int64_t length)
{
    unsigned n=0;
    if(r->start&&arrange_curve_boundary(points,*count,r->start-1,&arrange_lfo_points[n]))++n;
    for(int64_t at=r->start;;){
        if(n>=AM_AUTO_POINT_LIMIT-2)return 0;
        unsigned curve=r->shape==AM_AUTO_SQUARE?AM_AUTO_STEP:AM_AUTO_LINEAR;
        const int64_t phase=(at-r->start+r->offset+(int64_t)r->phase*r->period/128)%r->period;
        int64_t next;
        if(r->shape==AM_AUTO_SQUARE||r->shape==AM_AUTO_TRIANGLE)
            next=at+r->period/2-phase%(r->period/2);
        else if(r->shape==AM_AUTO_SAW_UP||r->shape==AM_AUTO_SAW_DOWN){
            next=at+r->period-1-phase;
            if(next==at){curve=AM_AUTO_STEP;++next;}
        }else next=at+r->period/16;
        if(at==r->end-1)curve=AM_AUTO_STEP;
        arrange_lfo_points[n++]=(struct am_auto_point){at,am_auto_lfo_value(lane,r,(double)at),curve};
        if(at==r->end-1)break;
        at=next<r->end?next:r->end-1;
    }
    if(r->end<length){
        if(!arrange_curve_boundary(points,*count,r->end,&arrange_lfo_points[n]))
            arrange_lfo_points[n]=(struct am_auto_point){r->end,0,AM_AUTO_RELEASE};
        ++n;
    }
    if(!arrange_curve_replace(points,count,arrange_lfo_points,n,0,
        arrange_lfo_points[0].tick,arrange_lfo_points[n-1].tick))return 0;
    *r=(struct am_auto_region){.start=r->start,.end=r->end,.kind=AM_AUTO_REGION_POINTS};
    return 1;
}

static void arrange_lfo_length(char *text,size_t size,const struct am_auto_region *r)
{
    const int64_t ticks=r->end-r->start;
    if(ticks<96||ticks%24)snprintf(text,size,"%lld ticks",(long long)ticks);
    else snprintf(text,size,"%.2f beats",ticks/960.);
}

static void arrange_lfo_knob_text(const struct am_auto_region *r,int shifted,char options[3][24])
{
    if(shifted)snprintf(options[0],sizeof options[0],"%u deg",r->phase*360/128);
    else snprintf(options[0],sizeof options[0],"%s",arrange_lfo_shapes[r->shape]);
    snprintf(options[1],sizeof options[1],"%u%%",(shifted?r->centre:r->depth)*100/127);
    if(shifted){arrange_lfo_length(options[2],sizeof options[2],r);return;}
    for(unsigned i=0;i<sizeof arrange_lfo_periods/sizeof *arrange_lfo_periods;++i)
        if(r->period==arrange_lfo_periods[i]){
            snprintf(options[2],sizeof options[2],"%s",arrange_lfo_rates[i]);return;
        }
    snprintf(options[2],sizeof options[2],"%u ticks",r->period);
}

static const char *arrange_lfo_knob_label(unsigned i,int shifted)
{
    static const char *const labels[2][3]={
        {"K1 Shape","K2 Depth","K3 Period"},
        {"K1 Phase","K2 Centre","K3 Length"}
    };
    return labels[shifted!=0][i];
}

static int arrange_lfo_knob(struct am_auto_region *r,unsigned cc,unsigned value,int shifted,int64_t limit)
{
    if(cc==0x10){
        unsigned *field=shifted?&r->phase:&r->shape;
        unsigned next=shifted?value:value*AM_AUTO_SHAPES/128;
        if(*field==next)return 0;
        *field=next;
    }else if(cc==0x11){
        unsigned *field=shifted?&r->centre:&r->depth;
        if(*field==value)return 0;
        *field=value;
    }else if(cc==0x12&&shifted){
        const int64_t end=arrange_auto_limit(r->start+(1+(int64_t)value*63/127)*3840,r->start+1,limit);
        if(r->end==end)return 0;
        r->end=end;
    }else if(cc==0x12){
        unsigned rate=value*(sizeof arrange_lfo_periods/sizeof *arrange_lfo_periods)/128;
        unsigned period=arrange_lfo_periods[rate];
        if(r->period==period)return 0;
        r->period=period;
        r->offset%=period;
    }else return 0;
    return 1;
}

static int arrange_lfo_control(unsigned cc,unsigned value,int shifted)
{
    if(value>127)return 1;
    arrange_lfo.status=NULL;
    struct am_auto_region *r=&arrange_lfo.region;
    if(cc==DATA_ENCODER){
        int delta=value>64?(int)value-128:value==64?0:(int)value;
        r->end=arrange_auto_limit(r->end+(int64_t)delta*(shifted?1:arrange_grid),
            r->start+1,arrange_lfo.length);
    }else arrange_lfo_knob(r,cc,value,shifted,arrange_lfo.length);
    repaint(screen);return 1;
}

static void arrange_lfo_apply(void)
{
    if(arrange_lfo_busy()){arrange_lfo.status="Stop and disarm automation first";return;}
    if(pt_epoch()!=arrange_lfo.epoch||pt_serial()!=arrange_lfo.receipt){
        arrange_lfo.status="Project changed / reopen LFO";
        return;
    }
    unsigned lane=arrange_lfo.lane;
    int ok=0;
    if(lane==ARRANGE_LFO_NEW_LANE){
        if(pt_arr_auto_add_target_lfo)ok=pt_arr_auto_add_target_lfo(&arrange_lfo.target,&arrange_lfo.region,
            arrange_lfo.epoch,arrange_lfo.receipt,&lane);
    }else{
        uint64_t epoch,receipt;unsigned points=0,regions=0;
        if(!arrange_auto_read(lane,arrange_auto_view_points,&points,arrange_auto_view_regions,
            &regions,&epoch,&receipt)||epoch!=arrange_lfo.epoch||receipt!=arrange_lfo.receipt){
            arrange_lfo.status="Project changed / reopen LFO";
            return;
        }
        if(arrange_lfo.index<regions)arrange_region_remove(arrange_auto_view_regions,&regions,arrange_lfo.index);
        if(!arrange_region_insert(arrange_auto_view_regions,&regions,arrange_lfo.region)){
            arrange_lfo.status="Block overlaps or lane is full";
            return;
        }
        ok=arrange_auto_save(lane,arrange_auto_view_points,points,arrange_auto_view_regions,regions,epoch,receipt);
    }
    if(!ok){arrange_lfo.status="LFO could not be saved / check lane limit";return;}
    arrange_lfo.active=0;
    arrange_tempo_refresh_playback();
    arrange_auto_lane=lane;
    arrange_auto_visible=1;
    arrange_auto_selected=lane+1;
    arrange_curve_timeline_lane=lane+1;
    arrange_curve_timeline=(struct arrange_curve_range){0};
    arrange_cursor=arrange_lfo.region.start;
    arrange_menu=0;
    if(arrange_lfo.return_menu==ARRANGE_AUTO_MENU)arrange_auto_open();
    say("LFO applied / one Undo / save project");
}

static int arrange_lfo_button(unsigned code,int shifted)
{
    if(code==B1||(code==B2&&shifted)){arrange_lfo.status=NULL;arrange_menu=ARRANGE_AUTO_TARGETS;}
    else if(code==B3)arrange_lfo_apply();
    repaint(screen);return 1;
}

static void arrange_lfo_paint(void *g)
{
    const struct am_auto_region *r=&arrange_lfo.region;
    char length[40],status[80],options[3][24];
    arrange_lfo_length(length,sizeof length,r);
    int shifted=atomic_load(&export_shift);
    arrange_lfo_knob_text(r,shifted,options);
    colour(g,0xff000000u);rect(g,0,0,320,240);
    colour(g,0xffffffffu);AM_UI_NATIVE_BUTTONS(g);text(g,"Back",0,4,106,25,13);text(g,"Save LFO",214,4,106,25,13);
    if(shifted)text(g,"Parameters",107,4,106,25,13);
    colour(g,0xffffc247u);text_at(g,arrange_lfo.target.label,6,31,308,22,14,0x21);
    colour(g,0xffc7d7deu);text_at(g,"LFO 2/2  Shape and length",6,51,308,12,10,0x21);
    colour(g,0xff17232du);rect(g,10,64,300,103);
    colour(g,0xff6ecfeau);int prev=-1;
    for(int x=0;x<300;++x){
        float value=am_auto_lfo_value(AM_AUTO_MIX_LANES,r,r->start+x*r->period/150.);
        int y=161-(int)lroundf(value*91.f);
        int top=prev>=0&&prev<y?prev:y,bottom=prev>y?prev:y;
        rect(g,10+x,top,1,bottom-top+1);prev=y;
    }
    colour(g,0xffc7d7deu);
    snprintf(status,sizeof status,"DATA Length  %s  /  Shift for fine",length);
    text(g,arrange_lfo.status?arrange_lfo.status:status,4,175,312,19,11);
    for(unsigned i=0;i<3;++i){
        AM_UI_COMPACT_K(g,i,arrange_lfo_knob_label(i,shifted),options[i],0);
    }
}
