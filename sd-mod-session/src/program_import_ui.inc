/* Included by workflow_ui.c. All state belongs to the native UI owner. */
static unsigned program_page,program_scanning,program_count,program_selected,program_bank,program_source_bank=8;
static unsigned program_program_selected;
#include <strings.h>
#define PROGRAM_LIMIT 4096u
static char **program_paths;
static unsigned program_total,program_filter,program_limited,program_moved;
static const char *const program_types[]={"All","PGM","XPM","XPJ"};
static const char *program_leaf(const char *path){
 const char *slash=strrchr(path,'/');
 return slash?slash+1:path;
}
static unsigned program_initial(const char *path){
 unsigned c=(unsigned char)*program_leaf(path);
 if(c>='a'&&c<='z')c-=32;
 return c>='A'&&c<='Z'?c-'A'+1:0;
}
static void program_insert(char *path){
 const char *name=program_leaf(path),*ext=strrchr(name,'.');
 if(program_filter&&(!ext||strcasecmp(ext+1,program_types[program_filter])))return;
 unsigned lo=0,hi=program_count;
 while(lo<hi){
  unsigned mid=(lo+hi)/2;
  int cmp=strcasecmp(name,program_leaf(program_paths[mid]));
  if(cmp<0||(!cmp&&strcmp(path,program_paths[mid])<0))hi=mid;
  else lo=mid+1;
 }
 memmove(program_paths+lo+1,program_paths+lo,(program_count-lo)*sizeof *program_paths);
 program_paths[lo]=path;
 if(program_moved&&program_count&&lo<=program_selected)++program_selected;
 ++program_count;
}
static void program_refilter(void){
 program_filter=(program_filter+1)%4;
 program_count=program_selected=program_moved=0;
 for(unsigned i=0;i<program_total;++i)program_insert(program_paths[PROGRAM_LIMIT+i]);
}
static char program_error[96];
static void program_paint(void*g);
static void program_close(void){
 if(program_page==3)return; /* Native reader pumps UI under its progress modal. */
 if(program_scanning)browser_tree_close();
 program_import_close();
 for(unsigned i=0;i<program_total;++i)free(program_paths[PROGRAM_LIMIT+i]);
 free(program_paths);program_paths=NULL;
 program_page=program_scanning=0;atomic_store(&custom,0);atomic_fetch_add(&epoch,1);
}
static void program_open(void){
 char root[1024];if(!am_midi_file_root(root,sizeof root)){browser_say("SD card unavailable");return;}
 close_search();if(seq_audition_off)seq_audition_off("program import");
 program_paths=calloc(2*PROGRAM_LIMIT,sizeof(*program_paths));
 if(!program_paths||!browser_tree_start(root,3)){free(program_paths);program_paths=NULL;browser_say("Could not open programs");return;}
 program_total=program_limited=program_filter=program_moved=program_count=program_selected=0;program_source_bank=8;int bank=step_native_browser_bank(-1);program_bank=bank>=0&&bank<8?(unsigned)bank:0;
 program_error[0]=0;program_page=program_scanning=1;atomic_store(&custom,1);atomic_fetch_add(&epoch,1);search_preview_stop();repaint(files);
}
static void program_tick(void){
 if(!program_page||program_page==3)return;
 if(!visible(files)){program_close();return;}
 if(!program_scanning||program_page!=1)return;
 /* Yield immediately on a tree time slice, even in a sparse library. */
 for(unsigned batch=0;batch<8;++batch){
  char path[1024];int r=browser_tree_next(path,sizeof path,128);
  if(!r)break;
  if(r<0||program_total==PROGRAM_LIMIT){
   program_limited=r>0||browser_tree_limited()||browser_tree_error();
   program_scanning=0;browser_tree_close();break;
  }
  size_t size=strlen(path)+1;
  char *copy=malloc(size);
  if(!copy){program_limited=1;program_scanning=0;browser_tree_close();break;}
  memcpy(copy,path,size);program_paths[PROGRAM_LIMIT+program_total++]=copy;
  program_insert(copy);
 }
 repaint(files);
}
static int program_button(unsigned code,unsigned down){
 if(!down||program_page==3)return 1;
 if(code==0x0c){if(program_page==2||program_page==4){program_import_close();program_page=1;program_error[0]=0;}else program_close();}
 else if(code==0x0d&&program_page==1){program_refilter();program_error[0]=0;}
 else if(code==0x23){program_bank=(program_bank+(shift?7:1))%8;step_native_browser_bank((int)program_bank);program_error[0]=0;}
 else if(code==0x36||code==0x37){if(program_page==1){program_moved=1;program_error[0]=0;program_selected=(unsigned)clamp((int)program_selected+(code==0x37?-1:1),0,program_count?(int)program_count-1:0);}
  else if(program_page==4)program_program_selected=(unsigned)clamp((int)program_program_selected+(code==0x37?-1:1),0,(int)program_import_program_count()-1);}
 else if(code==0x0e||code==0x6f){
  if(step_native_transport_state&&(step_native_transport_state()&5u)){snprintf(program_error,sizeof program_error,"Stop playback before importing a program");return 1;}
  if(program_page==1&&program_count){
   program_moved=1;program_page=3;repaint(files);
   int prepared=program_import_open(base,program_paths[program_selected],(void*)atomic_load(&copy_context),program_error);
   program_source_bank=8;
   program_program_selected=0;program_page=prepared==2?4u:prepared?2u:1u;
  }else if(program_page==4){
   program_page=3;int prepared=program_import_choose_program(program_program_selected,program_error);program_page=prepared?2u:1u;
  }else if(program_page==2){
   program_page=3;int applied=program_import_commit(program_bank,program_error);program_page=2;
   if(applied){program_close();browser_say("Program imported; Undo / Redo available");}
  }
 }
 repaint(files);return 1;
}
static int program_control(unsigned cc,unsigned v){
 if(cc==0x64&&v==64)return 1;
 if(cc==0x10){program_bank=v*8/128;step_native_browser_bank((int)program_bank);program_error[0]=0;}
 if(cc==0x11&&program_page==2){unsigned next=v*9/128;if(program_import_source_bank(next)){program_source_bank=next;program_error[0]=0;}}
 if(program_page==1&&program_count&&(cc==0x11||cc==0x64)){
  program_moved=1;program_error[0]=0;
  if(cc==0x11){
   unsigned letter=v*27/128;
   program_selected=0;
   if(letter)while(program_selected+1<program_count){
    unsigned key=program_initial(program_paths[program_selected]);
    if(key>=letter)break;
    ++program_selected;
   }
  }else program_selected=(unsigned)clamp((int)program_selected+(shift?6:1)*(v>64?(int)v-128:(int)v),0,(int)program_count-1);
 }
 if(cc==0x64&&program_page==4)program_program_selected=(unsigned)clamp((int)program_program_selected+(v>64?(int)v-128:(int)v),0,(int)program_import_program_count()-1);
 repaint(files);return 1;
}
