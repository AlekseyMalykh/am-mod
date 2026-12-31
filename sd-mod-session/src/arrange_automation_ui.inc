/* UI owner. One lane is edited as a draft and submitted as one Store change. */
#include "mixer_model.h"
#include "external_plugin_runtime.h"
#include "fx_automation.h"
#include "fx_catalog.h"
#pragma weak fx_catalog_find
#pragma weak fx_catalog_parameter_label
#pragma weak fx_own_is
#pragma weak fx_own_retired
#pragma weak pt_arr_auto_points
#pragma weak pt_arr_auto_recorded_lanes
#pragma weak pt_arr_auto_muted_lanes
#pragma weak pt_arr_auto_toggle_mute
#pragma weak pt_arr_auto_set
#pragma weak pt_arr_auto_regions
#pragma weak pt_arr_auto_edit
#pragma weak pt_arr_auto_add_target
#pragma weak pt_arr_auto_add_target_lfo
#pragma weak pt_arr_auto_clear
#pragma weak pt_arr_auto_muted_curves
#pragma weak pt_arr_auto_toggle_curve_mute
#pragma weak pt_arr_row_order
#pragma weak pt_arr_row_move
extern int am_automation_reset_parameter(unsigned,const struct am_auto_plugin_target*) __attribute__((weak));
#pragma weak pt_arr_auto_plugin_count
#pragma weak pt_arr_auto_plugin_info
extern int sample_record_mix_snapshot(struct mixer_project*,int*) __attribute__((weak));

#include "arrange_curve_edit.inc"

static struct {
    struct am_auto_point points[AM_AUTO_POINT_LIMIT];
    struct am_auto_region regions[AM_AUTO_REGION_LIMIT];
    unsigned region_count;
    uint64_t epoch,receipt;
    int64_t cursor,length,left,span;
    unsigned lane,lanes,count,original_count,original_regions,dirty,move,resize;
    unsigned data_held,data_turned,data_shifted;
    struct am_auto_plugin_target plugin;
    int selected;
    struct arrange_curve_range range;
    struct arrange_curve_move move_points;
    const char *status;
} arrange_auto_editor;

enum { ARRANGE_AUTO_MENU=22, ARRANGE_AUTO_PICKER=23, ARRANGE_AUTO_TARGETS=24, AUTO_GRAPH_X=40, AUTO_GRAPH_WIDTH=270,
       AUTO_GRAPH_TOP=66, AUTO_GRAPH_BOTTOM=175 };

/* The visible lane is independent of the editor draft. */
static unsigned arrange_auto_picker_index,arrange_auto_picker_count;
static const char*arrange_auto_picker_status;
static void arrange_auto_lane_paint_for(void*,int,int,unsigned,int);
static unsigned arrange_auto_picker_lanes[AM_AUTO_MIX_LANES+AM_AUTO_PLUGIN_LANES];
static unsigned arrange_auto_picker_points[AM_AUTO_MIX_LANES+AM_AUTO_PLUGIN_LANES];
static unsigned arrange_auto_picker_regions[AM_AUTO_MIX_LANES+AM_AUTO_PLUGIN_LANES];
static struct am_auto_point arrange_auto_view_points[AM_AUTO_POINT_LIMIT];

static struct am_auto_region arrange_auto_view_regions[AM_AUTO_REGION_LIMIT];
static unsigned arrange_auto_view_region_count;

/* A curve without a region is selected as a lane; regions have their own bounds. */
struct arrange_auto_item { unsigned lane,kind; int64_t start,end; };
static struct arrange_auto_item arrange_auto_items[512];
static unsigned arrange_auto_item_count,arrange_auto_single;
static uint64_t arrange_auto_selection_receipt;
static void arrange_auto_selection_clear(void)
{
    arrange_auto_item_count=arrange_auto_single=0;
}
static void arrange_auto_selection_validate(void)
{
    if(arrange_auto_selection_receipt!=pt_serial())arrange_auto_selection_clear();
}
static int arrange_auto_item_equal(struct arrange_auto_item a,struct arrange_auto_item b)
{
    return a.lane==b.lane&&a.kind==b.kind&&a.start==b.start&&a.end==b.end;
}
static unsigned arrange_auto_item_find(struct arrange_auto_item item)
{
    unsigned i=0;
    while(i<arrange_auto_item_count&&!arrange_auto_item_equal(arrange_auto_items[i],item))++i;
    return i;
}
static struct arrange_auto_item arrange_auto_region_item(unsigned lane,const struct am_auto_region *r)
{
    return (struct arrange_auto_item){lane,r->kind+1,r->start,r->end};
}


static int arrange_auto_read(unsigned lane,struct am_auto_point *points,unsigned *count,
    struct am_auto_region *regions,unsigned *size,uint64_t *epoch,uint64_t *receipt)
{
    *size=0;
    return pt_arr_auto_points&&pt_arr_auto_points(lane,points,AM_AUTO_POINT_LIMIT,count,epoch,receipt)&&
        (!pt_arr_auto_regions||pt_arr_auto_regions(lane,regions,size,*epoch,*receipt));
}

static int arrange_auto_item_at_cursor(struct arrange_auto_item *item)
{
    unsigned count;uint64_t epoch,receipt;
    unsigned lane=arrange_auto_selected-1;
    if(!arrange_auto_read(lane,arrange_auto_view_points,&count,arrange_auto_view_regions,
        &arrange_auto_view_region_count,&epoch,&receipt))return 0;
    unsigned i=arrange_region_at(arrange_auto_view_regions,arrange_auto_view_region_count,arrange_cursor);
    *item=i<arrange_auto_view_region_count?arrange_auto_region_item(lane,&arrange_auto_view_regions[i]):
        (struct arrange_auto_item){lane,0,0,0};
    unsigned next=arrange_curve_lower(arrange_auto_view_points,count,arrange_cursor+1);
    return i<arrange_auto_view_region_count||(next&&arrange_auto_view_points[next-1].curve!=AM_AUTO_RELEASE);
}

static int arrange_auto_save(unsigned lane,const struct am_auto_point *points,unsigned count,
    const struct am_auto_region *regions,unsigned size,uint64_t epoch,uint64_t receipt)
{
    if(pt_arr_auto_edit)return pt_arr_auto_edit(lane,points,count,regions,size,epoch,receipt);
    return !size&&pt_arr_auto_set&&pt_arr_auto_set(lane,points,count,epoch,receipt);
}

static unsigned arrange_auto_lane_count(void)
{
    return AM_AUTO_MIX_LANES+(pt_arr_auto_plugin_count?pt_arr_auto_plugin_count():0);
}

static void arrange_auto_label(unsigned lane,char *out,size_t size)
{
    if(lane<AM_AUTO_MIX_LANES){
        snprintf(out,size,"Track %c / %s",'A'+lane/AM_AUTO_FIELDS,
                 lane%AM_AUTO_FIELDS==AM_AUTO_PAN?"Pan":"Level");
    }else{
        struct am_auto_plugin_target target={0};
        if(pt_arr_auto_plugin_info&&pt_arr_auto_plugin_info(lane-AM_AUTO_MIX_LANES,&target))
            snprintf(out,size,"%s",target.label);
        else snprintf(out,size,"Parameter unavailable");
    }
}

static unsigned arrange_auto_view_read(unsigned lane)
{
    unsigned count=0;uint64_t epoch,receipt;
    if(!arrange_auto_read(lane,arrange_auto_view_points,&count,arrange_auto_view_regions,
        &arrange_auto_view_region_count,&epoch,&receipt))return 0;
    return count;
}

/* Recorded parameters are listed first; empty Mixer lanes remain available
 * for manual curve creation. Merely viewing never changes the project. */
static void arrange_auto_picker_refresh(void)
{
    unsigned lanes=arrange_auto_lane_count();
    arrange_auto_picker_count=0;
    for(unsigned lane=0;lane<lanes;++lane){
        arrange_auto_picker_points[lane]=arrange_auto_view_read(lane);
        arrange_auto_picker_regions[lane]=arrange_auto_view_region_count;
    }
    for(unsigned pass=0;pass<2;++pass)
        for(unsigned lane=0;lane<lanes;++lane)
            if(((arrange_auto_picker_points[lane]+arrange_auto_picker_regions[lane])==0)==(pass!=0))
                arrange_auto_picker_lanes[arrange_auto_picker_count++]=lane;
    arrange_auto_picker_index=0;
    for(unsigned i=0;i<arrange_auto_picker_count;++i)
        if(arrange_auto_picker_lanes[i]==arrange_auto_lane)arrange_auto_picker_index=i;
}

static void arrange_auto_select_recorded(void)
{
    uint32_t mask=pt_arr_auto_recorded_lanes?pt_arr_auto_recorded_lanes():0;
    if(mask&&!(mask&(UINT32_C(1)<<arrange_auto_lane)))arrange_auto_lane=(unsigned)__builtin_ctz(mask);
}

static void arrange_auto_picker_open(void)
{
    arrange_auto_picker_status=NULL;
    arrange_auto_picker_refresh();
    arrange_menu=ARRANGE_AUTO_PICKER;
}

static int64_t arrange_auto_limit(int64_t value,int64_t low,int64_t high)
{
    return value<low?low:value>high?high:value;
}

static int arrange_auto_busy(void)
{
    return arrange_play_state||(arrange_transport_state()&5u)||
           (pt_arr_auto_armed&&pt_arr_auto_armed());
}

static int64_t arrange_auto_span(int64_t span)
{
    const int64_t length=arrange_auto_editor.length;
    return arrange_auto_limit(span,length<240?length:240,length);
}

static void arrange_auto_focus(void)
{
    int64_t left=arrange_auto_editor.left,at=arrange_auto_editor.cursor,span=arrange_auto_editor.span;
    if(at<left||at>=left+span)left=at-span/2;
    arrange_auto_editor.left=arrange_auto_limit(left,0,arrange_auto_editor.length-span);
}

static unsigned arrange_auto_lower(int64_t tick)
{
    unsigned first=0,last=arrange_auto_editor.count;
    while(first<last){
        unsigned middle=first+(last-first)/2;
        if(arrange_auto_editor.points[middle].tick<tick)first=middle+1;
        else last=middle;
    }
    return first;
}

static void arrange_auto_select_cursor(void)
{
    unsigned index=arrange_auto_lower(arrange_auto_editor.cursor);
    arrange_auto_editor.selected=index<arrange_auto_editor.count&&
        arrange_auto_editor.points[index].tick==arrange_auto_editor.cursor?(int)index:-1;
}

static int arrange_auto_load(unsigned lane)
{
    struct am_auto_plugin_target plugin={0};
    if(lane>=AM_AUTO_MIX_LANES&&(!pt_arr_auto_plugin_info||
        !pt_arr_auto_plugin_info(lane-AM_AUTO_MIX_LANES,&plugin)))return 0;
    if(!arrange_auto_read(lane,arrange_auto_editor.points,&arrange_auto_editor.count,
            arrange_auto_editor.regions,&arrange_auto_editor.region_count,
            &arrange_auto_editor.epoch,&arrange_auto_editor.receipt))return 0;
    arrange_auto_editor.original_count=arrange_auto_editor.count;
    arrange_auto_editor.original_regions=arrange_auto_editor.region_count;
    arrange_auto_editor.lane=lane;
    arrange_auto_lane=lane;
    arrange_auto_editor.plugin=plugin;
    arrange_auto_editor.move=arrange_auto_editor.resize=0;
    arrange_auto_editor.range=(struct arrange_curve_range){0};
    arrange_auto_editor.move_points=(struct arrange_curve_move){0};
    arrange_auto_select_cursor();
    return 1;
}

