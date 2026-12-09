#define MPC_MULTI_INPUT_STAGE5 1
#define main previous_steps_main
#include "check_steps.c"
#undef main
static int plan_ok=1,window_ok=1,cache_calls;static int64_t plan_ticks=30720;
static unsigned char event_node[0x80];
int pt_arr_audio_windows(int64_t from,int64_t to,struct arrange_audio_window*out,unsigned cap,uint64_t*receipt){assert(!from&&!to&&cap>=1);if(!window_ok)return -1;*out=(struct arrange_audio_window){1,1000,100,500,0,400,5,5,0,0};*receipt=1;return 1;}
int am_arrange_render_window(const char*key,const int map[128],int64_t from,int64_t to,const struct arrange_audio_window*w,unsigned n,uint64_t receipt,struct step_event*out,unsigned cap,unsigned*count,int64_t*ticks){assert(!strcmp(key,"program")&&map[5]==5&&!from&&!to&&w&&n==1&&receipt==1&&cap==8192);if(!plan_ok)return 0;memset(out,0,sizeof *out);out->type=3;*count=1;*ticks=plan_ticks;return 1;}
int arrange_audio_cache_prepare(struct arrange_audio_window*w,unsigned n,uint64_t receipt){assert(w&&n==1&&receipt==1);++cache_calls;return 0;}
void arrange_audio_cache_consumed(void){}
const char*arrange_audio_cache_error(void){return "fixture error";}
const char*pt_error(void){return "";}
static int native_map(void*p,int pad){assert(p==control);return pad;}
static void*next_node(void*p){return FIELD(p,0,void*);}
int main(int argc,char**argv){
 assert(argc==2);load_elf(argv[1],0x1800000000ULL);stub(0x157f800,native_map);stub(0xb51738,next_node);__builtin___clear_cache((char*)base,(char*)(base+0x7500000));
 FIELD(things,0xb8,void*)=program;FIELD(program,0xdc8,const char*)="program";FIELD(seq,0xe8,void*)=time_list;FIELD(seq,0x480,int)=127;
 FIELD(time_list,0x30,void*)=sig_node;FIELD(sig_node,0,void*)=time_list+0x30;FIELD(sig_node,0x10,int)=6;FIELD(sig_node,0x14,int)=480;FIELD(list_storage,0x78,void*)=list_storage+0x68;
 char msg[160];window_ok=0;assert(render_into(control,things,seq,list_storage,1,msg,sizeof msg)==-1&&!cache_calls);window_ok=1;
 plan_ok=0;assert(render_into(control,things,seq,list_storage,1,msg,sizeof msg)==-1&&!cache_calls);plan_ok=1;
 plan_ticks=129*2880;assert(render_into(control,things,seq,list_storage,1,msg,sizeof msg)==-1&&!cache_calls&&strstr(msg,"128 bars"));plan_ticks=30720;
 FIELD(list_storage,0x78,void*)=NULL;assert(render_into(control,things,seq,list_storage,1,msg,sizeof msg)==-1&&!cache_calls&&strstr(msg,"unreadable"));
 FIELD(list_storage,0x78,void*)=event_node;FIELD(event_node,0,void*)=list_storage+0x68;FIELD(event_node,0x20+8,int)=3;
 assert(render_into(control,things,seq,list_storage,0,msg,sizeof msg)==-2&&!cache_calls&&strstr(msg,"press again"));
 FIELD(event_node,0,void*)=event_node;assert(render_into(control,things,seq,list_storage,1,msg,sizeof msg)==-1&&!cache_calls&&strstr(msg,"too many notes"));
 FIELD(list_storage,0x78,void*)=list_storage+0x68;assert(render_into(control,things,seq,list_storage,1,msg,sizeof msg)==-3&&cache_calls==1&&strstr(msg,"Preparing"));
 puts("PASS production Arrange writer preflight before audio allocation: invalid window/plan, real 6/8 signature over 128 bars, unreadable native list, note limit and replacement confirmation allocate no samples; valid 30720-tick 6/8 destination reaches async cache. Native PCM/cache/write boundary remains a fixture.");return 0;
}
