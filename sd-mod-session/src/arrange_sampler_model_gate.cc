#include "arrange_sampler_model_gate.h"
#include <exception>

namespace am_pattern {
namespace {
thread_local SamplerModelGate* reader=nullptr;
}
bool SamplerModelGate::publish(std::uint64_t epoch) noexcept {
    if(!epoch || epoch>max_epoch()) return false;
    Word old=state_.load(std::memory_order_acquire);
    if((old&Flags) || epoch<=(old>>2)) return false;
    return state_.compare_exchange_strong(old,(Word(epoch)<<2)|Open,
        std::memory_order_acq_rel,std::memory_order_acquire);
}
void SamplerModelGate::close() noexcept {
    state_.fetch_and(~Word(Open),std::memory_order_acq_rel);
}
bool SamplerModelGate::closed_and_drained() const noexcept {
    return !(state_.load(std::memory_order_acquire)&Flags);
}
bool SamplerModelGate::enter(std::uint64_t epoch) noexcept {
    if(reader || !epoch || epoch>max_epoch()) return false;
    Word expected=(Word(epoch)<<2)|Open;
    // One bounded attempt, no retry or waiting in the reader.
    if(!state_.compare_exchange_strong(expected,expected|Reading,
            std::memory_order_acq_rel,std::memory_order_acquire)) return false;
    reader=this;
    return true;
}
void SamplerModelGate::leave() noexcept {
    if(reader!=this) std::terminate();
    reader=nullptr;
    state_.fetch_and(~Word(Reading),std::memory_order_release);
}
bool SamplerModelGate::lease_valid(void* context,std::uint64_t epoch) noexcept {
    if(!context || reader!=context || !epoch || epoch>max_epoch()) return false;
    const auto state=reader->state_.load(std::memory_order_acquire);
    // Closing prevents new admissions, but an admitted dispatch still owns
    // the model until it exits. Writers must wait for closed_and_drained().
    return (state&Reading) && (state>>2)==epoch;
}
SamplerModelReadLease::SamplerModelReadLease(SamplerModelGate& gate,
    std::uint64_t epoch) noexcept {
    if(gate.enter(epoch)) gate_=&gate;
}
SamplerModelReadLease::~SamplerModelReadLease() noexcept {
    if(gate_) gate_->leave();
}
}
