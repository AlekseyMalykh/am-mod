extern "C" void am_performance_automation_drain(void) __attribute__((weak));
static std::atomic<uint64_t> manual_switch_epoch{0};
static std::atomic<unsigned> manual_switch_bits{0};
extern "C" void pt_arr_manual_switches(uint64_t generation,unsigned mask,unsigned values){
    if(!mask){manual_switch_bits.store(0);return;}
    if(generation!=epoch.load()||automation_armed.load())return;
    if(manual_switch_epoch.load()!=generation){
        manual_switch_bits.store(0);
        manual_switch_epoch.store(generation);
    }
    unsigned old=manual_switch_bits.load();
    manual_switch_bits.store((old&~mask)|(values&mask)|(mask<<16));
}
extern "C" int pt_arr_auto_arm(void) {
    std::lock_guard<std::mutex> lock(mutex);
    if (!current || current->mode == 2 || current->arr_mode == 2) return 0;
    automation_learning.store(false);
    manual_switch_bits.store(0);
    automation_armed.store(true);
    return 1;
}

extern "C" int pt_arr_auto_armed(void) { return automation_armed.load(); }

extern "C" int pt_arr_auto_learn_arm(void) {
    std::lock_guard<std::mutex> lock(mutex);
    if(!current||current->mode==2||current->arr_mode==2||automation_armed.load())return 0;
    automation_learned=UINT_MAX;
    automation_learning.store(true);
    return 1;
}

extern "C" int pt_arr_auto_learning(void) { return automation_learning.load(); }
extern "C" void pt_arr_auto_learn_cancel(void) { automation_learning.store(false); }

static int add_automation_target(const am_auto_plugin_target *target,unsigned *out,
    const am_auto_region *lfo,uint64_t generation,uint64_t receipt) {
    if(!out||!target||!target->instance||!am_auto_target_parameter_valid(target->kind,target->parameter)||!target->label[0]||
       !std::memchr(target->label,0,sizeof target->label))return 0;
    unsigned lane=0;
    if(!lfo){
        std::lock_guard<std::mutex> lock(mutex);
        if(!current||automation_armed.load())return 0;
        generation=epoch.load();
        const auto &plugins=current->song.plugin_automation;
        while(lane<plugins.size()&&!same_target(plugins[lane].target,*target))++lane;
        if(lane<plugins.size()){*out=AM_AUTO_MIX_LANES+lane;return 1;}
    }
    const int ok=arrange([&](Arrangement &song,Library &){
        if(epoch.load()!=generation||automation_armed.load()||(lfo&&serial.load()!=receipt))return Result::stale;
        auto &plugins=song.plugin_automation;
        auto slot=std::find_if(plugins.begin(),plugins.end(),[&](const PluginAutomationLane &entry){
            return same_target(entry.target,*target);
        });
        if(lfo&&(slot!=plugins.end()||lfo->kind!=AM_AUTO_REGION_LFO||lfo->end>song.length))
            return Result::invalid;
        if(slot==plugins.end())slot=std::find_if(plugins.begin(),plugins.end(),[&](const PluginAutomationLane &entry){
            return entry.points.empty()&&song.automation_regions[AM_AUTO_MIX_LANES+(&entry-plugins.data())].empty();
        });
        lane=static_cast<unsigned>(slot-plugins.begin());
        if(lane>=AM_AUTO_PLUGIN_LANES||song.revision==UINT64_MAX)return Result::limit;
        if(slot==plugins.end()){PluginAutomationLane entry;entry.target=*target;plugins.push_back(std::move(entry));}
        else slot->target=*target;
        if(lfo)song.automation_regions[AM_AUTO_MIX_LANES+lane].push_back(*lfo);
        ++song.revision;
        return Result::ok;
    });
    std::lock_guard<std::mutex> lock(mutex);
    if(!ok||epoch.load()!=generation)return 0;
    *out=AM_AUTO_MIX_LANES+lane;
    return 1;
}

