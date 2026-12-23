#ifndef AM_FREEZE_RESOURCES_H
#define AM_FREEZE_RESOURCES_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Two-phase sample-pool retention, on the existing native model queue.
 * No pad assignment, sample overwrite or native history command.
 * Project Save/Save As sees these WAVs as project-owned resources. */
int rear_freeze_resources_begin(const char*const*paths,const uint64_t*frames,unsigned count,uint64_t epoch);
/* 1 working, 2 registered/awaiting Store commit, 3 closed; -1 failed/closed. */
int rear_freeze_resources_poll(void);
int rear_freeze_resources_finish(int commit);
const char*rear_freeze_resources_error(void);
int rear_freeze_resources_keep_files(void);
void rear_freeze_resources_context_dead(void*copy);
#ifdef __cplusplus
}
#endif
#endif