static void arrange_auto_open(void)
{
    struct pt_arrangement song;
    if(arrange_auto_busy()){say("Stop and disarm automation first");return;}
    if(!pt_arr_info(&song)||song.read_only||song.length<=0){say("Automation unavailable");return;}
    arrange_auto_editor.length=song.length;
    arrange_auto_editor.cursor=arrange_auto_limit(arrange_cursor,0,song.length-1);
    arrange_auto_editor.span=arrange_auto_span(arrange_span);
    arrange_auto_editor.left=arrange_left;
    arrange_auto_editor.dirty=0;
    arrange_auto_editor.status=NULL;
    arrange_auto_editor.lanes=arrange_auto_lane_count();
    unsigned lane=arrange_auto_lane<arrange_auto_editor.lanes?arrange_auto_lane:0;
    if(!arrange_auto_load(lane)){say("Automation unavailable");return;}
    if((arrange_auto_editor.count||arrange_auto_editor.region_count)&&arrange_curve_timeline_lane==lane+1)arrange_auto_editor.range=arrange_curve_timeline;
    arrange_auto_focus();
    arrange_menu=ARRANGE_AUTO_MENU;
}

static float arrange_auto_base(unsigned lane)
{
    struct mixer_project project;
    int pending=0;
    if(!sample_record_mix_snapshot||!sample_record_mix_snapshot(&project,&pending)||pending)return 0;
    const struct mixer_mix *mix=&project.track[lane/AM_AUTO_FIELDS].mix;
    return lane%AM_AUTO_FIELDS==AM_AUTO_PAN?mix->pan:mix->level_db;
}

static void arrange_auto_insert(void)
{
    const int64_t at=arrange_auto_editor.cursor;
    unsigned index=arrange_auto_lower(at),count=arrange_auto_editor.count;
    struct am_auto_point *points=arrange_auto_editor.points;
    if(index<count&&points[index].tick==at){
        arrange_auto_editor.range=(struct arrange_curve_range){0};
        arrange_auto_editor.selected=(int)index;
        arrange_auto_editor.status="K2 value / Shift+DATA to add elsewhere";
        return;
    }
    if(count==AM_AUTO_POINT_LIMIT){arrange_auto_editor.status="Point limit";return;}
    const unsigned step=am_auto_target_step(arrange_auto_editor.plugin.kind,arrange_auto_editor.plugin.parameter);
    struct am_auto_point point={at,0,step?AM_AUTO_STEP:AM_AUTO_LINEAR};
    if(index){
        const struct am_auto_point left=points[index-1];
        point.curve=left.curve;
        point.value=index<count?am_auto_value(left,points[index],at):left.value;
        if(left.curve==AM_AUTO_RELEASE){point.curve=AM_AUTO_LINEAR;point.value=arrange_auto_editor.plugin.instance?0:arrange_auto_base(arrange_auto_editor.lane);}
    }else if(arrange_auto_editor.plugin.instance)point.value=count?points[0].value:0;
    else point.value=arrange_auto_base(arrange_auto_editor.lane);
    if(step&&point.curve!=AM_AUTO_RELEASE)point.curve=AM_AUTO_STEP;
    memmove(points+index+1,points+index,(count-index)*sizeof *points);
    arrange_auto_editor.range=(struct arrange_curve_range){0};
    points[index]=point;
    arrange_auto_editor.count=count+1;
    arrange_auto_editor.selected=(int)index;
    arrange_auto_editor.dirty=1;
}

static void arrange_auto_delete(void)
{
    unsigned first,last;
    struct am_auto_point *points=arrange_auto_editor.points;
    arrange_curve_indices(points,arrange_auto_editor.count,arrange_auto_editor.range,
        arrange_auto_editor.cursor,&first,&last);
    unsigned i=arrange_region_at(arrange_auto_editor.regions,arrange_auto_editor.region_count,
        arrange_auto_editor.cursor);
    if(!arrange_auto_editor.range.active&&i<arrange_auto_editor.region_count&&
       arrange_auto_editor.regions[i].kind==AM_AUTO_REGION_LFO){
        arrange_region_remove(arrange_auto_editor.regions,&arrange_auto_editor.region_count,i);
        arrange_auto_editor.dirty=1;
        return;
    }
    if(first==last)return;
    memmove(points+first,points+last,(arrange_auto_editor.count-last)*sizeof *points);
    arrange_auto_editor.count-=last-first;
    arrange_auto_editor.range=(struct arrange_curve_range){0};
    arrange_auto_editor.selected=-1;
    arrange_auto_editor.move=0;
    arrange_auto_editor.dirty=1;
}

/* Navigation commits the draft once, keeping the editor open on failure. */
static int arrange_auto_commit(void)
{
    if(!arrange_auto_editor.dirty)return 1;
    int clear=!arrange_auto_editor.count&&!arrange_auto_editor.region_count&&
        (arrange_auto_editor.original_count||arrange_auto_editor.original_regions);
    if(arrange_auto_busy()||!arrange_auto_save(arrange_auto_editor.lane,
        arrange_auto_editor.points,arrange_auto_editor.count,arrange_auto_editor.regions,
        arrange_auto_editor.region_count,arrange_auto_editor.epoch,arrange_auto_editor.receipt)){
        arrange_auto_editor.status="Save failed / Shift+Back discard";
        return 0;
    }
    arrange_auto_editor.dirty=0;
    arrange_auto_editor.receipt=pt_serial();
    arrange_auto_editor.original_count=arrange_auto_editor.count;
    arrange_auto_editor.original_regions=arrange_auto_editor.region_count;
    arrange_curve_timeline_lane=arrange_auto_editor.lane+1;
    arrange_curve_timeline=arrange_auto_editor.range;
    say(clear?"Curve cleared / one Undo / save project":"Curve saved / one Undo / save project");
    return 1;
}

#include "arrange_lfo_ui.inc"

static unsigned arrange_auto_lfo_index(void)
{
    unsigned count=arrange_auto_editor.region_count;
    if(arrange_auto_editor.range.active)return count;
    unsigned i=arrange_region_at(arrange_auto_editor.regions,count,arrange_auto_editor.cursor);
    return i<count&&arrange_auto_editor.regions[i].kind==AM_AUTO_REGION_LFO?i:count;
}

static int64_t arrange_auto_lfo_limit(unsigned index)
{
    int64_t length=arrange_auto_editor.length;
    return index+1<arrange_auto_editor.region_count?
        arrange_auto_limit(arrange_auto_editor.regions[index+1].start,1,length):length;
}

static void arrange_auto_lfo_changed(const struct am_auto_region *r)
{
    arrange_auto_editor.cursor=arrange_auto_limit(arrange_auto_editor.cursor,r->start,r->end-1);
    arrange_auto_editor.dirty=1;
    arrange_auto_select_cursor();
    arrange_auto_focus();
}

static void arrange_auto_inline_sync(void)
{
    if(!arrange_inline_editor)return;
    arrange_cursor=arrange_auto_editor.cursor;
    arrange_left=arrange_auto_editor.left;
    arrange_span=arrange_auto_editor.span;
}

static int arrange_auto_data_release(void)
{
    if(!arrange_auto_editor.data_held)return 0;
    arrange_auto_editor.data_held=0;
    if(arrange_menu!=ARRANGE_AUTO_MENU||arrange_lfo.active)return 1;
    if(arrange_auto_editor.data_turned)arrange_auto_editor.range.extending=0;
    else if(arrange_auto_editor.data_shifted){
        arrange_auto_editor.move=0;
        arrange_curve_select(&arrange_auto_editor.range,arrange_auto_editor.cursor);
    }else if(arrange_auto_editor.range.active)arrange_auto_editor.range=(struct arrange_curve_range){0};
    else if(arrange_auto_editor.selected>=0)arrange_auto_editor.move^=1u;
    repaint(screen);return 1;
}

static int arrange_auto_button(unsigned code,int shifted)
{
    if(arrange_lfo.active)return arrange_lfo_button(code,shifted);
    if(code==B3&&!arrange_auto_editor.move_points.held){
        arrange_lfo_open(arrange_auto_editor.lane);repaint(screen);return 1;
    }
    if(code==B1){
        arrange_auto_editor.data_held=arrange_auto_editor.move_points.held=0;
        const int reveal=!shifted&&arrange_auto_editor.dirty&&arrange_auto_editor.plugin.kind==AM_AUTO_PERFORMANCE;
        if(!shifted&&!arrange_auto_commit()){repaint(screen);return 1;}
        arrange_auto_editor.dirty=0;
        arrange_auto_inline_sync();
        arrange_inline_editor=0;arrange_menu=0;
        if(reveal){
            arrange_auto_selection_clear();
            arrange_selected=arrange_multi_count=arrange_range=0;
            if(arrange_auto_editor.count||arrange_auto_editor.region_count){
                arrange_auto_visible=1;
                arrange_auto_selected=arrange_auto_editor.lane+1;
                arrange_cursor=arrange_auto_editor.cursor;
            }else if(arrange_auto_selected==arrange_auto_editor.lane+1)arrange_auto_selected=0;
            arrange_tick();
        }
        repaint(screen);return 1;
    }
    if(arrange_auto_editor.move_points.held&&code!=0x0b)return 1;
    arrange_auto_editor.status=NULL;
    unsigned lfo=arrange_auto_lfo_index();
    if(lfo<arrange_auto_editor.region_count&&
       (!shifted&&(code==B2||(code==0x6f&&arrange_auto_editor.resize)))){
        arrange_auto_editor.resize^=1u;
        repaint(screen);return 1;
    }
    if(code!=PLUS&&code!=MINUS)arrange_auto_editor.resize=0;
    if(code==PLUS||code==MINUS){
        int64_t span=arrange_auto_editor.span;
        span=arrange_auto_span(code==PLUS?span/2:span*2);
        arrange_auto_editor.span=span;
        arrange_auto_editor.left=arrange_auto_editor.cursor-span/2;
        arrange_auto_focus();
    }else if(code==0x09){
        if(shifted)arrange_auto_editor.status=arrange_region_copy(arrange_auto_editor.regions,arrange_auto_editor.region_count,arrange_auto_editor.points,arrange_auto_editor.count,
            arrange_auto_editor.range,arrange_auto_editor.cursor,arrange_auto_editor.lane,arrange_auto_editor.epoch)?
            "Move DATA to destination / Shift+B2 Paste":"Select points or a block";
        else arrange_auto_delete();
    }else if(code==B2){
        if(shifted){
            if(arrange_region_paste(arrange_auto_editor.regions,&arrange_auto_editor.region_count,arrange_auto_editor.points,&arrange_auto_editor.count,arrange_auto_editor.lane,
                arrange_auto_editor.epoch,arrange_auto_editor.cursor,arrange_auto_editor.length,&arrange_auto_editor.range)){
                arrange_auto_editor.dirty=1;arrange_auto_select_cursor();
            }else arrange_auto_editor.status="Paste unavailable / check lane and range";
        }else arrange_auto_insert();
    }else if(code==0x0b){
        if(!arrange_auto_editor.move_points.held&&!arrange_region_move_begin(&arrange_auto_editor.move_points,
            arrange_auto_editor.regions,arrange_auto_editor.region_count,arrange_auto_editor.points,
            arrange_auto_editor.count,arrange_auto_editor.range,arrange_auto_editor.cursor,
            arrange_auto_editor.length,arrange_auto_editor.epoch,arrange_auto_editor.receipt,shifted))
            arrange_auto_editor.status=shifted?"Select two or more points":"Select points or a block";
    }else if(code==0x4b){
        int ok=shifted?arrange_curve_snap(arrange_auto_editor.points,arrange_auto_editor.count,
            &arrange_auto_editor.range,arrange_auto_editor.cursor,arrange_grid,arrange_auto_editor.length):
            arrange_region_chop(arrange_auto_editor.regions,&arrange_auto_editor.region_count,
            arrange_auto_editor.points,&arrange_auto_editor.count,arrange_auto_editor.cursor,&arrange_auto_editor.range);
        if(!ok)arrange_auto_editor.status=shifted?"Cannot snap: check grid and point spacing":"Put the cursor inside a block or curve";
        else{
            if(shifted)arrange_auto_editor.cursor=arrange_curve_first(arrange_auto_editor.range);
            arrange_auto_editor.dirty=1;arrange_auto_select_cursor();arrange_auto_focus();
        }
    }else if(code==0x6f){
        if(!arrange_auto_editor.data_held){
            arrange_auto_editor.data_held=1;
            arrange_auto_editor.data_shifted=shifted!=0;
            arrange_auto_editor.data_turned=0;
        }
    }
    repaint(screen);
    return 1;
}

