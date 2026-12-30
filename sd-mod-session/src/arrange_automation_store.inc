// The Store mutex owns recording. All audio-visible fields are atomic.
using Automation = decltype(Arrangement::automation);
using PluginAutomation = decltype(Arrangement::plugin_automation);
using AutomationRegions = decltype(Arrangement::automation_regions);
using Regions = AutomationRegions::value_type;
struct PublishedRegion {
    std::atomic<int64_t> start{0},end{0};
    std::atomic<unsigned> kind{0},muted{0},shape{0},period{1},phase{0},offset{0},centre{0},depth{0};
};
struct AutomationLane {
    std::atomic<unsigned> count{0},region_count{0},curve_muted{0};
    PublishedRegion regions[AM_AUTO_REGION_LIMIT];
    std::atomic<int64_t> tick[AM_AUTO_POINT_LIMIT]{};
    std::atomic<float> value[AM_AUTO_POINT_LIMIT]{};
    std::atomic<unsigned> curve[AM_AUTO_POINT_LIMIT]{};
};
static_assert(ATOMIC_LLONG_LOCK_FREE == 2 && ATOMIC_INT_LOCK_FREE == 2,
              "Automation requires lock-free time and value publication");
AutomationLane automation_lanes[AM_AUTO_MIX_LANES];
struct PluginAutomationSlot {
    std::atomic<uint64_t> instance{0};
    std::atomic<unsigned> parameter{0},kind{0};
    AutomationLane lane;
};
PluginAutomationSlot plugin_automation_lanes[AM_AUTO_PLUGIN_LANES];
std::atomic<uint64_t> plugin_automation_generation{0}, plugin_automation_epoch{0};
std::atomic<unsigned> plugin_automation_count{0};
std::atomic<uint64_t> automation_generation{0}, automation_epoch{0};
std::atomic<unsigned> automation_mask{0};
std::atomic<bool> automation_armed{false},automation_learning{false};
unsigned automation_learned=UINT_MAX;
std::atomic<uint32_t> automation_muted{0},automation_curve_muted{0};
struct AutomationTouch {
    int64_t tick = -1;
    uint64_t lap = 0;
    std::chrono::steady_clock::time_point at;
};
struct AutomationTake {
    Automation lanes;
    PluginAutomation plugins;
    AutomationRegions regions;
    std::shared_ptr<const State> base;
    AutomationTouch touch[AM_AUTO_MIX_LANES], plugin_touch[AM_AUTO_PLUGIN_LANES];
    unsigned last_lane=0;

    explicit AutomationTake(std::shared_ptr<const State> state):
        lanes(state->song.automation), plugins(state->song.plugin_automation),
        regions(state->song.automation_regions), base(state) {}

    std::size_t point_count() const {
        std::size_t result=0;
        for (const auto &lane : lanes) result+=lane.size();
        for (const auto &lane : plugins) result+=lane.points.size();
        return result;
    }
};
std::unique_ptr<AutomationTake> automation_take;

void publish_automation_points(AutomationLane &target,const std::vector<am_auto_point> *points) {
    const auto count=points?points->size():0;
    for (unsigned j=0;j<count;++j) {
        target.tick[j].store((*points)[j].tick);
        target.value[j].store((*points)[j].value);
        target.curve[j].store((*points)[j].curve);
    }
    target.count.store(count);
}

void publish_regions(AutomationLane &target,const Regions *regions,unsigned lane) {
    unsigned used=0;
    const bool curve_muted=(automation_curve_muted.load()&(UINT32_C(1)<<lane))!=0;
    if(regions)for(const auto &r:*regions)if(r.kind==AM_AUTO_REGION_LFO||r.muted||curve_muted){
        auto &dest=target.regions[used++];
        dest.start.store(r.start);dest.end.store(r.end);dest.kind.store(r.kind);dest.muted.store(r.muted);
        dest.shape.store(r.shape);dest.period.store(r.period);dest.phase.store(r.phase);
        dest.offset.store(r.offset);dest.centre.store(r.centre);dest.depth.store(r.depth);
    }
    target.curve_muted.store(curve_muted);
    target.region_count.store(used);
}

