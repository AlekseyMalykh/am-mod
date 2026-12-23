#ifndef AM_ARRANGE_EXPORT_PRIVATE_H
#define AM_ARRANGE_EXPORT_PRIVATE_H
#include "step_native.h"
#ifdef __cplusplus
#include <atomic>
#include <memory>
#include <string>
#include <vector>
#include <array>
struct ArrangeExportRequest {
 uint64_t epoch=0,receipt=0,body=0,total=0;uintptr_t program_identity=0;
 int64_t ticks=0;double bpm=120;unsigned rate=44100,depth=24;
 std::string key,path,actual_path,stem_folder,error;std::vector<step_event>events;std::vector<std::array<float,2>>event_mix;
 bool stems=false;unsigned stems_finished_before=0;
 std::atomic<unsigned>state{1},progress{0}; /* 1 prepared, 2 rendering, 3 done, 4 failed */
 std::atomic<bool>cancel{false},closed{false},failed{false};std::atomic<uint64_t>written{0};
};
bool arrange_export_private_arm(void*,const std::shared_ptr<ArrangeExportRequest>&) __attribute__((weak));
void arrange_export_private_disarm(const std::shared_ptr<ArrangeExportRequest>&) __attribute__((weak));
#endif
#ifdef __cplusplus
extern "C" {
#endif
/* Serialized control owner. Snapshot only, no native Sequence/Song mutations. */
int resample_stock_arrange_prepare(uintptr_t program,const char*key,const struct step_event*,unsigned,int64_t ticks,double bpm,uint64_t epoch,uint64_t receipt);
int resample_stock_arrange_prepare_mixed(uintptr_t,const char*,const struct step_event*,unsigned,int64_t,double,uint64_t,uint64_t,const float(*)[2]);
int resample_stock_arrange_submit(uintptr_t image,void*mode,const char*path);
void resample_stock_arrange_cancel(void);
void resample_stock_arrange_forget(void);
int resample_stock_arrange_status(unsigned*percent); /* 0 idle, 1 prepared, 2 rendering, 3 done, -1 failed */
const char*resample_stock_arrange_error(void);
/* Existing native offline render owner only; no live engine access. */
int am_arrange_export_private_active(void);
int am_arrange_export_private_input(void*engine,const void*event);
void am_arrange_export_private_forward(void*engine,const void*event,int begin);
int am_arrange_export_private_dispatch(void*engine,const void*event);
int am_arrange_export_private_prepare(uintptr_t,void*context,void*engine,int after);
int am_arrange_export_private_frame(void*engine,void*clock);
int am_arrange_export_private_mix(const float*,const float*,unsigned,int clear,int valid);
unsigned am_arrange_export_private_count(unsigned frames);
void am_arrange_export_private_close(void*writer);
#ifdef __cplusplus
}
#endif
#endif
