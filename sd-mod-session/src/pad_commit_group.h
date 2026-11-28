#ifndef AM_PAD_COMMIT_GROUP_H
#define AM_PAD_COMMIT_GROUP_H
#include "pad_resample_commit.h"
/* Model owner, inside one native history command. A failed part either
 * rolls itself back or reports recovery-required. Restore previously applied
 * parts on Apply failure, and already undone parts on Undo failure. */
static inline int pad_commit_group_apply(struct pad_resample_commit*const*parts,unsigned count,int*recovery){
 for(unsigned n=0;n<count;++n){
  if(pad_commit_apply(parts[n]))continue;
  if(pad_commit_status(parts[n])==PAD_COMMIT_RECOVERY_REQUIRED)*recovery=1;
  while(n>0)if(!pad_commit_undo(parts[--n]))*recovery=1;
  return 1;
 }
 return 0;
}
static inline int pad_commit_group_undo(struct pad_resample_commit*const*parts,unsigned count,int*recovery){
 for(unsigned n=count;n>0;--n){
  if(pad_commit_undo(parts[n-1]))continue;
  if(pad_commit_status(parts[n-1])==PAD_COMMIT_RECOVERY_REQUIRED)*recovery=1;
  for(unsigned restore=n;restore<count;++restore)if(!pad_commit_apply(parts[restore]))*recovery=1;
  return 1;
 }
 return 0;
}
#endif
