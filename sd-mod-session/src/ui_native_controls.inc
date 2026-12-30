/* Compact K strip for native screens with a separate status line. */
#include "ui_controls.h"
static void native_k_cell(void*g,unsigned k,const char*name,const char*value){
    AM_UI_COMPACT_K(g,k,name,value,0);
}
