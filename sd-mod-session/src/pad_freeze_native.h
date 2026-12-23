#ifndef AM_PAD_FREEZE_NATIVE_H
#define AM_PAD_FREEZE_NATIVE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* These hooks only observe the private native Sequence Resample worker.
 * Unrelated exports and the live Engine return 0 and keep their old path. */
int am_pad_freeze_native_prepare(uintptr_t,void*context,void*engine,int after);
int am_pad_freeze_native_frame(void*engine,void*clock);
int am_pad_freeze_native_active(void);
int am_pad_freeze_native_engine(void*engine);
int am_pad_freeze_native_mix(const float*,const float*,unsigned,int clear,int valid);
void am_pad_freeze_native_close(void*writer);
#ifdef __cplusplus
}
#include "arrange_playback_plan.h"
#include <atomic>
#include <memory>
#include <string>
struct PadFreezeRequest {
 std::shared_ptr<const am_pattern::ArrangePlaybackPlan>plan;
 std::string path,key,error;
 uint64_t body=0,total=0,epoch=0,receipt=0,frames=0;
 double bpm=120;
 std::atomic<bool>cancel{false},requested{false},submitted{false},finished{false},released{false},failed{false};
 std::atomic<unsigned>progress{0};
};
bool pad_freeze_make_plan(am_pattern::PreparedArrangement,const am_arrange_tempo_point*,unsigned,uint64_t receipt,int64_t from,int64_t end,const std::shared_ptr<PadFreezeRequest>&) __attribute__((weak));
bool pad_freeze_native_arm(void*services,const std::shared_ptr<PadFreezeRequest>&) __attribute__((weak));
void pad_freeze_native_complete(const std::shared_ptr<PadFreezeRequest>&,bool invoked) __attribute__((weak));
/* Model owner only. Uses native export submission, never its Assign callback. */
int resample_stock_freeze_start(uintptr_t,void*mode,const std::shared_ptr<PadFreezeRequest>&,void(*done)(void*,int),void*user) __attribute__((weak));
/* Existing Copy/model queue; UI submits immutable values, not model pointers. */
int rear_pad_freeze_submit(const std::shared_ptr<PadFreezeRequest>&) __attribute__((weak));
#endif
#endif
