#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#define MPC_SONG_UI 1
#define FIELD(p,o,T) (*(T*)((char*)(p)+(o)))
static _Atomic unsigned char native_buttons_down[112];static unsigned codes[8],edges[8],count,arrange,ui=1;
static int on_ui(void){return (int)ui;}
static int song_ui_performance_history(int direction){assert(direction==-1||direction==1);return (int)arrange;}
static void forward_buttons(void*event){unsigned c=FIELD(event,8,unsigned char),d=FIELD(event,9,unsigned char);assert(count<8);codes[count]=c;edges[count++]=d;atomic_store(&native_buttons_down[c],(unsigned char)d);}
#include "src/chords_history.inc"
int main(void){unsigned char e[16]={0};e[8]=0x37;e[9]=1;assert(phone_native_chords_history(e)&&count==4&&codes[0]==0x31&&edges[0]&&codes[1]==0x37&&edges[1]&&!edges[2]&&codes[3]==0x31&&!edges[3]&&!native_buttons_down[0x31]);count=0;native_buttons_down[0x31]=1;assert(phone_native_chords_history(e)&&count==2&&native_buttons_down[0x31]);count=0;arrange=1;assert(phone_native_chords_history(e)&&!count);ui=0;assert(!phone_native_chords_history(e));puts("PASS Chords history: paired native Shift/Undo gesture, original Shift retained, Arrange history isolated, UI owner only");}
