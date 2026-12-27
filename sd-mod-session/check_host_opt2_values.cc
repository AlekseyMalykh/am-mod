#ifndef HOST_RUNTIME_SOURCE
#define HOST_RUNTIME_SOURCE "src/external_plugin_runtime.cc"
#endif
#include HOST_RUNTIME_SOURCE
#include <cassert>
#include <chrono>
#include <cstdio>

int main(int argc,char**){
 Snapshot first,second;first.values.assign(256,.25f);second.values=first.values;second.values[19]=.75f;
 Handle h;h.snapshot=&first;h.button_values=first.values;h.button_baseline=first.values;h.block_values=first.values;h.button_override.assign(256,0);
 assert(audio_values(&h)[19]==.25f);for(unsigned i=0;i<4;++i)assert(audio_values(&h)[19]==.25f);
 h.buttons[0]={19,1,0};h.buttons[1]={19,2,0};h.button_head.store(2);
 assert(audio_values(&h)[19]==1&&h.button_tail.load()==1);
 assert(audio_values(&h)[19]==0&&h.button_tail.load()==2);assert(audio_values(&h)[19]==0);
 h.snapshot=&second;assert(audio_values(&h)[19]==.75f);
 h.buttons[2]={19,2,1};h.button_head.store(3);assert(audio_values(&h)[19]==1);
 am_external_fx_cancel_buttons(&h);assert(audio_values(&h)[19]==0);
 if(argc>1){volatile float sum=0;auto begin=std::chrono::steady_clock::now();const unsigned rounds=1000000;
  for(unsigned i=0;i<rounds;++i)sum+=audio_values(&h)[i%256];
  auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-begin).count();
  std::printf("BENCH %lld %u %f\n",(long long)ns,rounds,(double)sum);
 }
 puts("PASS actual host parameter preparation: stable blocks, ordered toggle/momentary commands, immutable snapshot changes and cancelled button release");
}
