#ifndef MPC_POLY_RECORD_H
#define MPC_POLY_RECORD_H
#include <stdint.h>
int poly_record_install(uintptr_t image);
void poly_record_context(void *current_things);
/* Native worker only: finish captured (enabled<<12 | kind<<8 | encoded value), then last-key audio. */
void poly_record_release_event(void *engine,void *track,unsigned source,unsigned choice,int last);
/* Chords arpeggiator (MPC_CHORDS). Held chord notes in press order, filled
 * on the pad input thread; the UI timer reads them and plays one step at a
 * time through the same native Engine/recorder route as a chord. */
void poly_record_chords_refresh(void) __attribute__((weak));
int poly_record_arp_notes(int *notes,int max,float *velocity);
int poly_record_arp_emit(int pitch,int on,float velocity);
/* UI owner under voice guard: hand held notes between chords and Repeat. */
void poly_record_arp_gate(int repeating,int resume) __attribute__((weak));
#endif
