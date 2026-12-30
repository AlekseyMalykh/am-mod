#ifndef AM_SOURCE_MIXER_H
#define AM_SOURCE_MIXER_H
#include "mixer_buses.h"
#ifdef __cplusplus
extern "C" {
#endif
struct source_mixer;
struct source_mixer_update;
struct source_mixer*source_mixer_prepare(const struct mixer_project*,double,unsigned,const struct fx_backend*,enum mixer_bus_result*);
void source_mixer_destroy(struct source_mixer*);
struct source_mixer_update*source_mixer_update_prepare(const struct mixer_project*,double,uint64_t,const struct fx_backend*,const struct fx_chain_config previous[9],enum mixer_bus_result*);
void source_mixer_configs(const struct mixer_project*,struct fx_chain_config out[9]);
void source_mixer_update_destroy(struct source_mixer_update*);
void source_mixer_update_flush(struct source_mixer_update*);
int source_mixer_ready_audio(const struct source_mixer*);
enum mixer_bus_result source_mixer_publish(struct source_mixer*,struct source_mixer_update*);
void source_mixer_shared_begin(struct source_mixer*,unsigned frames);
int source_mixer_shared_add(struct source_mixer*,const float*,const float*,unsigned frames);
int source_mixer_render(struct source_mixer*,struct mixer_buses*destination,unsigned frames,int live);
int source_mixer_render_recording(struct source_mixer*,struct mixer_buses*,unsigned frames,int live,int recording);
void source_mixer_collect(struct source_mixer*);
uint64_t source_mixer_applied_revision(const struct source_mixer*);
int source_mixer_fx_monitor(struct source_mixer*,unsigned source,unsigned slot,struct mixer_fx_monitor*);
#ifdef __cplusplus
}
#endif
#endif
