#ifndef AM_PROGRAM_IMPORT_H
#define AM_PROGRAM_IMPORT_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* UI owner. A detached reader is retained through review and dispatch.
 * No occupied destination is replaced; commit is one native Undo command. */
/* Returns 1 for a ready legacy program, 2 for a detached XPJ/XPM catalog. */
int program_import_open(uintptr_t base,const char *path,void *context,char error[96]);
unsigned program_import_program_count(void);
const char *program_import_program_name(unsigned);
int program_import_choose_program(unsigned,char error[96]);
int program_import_plan(unsigned bank,unsigned *pads,unsigned *layers,char error[96]);
/* source_bank 0..7 selects 16 pads, 8 selects the whole source program. */
int program_import_source_bank(unsigned source_bank);
unsigned program_import_source_banks(void); /* occupied-bank bit mask */
int program_import_commit(unsigned bank,char error[96]);
void program_import_close(void);
#ifdef __cplusplus
}
#endif
#endif
