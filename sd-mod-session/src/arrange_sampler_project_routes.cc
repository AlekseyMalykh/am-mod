#include "arrange_sampler_project_routes.h"
#include <algorithm>

namespace am_pattern {
namespace {
bool key_valid(const std::string& key) noexcept {
    return !key.empty() && key.size()<128 &&
           key.find('\0')==std::string::npos && key!=unassigned_program_key;
}
}
bool SamplerProjectRoutes::prepare(std::uint64_t epoch,
    const SamplerProjectRoute* entries,std::size_t count,
    LeaseValid valid,void* context){
    if(epoch_ || !epoch || !entries || !count || count>max_routes || !valid)
        return false;
    try {
        if(!valid(context,epoch)) return false;
        std::vector<SamplerProjectRoute> next;
        next.reserve(count);
        for(std::size_t i=0;i<count;++i){
            const auto& r=entries[i];
            if(!key_valid(r.key) || !r.track || !r.program) return false;
            // A Track has exactly one Program; a Program cannot have two
            // different keys within one immutable project snapshot.
            for(const auto& old:next){
                if(old.track==r.track ||
                   (old.program==r.program && old.key!=r.key)) return false;
            }
            next.push_back(r);
        }
        std::sort(next.begin(),next.end(),[](const SamplerProjectRoute&a,
            const SamplerProjectRoute&b){return a.key<b.key;});
        if(!valid(context,epoch)) return false;
        routes_.swap(next); context_=context; valid_=valid; epoch_=epoch;
        return true;
    }catch(...){return false;}
}
bool SamplerProjectRoutes::lookup(void* context,const InstrumentTarget& target,
    const IndependentEvent&,std::uint64_t epoch,void** track,void** program) noexcept {
    if(track) *track=nullptr;
    if(program) *program=nullptr;
    if(!context || !track || !program || track==program || !epoch ||
       target.synth_track || target.pad>=128 || target.source_note>=128 ||
       !key_valid(target.program_key)) return false;
    const auto& table=*static_cast<const SamplerProjectRoutes*>(context);
    if(epoch!=table.epoch_ || !table.valid_) return false;
    try {
        if(!table.valid_(table.context_,epoch)) return false;
        const auto& key=target.program_key;
        auto found=std::lower_bound(table.routes_.begin(),table.routes_.end(),key,
            [](const SamplerProjectRoute& r,const std::string& k){return r.key<k;});
        if(found==table.routes_.end() || found->key!=key) return false;
        auto next=found; ++next;
        if(next!=table.routes_.end() && next->key==key) return false;
        if(!table.valid_(table.context_,epoch)) return false;
        *track=found->track; *program=found->program;
        return true;
    }catch(...){return false;}
}
}
