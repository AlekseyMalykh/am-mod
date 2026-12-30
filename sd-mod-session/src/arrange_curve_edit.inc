/* Point operations shared by the timeline and the draft editor. UI thread only. */
struct arrange_curve_range {
    int64_t anchor, other;
    unsigned active, extending;
};

struct arrange_curve_move {
    int64_t offset, low, high;
    unsigned held, first, last;
    uint64_t epoch, receipt;
    unsigned block, stretch;
};

static struct {
    struct am_auto_point points[AM_AUTO_POINT_LIMIT];
    uint64_t epoch;
    unsigned count, domain, block;
    struct am_auto_region region;
} arrange_curve_clipboard;
static struct arrange_curve_range arrange_curve_timeline;
static struct arrange_curve_move arrange_curve_timeline_move;
static unsigned arrange_curve_timeline_lane;

static unsigned arrange_curve_lower(const struct am_auto_point *points,unsigned count,int64_t tick)
{
    unsigned first=0;
    while(first<count){
        unsigned middle=first+(count-first)/2;
        if(points[middle].tick<tick)first=middle+1;
        else count=middle;
    }
    return first;
}

static int64_t arrange_curve_first(struct arrange_curve_range range)
{
    return range.anchor<range.other?range.anchor:range.other;
}

static int64_t arrange_curve_last(struct arrange_curve_range range)
{
    return range.anchor>range.other?range.anchor:range.other;
}

static void arrange_curve_select(struct arrange_curve_range *range,int64_t at)
{
    if(range->extending){
        range->other=at;
        range->extending=0;
    }else{
        *range=(struct arrange_curve_range){at,at,1,1};
    }
}

static void arrange_curve_indices(const struct am_auto_point *points,unsigned count,
    struct arrange_curve_range range,int64_t cursor,unsigned *first,unsigned *last)
{
    *first=arrange_curve_lower(points,count,range.active?arrange_curve_first(range):cursor);
    *last=arrange_curve_lower(points,count,1+(range.active?arrange_curve_last(range):cursor));
}

static unsigned arrange_curve_domain(unsigned lane)
{
    return lane>=AM_AUTO_MIX_LANES?2:lane%AM_AUTO_FIELDS;
}

static int arrange_curve_copy(const struct am_auto_point *points,unsigned count,
    struct arrange_curve_range range,int64_t cursor,unsigned lane,uint64_t epoch)
{
    unsigned first,last;
    arrange_curve_indices(points,count,range,cursor,&first,&last);
    if(first==last)return 0;
    const int64_t start=points[first].tick;
    for(unsigned i=first;i<last;++i){
        arrange_curve_clipboard.points[i-first]=points[i];
        arrange_curve_clipboard.points[i-first].tick-=start;
    }
    arrange_curve_clipboard.epoch=epoch;
    arrange_curve_clipboard.domain=arrange_curve_domain(lane);
    arrange_curve_clipboard.count=last-first;
    arrange_curve_clipboard.block=0;
    return 1;
}

/* Replace a closed interval with sorted points. Validate before touching the draft. */
static int arrange_curve_replace(struct am_auto_point *points,unsigned *count,
    const struct am_auto_point *replacement,unsigned size,int64_t offset,int64_t first,int64_t last)
{
    unsigned begin=arrange_curve_lower(points,*count,first);
    unsigned end=arrange_curve_lower(points,*count,last+1);
    if(*count-(end-begin)+size>AM_AUTO_POINT_LIMIT)return 0;
    memmove(points+begin+size,points+end,(*count-end)*sizeof *points);
    for(unsigned i=0;i<size;++i){
        points[begin+i]=replacement[i];
        points[begin+i].tick+=offset;
    }
    *count=*count-(end-begin)+size;
    return 1;
}

