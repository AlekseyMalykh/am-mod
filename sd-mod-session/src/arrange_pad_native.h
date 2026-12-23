#ifndef AM_ARRANGE_PAD_NATIVE_H
#define AM_ARRANGE_PAD_NATIVE_H
#include "arrange_pad_backend.h"
namespace am_pattern {
// This context is STACK-OWNED by the actual live Program render wrapper.
// Never retain it, construct it from UI pointers, or use after that call.
struct ArrangePadNativeView {std::uintptr_t image=0;void*program=nullptr;unsigned frames=0;};
bool arrange_pad_native_view(ArrangePadNativeView&,ArrangePadView&) noexcept;
}
#endif
