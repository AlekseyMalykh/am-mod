#ifndef AM_ARRANGE_SAMPLER_STOCK_CALLS_H
#define AM_ARRANGE_SAMPLER_STOCK_CALLS_H
#include "arrange_sampler_backend.h"

namespace am_pattern {
/* Experimental ABI bridge. Does not establish a native lifetime lease.
 * Caller must pin the image/model/voice objects, serialize all mutations,
 * ensure synchronous exclusive capture, and retain this context and storage
 * until every voice retires. Do not use Strict Guard alone as that proof.
 * Stop is a fade request, not direct pool removal. */
struct SamplerStockCalls {
    SamplerNativeBackend* backend=nullptr;
    std::uintptr_t image=0;
    std::uint64_t epoch=0;
    SamplerVoiceToken* stopping=nullptr;
    std::size_t capacity=0;
    std::size_t count=0;
};
/* image must point to the readable executable mapping, not an arbitrary address. */
bool arrange_sampler_stock_image_valid(std::uintptr_t image,std::size_t bytes);
bool arrange_sampler_stock_bind(SamplerNativeBackend&,SamplerStockCalls&,
    std::size_t executable_bytes,SamplerVoiceToken*,std::size_t);
}
#endif