extern "C" int pt_arr_auto_add_target(const am_auto_plugin_target *target,unsigned *out) {
    return add_automation_target(target,out,nullptr,0,0);
}

extern "C" int pt_arr_auto_add_target_lfo(const am_auto_plugin_target *target,const am_auto_region *lfo,
    uint64_t generation,uint64_t receipt,unsigned *out) {
    return lfo&&add_automation_target(target,out,lfo,generation,receipt);
}

extern "C" int pt_arr_auto_learn_target(const am_auto_plugin_target *target) {
    if(!automation_learning.exchange(false))return 0;
    const auto generation=epoch.load();
    unsigned lane;
    if(!pt_arr_auto_add_target(target,&lane))return 0;
    std::lock_guard<std::mutex> lock(mutex);
    if(epoch.load()!=generation)return 0;
    automation_learned=lane;
    return 1;
}

extern "C" int pt_arr_auto_learned_lane(unsigned *lane) {
    if(!lane)return 0;
    std::lock_guard<std::mutex> lock(mutex);
    if(automation_learned==UINT_MAX)return 0;
    *lane=automation_learned;
    automation_learned=UINT_MAX;
    return 1;
}

extern "C" int pt_arr_auto_record(unsigned field, unsigned tracks, const float values[AM_AUTO_TRACKS],
                                  uint64_t generation, int64_t tick, uint64_t lap) {
    if (!pt_arr_auto_armed()) return 0;
    if (!values || field >= AM_AUTO_FIELDS || !tracks || tracks >= (1u << AM_AUTO_TRACKS)) return -1;
    try {
        std::lock_guard<std::mutex> lock(mutex);
        if (!automation_armed.load()) return 0;
        if (generation != epoch.load() || !current || current->mode == 2 || current->arr_mode == 2 ||
            tick < 0 || tick >= current->song.length) return -1;
        std::unique_ptr<AutomationTake> fresh;
        if (!automation_take) fresh.reset(new AutomationTake(current));
        auto &take = automation_take ? *automation_take : *fresh;
        const auto now = std::chrono::steady_clock::now();
        unsigned dirty = 0;
        auto total = take.point_count();
        std::array<std::vector<am_auto_point>, AM_AUTO_TRACKS> edits;
        std::array<Regions,AM_AUTO_TRACKS> region_edits;
        for (unsigned track = 0; track < AM_AUTO_TRACKS; ++track) {
            if (!(tracks & (1u << track))) continue;
            const float value = values[track];
            if (field == AM_AUTO_PAN ? !(value >= -1 && value <= 1) :
                !(value == -INFINITY || (value >= MIXER_LEVEL_MIN_DB && value <= MIXER_LEVEL_MAX_DB)))
                return -1;
            const unsigned lane = track * AM_AUTO_FIELDS + field;
            const auto &touch = take.touch[lane];
            const bool continuous = touch.lap == lap && now - touch.at < std::chrono::milliseconds(250);
            edits[track] = take.lanes[lane];
            region_edits[track]=take.regions[lane];
            if(!write_touch(edits[track],region_edits[track],take.base->song,lane,tick,value,continuous?touch.tick:-1))return -1;
            total = total - take.lanes[lane].size() + edits[track].size();
            dirty |= 1u << lane;
        }
        if (total > AM_AUTO_TOTAL_LIMIT) return -1;
        for (unsigned track = 0; track < AM_AUTO_TRACKS; ++track) {
            const unsigned lane = track * AM_AUTO_FIELDS + field;
            if (!(dirty & (1u << lane))) continue;
            take.lanes[lane] = std::move(edits[track]);
            take.regions[lane]=std::move(region_edits[track]);
            take.last_lane=lane;
            auto &touch = take.touch[lane];
            touch.tick = tick;
            touch.lap = lap;
            touch.at = now;
        }
        if (fresh) automation_take = std::move(fresh);
        publish_automation(&take.lanes,&take.regions,dirty);
        return 1;
    } catch (...) { return -1; }
}

