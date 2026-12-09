#ifndef AM_ARRANGE_SAMPLER_MODEL_GATE_H
#define AM_ARRANGE_SAMPLER_MODEL_GATE_H
#include <atomic>
#include <cstdint>

namespace am_pattern {
class SamplerModelReadLease;

// Experimental admission protocol, NOT an Akai model lifetime owner.
// One externally serialized control owner must close, observe drain, perform
// ALL model mutations/destruction and publish a strictly newer epoch. It must
// keep this gate, tables and objects alive until all leases have exited.
// Never wait for drain while holding a lock needed by the admitted reader.
// No hooks, native pointers, model mutation or route publication occur here.
// Before production, verify TLS initialization and atomic code generation in
// the actual ARM64 preload; lock-free does not imply wait-free.
class SamplerModelGate {
public:
    SamplerModelGate() noexcept = default;
    SamplerModelGate(const SamplerModelGate&) = delete;
    SamplerModelGate& operator=(const SamplerModelGate&) = delete;
    static constexpr std::uint64_t max_epoch() noexcept {
        return UINT64_MAX >> 2;
    }
    // Control owner only; publish only after preparation and all writers finish.
    bool publish(std::uint64_t epoch) noexcept;
    // Close admission, without revoking an already acquired lease.
    void close() noexcept;
    // Control owner only: mutation is permitted only once this is true.
    bool closed_and_drained() const noexcept;
    // SamplerNativeBackend::lease_valid / SamplerProjectRoutes::LeaseValid.
    // True only on the thread holding the matching scoped read lease.
    static bool lease_valid(void* context, std::uint64_t epoch) noexcept;
private:
    friend class SamplerModelReadLease;
    using Word = unsigned long long;
    static_assert(sizeof(Word)==8 && ATOMIC_LLONG_LOCK_FREE==2,
                  "Model gate requires always-lock-free 64-bit atomics");
    enum : Word { Open=1, Reading=2, Flags=3 };
    std::atomic<Word> state_{0};
    bool enter(std::uint64_t epoch) noexcept;
    void leave() noexcept;
};

// Thread-affine, single-reader, non-reentrant. Acquire once before accessing
// ANY borrowed object or table; keep alive across the entire native dispatch.
class SamplerModelReadLease {
public:
    SamplerModelReadLease(SamplerModelGate& gate, std::uint64_t epoch) noexcept;
    ~SamplerModelReadLease() noexcept;
    SamplerModelReadLease(const SamplerModelReadLease&) = delete;
    SamplerModelReadLease& operator=(const SamplerModelReadLease&) = delete;
    explicit operator bool() const noexcept { return gate_!=nullptr; }
private:
    SamplerModelGate* gate_=nullptr;
};
}
#endif