/* Paste merges individual points, replacing only points at the same tick. */
static int arrange_curve_paste(struct am_auto_point *points,unsigned *count,
    unsigned lane,uint64_t epoch,int64_t at,int64_t length,struct arrange_curve_range *range)
{
    unsigned n=arrange_curve_clipboard.count;
    const struct am_auto_point *clip=arrange_curve_clipboard.points;
    if(!n||arrange_curve_clipboard.epoch!=epoch||
       arrange_curve_clipboard.domain!=arrange_curve_domain(lane)||
       at<0||at>=length||clip[n-1].tick>=length-at)return 0;
    unsigned added=0;
    for(unsigned i=0;i<n;++i){
        int64_t tick=at+clip[i].tick;
        unsigned index=arrange_curve_lower(points,*count,tick);
        added+=index==*count||points[index].tick!=tick;
    }
    if(*count+added>AM_AUTO_POINT_LIMIT)return 0;
    for(unsigned i=0;i<n;++i){
        int64_t tick=at+clip[i].tick;
        arrange_curve_replace(points,count,clip+i,1,at,tick,tick);
    }
    *range=(struct arrange_curve_range){at,at+clip[n-1].tick,1,0};
    return 1;
}

static int arrange_curve_move_begin(struct arrange_curve_move *move,
    const struct am_auto_point *points,unsigned count,struct arrange_curve_range range,
    int64_t cursor,int64_t length,uint64_t epoch,uint64_t receipt)
{
    unsigned first,last;
    arrange_curve_indices(points,count,range,cursor,&first,&last);
    if(first==last)return 0;
    int64_t floor=first?points[first-1].tick+1:0;
    int64_t ceiling=last<count&&points[last].tick<length?points[last].tick-1:length-1;
    if(ceiling<points[last-1].tick)return 0;
    *move=(struct arrange_curve_move){0,floor-points[first].tick,ceiling-points[last-1].tick,
                                      1,first,last,epoch,receipt,0,0};
    return 1;
}

static int arrange_curve_chop(struct am_auto_point *points,unsigned *count,int64_t at,
    struct arrange_curve_range *range)
{
    unsigned next=arrange_curve_lower(points,*count,at);
    if(!next||next==*count||at>=points[*count-1].tick)return 0;
    int64_t end=range->active&&arrange_curve_last(*range)>at?arrange_curve_last(*range):points[*count-1].tick;
    if(points[next].tick!=at){
        const struct am_auto_point left=points[next-1];
        const struct am_auto_point split={at,am_auto_value(left,points[next],at),left.curve};
        if(!arrange_curve_replace(points,count,&split,1,0,at,at))return 0;
    }
    *range=(struct arrange_curve_range){at,end,1,0};
    return 1;
}

static void arrange_curve_move_apply(const struct arrange_curve_move *move,
    struct am_auto_point *points,struct arrange_curve_range *range,int64_t length)
{
    for(unsigned i=move->first;i<move->last;++i)points[i].tick+=move->offset;
    if(range->active){
        int64_t anchor=range->anchor+move->offset,other=range->other+move->offset;
        range->anchor=anchor<0?0:anchor>=length?length-1:anchor;
        range->other=other<0?0:other>=length?length-1:other;
    }
}

static unsigned arrange_region_at(const struct am_auto_region *regions,unsigned count,int64_t at)
{
    for(unsigned i=0;i<count;++i)
        if(at>=regions[i].start&&at<regions[i].end)return i;
    return count;
}

static int arrange_region_insert(struct am_auto_region *regions,unsigned *count,
    struct am_auto_region region)
{
    if(*count==AM_AUTO_REGION_LIMIT||region.start>=region.end)return 0;
    unsigned i=0;
    while(i<*count&&regions[i].end<=region.start)++i;
    if(i<*count&&regions[i].start<region.end)return 0;
    memmove(regions+i+1,regions+i,(*count-i)*sizeof *regions);
    regions[i]=region;++*count;
    return 1;
}

static void arrange_region_remove(struct am_auto_region *regions,unsigned *count,unsigned i)
{
    --*count;
    memmove(regions+i,regions+i+1,(*count-i)*sizeof *regions);
}