extern "C" int pt_arr_auto_finish_lane(unsigned *lane) {
    if(am_performance_automation_drain)am_performance_automation_drain();
    std::unique_ptr<AutomationTake> take;
    uint64_t generation;
    {
        std::lock_guard<std::mutex> lock(mutex);
        automation_armed.store(false);
        take = std::move(automation_take);
        generation = epoch.load();
    }
    if (!take) return 0;
    const int ok = arrange([&](Arrangement &song, Library &) {
        if (epoch.load() != generation || !same_automation(song, take->base->song))
            return Result::stale;
        if (song.revision == UINT64_MAX) return Result::limit;
        song.automation = std::move(take->lanes);
        song.plugin_automation = std::move(take->plugins);
        song.automation_regions=std::move(take->regions);
        for(unsigned i=0;i<song.automation_regions.size();++i)
            if(lane_points(song,i).empty()){
                song.automation_curve_muted&=~(UINT32_C(1)<<i);
                if(song.automation_regions[i].empty())song.automation_muted&=~(UINT32_C(1)<<i);
            }
        ++song.revision;
        return Result::ok;
    });
    if (!ok) {
        std::lock_guard<std::mutex> lock(mutex);
        publish_automation(current ? &current->song.automation : nullptr,current ? &current->song.automation_regions : nullptr);
        publish_plugin_automation(current ? &current->song.plugin_automation : nullptr,current ? &current->song.automation_regions : nullptr);
    }
    if(ok&&lane)*lane=take->last_lane;
    return ok ? 1 : -1;
}

extern "C" int pt_arr_auto_finish(void) { return pt_arr_auto_finish_lane(nullptr); }

extern "C" void pt_arr_auto_abort(void) {
    std::lock_guard<std::mutex> lock(mutex);
    reset_automation();
    publish_automation(current?&current->song.automation:nullptr,current?&current->song.automation_regions:nullptr);
    publish_plugin_automation(current?&current->song.plugin_automation:nullptr,current?&current->song.automation_regions:nullptr);
}

extern "C" int pt_arr_auto_plugin_record(const am_auto_plugin_target *target,float value,
                                         uint64_t generation,int64_t tick,uint64_t lap) {
    if (!pt_arr_auto_armed()) return 0;
    if (!target||!target->instance||!am_auto_target_parameter_valid(target->kind,target->parameter)||
        !target->label[0]||!std::memchr(target->label,0,sizeof target->label)||
        !(value>=0&&value<=1)) return -1;
    if(am_auto_target_boolean(target->kind,target->parameter)&&value!=0&&value!=1)return -1;
    try {
        std::lock_guard<std::mutex> lock(mutex);
        if (!automation_armed.load()) return 0;
        if (generation!=epoch.load()||!current||current->mode==2||current->arr_mode==2||
            tick<0||tick>=current->song.length) return -1;
        std::unique_ptr<AutomationTake> fresh;
        if (!automation_take) fresh.reset(new AutomationTake(current));
        auto &take=automation_take?*automation_take:*fresh;
        auto &lanes=take.plugins;
        unsigned index=0;
        while (index<lanes.size()&&!same_target(lanes[index].target,*target)) ++index;
        if(index==lanes.size()){
            const auto empty=std::find_if(lanes.begin(),lanes.end(),[&](const PluginAutomationLane &lane){
                return lane.points.empty()&&take.regions[AM_AUTO_MIX_LANES+(&lane-lanes.data())].empty();
            });
            index=static_cast<unsigned>(empty-lanes.begin());
        }
        if (index==AM_AUTO_PLUGIN_LANES) return -1;
        PluginAutomationLane lane;
        if (index<lanes.size()) lane=lanes[index];
        lane.target=*target;
        const auto before=lane.points.size();
        auto &touch=take.plugin_touch[index];
        const auto now=std::chrono::steady_clock::now();
        const bool step=am_auto_target_step(target->kind,target->parameter);
        const bool continuous=!step&&touch.lap==lap&&now-touch.at<std::chrono::milliseconds(250);
        const unsigned address=AM_AUTO_MIX_LANES+index;
        Regions regions=take.regions[address];
        const bool same=index<take.base->song.plugin_automation.size()&&
            same_target(take.base->song.plugin_automation[index].target,*target);
        if (!(same&&!step?write_touch(lane.points,regions,take.base->song,address,tick,value,continuous?touch.tick:-1):
                   write_automation(lane.points,tick,value,continuous?touch.tick:-1))||
            take.point_count()-before+lane.points.size()>AM_AUTO_TOTAL_LIMIT) return -1;
        if(step)for(auto &point:lane.points)if(point.curve!=AM_AUTO_RELEASE)point.curve=AM_AUTO_STEP;
        if (index==lanes.size()) lanes.push_back(std::move(lane));
        else lanes[index]=std::move(lane);
        take.regions[address]=std::move(regions);
        touch.tick=tick;touch.lap=lap;touch.at=now;
        take.last_lane=AM_AUTO_MIX_LANES+index;
        if (fresh) automation_take=std::move(fresh);
        publish_plugin_automation(&lanes,&take.regions,1u<<index);
        return 1;
    } catch (...) { return -1; }
}

