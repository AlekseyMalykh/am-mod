/* Native session state is real; queue/PCM state are explicit fixtures. */
#define MPC_MULTI_INPUT_STAGE3 1
#include "src/source_input.h"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "src/rear_native.cc"
#pragma GCC diagnostic pop
#include <cassert>
#include <initializer_list>
static unsigned test_context,test_states[4]{};
extern "C" unsigned sample_record_context(unsigned n){unsigned old=test_context;test_context=n;return old;}
extern "C" unsigned sample_record_state(void){return test_states[test_context];}
int main(){
 Session owner{};session.store(&owner);owner.multirecord=true;owner.busy.store(true);owner.phase.store(1);
 assert(sample_record_state()==SAMPLE_RECORD_IDLE);
 assert(sample_record_native_state()==SAMPLE_RECORD_PREPARING);
 owner.phase.store(2);
 for(unsigned value:{SAMPLE_RECORD_PREPARING,SAMPLE_RECORD_WAITING,SAMPLE_RECORD_RUNNING,SAMPLE_RECORD_READY,SAMPLE_RECORD_ERROR}){
  test_states[0]=value;assert(sample_record_native_state()==value);
 }
 test_states[0]=SAMPLE_RECORD_IDLE;owner.busy.store(false);owner.phase.store(0);assert(sample_record_native_state()==SAMPLE_RECORD_IDLE);
 Session child{};child.context_id=1;child.busy.store(true);child.phase.store(1);owner.children[0].store(&child);owner.groups.store(1);owner.independent.store(1);
 assert(sample_record_native_state()==SAMPLE_RECORD_PREPARING);
 child.phase.store(2);test_states[1]=SAMPLE_RECORD_WAITING;assert(sample_record_native_state()==SAMPLE_RECORD_WAITING&&test_context==0);
 test_states[1]=SAMPLE_RECORD_RUNNING;assert(sample_record_native_state()==SAMPLE_RECORD_RUNNING&&test_context==0);
 session.store(nullptr);
 puts("PASS real native session: queued grouped/independent Arm publishes PREPARING before PCM begin; writer/record/terminal states and thread context preserved");
}