void publish_plugin_automation(const PluginAutomation *plugins,const AutomationRegions *regions,unsigned dirty=UINT_MAX) {
    plugin_automation_generation.fetch_add(1);
    const auto count=plugins?plugins->size():0;
    for (unsigned i=0;i<count;++i) {
        if (!(dirty&(1u<<i))) continue;
        const auto &source=(*plugins)[i];
        auto &target=plugin_automation_lanes[i];
        target.instance.store(source.target.instance);
        target.parameter.store(source.target.parameter);
        target.kind.store(source.target.kind);
        publish_automation_points(target.lane,&source.points);
        publish_regions(target.lane,regions?&(*regions)[AM_AUTO_MIX_LANES+i]:nullptr,AM_AUTO_MIX_LANES+i);
    }
    plugin_automation_count.store(count);
    plugin_automation_epoch.store(epoch.load());
    plugin_automation_generation.fetch_add(1);
}

void publish_automation(const Automation *lanes,const AutomationRegions *regions,unsigned dirty=0xffffu) {
    automation_generation.fetch_add(1);
    auto active = automation_mask.load();
    for (unsigned i = 0; i < AM_AUTO_TRACKS * AM_AUTO_FIELDS; ++i) {
        const unsigned bit = 1u << i;
        if (!(dirty & bit)) continue;
        const auto *points=lanes?&(*lanes)[i]:nullptr;
        publish_automation_points(automation_lanes[i],points);
        publish_regions(automation_lanes[i],regions?&(*regions)[i]:nullptr,i);
        if ((points&&!points->empty())||automation_lanes[i].region_count.load()) active |= bit;
        else active &= ~bit;
    }
    automation_mask.store(active);
    automation_epoch.store(epoch.load());
    automation_generation.fetch_add(1);
}

void reset_automation() {
    automation_armed.store(false);
    automation_learning.store(false);
    automation_learned=UINT_MAX;
    automation_take.reset();
}

bool same_points(const std::vector<am_auto_point> &a,const std::vector<am_auto_point> &b) {
    if (a.size()!=b.size()) return false;
    for (unsigned i=0;i<a.size();++i)
        if (a[i].tick!=b[i].tick||a[i].value!=b[i].value||a[i].curve!=b[i].curve) return false;
    return true;
}

bool same_target(const am_auto_plugin_target &a,const am_auto_plugin_target &b) {
    return a.kind==b.kind&&a.instance==b.instance&&a.parameter==b.parameter;
}

bool same_regions(const Regions &a,const Regions &b) {
    if(a.size()!=b.size())return false;
    for(unsigned i=0;i<a.size();++i){
        const auto &x=a[i],&y=b[i];
        if(x.start!=y.start||x.end!=y.end||x.kind!=y.kind||x.shape!=y.shape||
           x.period!=y.period||x.phase!=y.phase||x.offset!=y.offset||
           x.centre!=y.centre||x.depth!=y.depth||x.muted!=y.muted)return false;
    }
    return true;
}

bool same_automation(const Arrangement &a,const Arrangement &b) {
    for(unsigned i=0;i<a.automation_regions.size();++i)
        if(!same_regions(a.automation_regions[i],b.automation_regions[i]))return false;
    for (unsigned i=0;i<a.automation.size();++i)
        if (!same_points(a.automation[i],b.automation[i])) return false;
    if (a.plugin_automation.size()!=b.plugin_automation.size()) return false;
    for (unsigned i=0;i<a.plugin_automation.size();++i) {
        const auto &x=a.plugin_automation[i],&y=b.plugin_automation[i];
        if (!same_target(x.target,y.target)||!same_points(x.points,y.points))return false;
    }
    return true;
}

bool write_automation(std::vector<am_auto_point> &lane, int64_t tick, float value,
                      int64_t previous) {
    auto after = std::upper_bound(lane.begin(), lane.end(), tick,
        [](int64_t time, const am_auto_point &p) { return time < p.tick; });
    auto first = std::lower_bound(lane.begin(), after, tick,
        [](const am_auto_point &p, int64_t time) { return p.tick < time; });
    const unsigned curve = first != after && first->curve != AM_AUTO_RELEASE ? first->curve : unsigned(AM_AUTO_LINEAR);
    if (previous >= 0 && previous < tick) {
        first = std::upper_bound(lane.begin(), after, previous,
            [](int64_t time, const am_auto_point &p) { return time < p.tick; });
    }
    if (lane.size() - (after - first) >= AM_AUTO_POINT_LIMIT) return false;
    lane.insert(lane.erase(first, after), am_auto_point{tick, value, curve});
    return true;
}

