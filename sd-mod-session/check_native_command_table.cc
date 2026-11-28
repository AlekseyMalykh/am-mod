#include "src/native_command_table.h"
struct RearAssignmentHistoryTag {};struct PadResampleHistoryTag {};struct BatchCopyHistoryTag {};
extern "C" uintptr_t*check_command_table(uintptr_t image,unsigned kind){
 static NativeCommandTable<RearAssignmentHistoryTag>a;static NativeCommandTable<PadResampleHistoryTag>b;static NativeCommandTable<BatchCopyHistoryTag>c;
 a.init(image);b.init(image);c.init(image);return kind==0?a.data():kind==1?b.data():c.data();
}
