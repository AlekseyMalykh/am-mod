#include "arrange_sampler_route_lifecycle.h"
#include <exception>

namespace am_pattern {
namespace {
struct Preparation {
    SamplerRouteLifecycle* owner;
    const SamplerNativeProjectRead* source;
};
thread_local const Preparation* preparing=nullptr;
}
SamplerRouteLifecycle::~SamplerRouteLifecycle() noexcept {
    gate_.close();
    if(busy_ || !gate_.closed_and_drained()) std::terminate();
}
std::uint64_t SamplerRouteLifecycle::begin_change() noexcept {
    if(busy_) return 0;
    gate_.close();
    pending_=0;
    if(serial_>=SamplerModelGate::max_epoch()) return 0;
    return pending_=++serial_;
}
bool SamplerRouteLifecycle::drained(std::uint64_t ticket) const noexcept {
    return !busy_ && ticket && ticket==pending_ && gate_.closed_and_drained();
}
bool SamplerRouteLifecycle::lease_valid(void* c,std::uint64_t epoch) noexcept {
    if(!c) return false;
    auto& self=*static_cast<SamplerRouteLifecycle*>(c);
    return SamplerModelGate::lease_valid(&self.gate_,epoch);
}
bool SamplerRouteLifecycle::index_valid(void* c,std::uint64_t epoch) noexcept {
    if(lease_valid(c,epoch)) return true;
    // Preparation is thread-local; never expose it as backend authority.
    if(!preparing || preparing->owner!=c) return false;
    const auto& s=*preparing->source;
    try { return s.epoch==epoch && s.lease_valid && s.lease_valid(s.lease_context,epoch); }
    catch(...) { return false; }
}
bool SamplerRouteLifecycle::publish(std::uint64_t ticket,const SamplerNativeProjectRead& source) noexcept {
    if(preparing || !drained(ticket) || source.epoch!=ticket || !source.lease_valid || !source.read) return false;
    busy_=true;
    pending_=0;
    const Preparation p{this,&source};
    preparing=&p;
    bool ok=false;
    try {
        std::unique_ptr<SamplerProjectRoutes> next(new SamplerProjectRoutes);
        auto read=source;
        read.lease_valid=index_valid;
        read.lease_context=this;
        if(arrange_sampler_prepare_native_project_routes(read,*next) && index_valid(this,ticket)) {
            // Closed and drained: no RT access to table_. Release publication
            // by gate_.publish makes the initialized table visible to readers.
            table_=std::move(next);
            ok=gate_.publish(ticket);
        }
    }catch(...){}
    preparing=nullptr;
    if(!ok) table_.reset();
    busy_=false;
    return ok;
}
bool SamplerRouteLifecycle::lookup(void* c,const InstrumentTarget& target,
    const IndependentEvent& event,std::uint64_t epoch,void** track,void** program) noexcept {
    if(track) *track=nullptr;
    if(program) *program=nullptr;
    if(!lease_valid(c,epoch)) return false;
    auto& self=*static_cast<SamplerRouteLifecycle*>(c);
    return self.table_ && SamplerProjectRoutes::lookup(self.table_.get(),target,event,epoch,track,program);
}
}
