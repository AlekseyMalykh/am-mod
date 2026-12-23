#ifndef AM_EXTERNAL_PLUGIN_WIRE_H
#define AM_EXTERNAL_PLUGIN_WIRE_H
#include "external_plugin.h"
namespace am_external {
/* Bounded binary result from an isolated scanner process. No native pointers.
 * Output preserved on malformed/truncated/unknown input. */
std::vector<unsigned char> encode_descriptor(const Descriptor&);
bool decode_descriptor(const unsigned char*,std::size_t,Descriptor&) noexcept;
}
#endif
