#include "src/phone_input.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static void tap(struct phone_input*s,unsigned pad,unsigned time){assert(phone_pad(s,pad,1,time)&&phone_pad(s,pad,0,time+1));}
static void expect(struct phone_input*s,const char*text){char out[600];phone_utf8(s,out,sizeof(out));assert(!strcmp(text,out));}
int main(void){
 struct phone_input s;char view[600];phone_init(&s,128);phone_enable(&s,1);
 tap(&s,14,10);tap(&s,14,100);expect(&s,"b");phone_view(&s,20,view,sizeof(view));assert(!strcmp(view,"b|"));
 phone_move(&s,-1);assert(s.cursor==0&&!s.pending);tap(&s,16,200);expect(&s,"b");
 s.shift=1;tap(&s,16,210);expect(&s,"");s.shift=0;
 assert(phone_sync(&s,"abcd",2));tap(&s,14,300);expect(&s,"abacd");tap(&s,14,310);expect(&s,"abbcd");
 phone_move(&s,-1);assert(s.cursor==2);tap(&s,16,320);expect(&s,"abcd");assert(s.cursor==1);
 s.shift=1;tap(&s,16,330);expect(&s,"acd");assert(s.cursor==1);
 phone_move(&s,1000);tap(&s,16,340);expect(&s,"acd");s.shift=0;tap(&s,16,350);expect(&s,"ac");
 assert(phone_sync(&s,"a\xc3\xa9\xd0\x96z",2));phone_view(&s,20,view,sizeof(view));assert(!strcmp(view,"a\xc3\xa9|\xd0\x96z"));
 tap(&s,16,400);expect(&s,"a\xd0\x96z");s.shift=1;tap(&s,16,410);expect(&s,"az");
 assert(phone_sync(&s,"ABCDEFGHIJK",5));phone_view(&s,5,view,sizeof(view));assert(!strcmp(view,"DE|FG"));
 phone_move(&s,100);phone_view(&s,5,view,sizeof(view));assert(!strcmp(view,"HIJK|"));
 phone_move(&s,-100);phone_view(&s,5,view,sizeof(view));assert(!strcmp(view,"|ABCD"));
 phone_view(&s,1,view,sizeof(view));assert(!strcmp(view,"|"));expect(&s,"ABCDEFGHIJK");
 phone_init(&s,2);phone_enable(&s,1);tap(&s,14,500);tap(&s,15,510);expect(&s,"ad");tap(&s,15,520);expect(&s,"ae");
 phone_move(&s,-1);tap(&s,13,600);expect(&s,"ae");assert(s.length==2);phone_move(&s,-1000);assert(s.cursor==0);
     {   /* Lost release: a later down on a held pad is a new tap; a duplicate down is not. */
        struct phone_input s;phone_init(&s,32);phone_enable(&s,1);phone_sync(&s,"abc",3);
        assert(phone_pad(&s,1,1,1000)&&s.cursor==2);
        assert(phone_pad(&s,1,1,1050)&&s.cursor==2);   /* duplicate within 120 ms */
        assert(phone_pad(&s,1,1,1400)&&s.cursor==1);   /* release was lost */
        assert(phone_pad(&s,1,0,1500)&&!(s.held&1u));
        assert(phone_pad(&s,3,1,1600)&&s.cursor==2);
    }
{struct phone_input c;phone_init(&c,32);phone_enable(&c,1);
 tap(&c,12,1000);assert(c.uppercase);tap(&c,14,1010);expect(&c,"A");
 c.shift=1;tap(&c,14,1100);expect(&c,"Aa");c.shift=0;tap(&c,14,1200);expect(&c,"AaA");
 tap(&c,12,1300);assert(!c.uppercase);tap(&c,14,1310);expect(&c,"AaAa");
 c.shift=1;tap(&c,14,1400);expect(&c,"AaAaA");c.shift=0;tap(&c,14,1500);expect(&c,"AaAaAa");
 phone_commit(&c);phone_turn_character(&c,1);assert(!c.uppercase);
 tap(&c,4,1600);tap(&c,14,1700);assert(c.numeric&&!c.uppercase);
 phone_enable(&c,0);phone_enable(&c,1);assert(!c.uppercase);
 puts("PASS text case: Pad12 latches Caps Lock, physical Shift inverts only while held, multitap case boundary, DATA does not latch Caps");}
puts("PASS pad input insertion and multi-tap, encoder cursor without text change, display-only caret, Backspace/Delete at beginning/end/middle, Unicode boundaries and capacity");return 0;
}
