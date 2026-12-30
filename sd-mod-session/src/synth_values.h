#ifndef AM_SYNTH_VALUES_H
#define AM_SYNTH_VALUES_H
static inline unsigned am_synth_parameter_max(unsigned i){return i==0||i==17||i==22||i==35?3:i==7?15:i==8||i==10?1:i==9||i==11||i==16?2:127;}
/* Shared with Pad Bank + knob and automation clear. */
static inline unsigned am_synth_parameter_default(unsigned i){
    static const unsigned char values[36]={0,100,2,40,90,40,100,15,0,0,0,
        0,0,0,40,0,0,0,30,64,0,127,0,0,64,0,0,0,64,21,2,40,90,40,0,0};
    return i<36?values[i]:0;
}
static inline int am_synth_value_valid(unsigned i,unsigned v){return i<36&&v<=am_synth_parameter_max(i);}
/* The remaining parameters configure input routing/controls outside DSP. */
static inline int am_synth_auto_parameter(unsigned i){return i<7||(i>=11&&i<36);}
#endif
