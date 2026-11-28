#include "src/pad_commit_group.h"
#include <assert.h>
#include <stdio.h>
struct pad_resample_commit {unsigned applied,fail_apply,fail_undo,recovery;};
int pad_commit_apply(struct pad_resample_commit*p){if(p->fail_apply){--p->fail_apply;return 0;}p->applied=1;return 1;}
int pad_commit_undo(struct pad_resample_commit*p){if(p->fail_undo){--p->fail_undo;return 0;}p->applied=0;return 1;}
enum pad_commit_state pad_commit_status(const struct pad_resample_commit*p){return p->recovery?PAD_COMMIT_RECOVERY_REQUIRED:p->applied?PAD_COMMIT_APPLIED:PAD_COMMIT_UNDONE;}
int main(void){
 for(unsigned failed=0;failed<3;++failed){struct pad_resample_commit p[3]={{0}};struct pad_resample_commit*parts[3]={p,p+1,p+2};int recovery=0;p[failed].fail_apply=1;assert(pad_commit_group_apply(parts,3,&recovery)==1&&!recovery);for(unsigned i=0;i<3;++i)assert(!p[i].applied);}
 for(unsigned failed=0;failed<3;++failed){struct pad_resample_commit p[3]={{0}};struct pad_resample_commit*parts[3]={p,p+1,p+2};int recovery=0;assert(!pad_commit_group_apply(parts,3,&recovery));p[failed].fail_undo=1;assert(pad_commit_group_undo(parts,3,&recovery)==1&&!recovery);for(unsigned i=0;i<3;++i)assert(p[i].applied);assert(!pad_commit_group_undo(parts,3,&recovery));for(unsigned i=0;i<3;++i)assert(!p[i].applied);}
 struct pad_resample_commit p[3]={{0}};struct pad_resample_commit*parts[3]={p,p+1,p+2};int recovery=0;p[2].fail_apply=1;p[1].fail_undo=1;assert(pad_commit_group_apply(parts,3,&recovery)==1&&recovery&&p[1].applied&&!p[0].applied);
 puts("PASS three-pad assignment: any failed Apply restores earlier pads, failed Undo restores already undone pads, recovery failures quarantined");return 0;
}