extern "C" unsigned pt_arr_row_order(am_arrange_row_key out[AM_ARRANGE_ROW_LIMIT]) {
    std::lock_guard<std::mutex> lock(mutex);
    if(!current||!out)return 0;
    const auto &order=current->song.row_order;
    std::copy(order.begin(),order.end(),out);
    return order.size();
}

extern "C" int pt_arr_row_move(unsigned from,unsigned to,uint32_t lanes,uint64_t generation,uint64_t receipt) {
    return edit_state([&](State &s) {
        if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;
        auto &song=s.song;
        if(song.revision==UINT64_MAX)return Result::limit;
        std::vector<am_arrange_row_key> order;
        for(const auto &key:song.row_order){
            if(key.track){
                if(std::any_of(song.tracks.begin(),song.tracks.end(),
                    [&](const ArrangementTrack &track){return track.id==key.track;}))order.push_back(key);
            }else if(key.lane<AM_AUTO_MIX_LANES+song.plugin_automation.size())order.push_back(key);
        }
        for(const auto &track:song.tracks)
            if(std::none_of(order.begin(),order.end(),[&](const am_arrange_row_key &key){return key.track==track.id;}))
                order.push_back({track.id,0});
        for(unsigned lane=0;lane<AM_AUTO_MIX_LANES+song.plugin_automation.size();++lane)
            if((lanes&(UINT32_C(1)<<lane))&&std::none_of(order.begin(),order.end(),
                [&](const am_arrange_row_key &key){return !key.track&&key.lane==lane;}))
                order.push_back({0,lane});
        std::vector<unsigned> positions;
        std::vector<am_arrange_row_key> visible;
        for(unsigned i=0;i<order.size();++i)
            if(order[i].track||(lanes&(UINT32_C(1)<<order[i].lane))){positions.push_back(i);visible.push_back(order[i]);}
        if(from>=visible.size()||to>=visible.size()||from==to)return Result::invalid;
        auto moved=visible[from];
        visible.erase(visible.begin()+from);
        visible.insert(visible.begin()+to,moved);
        for(unsigned i=0;i<positions.size();++i)order[positions[i]]=visible[i];
        if(moved.track){
            std::vector<ArrangementTrack> tracks;
            tracks.reserve(song.tracks.size());
            for(const auto &key:order)if(key.track)
                tracks.push_back(*std::find_if(song.tracks.begin(),song.tracks.end(),
                    [&](const ArrangementTrack &track){return track.id==key.track;}));
            song.tracks=std::move(tracks);
        }
        song.row_order=std::move(order);
        ++song.revision;
        s.arr_mode=1;
        return Result::ok;
    });
}

