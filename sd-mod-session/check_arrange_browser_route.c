#define main legacy_workflow_main
#include "check_workflow.c"
#undef main
static int arrange_source_fixture,arrange_captures,arrange_imports;static char arrange_import_path[1200];
int song_ui_arrange_lane(void){return arrange_source_fixture;}
int song_ui_arrange_browser_begin(void){++arrange_captures;return 1;}
int song_ui_arrange_browser_import(const char*path){++arrange_imports;snprintf(arrange_import_path,sizeof arrange_import_path,"%s",path);return 1;}
int main(int argc,char**argv){assert(argc==3);struct sigaction sa={0};sa.sa_sigaction=fault_signal;sa.sa_flags=SA_SIGINFO;sigaction(SIGSEGV,&sa,NULL);sigaction(SIGBUS,&sa,NULL);sigaction(SIGILL,&sa,NULL);load_elf(argv[1],0x1800000000ULL);
char short_caption[64];ui_caption(short_caption,sizeof(short_caption),"АБВГДЕЖЗ",6);assert(!strcmp(short_caption,"АБВ..."));
struct phone_input saved_query=query;phone_init(&query,128);assert(phone_sync(&query,"abcdefghijklmnopqrstuvXYZ",25));query_view(short_caption,sizeof(short_caption));assert(strstr(short_caption,"XYZ"));query.cursor=2;query_view(short_caption,sizeof(short_caption));assert(!strncmp(short_caption,"ab|c",4));query=saved_query;
stub(0x112fd50,component_visible);stub(0x112f6b0,unblocked);stub(0x1149880,invalidate);stub(0x102d5e0,set_colour);stub(0x102e000,fill);stub(0x1082810,font_make);stub(0x102dca0,font_use);stub(0x1070d60,font_end);stub(0x10817b0,output_text);
stub(0x286bbe0,get_instrument);stub(0x286bc20,get_sound_index);stub(0x2804760,has_sample);stub(0x28f9d60,select_pad);stub(0x15001a0,selected_file);stub(0x3b71f20,select_list_row);
stub(0x14fc8f0,native_delete);stub(0x3b71e80,list_selection);stub(0x11012d0,refresh_listing);
stub(0x1deee80,allow_directory);stub(0x3b88a60,directory_label);stub(0x11015b0,set_directory);
stub(0x1db0e80,directory_changed);
stub(0xb51828,unlocked);stub(0xb51808,unlocked);stub(0x143ad50,service_entry);stub(0x20be8c0,preview_file);stub(0x20beec0,stop_browser_preview);
stub(0x20be470,private_sample_receiver);stub(0x286d8a0,replace_private_voice);
__builtin___clear_cache((char*)base,(char*)(base+0x7500000));
FIELD(chop_sample,0x130,void*)=chop_backing;FIELD(chop_backing,4,unsigned)=32000;
for(unsigned n=0;n<128;++n){FIELD(sounds[n],0x22e8,void*)=copy_layers[n];FIELD(copy_layers[n],0x740+0x78,int64_t)=0;FIELD(copy_layers[n],0x740+0xd0,int64_t)=1000;}
char storage_name[80],storage_address[512];assert(storage_caption("/media/MPCMOD/MPC-Sample/Samples/User",storage_name,sizeof(storage_name),storage_address,sizeof(storage_address))&&!strcmp(storage_name,"SD: MPCMOD")&&!strcmp(storage_address,"SD:MPCMOD/MPC-Sample/Samples/User"));
assert(storage_caption("/data/MPC-Sample",storage_name,sizeof(storage_name),storage_address,sizeof(storage_address))&&!strcmp(storage_name,"Internal RAM")&&!strcmp(storage_address,"RAM:/MPC-Sample"));assert(!storage_caption("/database",storage_name,sizeof(storage_name),storage_address,sizeof(storage_address)));
assert(mkdtemp(test_root));FILE*f=fopen(test_path("/Kick drum.wav"),"wb");assert(f);fclose(f);f=fopen(test_path("/Snare.wav"),"wb");assert(f);fclose(f);
put_string(&paths[0],test_path("/Kick drum.wav"));put_string(&paths[1],test_path("/Snare.wav"));put_string(&paths[2],test_path(""));
FIELD(file_model,0x30,void*)=browser;FIELD(file_model,0x40,void*)=paths;FIELD(file_model,0x48,void*)=paths+3;
put_string(browser+0x4a0,test_path(""));put_string(file_model+0x38,test_path(""));
FIELD(file_root,0x100,void*)=surface_controls;FIELD(file_root,0x120,void*)=service;FIELD(file_root,0xff0+0x188,void*)=file_model;
FIELD(service,0x20,void*)=(void*)1;FIELD(service,0x28,uintptr_t)=(uintptr_t)sample_action;
FIELD(service,0x40,void*)=(void*)1;FIELD(service,0x48,uintptr_t)=(uintptr_t)load_file;
/* Actual native FileBrowsingActions constructor installs the live preview
 * closure. No fake DI lookup and no Copy context exists at this point. */
unsigned char native_bindings[0x320]={0},actions_object[8]={0};
FN(0x1501380,void(*)(void*,void*,void*,void*,void*,void*,void*))(actions_object,native_bindings,(void*)1,(void*)1,volume_object,(void*)1,(void*)1);
memcpy(service+0x90,native_bindings+0x90,0x20);
assert(FIELD(service,0x90,void*)==volume_object&&FIELD(service,0xa0,uintptr_t)==base+0x1500620&&FIELD(service,0xa8,uintptr_t)==base+0x1500560);
FIELD(browser_things,0xb8,void*)=copy_program;FIELD(browser_things,0x60,void*)=sounds[0];browser_context_live=1;
assert(FIELD((void*)base,0x6da3d18,uintptr_t)==base+0x19d0c80); /* address point, not vtable header */
FIELD(volume_object,0,uintptr_t)=base+0x6da3d18;FIELD(volume_object,0xc8,void*)=volume_object+0xc8;FIELD(volume_object,0xd0,void*)=volume_object+0xc8;FIELD(volume_object,0x110,float)=1.f;
FIELD(volume_object,0x358,void*)=copy_program;
raw_surface_owner=(void*)((uintptr_t)surface_controls-0x6c0);assert(!atomic_load(&copy_services)&&!atomic_load(&copy_context));workflow_registry_bind(volume_registry);
/* Fail closed before Main Volume is captured, even with a valid preview. */
files=file_root;assert(!workflow_preview_prepare(service,FILE_SAMPLES)&&FIELD(volume_object,0x110,float)==0.f&&!browser_previews);
FIELD(master_parameter,4,float)=1.f;FIELD(master_parameter,0x60,unsigned)=1;
workflow_master_volume_bind(master_parameter,surface_controls+0x2ea8);
assert(workflow_preview_prepare(service,FILE_SAMPLES)&&volume_ready&&volume_percent==75);
for(unsigned n=0;n<2;++n){void*c=file_root+(n?0x11d0:0x418);FIELD(c,0x18,void*)=file_root;FIELD(c,0x20,int)=0;FIELD(c,0x24,int)=n?40:6;FIELD(c,0x28,int)=n?320:106;FIELD(c,0x2c,int)=20;}
put_string(browser+0x4a0,"/media/MPCMOD/MPC-Sample/Samples/User");storage_paint(file_root,(void*)1);assert(!strcmp(last_text,"SD:MPCMOD/MPC-Sample/Samples/User"));put_string(browser+0x4a0,test_path(""));
FIELD(file_root,0x418+0x28,int)=0;FIELD(file_root,0x11d0+0x28,int)=0;

FN(0xf1c620,void(*)(void*))(service+0x1b0);FN(0xf1c620,void(*)(void*))(service+0x230);FN(0xf1c620,void(*)(void*))(service+0x238);FN(0xf1c620,void(*)(void*))(service+0x310);FN(0xf1c620,void(*)(void*))(service+0x318);
/* RTTI and actual callbacks pin Samples=0/Projects=1 and distinguish the
 * sample load, project load and preview functions; old tests swapped these. */
assert(strstr((char*)FIELD((void*)base,0x6e0d468,uintptr_t),"onSampleSelected"));
assert(strstr((char*)FIELD((void*)base,0x6e0d478,uintptr_t),"onProjectSelected"));
files=file_root;atomic_store(&files_id,(uintptr_t)files);is_visible=files;
 is_visible=NULL;arrange_source_fixture=1;arrange_browser_context_tick();assert(arrange_browser_was_song&&!arrange_browser_seen);
 is_visible=files;arrange_source_fixture=0;arrange_browser_context_tick();assert(arrange_browser_target&&arrange_captures==1);
 workflow_tick();int loaded_before=sample_loads;assert(workflow_owns(2,0x6f));button_event(0x6f,1);button_event(0x6f,0);
 assert(arrange_imports==1&&strstr(arrange_import_path,"Kick")&&sample_loads==loaded_before&&!arrange_browser_data_pair);
 search_scope=0;start_search();workflow_tick();phone_sync(&query,"Kick",4);filter();workflow_tick();results=1;assert(match_count==1);choose_result();
 assert(arrange_imports==2&&sample_loads==loaded_before);close_search();
 unsigned previews_before=browser_previews;unsigned char preview_button[16]={0};preview_button[8]=0x0e;preview_button[9]=1;assert(!workflow_button(preview_button,workflow_ticket()));
 struct file_result preview_file_value={0};assert(current_selection(&preview_file_value));int preview_context=FILE_SAMPLES;FN(0x14fb1c0,void(*)(void*,const int*,const void*))(service,&preview_context,&preview_file_value);FN(0xf0a290,void(*)(uint64_t*))(&preview_file_value.file);
 assert(browser_previews>previews_before&&sample_loads==loaded_before);
 is_visible=NULL;arrange_browser_context_tick();assert(!arrange_browser_target);
 is_visible=files;arrange_source_fixture=0;arrange_browser_context_tick();assert(!arrange_browser_target);
 start_search();workflow_tick();phone_sync(&query,"Kick",4);filter();workflow_tick();results=1;choose_result();assert(sample_loads==loaded_before+1&&arrange_imports==2);
 puts("PASS Arrange Sample Select: direct screen transition capture, native primary DATA/search import at cursor without pad loading, paired release consumed, ordinary Preview retained and Sample destination restored");return 0;
}