static void arrange_auto_turn_cursor(int delta,int shifted)
{
    int index=arrange_auto_editor.selected;
    struct am_auto_point *points=arrange_auto_editor.points;
    const int64_t last=arrange_auto_editor.length-1;
    int64_t tick=arrange_auto_editor.cursor+(int64_t)delta*(shifted?1:arrange_grid);
    if(arrange_auto_editor.move&&index>=0){
        int64_t low=index?points[index-1].tick+1:0;
        int64_t high=(unsigned)index+1<arrange_auto_editor.count?points[index+1].tick-1:last;
        if(high>last)high=last;
        if(low>high)return;
        tick=arrange_auto_limit(tick,low,high);
        if(tick!=points[index].tick){points[index].tick=tick;arrange_auto_editor.dirty=1;}
        arrange_auto_editor.cursor=tick;
    }else if(shifted||!arrange_auto_editor.count||
        (arrange_auto_editor.plugin.kind==AM_AUTO_PERFORMANCE&&
         !arrange_auto_editor.data_held&&!arrange_auto_editor.range.active&&
         ((delta>0&&arrange_auto_editor.cursor>=points[arrange_auto_editor.count-1].tick)||
          (delta<0&&arrange_auto_editor.cursor<=points[0].tick)))){
        arrange_auto_editor.cursor=arrange_auto_limit(arrange_auto_editor.cursor+(int64_t)delta*arrange_grid,0,last);
        arrange_auto_select_cursor();
    }else{
        if(index<0){
            const int next=(int)arrange_auto_lower(arrange_auto_editor.cursor);
            index=delta>0?next-1:next;
        }
        index=arrange_clamp(index+delta,0,(int)arrange_auto_editor.count-1);
        arrange_auto_editor.selected=index;
        arrange_auto_editor.cursor=points[index].tick;
    }
    arrange_auto_focus();
}

static int arrange_auto_control(unsigned cc,unsigned value,int shifted)
{
    if(arrange_lfo.active)return arrange_lfo_control(cc,value,shifted);
    if(value>127)return 1;
    arrange_auto_editor.status=NULL;
    if(cc==DATA_ENCODER){
        const int delta=value>64?(int)value-128:value==64?0:(int)value;
        if(delta&&arrange_auto_editor.move_points.held){
            struct arrange_curve_move *move=&arrange_auto_editor.move_points;
            move->offset=arrange_auto_limit(move->offset+(int64_t)delta*(shifted?1:arrange_grid),move->low,move->high);
        }else if(delta){
            unsigned i=arrange_auto_lfo_index();
            if(arrange_auto_editor.resize&&i<arrange_auto_editor.region_count){
                struct am_auto_region *r=&arrange_auto_editor.regions[i];
                int64_t end=arrange_auto_limit(r->end+(int64_t)delta*(shifted?1:arrange_grid),
                    r->start+1,arrange_auto_lfo_limit(i));
                if(end!=r->end){r->end=end;arrange_auto_lfo_changed(r);}
            }else{
                if(arrange_auto_editor.data_held&&!arrange_auto_editor.data_turned){
                    arrange_auto_editor.data_turned=1;
                    arrange_auto_editor.move=0;
                    if(!arrange_auto_editor.range.extending)
                        arrange_auto_editor.range=(struct arrange_curve_range){
                            arrange_auto_editor.cursor,arrange_auto_editor.cursor,1,1};
                }
                arrange_auto_turn_cursor(delta,shifted&&!arrange_auto_editor.data_held);
                if(arrange_auto_editor.range.extending)arrange_auto_editor.range.other=arrange_auto_editor.cursor;
            }
        }
        repaint(screen);return 1;
    }
    if(arrange_auto_editor.move_points.held)return 1;
    unsigned i=arrange_auto_lfo_index();
    if(i<arrange_auto_editor.region_count){
        struct am_auto_region *r=&arrange_auto_editor.regions[i];
        if(arrange_lfo_knob(r,cc,value,shifted,arrange_auto_lfo_limit(i)))arrange_auto_lfo_changed(r);
    }else if(cc==0x10&&arrange_inline_editor){
        int64_t span=(int64_t)(arrange_auto_editor.length/exp2(value*8./127));
        arrange_auto_editor.span=arrange_auto_span(span);
        arrange_auto_editor.left=arrange_auto_editor.cursor-arrange_auto_editor.span/2;
        arrange_auto_focus();
    }else if(cc==0x10){
        const unsigned lane=value*arrange_auto_editor.lanes/128;
        if(lane!=arrange_auto_editor.lane){
            if(arrange_auto_editor.dirty)arrange_auto_editor.status="Back saves / Shift+Back discard";
            else if(!arrange_auto_load(lane))arrange_auto_editor.status="Lane unavailable";
        }
    }else if(cc==0x11||cc==0x12){
        unsigned first,last;
        arrange_curve_indices(arrange_auto_editor.points,arrange_auto_editor.count,arrange_auto_editor.range,
            arrange_auto_editor.cursor,&first,&last);
        if(first==last)return 1;
        struct am_auto_point *point=arrange_auto_editor.points+first;
        if(cc==0x11){
            const int pan=arrange_auto_editor.lane%AM_AUTO_FIELDS==AM_AUTO_PAN;
            const float next=arrange_auto_editor.plugin.instance?(am_auto_target_boolean(arrange_auto_editor.plugin.kind,arrange_auto_editor.plugin.parameter)?(float)(value>=64):value/127.f):
                pan?(float)((int)value-64)/(value<64?64.f:63.f):
                value?MIXER_LEVEL_MIN_DB+roundf((value-1)*(MIXER_LEVEL_MAX_DB-MIXER_LEVEL_MIN_DB)*2/126)/2:-INFINITY;
            if(last-first==1){
                if(point->curve==AM_AUTO_RELEASE){
                    point->curve=am_auto_target_step(arrange_auto_editor.plugin.kind,arrange_auto_editor.plugin.parameter)?AM_AUTO_STEP:AM_AUTO_LINEAR;
                    arrange_auto_editor.dirty=1;
                }
                if(next!=point->value){point->value=next;arrange_auto_editor.dirty=1;}
            }else if(am_auto_target_boolean(arrange_auto_editor.plugin.kind,arrange_auto_editor.plugin.parameter)){
                for(unsigned i=first;i<last;++i){
                    struct am_auto_point *p=&arrange_auto_editor.points[i];
                    if(p->curve!=AM_AUTO_RELEASE&&p->value!=next){p->value=next;arrange_auto_editor.dirty=1;}
                }
            }else if(isfinite(next)){
                const float lo=arrange_auto_editor.plugin.instance?0:pan?-1:MIXER_LEVEL_MIN_DB;
                const float hi=arrange_auto_editor.plugin.instance||pan?1:MIXER_LEVEL_MAX_DB;
                float low=-INFINITY,high=INFINITY,anchor=NAN;
                for(unsigned i=first;i<last;++i){
                    float v=arrange_auto_editor.points[i].value;
                    if(arrange_auto_editor.points[i].curve==AM_AUTO_RELEASE||!isfinite(v))continue;
                    if(!isfinite(anchor))anchor=v;
                    low=fmaxf(low,lo-v);high=fminf(high,hi-v);
                }
                float change=fminf(high,fmaxf(low,next-anchor));
                if(change)for(unsigned i=first;i<last;++i)
                    if(arrange_auto_editor.points[i].curve!=AM_AUTO_RELEASE&&isfinite(arrange_auto_editor.points[i].value)){
                        arrange_auto_editor.points[i].value=fminf(hi,fmaxf(lo,arrange_auto_editor.points[i].value+change));
                        arrange_auto_editor.dirty=1;
                    }
            }
        }else if(cc==0x12){
            const unsigned curve=am_auto_target_step(arrange_auto_editor.plugin.kind,arrange_auto_editor.plugin.parameter)?AM_AUTO_STEP:value<64?AM_AUTO_LINEAR:AM_AUTO_STEP;
            for(unsigned i=first;i<last;++i)
                if(arrange_auto_editor.points[i].curve!=AM_AUTO_RELEASE&&curve!=arrange_auto_editor.points[i].curve){
                    arrange_auto_editor.points[i].curve=curve;arrange_auto_editor.dirty=1;
                }
        }
    }
    repaint(screen);
    return 1;
}

static int arrange_auto_y(float value,int pan,int plugin)
{
    if(!isfinite(value))return AUTO_GRAPH_BOTTOM;
    const int bottom=pan||plugin?AUTO_GRAPH_BOTTOM:AUTO_GRAPH_BOTTOM-8;
    const float fraction=plugin?value:pan?(value+1)/2:
        (value-MIXER_LEVEL_MIN_DB)/(MIXER_LEVEL_MAX_DB-MIXER_LEVEL_MIN_DB);
    return bottom-(int)lroundf(fraction*(bottom-AUTO_GRAPH_TOP));
}

static void arrange_region_paint(void *g,const struct am_auto_region *regions,unsigned count,
    int64_t left,int64_t span,int64_t cursor,int x,int width,int top,int bottom)
{
    for(unsigned i=0;i<count;++i){
        const struct am_auto_region *r=&regions[i];
        int64_t first=r->start,last=r->end;
        if(last<=left||first>=left+span)continue;
        int a=x+(int)((first>left?first-left:0)*width/span);
        int b=x+(int)((last<left+span?last-left:span)*width/span);
        if(b<=a)b=a+1;
        colour(g,r->muted?0xff929292u:cursor>=r->start&&cursor<r->end?0xffbe923fu:
            r->kind==AM_AUTO_REGION_LFO?0xff835aaau:0xff4b879cu);
        rect(g,a,top,b-a,1);rect(g,a,bottom,b-a,1);
        rect(g,a,top,1,bottom-top+1);rect(g,b-1,top,1,bottom-top+1);
        if(r->muted&&b-a>=12)text_at(g,"M",a+2,top+1,b-a-3,11,9,0x21);
        else if(r->kind==AM_AUTO_REGION_LFO&&b-a>=25)text_at(g,"LFO",a+2,top+1,b-a-3,11,9,0x21);
    }
}

