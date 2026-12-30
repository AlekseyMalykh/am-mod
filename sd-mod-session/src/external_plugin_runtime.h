#ifndef AM_EXTERNAL_PLUGIN_RUNTIME_H
#define AM_EXTERNAL_PLUGIN_RUNTIME_H
#include <stddef.h>
#include <stdint.h>
#include "fx_catalog.h"
#ifdef __cplusplus
extern "C" {
#endif
#define AM_EXTERNAL_ID(id) (((id)&0xff000000u)==0x58000000u)
#define AM_EXTERNAL_WEAK __attribute__((weak))
/* UI/control owner. Scan/probe runs on a worker; tick publishes its result.
 * card_root is the mounted SD root, not MPC-Sample or Projects. */
int am_external_start(const char*card_root,const char*cache_root,const char*probe) AM_EXTERNAL_WEAK;
void am_external_bootstrap(void) AM_EXTERNAL_WEAK;
void am_external_tick(void) AM_EXTERNAL_WEAK;
int am_external_scan_status(void) AM_EXTERNAL_WEAK;
const char*am_external_error(void) AM_EXTERNAL_WEAK;
unsigned am_external_catalog_count(void) AM_EXTERNAL_WEAK;
unsigned am_external_instrument_count(void) AM_EXTERNAL_WEAK;
const struct fx_catalog_entry*am_external_instrument_at(unsigned) AM_EXTERNAL_WEAK;
uint64_t am_external_instrument_state(unsigned) AM_EXTERNAL_WEAK;
/* UI-owned prepare, audio-owned activation. id is a stable Arrange instrument
 * identity, 0 only for the legacy input instrument. No audio allocation/free. */
int am_external_instrument_select(unsigned,uint64_t,uint64_t) AM_EXTERNAL_WEAK;
int am_external_instrument_active(unsigned) AM_EXTERNAL_WEAK;
/* Audio owner: prepared state/commands must be adopted before sleeping. */
int am_external_instrument_pending(unsigned) AM_EXTERNAL_WEAK;
struct am_external_offline_event {unsigned offset;unsigned char data[3];};
/* UI capture: 1 exact external state, 2 builtin, 0 busy/missing. No live mutation. */
int am_external_offline_capture(unsigned slot,uint64_t id,uint64_t*state) AM_EXTERNAL_WEAK;
void*am_external_offline_create(uint64_t state) AM_EXTERNAL_WEAK;
int am_external_offline_process(void*,float*stereo,unsigned frames,
 const struct am_external_offline_event*,unsigned,double bpm,double beat,int64_t sample) AM_EXTERNAL_WEAK;
int am_external_instrument_render(unsigned,uint64_t,float*,float*,unsigned,
 const unsigned*,const unsigned*,const uint64_t*,unsigned,float,float) AM_EXTERNAL_WEAK;
const struct fx_catalog_entry*am_external_catalog_at(unsigned) AM_EXTERNAL_WEAK;
const struct fx_catalog_entry*am_external_catalog_find(uint32_t) AM_EXTERNAL_WEAK;
const char*am_external_parameter_name(uint32_t,unsigned) AM_EXTERNAL_WEAK;
unsigned am_external_parameter_count(uint32_t) AM_EXTERNAL_WEAK;
int am_external_catalog_stage(unsigned,double,struct fx_stage*) AM_EXTERNAL_WEAK;
float am_external_stage_value(uint64_t,unsigned) AM_EXTERNAL_WEAK;
int am_external_snapshot_value_text(uint64_t,unsigned,char*,unsigned) AM_EXTERNAL_WEAK;
struct am_auto_plugin_target;
int am_external_automation_target(uint64_t,unsigned,float *value,float *base,
                                  struct am_auto_plugin_target*) AM_EXTERNAL_WEAK;
int am_external_stage_set(struct fx_stage*,unsigned,float) AM_EXTERNAL_WEAK;
int am_external_stage_reset(struct fx_stage*,unsigned) AM_EXTERNAL_WEAK;
int am_external_stage_clone(struct fx_stage*) AM_EXTERNAL_WEAK;
/* Control owner: capture live chunk/state and clone an independent identity.
 * Fails while the DSP owner is busy; never records a builtin substitute. */
int am_external_stage_capture_clone(struct fx_stage*) AM_EXTERNAL_WEAK;
int am_external_stage_feedback(struct fx_stage*) AM_EXTERNAL_WEAK;
void am_external_request_capture(uint64_t) AM_EXTERNAL_WEAK;
float am_external_parameter_default(uint64_t,unsigned) AM_EXTERNAL_WEAK;
int am_external_stage_available(uint64_t) AM_EXTERNAL_WEAK;
/* Immutable snapshots survive project history and live FX exchanges. */
int am_external_snapshot_valid(uint64_t) AM_EXTERNAL_WEAK;
int am_external_snapshot_is_instrument(uint64_t) AM_EXTERNAL_WEAK;
uint32_t am_external_snapshot_id(uint64_t) AM_EXTERNAL_WEAK;
uint64_t am_external_snapshot_instance(uint64_t) AM_EXTERNAL_WEAK;
int am_external_snapshot_same_base(uint64_t,uint64_t) AM_EXTERNAL_WEAK;
const void*am_external_snapshot_resolve(uint64_t) AM_EXTERNAL_WEAK;
void*am_external_fx_create(uint64_t,double,const struct fx_backend*) AM_EXTERNAL_WEAK;
void am_external_fx_destroy(void*) AM_EXTERNAL_WEAK;
void am_external_fx_update_audio(void*,const void*) AM_EXTERNAL_WEAK;
void am_external_fx_process(void*,float*,size_t) AM_EXTERNAL_WEAK;
void am_external_audio_diag(uint64_t out[3]) AM_EXTERNAL_WEAK;
/* UI producer -> bounded audio queue. kind 1 toggles once; kind 2 sets down.
 * No project snapshot or Undo entry for a command; releases have reserved room. */
int am_external_fx_button(uint64_t,unsigned,unsigned,int) AM_EXTERNAL_WEAK;
int am_external_fx_button_set(uint64_t,unsigned,float) AM_EXTERNAL_WEAK;
void am_external_fx_cancel_buttons(void*) AM_EXTERNAL_WEAK;
/* Project extension stores full parameter vectors/chunks separately from the
 * legacy 32-float native FX codec. malloc output, freed by free(). */
struct mixer_project;
int am_external_project_encode(const struct mixer_project*,char**,size_t*) AM_EXTERNAL_WEAK;
int am_external_project_decode(const char*,size_t) AM_EXTERNAL_WEAK;
/* Holds instance lifetime on UI/control only; audio never takes this lock.
 * callback gets am_external::Instance*, Skin*, normalized values and count. */
int am_external_fx_with_ui(uint64_t,void*,int(*)(void*,void*,void*,const float*,unsigned)) AM_EXTERNAL_WEAK;
const char*am_external_fx_ui_error(void) AM_EXTERNAL_WEAK;
#ifdef __cplusplus
}
#include "external_plugin_catalog.h"
namespace am_external {bool start_catalog(const CatalogOptions&) noexcept;}
#endif
#endif
