/* Chords owns the physical pad layout while open, including Synth keys.
 * Shared by native RGB interception and periodic refresh so stock LED writes
 * cannot restore the keyboard palette over the active chord controls. */
static int performance_pad_light(unsigned pad,uint64_t *out){
#ifdef MPC_CHORDS
 if(chords_light(pad,out))return 1;
#endif
 return synth_keys_light(pad,out);
}
