#define main previous_ui_main
#include "check_sample_record_ui.c"
#undef main
int main(void){
 record_count_in_set(0);mixer_defaults(&model);occupied=0;sample_record_ui_tick(1);
 unsigned cases=0;
 for(unsigned synth=0;synth<2;++synth)for(unsigned to_seq=0;to_seq<2;++to_seq)
 for(unsigned playing=0;playing<2;++playing)for(unsigned button_mode=0;button_mode<2;++button_mode){
  native_busy=0;sample_record_ui_tick(0);sample_record_ui_tick(1);
  sample_record_ui_control(0x12,button_mode?127:0,0);
  assert(sample_record_ui_input_source(synth));
  if(sample_record_ui_to_seq()!=to_seq)button(0x0d);
  waiting=!playing;sample_record_ui_pad(4,1);unsigned before=starts;button(0x0e);sample_record_ui_tick(1);
  assert(starts==before+1&&started.to_seq==to_seq&&started.row[synth?0:1].enabled);
  assert((started.threshold==0)==(button_mode||(synth&&to_seq)));
  assert(!sample_record_ui_owns(2,0x52)); /* Play belongs to transport, not Seq Rec. */
  unsigned immutable=sample_record_ui_to_seq();button(0x0d);assert(sample_record_ui_to_seq()==immutable&&strstr(sample_record_ui_notice(),"Arm"));
  unsigned before_cancel=cancelled;button(0x51);assert(cancelled==before_cancel+1&&!native_busy);
  sample_record_ui_tick(1);assert(starts==before+1);++cases;
 }
 printf("PASS Sample UI matrix: %u Synth/physical x To Seq x stopped/playing x Auto/Button; explicit Arm, immutable To Seq, Play passthrough, Stop cancellation and no unintended re-arm\n",cases);
 return 0;
}
