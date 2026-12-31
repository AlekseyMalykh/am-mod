#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src/program_import.h"
static int shift,screen=1,opens,chooses,commits,closes,transport;
static unsigned chosen,source_choice,destination,scan;
static void*files=(void*)1;
static uintptr_t base=0x1000;
static _Atomic unsigned custom,epoch;
static _Atomic uintptr_t copy_context=0x1234;
static char notice[96];
static int clamp(int n,int low,int high){return n<low?low:n>high?high:n;}
static int am_midi_file_root(char*p,unsigned n){snprintf(p,n,"/card");return 1;}
static void browser_say(const char*s){snprintf(notice,sizeof notice,"%s",s);}
static void close_search(void){}
static void (*seq_audition_off)(const char*);
static int browser_tree_start(const char*p,int mode){assert(!strcmp(p,"/card")&&mode==3);scan=0;return 1;}
static void browser_tree_close(void){}
static unsigned library;
static int browser_tree_limited(void){return 0;}
static int browser_tree_error(void){return 0;}
static int browser_tree_next(char*p,unsigned n,unsigned budget){assert(budget==128);if(library){
 if(scan>=library)return -1;
 if(scan<2)snprintf(p,n,"/card/%c/Zulu.xpm",scan?'A':'B');
 else if(scan==2)snprintf(p,n,"/card/Mini.PGM");
 else snprintf(p,n,"/card/Bass%04u.xpj",scan);
 ++scan;return 1;
}if(scan++)return -1;snprintf(p,n,"/card/Kit.xpj");return 1;}
static int step_native_browser_bank(int value){if(value>=0)destination=(unsigned)value;return (int)destination;}
static void search_preview_stop(void){}
static void repaint(void*p){assert(p==files);}
static int visible(void*p){assert(p==files);return screen;}
static unsigned state(void){return (unsigned)transport;}
static unsigned (*step_native_transport_state)(void)=state;
static void program_paint(void*g);
#include "src/program_import_ui.inc"
static void program_paint(void*g){(void)g;}
void program_import_close(void){++closes;}
int program_import_open(uintptr_t b,const char*p,void*c,char error[96]){
 assert(b==base&&!strcmp(p,"/card/Kit.xpj")&&c==(void*)0x1234);++opens;error[0]=0;
 unsigned before=(unsigned)closes;program_button(0x0c,1);assert((unsigned)closes==before&&program_page==3);return 2;
}
unsigned program_import_program_count(void){return 2;}
const char*program_import_program_name(unsigned n){return n?"Second":"First";}
int program_import_choose_program(unsigned n,char error[96]){assert(program_page==3&&n<2);++chooses;chosen=n;error[0]=0;return 1;}
int program_import_source_bank(unsigned n){assert(n<=8);source_choice=n;return 1;}
unsigned program_import_source_banks(void){return 1u<<5;}
int program_import_plan(unsigned bank,unsigned*pads,unsigned*layers,char error[96]){(void)bank;*pads=16;*layers=16;error[0]=0;return 1;}
int program_import_commit(unsigned bank,char error[96]){assert(program_page==3&&bank==7&&source_choice==5);++commits;error[0]=0;return 1;}
int main(void){
 program_paint(NULL);program_open();assert(program_page==1&&program_scanning&&atomic_load(&custom));program_tick();program_tick();assert(!program_scanning&&program_count==1);
 transport=1;program_button(0x0e,1);assert(!opens&&strstr(program_error,"Stop playback"));transport=0;
 program_button(0x0e,1);assert(opens==1&&program_page==4&&!chooses&&!commits);
 program_control(0x64,1);assert(program_program_selected==1);program_button(0x0e,1);assert(chooses==1&&chosen==1&&program_page==2&&!commits);
 program_control(0x10,127);program_control(0x11,80);assert(destination==7&&program_source_bank==5);
 program_button(0x0e,1);assert(commits==1&&!program_page&&!program_paths&&!atomic_load(&custom)&&strstr(notice,"Undo"));
 program_open();program_tick();program_tick();program_button(0x0e,1);assert(program_page==4);
 program_button(0x0c,1);assert(program_page==1&&commits==1&&chooses==1);program_button(0x0c,1);assert(!program_paths&&!program_page);
 program_open();screen=0;program_tick();assert(!program_paths&&!program_page&&!atomic_load(&custom));
 screen=1;library=320;program_open();program_tick();
 assert(program_scanning&&program_count==8);
 program_control(0x11,127);
 assert(!strcmp(program_paths[program_selected],"/card/A/Zulu.xpm"));
 program_control(0x64,1);
 while(program_scanning)program_tick();
 assert(program_count==320&&!program_limited&&!strcmp(program_paths[program_selected],"/card/B/Zulu.xpm"));
 program_button(0x0d,1);assert(program_count==1&&!strcmp(program_leaf(program_paths[0]),"Mini.PGM"));
 program_button(0x0d,1);assert(program_count==2);
 program_button(0x0d,1);assert(program_count==317);
 shift=1;program_control(0x64,1);assert(program_selected==6);shift=0;
 program_close();library=PROGRAM_LIMIT+1;program_open();while(program_scanning)program_tick();
 assert(program_limited&&program_count==PROGRAM_LIMIT);program_close();
 puts("PASS program-bank UI: file -> detached catalog -> selected program -> source/destination bank review -> single commit; playback gate, reentrant close protection, cancel and context exit");
}