const std::vector<am_auto_point> &lane_points(const Arrangement &song,unsigned lane) {
    static const std::vector<am_auto_point> empty;
    if(lane<AM_AUTO_MIX_LANES)return song.automation[lane];
    const unsigned i=lane-AM_AUTO_MIX_LANES;
    return i<song.plugin_automation.size()?song.plugin_automation[i].points:empty;
}

bool touch_value(const Arrangement &song,unsigned lane,int64_t tick,am_auto_point &out) {
    const auto &points=lane_points(song,lane);
    auto next=std::upper_bound(points.begin(),points.end(),tick,
        [](int64_t time,const am_auto_point &p){return time<p.tick;});
    if(next==points.begin())return false;
    const auto left=*(next-1);
    if(left.curve==AM_AUTO_RELEASE)return false;
    out={tick,next==points.end()?left.value:am_auto_value(left,*next,tick),left.curve};
    return true;
}

bool write_touch(std::vector<am_auto_point> &points,Regions &regions,const Arrangement &base,
                 unsigned lane,int64_t tick,float value,int64_t previous) {
    const bool continuous=previous>=0&&previous<=tick;
    const int64_t first=continuous?previous:tick;
    const int64_t end=tick+1;
    auto put=[&](am_auto_point point){
        auto at=std::lower_bound(points.begin(),points.end(),point.tick,
            [](const am_auto_point &p,int64_t time){return p.tick<time;});
        if(at!=points.end()&&at->tick==point.tick)return true;
        if(points.size()==AM_AUTO_POINT_LIMIT)return false;
        points.insert(at,point);
        return true;
    };
    am_auto_point boundary;
    if(!continuous&&tick>0&&touch_value(base,lane,tick-1,boundary)&&!put(boundary))return false;
    if(!write_automation(points,tick,value,continuous?previous:-1))return false;
    const bool overwriting=!lane_points(base,lane).empty()||!base.automation_regions[lane].empty();
    if(overwriting){
        auto at=std::lower_bound(points.begin(),points.end(),tick,
            [](const am_auto_point &p,int64_t time){return p.tick<time;});
        at->curve=AM_AUTO_STEP;
        if(continuous&&previous<tick&&at!=points.begin())(at-1)->curve=AM_AUTO_LINEAR;
        if(end<base.length){
            if(!touch_value(base,lane,end,boundary))boundary={end,0,AM_AUTO_RELEASE};
            if(!put(boundary))return false;
        }
    }

    Regions surviving;
    for(auto region:regions){
        if(region.kind!=AM_AUTO_REGION_LFO||region.end<=first||region.start>=end){
            surviving.push_back(region);
            continue;
        }
        if(region.start<first){auto left=region;left.end=first;surviving.push_back(left);}
        if(region.end>end){
            region.offset=unsigned((region.offset+end-region.start)%region.period);
            region.start=end;surviving.push_back(region);
        }
    }
    if(surviving.size()>AM_AUTO_REGION_LIMIT)return false;
    regions=std::move(surviving);
    return true;
}

bool read_automation(const AutomationLane &lane,unsigned index,long double tick,float &out) {
    const unsigned n=lane.region_count.load();
    bool curve_muted=lane.curve_muted.load()!=0;
    for(unsigned i=0;i<n;++i){
        const auto &l=lane.regions[i];
        const int64_t start=l.start.load();
        if(tick<start)break;
        if(tick>=l.end.load())continue;
        if(l.muted.load())return false;
        if(l.kind.load()==AM_AUTO_REGION_POINTS){curve_muted=false;break;}
        const am_auto_region r{start,0,AM_AUTO_REGION_LFO,l.shape.load(),l.period.load(),
            l.phase.load(),l.offset.load(),l.centre.load(),l.depth.load(),0};
        if(!r.period)break;
        out=am_auto_lfo_value(index,&r,static_cast<double>(tick));
        return true;
    }
    if(curve_muted)return false;
    unsigned first = 0, last = lane.count.load(), end = last;
    while (first < last) {
        const unsigned middle = first + (last - first) / 2;
        if (lane.tick[middle].load() <= tick) first = middle + 1;
        else last = middle;
    }
    if (!first) return false;
    const am_auto_point left{lane.tick[first - 1].load(), lane.value[first - 1].load(),
                             lane.curve[first - 1].load()};
    if(left.curve==AM_AUTO_RELEASE)return false;
    out = left.value;
    if (first < end) {
        const am_auto_point right{lane.tick[first].load(), lane.value[first].load(), lane.curve[first].load()};
        out = am_auto_value(left, right, tick);
    }
    return true;
}