extern "C" uint32_t pt_arr_auto_muted_curves(void) { return automation_curve_muted.load(); }

extern "C" int pt_arr_auto_toggle_curve_mute(unsigned lane,uint64_t generation,uint64_t receipt) {
    return edit_state([&](State &s) {
        if(epoch.load()!=generation||serial.load()!=receipt||pt_arr_auto_armed())return Result::stale;
        if(lane>=AM_AUTO_MIX_LANES+s.song.plugin_automation.size()||lane_points(s.song,lane).empty())
            return Result::invalid;
        if(s.song.revision==UINT64_MAX)return Result::limit;
        s.song.automation_curve_muted^=UINT32_C(1)<<lane;
        ++s.song.revision;
        s.arr_mode=1;
        return Result::ok;
    });
}

extern "C" uint32_t pt_arr_auto_muted_lanes(void) { return automation_muted.load(); }

extern "C" int pt_arr_auto_toggle_mute(unsigned lane) {
    return edit_state([&](State &s) {
        if(lane>=AM_AUTO_MIX_LANES+s.song.plugin_automation.size())return Result::invalid;
        const auto &points=lane<AM_AUTO_MIX_LANES?s.song.automation[lane]:
            s.song.plugin_automation[lane-AM_AUTO_MIX_LANES].points;
        if(points.empty()&&s.song.automation_regions[lane].empty())return Result::invalid;
        if(s.song.revision==UINT64_MAX)return Result::limit;
        s.song.automation_muted^=UINT32_C(1)<<lane;
        ++s.song.revision;
        s.arr_mode=1;
        return Result::ok;
    });
}

extern "C" uint32_t pt_arr_auto_recorded_lanes(void) {
    static_assert(AM_AUTO_MIX_LANES+AM_AUTO_PLUGIN_LANES<=32,"Automation lane mask");
    std::lock_guard<std::mutex> lock(mutex);
    if (!current) return 0;
    const auto &lanes=automation_take?automation_take->lanes:current->song.automation;
    const auto &plugins=automation_take?automation_take->plugins:current->song.plugin_automation;
    uint32_t mask=0;
    for (unsigned i=0;i<lanes.size();++i)
        if (!lanes[i].empty()) mask|=UINT32_C(1)<<i;
    for (unsigned i=0;i<plugins.size();++i)
        if (!plugins[i].points.empty()) mask|=UINT32_C(1)<<(AM_AUTO_MIX_LANES+i);
    const auto &regions=automation_take?automation_take->regions:current->song.automation_regions;
    for(unsigned i=0;i<regions.size();++i)if(!regions[i].empty())mask|=UINT32_C(1)<<i;
    return mask;
}

extern "C" unsigned pt_arr_auto_plugin_count(void) {
    std::lock_guard<std::mutex> lock(mutex);
    if (!current) return 0;
    const auto &plugins=automation_take?automation_take->plugins:current->song.plugin_automation;
    return static_cast<unsigned>(plugins.size());
}

extern "C" int pt_arr_auto_plugin_info(unsigned index,am_auto_plugin_target *target) {
    if (!target) return 0;
    std::lock_guard<std::mutex> lock(mutex);
    if (!current) return 0;
    const auto &plugins=automation_take?automation_take->plugins:current->song.plugin_automation;
    if (index>=plugins.size()) return 0;
    *target=plugins[index].target;
    return 1;
}

extern "C" unsigned pt_arr_auto_target_values(uint64_t generation,unsigned kind,uint64_t instance,long double tick,
                                              am_auto_plugin_value out[AM_AUTO_PLUGIN_LANES]) {
    const auto version=plugin_automation_generation.load();
    if ((version&1)||plugin_automation_epoch.load()!=generation) return 0;
    const unsigned count=plugin_automation_count.load();
    const uint32_t muted=automation_muted.load()>>AM_AUTO_MIX_LANES;
    unsigned used=0;
    for (unsigned i=0;i<count;++i) {
        if(muted&(UINT32_C(1)<<i))continue;
        const auto &target=plugin_automation_lanes[i];
        float value;
        if (target.kind.load()==kind&&target.instance.load()==instance&&read_automation(target.lane,AM_AUTO_MIX_LANES+i,tick,value))
            out[used++]={target.parameter.load(),value};
    }
    return plugin_automation_generation.load()==version?used:0;
}