static int arrange_curve_value_at(unsigned lane,const struct am_auto_point *points,
    unsigned next,unsigned count,const struct am_auto_region *regions,unsigned size,int64_t at,float *out)
{
    unsigned i=arrange_region_at(regions,size,at);
    if(i<size&&regions[i].kind==AM_AUTO_REGION_LFO)*out=am_auto_lfo_value(lane,&regions[i],(double)at);
    else if(!next||points[next-1].curve==AM_AUTO_RELEASE)return 0;
    else *out=next<count?am_auto_value(points[next-1],points[next],at):points[next-1].value;
    return 1;
}

struct arrange_curve_display {
    const struct am_auto_point *points;
    const struct am_auto_region *regions;
    struct arrange_curve_range range;
    int64_t cursor;
};

static void arrange_curve_preview(struct arrange_curve_display *display,unsigned count,unsigned size,
    const struct arrange_curve_move *move,int64_t length)
{
    if(!move->held||!move->offset||move->block>size||move->last>count)return;
    static struct am_auto_point points[AM_AUTO_POINT_LIMIT];
    static struct am_auto_region regions[AM_AUTO_REGION_LIMIT];
    memcpy(points,display->points,count*sizeof *points);
    memcpy(regions,display->regions,size*sizeof *regions);
    struct arrange_curve_range range=display->range;
    if(!arrange_region_move_apply(move,regions,points,&range,length))return;
    display->points=points;
    display->regions=regions;
    display->range=range;
    display->cursor=arrange_auto_limit(display->cursor+move->offset,0,length-1);
}

static void arrange_auto_strip(void *g,int inline_editor)
{
    const struct arrange_curve_move *move=&arrange_auto_editor.move_points;
    const unsigned lane=arrange_auto_editor.lane;
    const int plugin=arrange_auto_editor.plugin.instance!=0,pan=!plugin&&lane%AM_AUTO_FIELDS==AM_AUTO_PAN;
    const unsigned i=arrange_auto_lfo_index();
    const struct am_auto_region *r=i<arrange_auto_editor.region_count?&arrange_auto_editor.regions[i]:NULL;
    const int shifted=atomic_load(&export_shift);
    char value[32]="Select point",shape[16]="Select point",lfo_options[3][24],length[40],hint[80],zoom[24];
    unsigned first,last;
    arrange_curve_indices(arrange_auto_editor.points,arrange_auto_editor.count,
        arrange_auto_editor.range,arrange_auto_editor.cursor,&first,&last);
    if(first<last){
        const struct am_auto_point *point=&arrange_auto_editor.points[first];
        const float v=point->value;
        if(plugin&&am_auto_target_boolean(arrange_auto_editor.plugin.kind,arrange_auto_editor.plugin.parameter))snprintf(value,sizeof value,"%s",v>=.5f?"On":"Off");
        else if(plugin)snprintf(value,sizeof value,"%.0f%%",v*100);
        else if(pan)snprintf(value,sizeof value,"%+.0f%%",v*100);
        else if(isfinite(v))snprintf(value,sizeof value,"%+.1f dB",v);
        else snprintf(value,sizeof value,"Off");
        snprintf(shape,sizeof shape,"%s",point->curve==AM_AUTO_RELEASE?"Base":point->curve==AM_AUTO_STEP?"Step":"Linear");
    }
    const char *status=arrange_auto_editor.status;
    if(!status&&move->held)status=move->stretch?"DATA stretch / Release NR":"DATA move / Release NR";
    if(!status&&r){
        arrange_lfo_length(length,sizeof length,r);
        snprintf(hint,sizeof hint,"LFO %s / %s",length,arrange_auto_editor.resize?
            "DATA resize / B2 Cursor":"B2 Length, Hold NR move");
        status=hint;
    }
    if(!status&&!arrange_auto_editor.move&&!arrange_auto_editor.range.active)
        status=first==last?"DATA grid / B2 Add point / K2 Value":"K2 Value / Shift+DATA grid / B2 Add";
    if(!status)status=arrange_auto_editor.move?"DATA move point / Shift fine":
        shifted?"Hold DATA + turn: range / NR stretch":"Hold + turn DATA: select / Hold NR: move";
    colour(g,0xffc7d7deu);text(g,status,3,inline_editor?195:185,314,13,10);
    const char *labels[]={inline_editor?"K1 Zoom":"K1 Lane","K2 Value","K3 Curve"};
    const unsigned kind=arrange_auto_editor.plugin.kind;
    const char *values[]={plugin?((kind==AM_AUTO_SYNTH||kind==AM_AUTO_SYNTH_INSTANCE)?"Synth":kind==AM_AUTO_SYNTH_MIX?"Synth mix":(kind==AM_AUTO_BUILTIN_FX||kind==AM_AUTO_SYNTH_FX)?"FX":"Plugin"):
                          pan?"Pan":"Level",value,shape};
    if(r)arrange_lfo_knob_text(r,shifted,lfo_options);
    else if(inline_editor){
        snprintf(zoom,sizeof zoom,"%.2f bars",arrange_auto_editor.span/3840.);
        values[0]=zoom;
    }
    for(unsigned i=0;i<3;++i){
        AM_UI_COMPACT_K(g,i,r?arrange_lfo_knob_label(i,shifted):labels[i],r?lfo_options[i]:values[i],0);
    }
}

static void arrange_auto_paint(void *g)
{
    if(arrange_lfo.active){arrange_lfo_paint(g);return;}
    const unsigned lane=arrange_auto_editor.lane,count=arrange_auto_editor.count;
    const int plugin=arrange_auto_editor.plugin.instance!=0;
    const int pan=!plugin&&lane%AM_AUTO_FIELDS==AM_AUTO_PAN;
    const int64_t left=arrange_auto_editor.left,span=arrange_auto_editor.span;
    const struct arrange_curve_move *move=&arrange_auto_editor.move_points;
    struct arrange_curve_display display={arrange_auto_editor.points,arrange_auto_editor.regions,
        arrange_auto_editor.range,arrange_auto_editor.cursor};
    const unsigned size=arrange_auto_editor.region_count;
    arrange_curve_preview(&display,count,size,move,arrange_auto_editor.length);
    const struct am_auto_point *points=display.points;
    const unsigned lfo=arrange_auto_lfo_index();
    const struct am_auto_region *r=lfo<size?&display.regions[lfo]:NULL;
    const int shifted=atomic_load(&export_shift);
    const int x0=AUTO_GRAPH_X,w=AUTO_GRAPH_WIDTH,top=AUTO_GRAPH_TOP,bottom=AUTO_GRAPH_BOTTOM;
    char title[48],position[36];
    if(plugin)snprintf(title,sizeof title,"%.44s%s",arrange_auto_editor.plugin.label,
                       arrange_auto_editor.dirty?" *":"");
    else snprintf(title,sizeof title,"Track %c / %s%s",'A'+lane/AM_AUTO_FIELDS,pan?"Pan":"Level",
                  arrange_auto_editor.dirty?" *":"");
    const int64_t tick=display.cursor;
    snprintf(position,sizeof position,"%lld.%lld.%03lld",(long long)(tick/3840+1),
             (long long)(tick%3840/960+1),(long long)(tick%960));
    colour(g,0xff000000u);rect(g,0,0,320,240);
    colour(g,0xffffffffu);
    AM_UI_NATIVE_BUTTONS(g);text(g,shifted&&arrange_auto_editor.dirty?"Discard":"Back",0,4,106,25,13);
    text(g,shifted?"Paste":r?(arrange_auto_editor.resize?"Cursor":"Length"):"Add point",107,4,106,25,13);
    text(g,"LFO setup",214,4,106,25,13);
    colour(g,0xffffc247u);text(g,title,6,36,195,20,14);text(g,position,204,36,107,20,13);
    colour(g,0xff17232du);rect(g,x0,top,w,bottom-top+1);
    colour(g,0xff3d4c55u);
    for(int y=top;y<=bottom;y+=(bottom-top)/2)rect(g,x0,y,w,1);
    colour(g,0xffa4b8c2u);
    text(g,plugin?"100%":pan?"R":" +6",0,top-5,x0,12,10);
    text(g,plugin?"0%":pan?"L":"Off",0,bottom-7,x0,12,10);
    if(pan)text(g,"C",0,(top+bottom)/2-5,x0,12,10);
    const int cursor_x=x0+(int)((tick-left)*w/span);
    colour(g,0xff8a6935u);
    if(cursor_x>=x0&&cursor_x<x0+w)rect(g,cursor_x,top,1,bottom-top+1);
    arrange_region_paint(g,display.regions,size,left,span,tick,x0,w,top,bottom);
    unsigned next=0;
    int prev=-1;
    colour(g,0xff6ecfeau);
    for(int x=0;x<w;++x){
        const int64_t at=left+(int64_t)x*span/w;
        while(next<count&&points[next].tick<=at)++next;
        float v;
        if(!arrange_curve_value_at(lane,points,next,count,display.regions,size,at,&v)){prev=-1;continue;}
        const int y=arrange_auto_y(v,pan,plugin);
        int from=prev>=0&&prev<y?prev:y,to=prev>y?prev:y;
        rect(g,x0+x,from,1,to-from+1);
        prev=y;
    }
    unsigned first,last;
    arrange_curve_indices(points,count,display.range,tick,&first,&last);
    for(unsigned i=0;i<count;++i){
        int marked=i>=first&&i<last;
        int64_t at=points[i].tick;
        if(at<left||at>=left+span)continue;
        const int x=x0+(int)((at-left)*w/span);
        const int y=arrange_auto_y(points[i].value,pan,plugin);
        colour(g,marked?0xffffc247u:0xffffffffu);rect(g,x-2,y-2,5,5);
    }
    if(!count&&!arrange_auto_editor.region_count){colour(g,0xffa4b8c2u);text(g,"No points",x0,103,w,26,13);}
    colour(g,0xffc7d7deu);
    arrange_auto_strip(g,0);
}

static int arrange_auto_picker_button(unsigned code)
{
    if(code==B1){arrange_menu=0;}
    else if(code==0x09){
        if(arrange_auto_picker_index>=arrange_auto_picker_count)return 1;
        unsigned lane=arrange_auto_picker_lanes[arrange_auto_picker_index],count=0;
        uint64_t generation=0,receipt=0;
        if(arrange_auto_busy())arrange_auto_picker_status="Stop/disarm before clearing";
        else if(!pt_arr_auto_points||!pt_arr_auto_clear||!am_automation_reset_parameter||
                !pt_arr_auto_points(lane,arrange_auto_view_points,AM_AUTO_POINT_LIMIT,&count,&generation,&receipt))
            arrange_auto_picker_status="Parameter unavailable";
        else if(!arrange_auto_picker_points[lane]&&!arrange_auto_picker_regions[lane])arrange_auto_picker_status="No curve to clear";
        else if(pt_arr_auto_clear(lane,generation,receipt,am_automation_reset_parameter)){
            arrange_auto_picker_refresh();
            for(unsigned i=0;i<arrange_auto_picker_count;++i)
                if(arrange_auto_picker_lanes[i]==lane)arrange_auto_picker_index=i;
            arrange_auto_picker_status="Curve cleared / default restored";
        }else arrange_auto_picker_status="Clear failed";
    }else if(code==B2||code==B3||code==0x6f){
        if(arrange_auto_picker_index>=arrange_auto_picker_count)return 1;
        arrange_auto_lane=arrange_auto_picker_lanes[arrange_auto_picker_index];
        arrange_menu=0;
        if(code==B2)arrange_auto_open();
        else arrange_auto_visible=1;
    }
    repaint(screen);return 1;
}

