#ifndef AM_ARRANGE_PAD_BACKEND_H
#define AM_ARRANGE_PAD_BACKEND_H
#include "arrange_sampler_adapter.h"
#include "midi_event.h"
#include <array>
#include <atomic>
namespace am_pattern {
/* Render-owned Pads. No retained native Track, Program, Instrument or Voice
 * pointer. Native addresses in slots are opaque identity values only.
 * Actual calls require the fresh Program view supplied by its real live render
 * entry, and membership in THAT Program's active voice vector. Never use a
 * selected UI Track or the root mutex as a substitute for this entry contract.
 * Lifecycle callbacks only invalidate atomic identity values; they never
 * dereference native memory and never confer permission to call native code. */
struct ArrangePadView {
 std::uintptr_t identity=0;
 const char*key=nullptr; // synchronous view, never retained
 unsigned frames=0;
 void*context=nullptr;
 bool (*mapping)(void*,unsigned,unsigned*)=nullptr;
 bool (*contains)(void*,std::uintptr_t)=nullptr;
 bool (*on)(void*,unsigned,const unsigned char*)=nullptr;
 bool (*release)(void*,std::uintptr_t,unsigned,bool)=nullptr;
};
class ArrangePadBackend {
public:
 static constexpr unsigned capacity=4096;
 bool configure(std::uint64_t,const char*,am_midi_choice_get=nullptr) noexcept;
 bool supports(const IndependentEventPlan&)const noexcept;
 // Scope entry/exit only on the serialized live Program renderer.
 bool enter(const ArrangePadView&) noexcept;
 void leave() noexcept;
 void initialized(std::uintptr_t) noexcept;
 void retired(std::uintptr_t) noexcept;
 void registered(std::uintptr_t owner,std::uintptr_t voice) noexcept; // only synchronous own On capture
 void row_mix_enabled(bool on)noexcept{row_mix_=on;}
 bool capture_external(std::uintptr_t,float,float)noexcept;
 void capture_external_end()noexcept;
 bool voice_mix(std::uintptr_t,float*,float*) noexcept;
 bool healthy()const noexcept{return !fault_;}
 SamplerMultiBackend backend()const noexcept;
private:
 struct Slot {std::atomic<std::uintptr_t> key{0};std::atomic<unsigned long long> live{0};std::uintptr_t program=0;std::uint64_t clip=0;unsigned mix_revision=~0u;float gl=1,gr=1;bool fixed=false,killing=false;};
 std::array<Slot,capacity> slots_{};
 std::array<unsigned,capacity> used_{};
 unsigned count_=0;
 unsigned long long generation_=0;
 std::uint64_t epoch_=0;
 char key_[128]{};
 am_midi_choice_get get_=nullptr;
 ArrangePadView view_{};
 SamplerVoiceCollector collect_=nullptr;void*collector_=nullptr;
 std::uint64_t capture_clip_=0;bool row_mix_=true,capture_fixed_=false;float capture_gl_=1,capture_gr_=1;
 bool fault_=false,capturing_=false,collected_=true;
 Slot*find(std::uintptr_t,bool,unsigned*index=nullptr) noexcept;
 Slot*token(const SamplerVoiceToken&) noexcept;
 bool any()const noexcept;
 static bool on(void*,const InstrumentTarget&,const IndependentEvent&,std::uint64_t,unsigned,SamplerVoiceCollector,void*);
 static SamplerOffResult finish(void*,const SamplerVoiceToken&,unsigned,bool);
 static SamplerOffResult off(void*,const SamplerVoiceToken&,unsigned);
 static SamplerOffResult kill(void*,const SamplerVoiceToken&,unsigned);
 static bool reconcile(void*,ArrangeSamplerAdapter&);
 static bool drained(void*);
};
}
extern "C" {
void am_arrange_pad_observer_bind(void*);
void am_arrange_pad_initialized(void*);
void am_arrange_pad_registered(void*,void*);
void am_arrange_pad_retired(void*);
}
#endif
