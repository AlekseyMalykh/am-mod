#ifndef AM_EXTERNAL_PLUGIN_H
#define AM_EXTERNAL_PLUGIN_H
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "third_party/sample-plugin-sdk/sample_screen.h"
namespace am_external {
enum class Format {Vst2,Clap};
struct Parameter {
 std::uint32_t id=0;std::string name,module;
 double minimum=0,maximum=1,initial=0;
 bool stepped=false,readonly=false;
};
struct Descriptor {
 Format format=Format::Vst2;
 std::string path,id,name,vendor,version;
 std::vector<std::string> factory_ids;
 bool instrument=false;
 unsigned inputs=0,outputs=0,latency=0;
 std::vector<Parameter> parameters;
};
/* Read-only numeric representation when a plugin has not formatted the requested value. */
bool parameter_numeric_text(const Parameter&,float normalized,char*,unsigned) noexcept;
struct Midi {unsigned offset=0;unsigned char data[3]{};};
struct Transport {
 double bpm=120,beat=0;std::int64_t sample=0;
 unsigned numerator=4,denominator=4;bool playing=false;
};
/* Creation, destruction, parameter metadata and state I/O: control only.
 * One serialized audio owner calls process. Buffers/events are prepared
 * before activation; no host allocation, dlopen or locks inside process.
 * State methods require audio to be stopped and joined by the caller.
 * Supports Linux float32 mono/stereo; unsupported buses fail explicitly.
 */
class Instance {
public:
 static std::unique_ptr<Instance> open(const char*path,Format,const char*plugin_id,
   double rate,unsigned max_frames,std::string&error) noexcept;
 ~Instance();
 Instance(const Instance&)=delete;Instance&operator=(const Instance&)=delete;
 const Descriptor& descriptor()const;
 bool process(float*interleaved,unsigned frames,const Midi*,unsigned count,
   const Transport&,const float*normalized,unsigned parameters,bool suppress_feedback=false) noexcept;
 std::vector<unsigned char> save_state();
 bool load_state(const unsigned char*,std::size_t);
 bool value_text(unsigned,float,char*,unsigned)const;
 bool button_parameter(unsigned)const noexcept;
 // Control owner after acquiring exclusive instance access. Returns restart
 // requests; the runtime prepares a replacement rather than restarting on RT.
 unsigned service_control();
 bool control_pending()const noexcept;
 std::vector<float> parameter_values()const;
 // Author-provided Sample/Melodee screen ABI. UI/control owner only, serialized
 // with other non-audio plugin calls; pixels persist between redraws.
 bool has_screen()const noexcept;
 bool screen_draw(const sample_screen_frame_t&) noexcept;
 bool screen_input(const sample_screen_input_t&) noexcept;
 void screen_controls(unsigned indices[3])const noexcept; // parameter indices, UINT32_MAX = none
 unsigned screen_redraw() noexcept;
 bool parameter_feedback(float*normalized,unsigned count) noexcept;
private:
 struct Impl;std::unique_ptr<Impl> p_;
 explicit Instance(std::unique_ptr<Impl>);
};
}
#endif
