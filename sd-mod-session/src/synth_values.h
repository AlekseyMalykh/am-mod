#ifndef AM_SYNTH_VALUES_H
#define AM_SYNTH_VALUES_H
static inline unsigned am_synth_parameter_max(unsigned i){return i==0||i==17||i==22||i==35?3:i==7?15:i==8||i==10?1:i==9||i==11||i==16?2:127;}
static inline int am_synth_value_valid(unsigned i,unsigned v){return i<36&&v<=am_synth_parameter_max(i);}
#endif