extern "C" unsigned pt_arr_auto_plugin_values(uint64_t generation,uint64_t instance,long double tick,
                                               am_auto_plugin_value out[AM_AUTO_PLUGIN_LANES]) {
    unsigned n=pt_arr_auto_target_values(generation,AM_AUTO_EXTERNAL,instance,tick,out);
    am_auto_plugin_value switches[AM_AUTO_PLUGIN_LANES];
    unsigned m=pt_arr_auto_target_values(generation,AM_AUTO_EXTERNAL_SWITCH,instance,tick,switches);
    for(unsigned i=0;i<m&&n<AM_AUTO_PLUGIN_LANES;++i){
        unsigned j=0;while(j<n&&out[j].parameter!=switches[i].parameter)++j;
        if(j==n)++n;
        out[j]=switches[i];
    }
    return n;
}

extern "C" int pt_arr_auto_points(unsigned lane, am_auto_point *out, unsigned capacity,
                                  unsigned *count, uint64_t *generation, uint64_t *receipt) {
    if (!count || !generation || !receipt) return 0;
    std::lock_guard<std::mutex> lock(mutex);
    if (!current || current->mode == 2 || current->arr_mode == 2) return 0;
    const auto &song=current->song;
    const auto &lanes=automation_take?automation_take->lanes:song.automation;
    const auto &plugins=automation_take?automation_take->plugins:song.plugin_automation;
    if (lane>=AM_AUTO_MIX_LANES+plugins.size()) return 0;
    const auto &points=lane<AM_AUTO_MIX_LANES?lanes[lane]:plugins[lane-AM_AUTO_MIX_LANES].points;
    if (points.size() > capacity || (!points.empty() && !out)) return 0;
    if (!points.empty()) std::copy(points.begin(), points.end(), out);
    *count = static_cast<unsigned>(points.size());
    *generation = epoch.load();
    *receipt = serial.load();
    return 1;
}

extern "C" int pt_arr_auto_regions(unsigned lane,am_auto_region out[AM_AUTO_REGION_LIMIT],unsigned *count,
                                    uint64_t generation,uint64_t receipt) {
    if(!count||!out)return 0;
    std::lock_guard<std::mutex> lock(mutex);
    if(!current||generation!=epoch.load()||receipt!=serial.load())return 0;
    const auto &all=automation_take?automation_take->regions:current->song.automation_regions;
    if(lane>=all.size())return 0;
    const auto &regions=all[lane];
    std::copy(regions.begin(),regions.end(),out);
    *count=static_cast<unsigned>(regions.size());
    return 1;
}

