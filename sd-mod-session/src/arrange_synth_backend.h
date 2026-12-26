#ifndef AM_ARRANGE_SYNTH_BACKEND_H
#define AM_ARRANGE_SYNTH_BACKEND_H
#include "arrange_sampler_adapter.h"
#include "midi_event.h"
#include "synth.h"
#include <array>
namespace am_pattern {
struct ArrangeSynthBinding {
 std::uint64_t id=0,revision=0;
 unsigned slot=0;
 int transpose=0;
};
/* A value-only Synth backend for the independent executor. One serialized
 * music/render owner. Configure on the serialized music owner while idle, or with all callbacks detached and drained.
 * Control prepares bindings before admission; caller must
 * detach/drain callbacks before destruction. No native Track/Program/Sequence.
 *
 * begin once per output buffer, process session, then render EVERY bound slot
 * once, even while stopping. Events are injected between real DSP segments so
 * sample offsets reach the audio, rather than only appearing in a log.
 * Render into cleared private stereo scratch, before channel mix/FX. A route
 * change zeros the whole scratch buffer; never pass a shared output bus here.
 * Skipped render never plays an old On late: begin faults and cancels it.
 * healthy()==false requires Stop/drain before another Start. Reconcile remains
 * available for that drain; a fault never authorizes dropping a live handle.
 * Owned Synth handles distinguish unisons, preview and manual MIDI voices.
 * Release envelopes retain copied Synth state, never borrowed plan data. */
class ArrangeSynthBackend {
public:
 ArrangeSynthBackend()=default;
 ArrangeSynthBackend(const ArrangeSynthBackend&)=delete;
 ArrangeSynthBackend&operator=(const ArrangeSynthBackend&)=delete;
 ArrangeSynthBackend(ArrangeSynthBackend&&)=delete;
 ArrangeSynthBackend&operator=(ArrangeSynthBackend&&)=delete;
 static constexpr unsigned voice_capacity=256,command_capacity=512;
 using Validate=bool(*)(void*,std::uint64_t,const ArrangeSynthBinding&);
 bool configure(std::uint64_t,const ArrangeSynthBinding*,unsigned,Validate,void*,am_midi_choice_get=nullptr) noexcept;
 using Resolve=bool(*)(void*,std::uint64_t,std::uint64_t,ArrangeSynthBinding&);
 void resolver(Resolve f,void*p)noexcept{resolve_=f;resolve_context_=p;}
 bool bound(unsigned slot)const noexcept{for(unsigned i=0;i<count_;++i)if(bindings_[i].slot==slot)return true;return false;}
 bool supports(const IndependentEventPlan&,bool mixed=false)const noexcept;
 // Existing Synth DSP runs at 44100 Hz; reject a mismatched source clock.
 bool begin(std::uint64_t,unsigned frames,unsigned rate=44100) noexcept;
 bool render(unsigned slot,float*left,float*right,unsigned frames) noexcept;
 // Fault drain without relying on a removed/muted route renderer. Only exact
 // owned value handles are released; no instance reset or native pointers.
 bool cancel() noexcept;
 bool healthy()const noexcept{return !fault_;}
 unsigned voices()const noexcept{return live_;}
 SamplerMultiBackend backend()const noexcept;
private:
 enum : unsigned {Free,Queued,Sounding};
 struct Voice {
  std::uint64_t generation=0;
  std::uint64_t clip=0;
  am_synth_handle handle{};
  unsigned state=Free,binding=0,off_queued=0;
 };
 struct Command {
  std::uint64_t generation=0;
  unsigned voice=0,offset=0,on=0,pitch=0,velocity=0,pending=0;
 };
 std::array<ArrangeSynthBinding,8> bindings_{};
 std::array<Voice,voice_capacity> voices_{};
 std::array<Command,command_capacity> commands_{};
 Resolve resolve_=nullptr;void*resolve_context_=nullptr;
 Validate validate_=nullptr;
 void*context_=nullptr;
 am_midi_choice_get get_=nullptr;
 std::uint64_t epoch_=0,generation_=0;
 unsigned count_=0,frames_=0,live_=0,used_=0,pending_=0,rendered_=0;
 bool fault_=false,building_=false;
 bool valid(unsigned)const noexcept;
 Voice*find(const SamplerVoiceToken&) noexcept;
 void forget(unsigned) noexcept;
 bool append(unsigned,unsigned,unsigned,unsigned=0,unsigned=0) noexcept;
 static bool on(void*,const InstrumentTarget&,const IndependentEvent&,std::uint64_t,unsigned,SamplerVoiceCollector,void*);
 static SamplerOffResult off(void*,const SamplerVoiceToken&,unsigned);
 static SamplerOffResult kill(void*,const SamplerVoiceToken&,unsigned);
 static bool reconcile(void*,ArrangeSamplerAdapter&);
 static bool drained(void*);
};
}
#endif
