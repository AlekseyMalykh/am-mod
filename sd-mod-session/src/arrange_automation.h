#ifndef AM_ARRANGE_AUTOMATION_H
#define AM_ARRANGE_AUTOMATION_H
#include <stdint.h>
#include <math.h>

enum {
    AM_AUTO_TRACKS = 8,
    AM_AUTO_LEVEL = 0,
    AM_AUTO_PAN = 1,
    AM_AUTO_FIELDS = 2,
    AM_AUTO_MIX_LANES = AM_AUTO_TRACKS * AM_AUTO_FIELDS,
    AM_AUTO_PLUGIN_LANES = 16,
    AM_AUTO_PLUGIN_LABEL = 56,
    AM_AUTO_PLUGIN_PARAMETERS = 4096,
    AM_AUTO_EXTERNAL = 0,
    AM_AUTO_SYNTH = 1,
    AM_AUTO_BUILTIN_FX = 2,
    AM_AUTO_SYNTH_INSTANCE = 3, /* instance is the stable project instrument ID */
    AM_AUTO_SYNTH_MIX = 4, /* stable instrument ID; normalized Level/Pan */
    AM_AUTO_SYNTH_FX = 5, /* stable instrument ID; effect/slot/field address */
    AM_AUTO_MIX_SWITCH = 6, /* Mixer bus 1..8; Mute/Solo/chain bypass */
    AM_AUTO_FX_SWITCH = 7, /* effect-qualified bus/slot address; bypass */
    AM_AUTO_PERFORMANCE = 8, /* 1 Flex; 2 native Pad-Controlled FX */
    AM_AUTO_EXTERNAL_SWITCH = 9, /* plugin toggle/momentary parameter */
    AM_AUTO_LINEAR = 0,
    AM_AUTO_STEP = 1,
    AM_AUTO_RELEASE = 2, /* Resume the parameter base until the next point. */
    AM_AUTO_POINT_LIMIT = 2048,
    AM_AUTO_TOTAL_LIMIT = 8192,
    AM_AUTO_REGION_LIMIT = 24,
    AM_AUTO_REGION_POINTS = 0,
    AM_AUTO_REGION_LFO = 1,
    AM_AUTO_SINE = 0, AM_AUTO_TRIANGLE, AM_AUTO_SQUARE, AM_AUTO_SAW_UP, AM_AUTO_SAW_DOWN, AM_AUTO_SHAPES
};

static inline int am_auto_target_parameter_valid(unsigned kind,unsigned parameter)
{
    if(kind==AM_AUTO_MIX_SWITCH)return parameter<3;
    if(kind==AM_AUTO_FX_SWITCH)return parameter==0;
    if(kind==AM_AUTO_PERFORMANCE)return (parameter<67&&parameter!=1)||(parameter>=128&&parameter<208);
    if(kind==AM_AUTO_EXTERNAL_SWITCH)return parameter<AM_AUTO_PLUGIN_PARAMETERS;
    if(kind==AM_AUTO_SYNTH_MIX)return parameter<AM_AUTO_FIELDS;
    if(kind==AM_AUTO_SYNTH_FX)return parameter<16384;
    return kind<=AM_AUTO_SYNTH_INSTANCE&&parameter<AM_AUTO_PLUGIN_PARAMETERS;
}

static inline int am_auto_target_step(unsigned kind,unsigned parameter)
{
    return kind==AM_AUTO_MIX_SWITCH||kind==AM_AUTO_FX_SWITCH||kind==AM_AUTO_EXTERNAL_SWITCH||
        (kind==AM_AUTO_PERFORMANCE&&(parameter<128?parameter!=0:(parameter-128)%5==1));
}
static inline int am_auto_target_boolean(unsigned kind,unsigned parameter){
    return kind==AM_AUTO_MIX_SWITCH||kind==AM_AUTO_FX_SWITCH||
        (kind==AM_AUTO_PERFORMANCE&&(parameter==2||(parameter>=35&&parameter<51)||(parameter>=128&&(parameter-128)%5==1)));
}

struct am_auto_point {
    int64_t tick;
    float value;
    unsigned curve; /* Outgoing segment. Off always changes by a step. */
};

static inline float am_auto_value(struct am_auto_point left, struct am_auto_point right,
                                  long double tick)
{
    if (left.curve == AM_AUTO_LINEAR && right.curve != AM_AUTO_RELEASE && isfinite(left.value) && isfinite(right.value) &&
        left.tick <= tick && tick < right.tick)
        return left.value + (right.value - left.value) *
            (float)((tick - left.tick) / (right.tick - left.tick));
    return left.value;
}

/* Half-open range in song ticks. Offset carries LFO phase across a split. */
struct am_auto_region {
    int64_t start,end;
    unsigned kind,shape,period,phase,offset,centre,depth;
    unsigned muted;
};

static inline float am_auto_lfo_value(unsigned lane,const struct am_auto_region *r,double tick)
{
    double phase=(tick-r->start+r->offset)/r->period+r->phase/128.;
    phase-=floor(phase);
    float wave=0;
    switch(r->shape){
    case AM_AUTO_SINE:wave=sinf(6.283185307f*(float)phase);break;
    case AM_AUTO_TRIANGLE:wave=1.f-4.f*fabsf((float)phase-.5f);break;
    case AM_AUTO_SQUARE:wave=phase<.5?1.f:-1.f;break;
    case AM_AUTO_SAW_UP:wave=2.f*(float)phase-1.f;break;
    case AM_AUTO_SAW_DOWN:wave=1.f-2.f*(float)phase;break;
    }
    const float fraction=fminf(1.f,fmaxf(0.f,(r->centre+wave*r->depth*.5f)/127.f));
    if(lane>=AM_AUTO_MIX_LANES)return fraction;
    if(lane%AM_AUTO_FIELDS==AM_AUTO_PAN)return 2.f*fraction-1.f;
    return -60.f+66.f*fraction;
}

