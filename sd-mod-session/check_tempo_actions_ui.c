#define AM_RECORD_UI_MAIN all_recording_regressions_main
#include "check_arrange_record_ui.c"
int main(int argc,char**argv){
 assert(argc==3);take_directory=argv[2];
 record_count_in_set(0);record_count_in_arrange_set(0);
 assert(!sequential_main(2,argv));screen=screen_obj;atomic_store(&shown,1);
 pt_init(elf_image);pt_reset();pt_expect_epoch(0);mixer_defaults(&record_mix);
 stub(0x19a2d20,record_insert);
 check_tempo_ui();
 puts("PASS focused production Tempo Actions/UI regression; native screen/transport boundaries are fixtures");
}