static int arrange_auto_picker_control(unsigned cc,unsigned value)
{
    if(!arrange_auto_picker_count)return 1;
    arrange_auto_picker_status=NULL;
    int last=(int)arrange_auto_picker_count-1;
    if(cc==DATA_ENCODER){int delta=value>64?(int)value-128:value==64?0:(int)value;
        arrange_auto_picker_index=(unsigned)arrange_clamp((int)arrange_auto_picker_index+delta,0,last);}
    else if(cc==0x14)arrange_auto_picker_index=(unsigned)ui_list_fader(value,last);
    else if(cc==K1)arrange_auto_picker_index=value*(unsigned)last/127;
    repaint(screen);return 1;
}

static void arrange_auto_picker_paint(void *g)
{
    colour(g,0xff000000u);rect(g,0,0,320,240);colour(g,0xffffffffu);
    AM_UI_NATIVE_BUTTONS(g);text(g,"Back",0,4,106,25,13);text(g,"Edit",107,4,106,25,13);text(g,"Show",214,4,106,25,13);
    colour(g,0xffffc247u);text(g,"Automation / Parameter",6,32,308,22,14);
    int first=ui_list_first((int)arrange_auto_picker_index,(int)arrange_auto_picker_count,3);
    for(unsigned i=(unsigned)first;i<arrange_auto_picker_count&&i<(unsigned)first+3;++i){
        unsigned lane=arrange_auto_picker_lanes[i],count=arrange_auto_picker_points[lane];
        int y=57+((int)i-first)*30;
        AM_UI_NATIVE_ROW(g,5,y,305,28,i==arrange_auto_picker_index,0);
        char label[80],detail[40];arrange_auto_label(lane,label,sizeof label);
        colour(g,i==arrange_auto_picker_index?0xffffc247u:0xffffffffu);text_at(g,label,9,y+1,297,15,12,0x21);
        unsigned blocks=arrange_auto_picker_regions[lane];
        if(blocks)snprintf(detail,sizeof detail,"%u points / %u blocks",count,blocks);
        else if(count)snprintf(detail,sizeof detail,"%u points",count);
        else snprintf(detail,sizeof detail,"No curve");
        colour(g,count||blocks?0xff6ecfeau:0xff999999u);text_at(g,detail,9,y+16,297,11,10,0x21);
    }
    if(arrange_auto_picker_index<arrange_auto_picker_count)
        arrange_auto_lane_paint_for(g,151,53,arrange_auto_picker_lanes[arrange_auto_picker_index],1);
    colour(g,0xffaaaaaau);text(g,arrange_auto_picker_status?arrange_auto_picker_status:"DATA: parameter / Erase: clear",4,216,312,17,11);
}

static int arrange_auto_lane_y(float value,int pan,int plugin,int y,int h)
{
    int graph=arrange_auto_y(value,pan,plugin);
    return y+3+(graph-AUTO_GRAPH_TOP)*(h-7)/(AUTO_GRAPH_BOTTOM-AUTO_GRAPH_TOP);
}

static void arrange_auto_lane_paint_for(void *g,int y,int h,unsigned lane,int focused)
{
    const int editing=arrange_inline_editor&&arrange_menu==ARRANGE_AUTO_MENU&&lane==arrange_auto_editor.lane;
    const unsigned count=editing?arrange_auto_editor.count:arrange_auto_view_read(lane);
    const int muted=pt_arr_auto_muted_lanes&&(pt_arr_auto_muted_lanes()&(UINT32_C(1)<<lane));
    const int plugin=lane>=AM_AUTO_MIX_LANES,pan=!plugin&&lane%AM_AUTO_FIELDS==AM_AUTO_PAN;
    const int selected=editing||(focused&&!arrange_menu&&arrange_curve_timeline_lane==lane+1);
    struct arrange_curve_display display={arrange_auto_view_points,arrange_auto_view_regions,
        selected?arrange_curve_timeline:(struct arrange_curve_range){0},focused?arrange_cursor:-1};
    const unsigned size=editing?arrange_auto_editor.region_count:arrange_auto_view_region_count;
    if(editing){
        display=(struct arrange_curve_display){arrange_auto_editor.points,arrange_auto_editor.regions,
            arrange_auto_editor.range,arrange_auto_editor.cursor};
        arrange_curve_preview(&display,count,size,&arrange_auto_editor.move_points,arrange_auto_editor.length);
    }else if(selected&&arrange_curve_timeline_move.held){
        struct pt_arrangement song;
        if(pt_arr_info(&song))arrange_curve_preview(&display,count,size,&arrange_curve_timeline_move,song.length);
    }
    const struct am_auto_point *points=display.points;
    colour(g,0xff14212bu);rect(g,0,y,312,h-1);arrange_grid_lines(g,y,h-1);
    colour(g,focused?0xff3d3422u:0xff202020u);rect(g,0,y,69,h-1);
    colour(g,muted?0xffa0a0a0u:focused?0xffffc247u:0xff6ecfeau);
    char label[80];arrange_auto_label(lane,label,sizeof label);
    if(!plugin)snprintf(label,sizeof label,"%c %s",'A'+lane/AM_AUTO_FIELDS,pan?"Pan":"Level");
    char *parameter=plugin?strchr(label,'/'):NULL;
    if(parameter&&parameter>label&&parameter[1]==' '&&h>=26){
        parameter[-1]=0;
        text_at(g,label,3,y+1,muted?52:64,11,9,0x21);
        text_at(g,parameter+2,3,y+13,64,11,10,0x21);
    }else text_at(g,parameter&&parameter[1]==' '?parameter+2:label,3,y+1,muted?52:64,h-2,10,0x21);
    if(muted){colour(g,0xffff7070u);text_at(g,"M",56,y+1,12,12,10,0x21);}
    if(!count&&!size){colour(g,0xffaaaaaau);text(g,"No points",72,y+2,240,h-5,11);}
    arrange_region_paint(g,display.regions,size,arrange_left,arrange_span,display.cursor,72,240,y+1,y+h-2);
    arrange_auto_selection_validate();
    if(!editing){
        for(unsigned i=0;i<arrange_auto_item_count;++i){
            struct arrange_auto_item item=arrange_auto_items[i];
            if(item.lane!=lane)continue;
            int a=item.kind?arrange_clamp(arrange_x(item.start),72,312):72;
            int b=item.kind?arrange_clamp(arrange_x(item.end),72,312):312;
            if(b>a){colour(g,0xffffc247u);rect(g,a,y+1,b-a,2);rect(g,a,y+h-3,b-a,2);
                rect(g,a,y+1,2,h-3);rect(g,b-2,y+1,2,h-3);}
        }
    }
    unsigned next=0;int previous=-1;
    const int curve_muted=pt_arr_auto_muted_curves&&(pt_arr_auto_muted_curves()&(UINT32_C(1)<<lane));
    unsigned region=0;
    uint32_t last_ink=0;
    for(int x=72;x<312;++x){
        int64_t tick=arrange_left+(int64_t)(x-72)*arrange_span/240;
        while(next<count&&points[next].tick<=tick)++next;
        float value;
        if(!arrange_curve_value_at(lane,points,next,count,display.regions,size,tick,&value)){previous=-1;continue;}
        while(region<size&&display.regions[region].end<=tick)++region;
        int block_muted=region<size&&tick>=display.regions[region].start?
            display.regions[region].muted!=0:curve_muted;
        uint32_t ink=muted||block_muted?0xff7b858cu:0xff6ecfeau;
        if(ink!=last_ink){colour(g,ink);last_ink=ink;}
        int py=arrange_auto_lane_y(value,pan,plugin,y,h);
        int low=previous>=0&&previous<py?previous:py,high=previous>py?previous:py;
        rect(g,x,low,1,high-low+1);previous=py;
    }
    unsigned first=0,last=0;
    if(selected)arrange_curve_indices(points,count,display.range,display.cursor,&first,&last);
    for(unsigned i=0;i<count;++i){
        int marked=i>=first&&i<last;
        int x=arrange_x(points[i].tick);
        colour(g,marked?0xffffc247u:muted?0xff7b858cu:0xffffffffu);
        if(x>=72&&x<312){int start=x==72?72:x-1,end=x==311?312:x+2;
            rect(g,start,arrange_auto_lane_y(points[i].value,pan,plugin,y,h)-1,end-start,3);}}
    colour(g,0xff405060u);rect(g,0,y+h-1,312,1);
}

static uint32_t arrange_auto_rows(void)
{
    uint32_t rows=arrange_auto_visible&&pt_arr_auto_recorded_lanes?pt_arr_auto_recorded_lanes():0;
    if(arrange_inline_editor&&arrange_menu==ARRANGE_AUTO_MENU)
        rows|=UINT32_C(1)<<arrange_auto_editor.lane;
    return rows;
}

/* Timeline entries are track indexes, or the complement of an automation lane.
 * Temporary recording rows and track creation actions follow the saved rows. */
static unsigned arrange_row_list(int rows[AM_ARRANGE_ROW_LIMIT+3],unsigned tracks,unsigned visible_tracks)
{
    uint32_t lanes=arrange_auto_rows(),seen=0;
    struct am_arrange_row_key order[AM_ARRANGE_ROW_LIMIT];
    unsigned count=pt_arr_row_order?pt_arr_row_order(order):0,used=0;
    uint64_t ids[32]={0};
    if(count)for(unsigned i=0;i<tracks;++i){
        struct pt_arr_track track;
        if(pt_arr_track_at(i,&track))ids[i]=track.id;
    }
    for(unsigned i=0;i<count;++i){
        if(order[i].track){
            for(unsigned index=0;index<tracks;++index)if(ids[index]==order[i].track){
                rows[used++]=(int)index;seen|=UINT32_C(1)<<index;break;
            }
        }else if(lanes&(UINT32_C(1)<<order[i].lane)){
            rows[used++]=~(int)order[i].lane;lanes&=~(UINT32_C(1)<<order[i].lane);
        }
    }
    for(unsigned i=0;i<tracks;++i)if(!(seen&(UINT32_C(1)<<i)))rows[used++]=(int)i;
    for(;lanes;lanes&=lanes-1)rows[used++]=~__builtin_ctz(lanes);
    for(unsigned i=tracks;i<visible_tracks;++i)rows[used++]=(int)i;
    return used;
}

static int arrange_row_index(unsigned visible_tracks)
{
    struct pt_arrangement song;
    if(!pt_arr_info(&song))return 0;
    int rows[AM_ARRANGE_ROW_LIMIT+3];
    unsigned count=arrange_row_list(rows,song.tracks,visible_tracks);
    int target=arrange_auto_selected?~(int)(arrange_auto_selected-1):arrange_row;
    for(unsigned i=0;i<count;++i)if(rows[i]==target)return (int)i;
    return 0;
}