static int arrange_region_chop(struct am_auto_region *regions,unsigned *size,
    struct am_auto_point *points,unsigned *count,int64_t at,struct arrange_curve_range *range)
{
    unsigned i=arrange_region_at(regions,*size,at);
    if(i==*size)return arrange_curve_chop(points,count,at,range);
    struct am_auto_region right=regions[i];
    if(*size==AM_AUTO_REGION_LIMIT||at==right.start)return 0;
    if(right.kind==AM_AUTO_REGION_LFO)
        right.offset=(right.offset+(at-right.start)%right.period)%right.period;
    else{
        unsigned next=arrange_curve_lower(points,*count,at);
        if(next&&(next==*count||points[next].tick!=at)){
            struct am_auto_point split=points[next-1];
            if(next<*count)split.value=am_auto_value(points[next-1],points[next],at);
            split.tick=at;
            if(!arrange_curve_replace(points,count,&split,1,0,at,at))return 0;
        }
    }
    regions[i].end=at;
    right.start=at;
    arrange_region_insert(regions,size,right);
    *range=(struct arrange_curve_range){0};
    return 1;
}

static int arrange_region_repeat(struct am_auto_region *regions,unsigned *size,
    struct am_auto_point *points,unsigned *count,int64_t at,int64_t length)
{
    unsigned i=arrange_region_at(regions,*size,at);
    if(i==*size)return 0;
    struct am_auto_region copy=regions[i];
    const int64_t duration=copy.end-copy.start;
    const unsigned begin=arrange_curve_lower(points,*count,copy.start);
    const unsigned end=arrange_curve_lower(points,*count,copy.end);
    if(duration>length-copy.end)return 0;
    copy.start=copy.end;copy.end+=duration;
    if(copy.kind==AM_AUTO_REGION_POINTS&&(*count+end-begin>AM_AUTO_POINT_LIMIT||
        (end<*count&&points[end].tick<copy.end)))return 0;
    if(!arrange_region_insert(regions,size,copy))return 0;
    if(copy.kind==AM_AUTO_REGION_POINTS){
        memmove(points+end+(end-begin),points+end,(*count-end)*sizeof *points);
        for(unsigned j=begin;j<end;++j){
            points[end+j-begin]=points[j];
            points[end+j-begin].tick+=duration;
        }
        *count+=end-begin;
    }
    return 1;
}

static int arrange_region_move_begin(struct arrange_curve_move *move,
    const struct am_auto_region *regions,unsigned size,const struct am_auto_point *points,
    unsigned count,struct arrange_curve_range range,int64_t at,int64_t length,
    uint64_t epoch,uint64_t receipt,int stretch)
{
    unsigned i=arrange_region_at(regions,size,at);
    if(!range.active&&i<size&&!stretch){
        const struct am_auto_region r=regions[i];
        unsigned a=arrange_curve_lower(points,count,r.start),b=arrange_curve_lower(points,count,r.end);
        int64_t low=i?regions[i-1].end:0,high=i+1<size?regions[i+1].start:length;
        if(r.kind==AM_AUTO_REGION_POINTS){
            if(a&&points[a-1].tick+1>low)low=points[a-1].tick+1;
            if(b<count&&points[b].tick<high)high=points[b].tick;
        }else a=b=0;
        if(low>r.start||high<r.end)return 0;
        *move=(struct arrange_curve_move){0,low-r.start,high-r.end,1,a,b,epoch,receipt,i+1,0};
        return 1;
    }
    if(!arrange_curve_move_begin(move,points,count,range,at,length,epoch,receipt))return 0;
    if(stretch){
        if(move->last-move->first<2){move->held=0;return 0;}
        move->stretch=1;
        move->low=(int64_t)(move->last-move->first-1)-(points[move->last-1].tick-points[move->first].tick);
    }
    return 1;
}

static int64_t arrange_curve_scaled(const struct am_auto_point *points,
    const struct arrange_curve_move *move,unsigned i)
{
    int64_t start=points[move->first].tick,width=points[move->last-1].tick-start;
    return start+(int64_t)(((__int128)(points[i].tick-start)*(width+move->offset)+width/2)/width);
}