/* A track has a nonzero ID. Automation rows use a zero track and a lane index. */
struct am_arrange_row_key { uint64_t track; unsigned lane; };
#define AM_ARRANGE_ROW_LIMIT (32 + AM_AUTO_MIX_LANES + AM_AUTO_PLUGIN_LANES)

struct am_auto_plugin_target {
    uint64_t instance;
    unsigned parameter;
    char label[AM_AUTO_PLUGIN_LABEL];
    unsigned kind;
};

/* The effect code is part of the address, so replacing a slot with a
 * different effect does not inherit the previous effect's lanes. */
static inline uint64_t am_auto_fx_address(unsigned bus,unsigned slot,uint32_t effect)
{
    return ((uint64_t)effect<<16)|((uint64_t)bus<<8)|(slot+1);
}

struct am_auto_plugin_value {
    unsigned parameter;
    float value;
};

struct am_auto_mix {
    unsigned mask; /* bit AM_AUTO_LEVEL or AM_AUTO_PAN */
    float value[AM_AUTO_FIELDS];
    unsigned switch_mask,mute,solo;
};

#ifdef __cplusplus
extern "C" {
#endif
unsigned pt_arr_row_order(struct am_arrange_row_key out[AM_ARRANGE_ROW_LIMIT]);
int pt_arr_row_move(unsigned from,unsigned to,uint32_t lanes,uint64_t epoch,uint64_t receipt);
int pt_arr_auto_arm(void);
int pt_arr_auto_armed(void);
int pt_arr_auto_learn_arm(void);
int pt_arr_auto_learning(void);
void pt_arr_auto_learn_cancel(void);
int pt_arr_auto_learn_target(const struct am_auto_plugin_target*);
int pt_arr_auto_learned_lane(unsigned *lane);
int pt_arr_auto_add_target(const struct am_auto_plugin_target*,unsigned *lane);
int pt_arr_auto_add_target_lfo(const struct am_auto_plugin_target*,const struct am_auto_region*,
                               uint64_t epoch,uint64_t receipt,unsigned *lane);
int pt_arr_auto_regions(unsigned lane,struct am_auto_region out[AM_AUTO_REGION_LIMIT],
                        unsigned *count,uint64_t epoch,uint64_t receipt);
int pt_arr_auto_edit(unsigned lane,const struct am_auto_point *points,unsigned count,
                     const struct am_auto_region *regions,unsigned region_count,uint64_t epoch,uint64_t receipt);
int pt_arr_auto_finish(void);
void pt_arr_auto_abort(void);
/* Reports the last touched lane only if the take was committed. */
int pt_arr_auto_finish_lane(unsigned *lane);
/* UI only. Includes curves in the active take. */
uint32_t pt_arr_auto_recorded_lanes(void);
uint32_t pt_arr_auto_muted_lanes(void);
int pt_arr_auto_toggle_mute(unsigned lane);
uint32_t pt_arr_auto_muted_curves(void);
int pt_arr_auto_toggle_curve_mute(unsigned lane,uint64_t epoch,uint64_t receipt);
int pt_arr_auto_points(unsigned lane, struct am_auto_point *out, unsigned capacity,
                       unsigned *count, uint64_t *epoch, uint64_t *receipt);
unsigned pt_arr_auto_plugin_count(void);
int pt_arr_auto_plugin_info(unsigned index, struct am_auto_plugin_target *target);
int pt_arr_auto_plugin_record(const struct am_auto_plugin_target *target, float value,
                              uint64_t epoch, int64_t tick, uint64_t lap);
unsigned pt_arr_auto_target_values(uint64_t epoch,unsigned kind,uint64_t instance,long double tick,
                                  struct am_auto_plugin_value out[AM_AUTO_PLUGIN_LANES]);
unsigned pt_arr_auto_plugin_values(uint64_t epoch, uint64_t instance, long double tick,
                                  struct am_auto_plugin_value out[AM_AUTO_PLUGIN_LANES]);
typedef int (*am_auto_reset_parameter)(unsigned lane,const struct am_auto_plugin_target*);
/* Clear a lane and reset its parameter before committing the Store edit. */
int pt_arr_auto_clear(unsigned lane,uint64_t epoch,uint64_t receipt,am_auto_reset_parameter reset);
int pt_arr_auto_set(unsigned lane, const struct am_auto_point *points, unsigned count,
                    uint64_t epoch, uint64_t receipt);
/* 0: edit the base mix; 1: handled by automation; -1: automation refused. */
int pt_arr_auto_record(unsigned field, unsigned tracks, const float values[AM_AUTO_TRACKS],
                       uint64_t epoch, int64_t tick, uint64_t lap);
/* Audio owner. Returns false if the snapshot changed during the read. */
/* UI-only manual overrides for recorded switches, released on Stop or Record. */
void pt_arr_manual_switches(uint64_t epoch,unsigned mask,unsigned values);
int pt_arr_auto_mix(uint64_t epoch, long double tick, struct am_auto_mix out[AM_AUTO_TRACKS]);
#ifdef __cplusplus
}
#endif
#endif