static int set_automation_points(unsigned lane,const am_auto_point *points,unsigned count,
                                 const am_auto_region *regions,unsigned region_count,int edit_regions,
                                 uint64_t generation,uint64_t receipt,am_auto_reset_parameter reset) {
    if (lane >= AM_AUTO_MIX_LANES + AM_AUTO_PLUGIN_LANES || count > AM_AUTO_POINT_LIMIT ||
        (count && !points) || region_count>AM_AUTO_REGION_LIMIT||(region_count&&!regions)||!receipt || !generation || pt_arr_auto_armed()) return 0;
    struct ResetContext {
        unsigned lane;
        am_auto_reset_parameter reset;
        am_auto_plugin_target target;
    } context{lane,reset,{}};
    int(*before_commit)(void*)=nullptr;
    if(reset)before_commit=[](void *data){
        auto &c=*static_cast<ResetContext*>(data);
        return c.reset(c.lane,c.lane<AM_AUTO_MIX_LANES?nullptr:&c.target);
    };
    return edit_state([&](State &s) {
        if (epoch.load() != generation || serial.load() != receipt || pt_arr_auto_armed())
            return Result::stale;
        if (s.song.revision == UINT64_MAX) return Result::limit;
        if (lane>=AM_AUTO_MIX_LANES+s.song.plugin_automation.size()) return Result::invalid;
        if(reset&&lane>=AM_AUTO_MIX_LANES)context.target=s.song.plugin_automation[lane-AM_AUTO_MIX_LANES].target;
        auto &target=lane<AM_AUTO_MIX_LANES?s.song.automation[lane]:
            s.song.plugin_automation[lane-AM_AUTO_MIX_LANES].points;
        auto &zones=s.song.automation_regions[lane];
        if(reset&&target.empty()&&zones.empty())return Result::invalid;
        if(edit_regions||reset){
            zones.clear();
            if(region_count)zones.assign(regions,regions+region_count);
        }
        target.clear();
        if (count) target.assign(points, points + count);
        else {
            s.song.automation_curve_muted&=~(UINT32_C(1)<<lane);
            if(zones.empty())s.song.automation_muted&=~(UINT32_C(1)<<lane);
        }
        ++s.song.revision;
        s.arr_mode = 1;
        return Result::ok;
    },before_commit,&context);
}

extern "C" int pt_arr_auto_set(unsigned lane,const am_auto_point *points,unsigned count,
                               uint64_t generation,uint64_t receipt) {
    return set_automation_points(lane,points,count,nullptr,0,0,generation,receipt,nullptr);
}

extern "C" int pt_arr_auto_edit(unsigned lane,const am_auto_point *points,unsigned count,
                               const am_auto_region *regions,unsigned region_count,uint64_t generation,uint64_t receipt) {
    return set_automation_points(lane,points,count,regions,region_count,1,generation,receipt,nullptr);
}

extern "C" int pt_arr_auto_clear(unsigned lane,uint64_t generation,uint64_t receipt,am_auto_reset_parameter reset) {
    if(!reset)return 0;
    return set_automation_points(lane,nullptr,0,nullptr,0,1,generation,receipt,reset);
}

extern "C" int pt_arr_auto_mix(uint64_t generation, long double tick,
                               struct am_auto_mix out[AM_AUTO_TRACKS]) {
    const auto version = automation_generation.load();
    if ((version & 1) || automation_epoch.load() != generation) return 0;
    const auto active = automation_mask.load()&~automation_muted.load();
    const unsigned manual=manual_switch_epoch.load()==generation?manual_switch_bits.load():0;
    unsigned switch_any=0;
    for (unsigned track = 0; track < AM_AUTO_TRACKS; ++track) {
        out[track].mask = 0;
        out[track].switch_mask=out[track].mute=out[track].solo=0;
        am_auto_plugin_value switches[AM_AUTO_PLUGIN_LANES];
        const unsigned n=pt_arr_auto_target_values(generation,AM_AUTO_MIX_SWITCH,track+1,tick,switches);
        for(unsigned i=0;i<n;++i)if(switches[i].parameter<2){
            out[track].switch_mask|=1u<<switches[i].parameter;
            switch_any=1;
            if(switches[i].parameter==0)out[track].mute=switches[i].value>=.5f;
            else out[track].solo=switches[i].value>=.5f;
        }
        const unsigned overrides=(manual>>(16+2*track))&out[track].switch_mask;
        if(overrides&1u)out[track].mute=(manual>>(2*track))&1u;
        if(overrides&2u)out[track].solo=(manual>>(2*track+1))&1u;
        for (unsigned field = 0; field < AM_AUTO_FIELDS; ++field) {
            const unsigned lane = track * AM_AUTO_FIELDS + field;
            if ((active & (1u << lane)) &&
                read_automation(automation_lanes[lane],lane,tick, out[track].value[field]))
                out[track].mask |= 1u << field;
        }
    }
    return (active||switch_any)&&automation_generation.load() == version;
}