/* Select overlapping regions and any unbounded curve outside those regions. */
static void arrange_auto_rectangle(unsigned lane,int64_t first,int64_t end,int64_t length)
{
    unsigned count;uint64_t epoch,receipt;
    if(!arrange_auto_read(lane,arrange_auto_view_points,&count,arrange_auto_view_regions,
        &arrange_auto_view_region_count,&epoch,&receipt))return;
    unsigned size=arrange_auto_view_region_count;
    for(unsigned i=0;i<size&&arrange_auto_item_count<512;++i){
        const struct am_auto_region *r=&arrange_auto_view_regions[i];
        if(r->start<end&&r->end>first)
            arrange_auto_items[arrange_auto_item_count++]=arrange_auto_region_item(lane,r);
    }
    /* A point contributes a curve until the next point or the end of the song. */
    if(arrange_auto_item_count==512)return;
    for(unsigned i=0;i<count;++i){
        const struct am_auto_point *point=&arrange_auto_view_points[i];
        if(point->curve==AM_AUTO_RELEASE)continue;
        int64_t from=point->tick>first?point->tick:first;
        int64_t to=i+1<count?arrange_auto_view_points[i+1].tick:length;
        if(to>end)to=end;
        for(unsigned j=0;j<size&&from<to;++j){
            const struct am_auto_region *r=&arrange_auto_view_regions[j];
            if(r->start>from)break;
            if(r->end>from)from=r->end;
        }
        if(from<to){
            arrange_auto_items[arrange_auto_item_count++]=(struct arrange_auto_item){lane,0,0,0};
            break;
        }
    }
}

static void arrange_select_row(int row,unsigned tracks)
{
    struct pt_arrangement song;
    if(!pt_arr_info(&song))return;
    int rows[AM_ARRANGE_ROW_LIMIT+3];
    int count=(int)arrange_row_list(rows,song.tracks,tracks);
    int entry=count?rows[arrange_clamp(row,0,count-1)]:0;
    if(entry>=0){
        arrange_auto_selected=0;
        arrange_curve_timeline.extending=0;
        arrange_row=entry;
        return;
    }
    unsigned chosen=1+(unsigned)~entry;
    if(chosen!=arrange_auto_selected)arrange_curve_timeline.extending=0;
    arrange_auto_selected=chosen;
    arrange_auto_lane=arrange_auto_selected-1;
}
static void arrange_curve_reset(void)
{
    arrange_auto_selection_clear();
    arrange_curve_timeline_lane=0;
    arrange_curve_timeline=(struct arrange_curve_range){0};
    arrange_curve_timeline_move=(struct arrange_curve_move){0};
    arrange_auto_editor.move_points=(struct arrange_curve_move){0};
    arrange_auto_editor.data_held=0;
    arrange_curve_clipboard.count=arrange_curve_clipboard.block=0;
    arrange_lfo.active=0;
    if(pt_arr_auto_learn_cancel)pt_arr_auto_learn_cancel();
}

static void arrange_curve_timeline_select(unsigned lane)
{
    if(arrange_curve_timeline_lane==lane+1)return;
    arrange_curve_timeline_lane=lane+1;
    arrange_curve_timeline=(struct arrange_curve_range){0};
    arrange_curve_timeline_move=(struct arrange_curve_move){0};
}

static void arrange_curve_track_erase(void)
{
    if(arrange_auto_busy()){say("Stop and disarm automation first");return;}
    uint64_t epoch=pt_epoch(),receipt=pt_serial();
    unsigned lane=arrange_auto_selected-1;
    int ok=pt_arr_auto_clear&&am_automation_reset_parameter?
        pt_arr_auto_clear(lane,epoch,receipt,am_automation_reset_parameter):
        arrange_auto_save(lane,NULL,0,NULL,0,epoch,receipt);
    if(ok){
        arrange_auto_selected=0;
        arrange_curve_timeline=(struct arrange_curve_range){0};
        arrange_auto_selection_clear();
        say("Automation track deleted / Shift-minus: Undo");
        arrange_tick();
    }else say("Automation track could not be deleted");
}

static void arrange_curve_timeline_button(unsigned code,int shifted)
{
    const unsigned lane=arrange_auto_selected-1;
    arrange_curve_timeline_select(lane);
    if(code==0x6f){
        arrange_curve_select(&arrange_curve_timeline,arrange_cursor);
        say(arrange_curve_timeline.extending?"Turn DATA to extend / Shift+click to finish":"Curve range selected");
        return;
    }
    unsigned count=0;uint64_t epoch,receipt;
    if(!arrange_auto_read(lane,arrange_auto_view_points,&count,arrange_auto_view_regions,
        &arrange_auto_view_region_count,&epoch,&receipt)){
        say("Curve unavailable");return;
    }
    if(code==0x09&&shifted){
        say(arrange_region_copy(arrange_auto_view_regions,arrange_auto_view_region_count,arrange_auto_view_points,count,arrange_curve_timeline,arrange_cursor,lane,epoch)?
            "Move DATA to destination / Shift+B2 Paste":"Select points or a block");
        return;
    }
    if(arrange_auto_busy()){say("Stop and disarm automation first");return;}
    struct pt_arrangement song;
    if(!pt_arr_info(&song)||song.read_only)return;
    if(code==0x0b){
        if(arrange_curve_timeline_move.held)return;
        struct arrange_curve_range move_range=arrange_curve_timeline;
        if(!shifted&&!move_range.active&&!arrange_auto_view_region_count&&count){
            unsigned next=arrange_curve_lower(arrange_auto_view_points,count,arrange_cursor+1);
            if(next&&arrange_auto_view_points[next-1].curve!=AM_AUTO_RELEASE)
                move_range=(struct arrange_curve_range){
                    arrange_auto_view_points[0].tick,arrange_auto_view_points[count-1].tick,1,0};
        }
        say(arrange_region_move_begin(&arrange_curve_timeline_move,
            arrange_auto_view_regions,arrange_auto_view_region_count,arrange_auto_view_points,count,
            move_range,arrange_cursor,song.length,epoch,receipt,shifted)?
            (shifted?"Turn DATA to stretch":"Turn DATA to move"):"Select points or a block");
        return;
    }
    struct arrange_curve_range range=arrange_curve_timeline;
    if(code==B2){
        if(!arrange_region_paste(arrange_auto_view_regions,&arrange_auto_view_region_count,arrange_auto_view_points,&count,lane,epoch,arrange_cursor,song.length,&range)){
            say("Paste unavailable / check lane and range");return;
        }
    }else if(code==0x4b){
        int ok=shifted?arrange_curve_snap(arrange_auto_view_points,count,&range,arrange_cursor,arrange_grid,song.length):
            arrange_region_chop(arrange_auto_view_regions,&arrange_auto_view_region_count,arrange_auto_view_points,
            &count,arrange_cursor,&range);
        if(!ok){say(shifted?"Cannot snap: check grid and point spacing":"Put the cursor inside a block or curve");return;}
    }else if(code==0x2b){
        unsigned i=arrange_region_at(arrange_auto_view_regions,arrange_auto_view_region_count,arrange_cursor);
        if(i==arrange_auto_view_region_count){
            float value;
            unsigned next=arrange_curve_lower(arrange_auto_view_points,count,arrange_cursor+1);
            if(!arrange_curve_value_at(lane,arrange_auto_view_points,next,count,arrange_auto_view_regions,i,
                arrange_cursor,&value)){say("No automation block here");return;}
            if(pt_arr_auto_toggle_curve_mute&&pt_arr_auto_toggle_curve_mute(lane,epoch,receipt))
                say(pt_arr_auto_muted_curves&&(pt_arr_auto_muted_curves()&(UINT32_C(1)<<lane))?
                    "Curve muted":"Curve unmuted");
            else say("Curve mute unavailable");
            return;
        }
        arrange_auto_view_regions[i].muted^=1u;
    }else if(code==0x09){
        if(range.active){
            unsigned first,last;
            arrange_curve_indices(arrange_auto_view_points,count,range,arrange_cursor,&first,&last);
            if(first==last){say("No points in the range");return;}
            arrange_curve_replace(arrange_auto_view_points,&count,NULL,0,0,
                arrange_auto_view_points[first].tick,arrange_auto_view_points[last-1].tick);
        }else{
            unsigned i=arrange_region_at(arrange_auto_view_regions,arrange_auto_view_region_count,arrange_cursor);
            if(i<arrange_auto_view_region_count){
                struct am_auto_region r=arrange_auto_view_regions[i];
                if(r.kind==AM_AUTO_REGION_POINTS){
                    unsigned first=arrange_curve_lower(arrange_auto_view_points,count,r.start);
                    const struct am_auto_point release={r.start,0,AM_AUTO_RELEASE};
                    unsigned needed=first&&arrange_auto_view_points[first-1].curve!=AM_AUTO_RELEASE;
                    if(!arrange_curve_replace(arrange_auto_view_points,&count,&release,needed,0,r.start,r.end-1)){
                        say("Cannot erase block: point limit");return;
                    }
                }
                arrange_region_remove(arrange_auto_view_regions,&arrange_auto_view_region_count,i);
            }else{
                float value;
                unsigned next=arrange_curve_lower(arrange_auto_view_points,count,arrange_cursor+1);
                if(!arrange_curve_value_at(lane,arrange_auto_view_points,next,count,arrange_auto_view_regions,i,
                    arrange_cursor,&value)){say("No automation block here");return;}
                unsigned kept=0;
                for(unsigned j=0;j<count;++j){
                    unsigned region=arrange_region_at(arrange_auto_view_regions,i,arrange_auto_view_points[j].tick);
                    if(region<i&&arrange_auto_view_regions[region].kind==AM_AUTO_REGION_POINTS)
                        arrange_auto_view_points[kept++]=arrange_auto_view_points[j];
                }
                count=kept;
            }
        }
        range=(struct arrange_curve_range){0};
    }
    if(arrange_auto_save(lane,arrange_auto_view_points,count,arrange_auto_view_regions,
        arrange_auto_view_region_count,epoch,receipt)){
        arrange_curve_timeline=range;
        say(code==0x09?"Deleted / Shift-minus: Undo":code==0x2b?
            "Block mute updated / Shift-minus: Undo":"Curve updated / Shift-minus: Undo");
    }else say("Curve changed or exceeds point limit");
}

static int arrange_curve_note_release(void)
{
    struct arrange_curve_move *move=&arrange_auto_editor.move_points;
    if(move->held){
        if(move->offset&&arrange_menu==ARRANGE_AUTO_MENU){
            if(arrange_region_move_apply(move,arrange_auto_editor.regions,arrange_auto_editor.points,
                &arrange_auto_editor.range,arrange_auto_editor.length)){
                arrange_auto_editor.cursor=arrange_auto_limit(arrange_auto_editor.cursor+move->offset,0,arrange_auto_editor.length-1);
                arrange_auto_editor.dirty=1;
                arrange_auto_select_cursor();arrange_auto_focus();
            }else arrange_auto_editor.status="Points would overlap";
        }
        move->held=0;repaint(screen);return 1;
    }
    move=&arrange_curve_timeline_move;
    if(!move->held)return 0;
    move->held=0;
    if(move->offset&&arrange_auto_selected==arrange_curve_timeline_lane&&!arrange_menu&&!arrange_auto_busy()){
        unsigned count=0;uint64_t epoch,receipt;struct pt_arrangement song;
        unsigned lane=arrange_auto_selected-1;
        if(pt_arr_info(&song)&&arrange_auto_read(lane,arrange_auto_view_points,&count,arrange_auto_view_regions,
           &arrange_auto_view_region_count,&epoch,&receipt)&&epoch==move->epoch&&receipt==move->receipt&&move->last<=count){
            struct arrange_curve_range range=arrange_curve_timeline;
            if(arrange_region_move_apply(move,arrange_auto_view_regions,arrange_auto_view_points,&range,song.length)&&
                arrange_auto_save(lane,arrange_auto_view_points,count,arrange_auto_view_regions,
                    arrange_auto_view_region_count,epoch,receipt)){
                arrange_curve_timeline=range;
                arrange_cursor=arrange_auto_limit(arrange_cursor+move->offset,0,song.length-1);
                say(move->stretch?"Points stretched":move->block?"Automation block moved":"Points moved");repaint(screen);return 1;
            }
        }
        say("Curve changed / move cancelled");
    }
    repaint(screen);return 1;
}

