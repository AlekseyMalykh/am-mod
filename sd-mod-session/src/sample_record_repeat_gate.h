#ifndef AM_SAMPLE_RECORD_REPEAT_GATE_H
#define AM_SAMPLE_RECORD_REPEAT_GATE_H
/* Producer-only paired hold. The caller publishes host Repeat state for
 * the performance engine while keeping both edges out of the native modal. */
static inline int am_sample_record_repeat_gate(unsigned*held,unsigned code,unsigned down,unsigned active){
 if(!held||code!=0x0b)return 0;
 if(!*held&&(!down||!active))return 0;
 *held=down!=0;return 1;
}
#endif
