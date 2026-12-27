#ifndef AM_SYNTH_INPUT_POLICY_H
#define AM_SYNTH_INPUT_POLICY_H
/* Sample Record captures Synth PCM independently of the saved Seq/Arrange mode.
 * Do not create native MIDI events while playing into that audio take. */
static inline int am_synth_input_midi(unsigned record_mode,int sample_record,int arrange){return record_mode==0&&(!sample_record||arrange);}
#endif