static void arrange_block_action(unsigned action)
{
    if(arrange_auto_busy()){say("Stop and disarm automation first");return;}
    unsigned lane=arrange_auto_selected?arrange_auto_selected-1:arrange_auto_lane;
    unsigned count=0;uint64_t epoch,receipt;
    struct pt_arrangement song;
    if(!pt_arr_info(&song)||song.read_only||!arrange_auto_read(lane,arrange_auto_view_points,&count,
        arrange_auto_view_regions,&arrange_auto_view_region_count,&epoch,&receipt))return;
    int ok=0;
    if(action==38&&arrange_curve_timeline_lane==lane+1&&arrange_curve_timeline.active){
        int64_t first=arrange_curve_first(arrange_curve_timeline),last=arrange_curve_last(arrange_curve_timeline);
        if(last<song.length&&arrange_curve_lower(arrange_auto_view_points,count,first)<
            arrange_curve_lower(arrange_auto_view_points,count,last+1))
            ok=arrange_region_insert(arrange_auto_view_regions,&arrange_auto_view_region_count,
                (struct am_auto_region){.start=first,.end=last+1,.kind=AM_AUTO_REGION_POINTS});
    }else if(action==39)ok=arrange_region_repeat(arrange_auto_view_regions,&arrange_auto_view_region_count,
        arrange_auto_view_points,&count,arrange_cursor,song.length);
    else if(action==40){
        unsigned i=arrange_region_at(arrange_auto_view_regions,arrange_auto_view_region_count,arrange_cursor);
        if(i<arrange_auto_view_region_count&&arrange_auto_view_regions[i].kind==AM_AUTO_REGION_LFO)
            ok=arrange_lfo_flatten(&arrange_auto_view_regions[i],arrange_auto_view_points,&count,lane,song.length);
    }
    if(ok&&arrange_auto_save(lane,arrange_auto_view_points,count,arrange_auto_view_regions,
        arrange_auto_view_region_count,epoch,receipt)){
        arrange_curve_timeline=(struct arrange_curve_range){0};
        say(action==38?"Automation block created":action==39?"Automation block repeated":"LFO converted to points");
    }else say(action==38?"Select a range with points and no blocks":action==39?
        "Select a block with space after it":"Select an LFO block within the point limit");
}

enum { ARRANGE_TARGET_MASTER=8, ARRANGE_TARGET_SYNTH, ARRANGE_TARGET_LANES,ARRANGE_TARGET_FLEX,ARRANGE_TARGET_PADFX, ARRANGE_TARGET_SLOT1, ARRANGE_TARGET_SLOT2, ARRANGE_TARGET_SLOT3 };
enum { ARRANGE_TARGET_SOURCES, ARRANGE_TARGET_SLOTS, ARRANGE_TARGET_PARAMETERS };
static struct {
    struct am_auto_plugin_target items[AM_AUTO_PLUGIN_PARAMETERS];
    struct mixer_project project;
    int have_project;
    uint64_t instrument_state,owners[3],plugins[3];
    char instrument_name[AM_AUTO_PLUGIN_LABEL];
    unsigned page,source,slot,index,count,initial_lane;
} arrange_targets;

static void arrange_targets_add_row(unsigned id,const char *label)
{
    struct am_auto_plugin_target *row=&arrange_targets.items[arrange_targets.count++];
    *row=(struct am_auto_plugin_target){.parameter=id};
    snprintf(row->label,sizeof row->label,"%s",label);
}

static const struct fx_chain_config *arrange_targets_fx(void)
{
    return arrange_targets.source==ARRANGE_TARGET_MASTER?&arrange_targets.project.master.fx:
        &arrange_targets.project.track[arrange_targets.source].fx;
}

static const char *arrange_targets_fx_name(const struct fx_stage *stage)
{
    if(stage->kind==FX_STAGE_EQ)return "EQ";
    uint32_t id=stage->kind==FX_STAGE_EXTERNAL&&am_external_snapshot_id?
        am_external_snapshot_id(stage->external_state):stage->native_id;
    const struct fx_catalog_entry *effect=fx_catalog_find?fx_catalog_find(id):NULL;
    return effect?effect->name:stage->kind==FX_STAGE_EXTERNAL?"Plugin":"Effect";
}

static void arrange_targets_external(uint64_t state)
{
    if(!am_external_snapshot_id||!am_external_parameter_count||!am_external_automation_target)return;
    unsigned n=am_external_parameter_count(am_external_snapshot_id(state));
    if(n>AM_AUTO_PLUGIN_PARAMETERS)n=AM_AUTO_PLUGIN_PARAMETERS;
    for(unsigned i=0;i<n;++i){
        float value=0,base=0;
        struct am_auto_plugin_target target={0};
        if(am_external_automation_target(state,i,&value,&base,&target))
            arrange_targets.items[arrange_targets.count++]=target;
    }
}

static void arrange_targets_parameters(void)
{
    arrange_targets.page=ARRANGE_TARGET_PARAMETERS;
    arrange_targets.index=arrange_targets.count=0;
    unsigned source=arrange_targets.source,slot=arrange_targets.slot;
    if(source==ARRANGE_TARGET_LANES){
        for(unsigned lane=0;lane<arrange_auto_lane_count();++lane){
            struct am_auto_plugin_target item={.parameter=lane};
            if(lane>=AM_AUTO_MIX_LANES&&(!pt_arr_auto_plugin_info||
               !pt_arr_auto_plugin_info(lane-AM_AUTO_MIX_LANES,&item)))continue;
            arrange_auto_label(lane,item.label,sizeof item.label);
            arrange_targets.items[arrange_targets.count++]=item;
        }
        return;
    }
    if(source>=ARRANGE_TARGET_SLOT1&&source<=ARRANGE_TARGET_SLOT3){
        unsigned k=source-ARRANGE_TARGET_SLOT1;
        uint64_t owner=arrange_targets.owners[k];
        if(!owner)return;
        if(arrange_targets.plugins[k]){arrange_targets_external(arrange_targets.plugins[k]);return;}
        for(unsigned i=0;i<36;++i)if(am_synth_auto_parameter(i)){
            struct am_auto_plugin_target target={.instance=owner,.parameter=i,.kind=AM_AUTO_SYNTH_INSTANCE};
            snprintf(target.label,sizeof target.label,"Synth %u / %.35s",k+1,arrange_synth_names[i]);
            arrange_targets.items[arrange_targets.count++]=target;
        }
        return;
    }
    if(source==ARRANGE_TARGET_SYNTH){
        if(arrange_targets.instrument_state){arrange_targets_external(arrange_targets.instrument_state);return;}
        for(unsigned i=0;i<36;++i)if(am_synth_auto_parameter(i)){
            struct am_auto_plugin_target target={.instance=1,.parameter=i,.kind=AM_AUTO_SYNTH};
            snprintf(target.label,sizeof target.label,"AM Synth / %s",arrange_synth_names[i]);
            arrange_targets.items[arrange_targets.count++]=target;
        }
        return;
    }
    if(source==ARRANGE_TARGET_FLEX||source==ARRANGE_TARGET_PADFX){
        unsigned flex=source==ARRANGE_TARGET_FLEX;
        for(unsigned i=0;i<(flex?51u:80u);++i){
            if(flex&&i==1)continue;
            struct am_auto_plugin_target target={.instance=flex?1u:2u,.parameter=flex?i:128+i,.kind=AM_AUTO_PERFORMANCE};
            if(flex){
                if(i==0)snprintf(target.label,sizeof target.label,"Flex Beat Mix");
                else if(i==2)snprintf(target.label,sizeof target.label,"Flex Beat Latch");
                else snprintf(target.label,sizeof target.label,"Flex Beat %s %u",i>=35?"Gate":i>=19?"Mode":"Pattern",i>=35?i-34:i>=19?i-18:i-2);
            }else snprintf(target.label,sizeof target.label,"Pad FX %02u %s %u",i/5+1,i%5==1?"Enable":"Parameter",i%5);
            arrange_targets.items[arrange_targets.count++]=target;
        }
        return;
    }
    if(source<ARRANGE_TARGET_MASTER&&!slot){
        arrange_targets.count=2;
        for(unsigned i=0;i<2;++i){
            arrange_targets.items[i]=(struct am_auto_plugin_target){.parameter=source*AM_AUTO_FIELDS+i};
            arrange_auto_label(source*AM_AUTO_FIELDS+i,arrange_targets.items[i].label,AM_AUTO_PLUGIN_LABEL);
        }
        for(unsigned i=0;i<3;++i){
            struct am_auto_plugin_target target={.instance=source+1,.parameter=i,.kind=AM_AUTO_MIX_SWITCH};
            snprintf(target.label,sizeof target.label,"%c %s",'A'+source,i==0?"Mute":i==1?"Solo":"FX Bypass");
            arrange_targets.items[arrange_targets.count++]=target;
        }
        return;
    }
    if(!arrange_targets.have_project)return;
    const struct fx_chain_config *fx=arrange_targets_fx();
    if(!slot||slot>FX_CHAIN_MAX||slot>fx->count)return;
    const struct fx_stage *stage=&fx->stage[slot-1];
    struct am_auto_plugin_target bypass={.instance=am_auto_fx_address(source+1,slot-1,fx_auto_effect(stage)),.parameter=0,.kind=AM_AUTO_FX_SWITCH};
    snprintf(bypass.label,sizeof bypass.label,"%c FX%u Bypass",source==8?'M':'A'+source,slot);
    if(stage->kind==FX_STAGE_EXTERNAL){arrange_targets_external(stage->external_state);arrange_targets.items[arrange_targets.count++]=bypass;return;}
    if(stage->kind==FX_STAGE_NATIVE&&(!fx_own_is||!fx_own_retired))return;
    const struct fx_catalog_entry *effect=fx_catalog_find?fx_catalog_find(stage->native_id):NULL;
    const char *name=arrange_targets_fx_name(stage);
    static const char *const band[]={"Frequency","Gain","Type","Q","Enabled"};
    for(unsigned i=0;i<=FX_AUTO_OUTPUT;++i)if(fx_auto_parameter(stage,i)){
        char parameter[30];
        if(stage->kind==FX_STAGE_EQ){
            if(i==FX_AUTO_OUTPUT)snprintf(parameter,sizeof parameter,"Output");
            else snprintf(parameter,sizeof parameter,"B%u %s",1+i/FX_AUTO_BAND_FIELDS,band[i%FX_AUTO_BAND_FIELDS]);
        }else{
            const char *label=effect&&fx_catalog_parameter_label?fx_catalog_parameter_label(effect,i):NULL;
            if(label)snprintf(parameter,sizeof parameter,"%s",label);
            else snprintf(parameter,sizeof parameter,"Parameter %u",i+1);
        }
        struct am_auto_plugin_target target={.instance=am_auto_fx_address(source+1,slot-1,fx_auto_effect(stage)),
            .parameter=i,.kind=AM_AUTO_BUILTIN_FX};
        if(source==ARRANGE_TARGET_MASTER)snprintf(target.label,sizeof target.label,"Master FX%u %.14s / %.19s",slot,name,parameter);
        else snprintf(target.label,sizeof target.label,"%c FX%u %.16s / %.21s",'A'+source,slot,name,parameter);
        arrange_targets.items[arrange_targets.count++]=target;
    }
    arrange_targets.items[arrange_targets.count++]=bypass;
}

