#ifndef AM_PROGRAM_MANIFEST_H
#define AM_PROGRAM_MANIFEST_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
struct program_sample {unsigned pad,layer;char name[256],file[1024];};
struct program_manifest {unsigned count;struct program_sample samples[512];};
/* XML metadata only. Expat is resolved from the firmware; no native model,
 * external entities or DTD. Caller allocates output; failures leave it intact. */
int program_xpm_read(const void*,size_t,struct program_manifest*,char error[96]);
enum program_legacy_kind {PROGRAM_LEGACY_2000=1,PROGRAM_LEGACY_60=2};
/* Read only the bounded legacy sample-name table. Pad parameters and MIDI
 * mapping stay with the matching native reader, never a PGM1000 conversion. */
int program_legacy_read(const void*,size_t,struct program_manifest*,unsigned *kind,char error[96]);
#ifdef __cplusplus
}
#endif
#endif