static int arrange_region_move_apply(const struct arrange_curve_move *move,struct am_auto_region *regions,
    struct am_auto_point *points,struct arrange_curve_range *range,int64_t length)
{
    if(move->stretch){
        int64_t prev=-1;
        for(unsigned i=move->first;i<move->last;++i){
            int64_t at=arrange_curve_scaled(points,move,i);
            if(at<=prev)return 0;
            prev=at;
        }
        for(unsigned i=move->first+1;i+1<move->last;++i)
            points[i].tick=arrange_curve_scaled(points,move,i);
        points[move->last-1].tick+=move->offset;
        *range=(struct arrange_curve_range){points[move->first].tick,points[move->last-1].tick,1,0};
        return 1;
    }
    if(move->block){
        regions[move->block-1].start+=move->offset;
        regions[move->block-1].end+=move->offset;
    }
    arrange_curve_move_apply(move,points,range,length);
    return 1;
}

static int arrange_curve_snap(struct am_auto_point *points,unsigned count,
    struct arrange_curve_range *range,int64_t at,int64_t grid,int64_t length)
{
    unsigned a,b;
    arrange_curve_indices(points,count,*range,at,&a,&b);
    if(a==b)return 0;
    int64_t prev=a?points[a-1].tick:-1,limit=b<count?points[b].tick:length;
    for(unsigned i=a;i<b;++i){
        int64_t tick=(points[i].tick+grid/2)/grid*grid;
        if(tick<=prev||tick>=limit)return 0;
        prev=tick;
    }
    for(unsigned i=a;i<b;++i)points[i].tick=(points[i].tick+grid/2)/grid*grid;
    *range=(struct arrange_curve_range){points[a].tick,points[b-1].tick,1,0};
    return 1;
}

static int arrange_region_copy(const struct am_auto_region *regions,unsigned size,
    const struct am_auto_point *points,unsigned count,struct arrange_curve_range range,
    int64_t cursor,unsigned lane,uint64_t epoch)
{
    unsigned i=arrange_region_at(regions,size,cursor);
    if(range.active||i==size)return arrange_curve_copy(points,count,range,cursor,lane,epoch);
    const struct am_auto_region r=regions[i];
    unsigned a=arrange_curve_lower(points,count,r.start),b=arrange_curve_lower(points,count,r.end);
    if(r.kind==AM_AUTO_REGION_LFO)b=a;
    for(unsigned j=a;j<b;++j){
        arrange_curve_clipboard.points[j-a]=points[j];
        arrange_curve_clipboard.points[j-a].tick-=r.start;
    }
    arrange_curve_clipboard.count=b-a;
    arrange_curve_clipboard.domain=arrange_curve_domain(lane);
    arrange_curve_clipboard.epoch=epoch;
    arrange_curve_clipboard.block=1;
    arrange_curve_clipboard.region=r;
    return 1;
}

static int arrange_region_paste(struct am_auto_region *regions,unsigned *size,
    struct am_auto_point *points,unsigned *count,unsigned lane,uint64_t epoch,
    int64_t at,int64_t length,struct arrange_curve_range *range)
{
    if(!arrange_curve_clipboard.block)
        return arrange_curve_paste(points,count,lane,epoch,at,length,range);
    struct am_auto_region r=arrange_curve_clipboard.region;
    int64_t duration=r.end-r.start;
    if(epoch!=arrange_curve_clipboard.epoch||arrange_curve_domain(lane)!=arrange_curve_clipboard.domain||
       at<0||at>=length||duration>length-at)return 0;
    r.start=at;r.end=at+duration;
    const unsigned begin=arrange_curve_lower(points,*count,at),n=arrange_curve_clipboard.count;
    if(r.kind==AM_AUTO_REGION_POINTS&&(*count+n>AM_AUTO_POINT_LIMIT||
        (begin<*count&&points[begin].tick<r.end)))return 0;
    if(!arrange_region_insert(regions,size,r))return 0;
    if(n)arrange_curve_replace(points,count,arrange_curve_clipboard.points,n,at,at,r.end-1);
    *range=(struct arrange_curve_range){0};
    return 1;
}