static void arrange_targets_highlight(unsigned item)
{
    for(unsigned i=0;i<arrange_targets.count;++i)
        if(arrange_targets.items[i].parameter==item){arrange_targets.index=i;return;}
}

static void arrange_targets_sources(void)
{
    arrange_targets.page=ARRANGE_TARGET_SOURCES;
    arrange_targets.index=arrange_targets.count=0;
    for(unsigned i=0;i<ARRANGE_TARGET_MASTER;++i){
        char label[32];
        snprintf(label,sizeof label,"Track %c",'A'+i);
        arrange_targets_add_row(i,label);
    }
    arrange_targets_add_row(ARRANGE_TARGET_MASTER,"Master");
    char instrument[AM_AUTO_PLUGIN_LABEL];
    snprintf(instrument,sizeof instrument,"Instrument / %.40s",arrange_targets.instrument_name);
    arrange_targets_add_row(ARRANGE_TARGET_SYNTH,instrument);
    for(unsigned k=0;k<3;++k)if(arrange_targets.owners[k]){
        char label[48];
        snprintf(label,sizeof label,"Synth %u / %s",k+1,arrange_targets.plugins[k]?"Plugin":"AM Synth");
        arrange_targets_add_row(ARRANGE_TARGET_SLOT1+k,label);
    }
    arrange_targets_add_row(ARRANGE_TARGET_LANES,"Automation lanes");
    arrange_targets_add_row(ARRANGE_TARGET_FLEX,"Flex Beat");
    arrange_targets_add_row(ARRANGE_TARGET_PADFX,"Pad FX");
    arrange_targets_highlight(arrange_targets.source);
}

static void arrange_targets_slots(void)
{
    arrange_targets.page=ARRANGE_TARGET_SLOTS;
    arrange_targets.index=arrange_targets.count=0;
    unsigned source=arrange_targets.source;
    if(source<ARRANGE_TARGET_MASTER)arrange_targets_add_row(0,"Mixer (Level, Pan, Mute, Solo)");
    if(!arrange_targets.have_project)return;
    const struct fx_chain_config *fx=arrange_targets_fx();
    for(unsigned i=0;i<fx->count&&i<FX_CHAIN_MAX;++i){
        const struct fx_stage *stage=&fx->stage[i];
        if(stage->kind==FX_STAGE_EMPTY)continue;
        if(stage->kind==FX_STAGE_NATIVE&&(!fx_own_is||!fx_own_retired||!fx_auto_parameter(stage,0)))continue;
        char label[AM_AUTO_PLUGIN_LABEL];
        snprintf(label,sizeof label,"FX %u / %.44s",i+1,arrange_targets_fx_name(stage));
        arrange_targets_add_row(i+1,label);
    }
    arrange_targets_highlight(arrange_targets.slot);
}

static void arrange_targets_begin(unsigned lane)
{
    int pending=0;
    arrange_targets.have_project=sample_record_mix_snapshot&&
        sample_record_mix_snapshot(&arrange_targets.project,&pending)&&!pending;
    memset(arrange_targets.owners,0,sizeof arrange_targets.owners);
    memset(arrange_targets.plugins,0,sizeof arrange_targets.plugins);
    uint64_t epoch,receipt;
    if(pt_synth_slots_initialized()&&pt_synth_slots(arrange_targets.owners,&epoch,&receipt)&&arrange_targets.have_project){
        for(unsigned k=0;k<3;++k)for(unsigned j=0;j<arrange_targets.project.external_instrument_count;++j)
            if(arrange_targets.project.external_instrument[j].id==arrange_targets.owners[k])
                arrange_targets.plugins[k]=arrange_targets.project.external_instrument[j].state;
    }
    arrange_targets.instrument_state=0;
    if(arrange_targets.have_project)for(unsigned i=0;i<arrange_targets.project.external_instrument_count;++i)
        if(!arrange_targets.project.external_instrument[i].id){arrange_targets.instrument_state=arrange_targets.project.external_instrument[i].state;break;}
    const struct fx_catalog_entry *instrument=NULL;
    if(arrange_targets.instrument_state&&am_external_snapshot_id&&fx_catalog_find)
        instrument=fx_catalog_find(am_external_snapshot_id(arrange_targets.instrument_state));
    snprintf(arrange_targets.instrument_name,sizeof arrange_targets.instrument_name,"%s",
        instrument?instrument->name:arrange_targets.instrument_state?"Plugin":"AM Synth");
    arrange_targets.initial_lane=lane;
    arrange_targets.source=lane<AM_AUTO_MIX_LANES?lane/AM_AUTO_FIELDS:ARRANGE_TARGET_LANES;
    arrange_targets.slot=0;
    arrange_targets_sources();
    arrange_menu=ARRANGE_AUTO_TARGETS;
}

static void arrange_targets_open(void)
{
    arrange_targets_begin(arrange_auto_lane);
}

static void arrange_targets_open_lfo(unsigned lane)
{
    arrange_targets_begin(lane);
}

static void arrange_targets_show_parameters(void)
{
    arrange_targets_parameters();
    unsigned lane=arrange_lfo.active&&arrange_lfo.configured?arrange_lfo.lane:arrange_targets.initial_lane;
    struct am_auto_plugin_target target={.parameter=lane};
    if(lane>=AM_AUTO_MIX_LANES&&
       (!pt_arr_auto_plugin_info||!pt_arr_auto_plugin_info(lane-AM_AUTO_MIX_LANES,&target)))return;
    for(unsigned i=0;i<arrange_targets.count;++i)
        if(arrange_lfo_same_target(&arrange_targets.items[i],&target)){arrange_targets.index=i;break;}
}

static int arrange_targets_button(unsigned code)
{
    unsigned page=arrange_targets.page;
    if(code==B1){
        if(page==ARRANGE_TARGET_PARAMETERS&&arrange_targets.source<ARRANGE_TARGET_SYNTH)arrange_targets_slots();
        else if(page!=ARRANGE_TARGET_SOURCES)arrange_targets_sources();
        else if(arrange_lfo.active){arrange_lfo.active=0;arrange_menu=arrange_lfo.return_menu;}
        else arrange_menu=0;
    }else if(code==B2){
        if(page==ARRANGE_TARGET_SOURCES){
            arrange_targets.source=ARRANGE_TARGET_LANES;
            arrange_targets_show_parameters();
        }else arrange_targets_sources();
    }else if((code==B3||code==0x6f)&&arrange_targets.count){
        const struct am_auto_plugin_target *item=&arrange_targets.items[arrange_targets.index];
        if(page==ARRANGE_TARGET_SOURCES){
            arrange_targets.source=item->parameter;
            arrange_targets.slot=0;
            if(arrange_targets.source>=ARRANGE_TARGET_SYNTH)
                arrange_targets_show_parameters();
            else arrange_targets_slots();
        }else if(page==ARRANGE_TARGET_SLOTS){
            arrange_targets.slot=item->parameter;
            arrange_targets_show_parameters();
        }else if(arrange_lfo.active){
            if(am_auto_target_step(item->kind,item->parameter))say("Switch / Step events only");
            else arrange_lfo_pick(item);
        }
        else if(arrange_auto_busy())say("Stop and disarm automation first");
        else{
            unsigned lane=item->parameter;
            if(!item->instance||(pt_arr_auto_add_target&&pt_arr_auto_add_target(item,&lane))){
                arrange_auto_lane=lane;
                arrange_auto_open();
            }else say("No free automation lane");
        }
    }
    if(arrange_lfo.active&&arrange_menu==ARRANGE_AUTO_TARGETS&&(code==B1||code==B2))arrange_lfo.status=NULL;
    repaint(screen);return 1;
}

static int arrange_targets_control(unsigned cc,unsigned value)
{
    if(value>127||!arrange_targets.count)return 1;
    int last=(int)arrange_targets.count-1;
    if(cc==DATA_ENCODER){
        int delta=value>64?(int)value-128:value==64?0:(int)value;
        arrange_targets.index=(unsigned)arrange_clamp((int)arrange_targets.index+delta,0,last);
    }else if(cc==0x14)arrange_targets.index=(unsigned)ui_list_fader(value,last);
    repaint(screen);return 1;
}

static void arrange_targets_paint(void *g)
{
    unsigned source=arrange_targets.source,slot=arrange_targets.slot,page=arrange_targets.page;
    char title[68];
    if(page==ARRANGE_TARGET_SOURCES)snprintf(title,sizeof title,"Choose a source");
    else if(source==ARRANGE_TARGET_FLEX)snprintf(title,sizeof title,"Flex Beat");
    else if(source==ARRANGE_TARGET_PADFX)snprintf(title,sizeof title,"Pad FX");
    else if(source==ARRANGE_TARGET_LANES)snprintf(title,sizeof title,"Automation lanes");
    else if(source>=ARRANGE_TARGET_SLOT1)snprintf(title,sizeof title,"Synth %u",source-ARRANGE_TARGET_SLOT1+1);
    else if(source==ARRANGE_TARGET_SYNTH)snprintf(title,sizeof title,"%s",arrange_targets.instrument_name);
    else if(source==ARRANGE_TARGET_MASTER&&page==ARRANGE_TARGET_SLOTS)snprintf(title,sizeof title,"Master");
    else if(source==ARRANGE_TARGET_MASTER)snprintf(title,sizeof title,"Master / FX %u",slot);
    else if(page==ARRANGE_TARGET_SLOTS)snprintf(title,sizeof title,"Track %c",'A'+source);
    else if(slot)snprintf(title,sizeof title,"Track %c / FX %u",'A'+source,slot);
    else snprintf(title,sizeof title,"Track %c / Mixer",'A'+source);
    colour(g,0xff000000u);rect(g,0,0,320,240);
    colour(g,0xffffffffu);
    AM_UI_NATIVE_BUTTONS(g);text(g,arrange_lfo.active&&page==ARRANGE_TARGET_SOURCES?"Cancel":"Back",0,4,106,25,13);
    text(g,page==ARRANGE_TARGET_SOURCES?"Lanes":"Sources",107,4,106,25,13);
    if(arrange_targets.count)text(g,page==ARRANGE_TARGET_PARAMETERS?
        (arrange_lfo.active?"Next":"Edit"):"Open",214,4,106,25,13);
    if(arrange_lfo.active){
        colour(g,0xffc7d7deu);text_at(g,"LFO 1/2  Choose parameter",6,30,308,13,10,0x21);
    }
    colour(g,0xffffc247u);text(g,title,6,42,308,20,14);
    unsigned first=(unsigned)ui_list_first((int)arrange_targets.index,(int)arrange_targets.count,4);
    for(unsigned i=first;i<arrange_targets.count&&i<first+4;++i){
        int y=66+((int)i-(int)first)*29;
        AM_UI_NATIVE_ROW(g,5,y,310,27,i==arrange_targets.index,0);
        colour(g,i==arrange_targets.index?AM_UI_ACCENT:0xffffffffu);text_at(g,arrange_targets.items[i].label,9,y+2,300,23,12,0x21);
    }
    if(!arrange_targets.count){colour(g,0xffc7d7deu);text(g,"No automatable parameters here",5,83,310,24,12);}
    colour(g,0xffc7d7deu);
    text(g,arrange_lfo.active&&arrange_lfo.status?arrange_lfo.status:"Turn DATA to browse / click to select",4,203,312,24,11);
}
