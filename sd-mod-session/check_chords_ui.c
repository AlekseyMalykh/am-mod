#define main old_fx_main
#include "check_fx_native.c"
#undef main
#include "src/chords.h"
#include "src/chords_ui.h"
#include "src/music_settings.h"
#define F(p,o,T) (*(T*)((char*)(p)+(o)))
static unsigned char things[0x700],instrument[0x1700];
static FILE*svg;
static unsigned ink,texts,rects,repaints,underlines;static int underline_x;
static unsigned poly_requests,history_undo,history_redo;
int phone_native_chords_history(void*event){unsigned c=F(event,8,unsigned char);assert(c==0x36||c==0x37);if(c==0x37)++history_undo;else ++history_redo;return 1;}
static uint64_t physical_ms=1000;
static float font_size;
static unsigned octave_labels;static char highlighted_label[16];
static unsigned synth_available,synth_keys,test_arp,header_names,highlighted_notes,header_count,note_label_count;
int chords_ui_test_arp_step(void);unsigned chords_ui_test_visual(void);uint64_t chords_ui_test_gate_ms(void);
int workflow_synth_chords_available(void){return synth_available&&synth_keys;}
void am_synth_keys_set(int enabled){synth_keys=enabled!=0;}
uint64_t am_synth_pad_info(unsigned pad,unsigned*out){assert(pad==0);if(out)*out=60;return 0;}
void am_synth_keys_get_cfg(unsigned*a,unsigned*b,unsigned*c,unsigned*d,unsigned*e,unsigned*f){if(a)*a=synth_keys;if(b)*b=0;if(c)*c=1;if(d)*d=0;if(e)*e=0;if(f)*f=0;}
void *note_native_context(void){return things;}
int note_native_request_poly(void){++poly_requests;return F(instrument,0x1690,int)==0?1:2;}
int note_native_pad_index(unsigned*p){*p=12;return 1;}
int note_native_current(char*out,size_t size){snprintf(out,size,"Chord test A13");return 1;}
void note_native_repaint_sample(void){++repaints;}
int music_lighting_levels_state(unsigned*enabled,unsigned*mode,unsigned*origin){*enabled=1;*mode=1;*origin=3;return 1;}
int music_ui_knob_fx_active(void){return 0;}
int music_ui_shift_active(void){return 0;}
/* Arpeggiator/playback seams: no sequence playback or held arp notes here. */
int step_native_playback_pitches(int*o,int m){(void)o;(void)m;return 0;}
int64_t step_native_clock_ticks(uint64_t*s,unsigned*r){if(s)*s=0;if(r)*r=0;return 0;}
int poly_record_arp_notes(int*n,int m,float*v){if(!test_arp)return 0;assert(m>=3);n[0]=0;n[1]=4;n[2]=test_arp==2?12:7;if(test_arp==3){assert(m>=4);n[3]=11;}if(v)*v=1;return test_arp==3?4:3;}
int poly_record_arp_emit(int p,int on,float v){(void)p;(void)on;(void)v;return test_arp!=0;}
void voice_guard_lock(void){}
int music_ui_repeat_rate(void){return -1;}
void music_ui_repeat_host_cancel(void){}
void note_native_button_requested(unsigned code,unsigned down){assert(code==0x0b&&!down);}
unsigned phone_native_button_light(unsigned c){(void)c;return 1;}
void voice_guard_unlock(void){}
int music_ui_chords_available(void){return 1;}
int workflow_blocks_sample_controls(void){return 0;}
int resample_ui_active(void){return 0;}
int resample_ui_shutdown_busy(void){return 0;}
static void redirect(uintptr_t offset,void*fn){
 uint32_t code[]={0x58000050,0xd61f0200};memcpy((void*)(base+offset),code,8);F((void*)base,offset+8,uintptr_t)=(uintptr_t)fn;
 __builtin___clear_cache((char*)base+offset,(char*)base+offset+16);
}
static void set_colour(void*g,uint32_t c){assert(g==(void*)0x1234);ink=c&0xffffff;}
static void rectangle(void*g,int x,int y,int w,int h){assert(g==(void*)0x1234&&x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=240);++rects;
 if(y==29&&h==3&&ink==0){++underlines;underline_x=x;}
 fprintf(svg,"<rect x='%d' y='%d' width='%d' height='%d' fill='#%06x'/>\n",x,y,w,h,ink);}
static void font_create(uint64_t*f,int family,float height){(void)family;*f=0;font_size=height;}
static void font_destroy(uint64_t*f){(void)f;}
static void font_set(void*g,const void*f){(void)g;(void)f;}
static void draw_text(void*g,const uint64_t*s,int x,int y,int w,int h,int align,int lines,float scale){
 (void)align;(void)lines;(void)scale;assert(g==(void*)0x1234&&x>=0&&y>=0&&x+w<=320&&y+h<=240);++texts;
 const char*label=(const char*)(uintptr_t)*s;
 if(x<158&&y>=35&&y<63){++header_count;if(!strcmp(label,"C"))header_names|=1;if(!strcmp(label,"Em"))header_names|=2;}
 if(x>=158&&y>=35&&y<80){if(y<63)++note_label_count;if(!strcmp(label,"C4"))octave_labels|=1;if(!strcmp(label,"C5"))octave_labels|=2;
  if(ink==0){++highlighted_notes;snprintf(highlighted_label,sizeof highlighted_label,"%s",label);}}
 fprintf(svg,"<text x='%g' y='%g' font-family='monospace' font-size='%g' text-anchor='middle' fill='#%06x'>%s</text>\n",x+w/2.,y+h*.78,font_size,ink,(const char*)(uintptr_t)*s);
}
static int button(unsigned code,unsigned down){unsigned char e[16]={0};e[8]=(unsigned char)code;e[9]=(unsigned char)down;physical_ms+=20;return chords_ui_button_at(e,physical_ms);}
static int mixer_pads;
int phone_native_mixer_chord_pads(void){return mixer_pads;}
int main(int argc,char**argv){
 assert(argc==3);load(argv[1]);F(things,0x668,void*)=instrument;
 redirect(0x102d5e0,set_colour);redirect(0x102e000,rectangle);redirect(0x1082810,font_create);
 redirect(0x1070d60,font_destroy);redirect(0x102dca0,font_set);redirect(0x10817b0,draw_text);
 struct music_sample settings={.root=0,.tonic=-1,.scale=-1};music_publish(&settings,0);
 chords_ui_init(base);chords_ui_tick(1);assert(chords_ui_button_owns(0x4b));
 assert(button(0x4b,1)&&button(0x4b,0)&&chords_active());
 assert(!button(0x52,1)&&chords_active()); /* Play remains native. */
 svg=fopen(argv[2],"w");assert(svg);fputs("<svg xmlns='http://www.w3.org/2000/svg' width='960' height='720' viewBox='0 0 320 240'>\n",svg);
 assert(chords_ui_paint(NULL,(void*)0x1234));fputs("</svg>\n",svg);fclose(svg);
 assert(texts>=12&&rects>=10&&repaints);
 assert(button(0x6f,1)&&button(0x6f,0));unsigned char e[16]={0};e[8]=0x64;e[9]=1;assert(chords_ui_control(e));
 struct chord_config c;chords_get(&c);assert(c.inversion==1);
 e[9]=64;assert(chords_ui_control(e));chords_get(&c);assert(c.inversion==1);
 chords_roots(1,0);
 assert(chords_ui_button_owns(0x0b)&&button(0x0b,1)&&button(0x0b,0)&&chords_active());
 assert(chords_ui_button_owns(0x09)&&button(0x09,1)&&button(0x09,0)&&chords_active());
 assert(button(0x0b,1)&&button(0x0b,0)); /* second press releases toolbar */
 assert(button(0x0c,1)&&!chords_active()&&button(0x0c,0)); /* Back never traps a held key. */
 chords_roots(0,-1);chords_ui_tick(1);
 assert(button(0x4b,1)&&button(0x4b,0));chords_ui_tick(0);assert(!chords_active());
 chords_ui_tick(1);assert(button(0x4b,1)&&button(0x4b,0));
 /* Note Repeat keeps Chords: held, the chord repeats whole at the native
  * repeat rate (1/16 until the native overlay was seen). */
 assert(chords_ui_button_owns(0x0b)&&button(0x0b,1)&&button(0x0b,0)&&chords_active());
 chords_get(&c);assert(c.repeat&&c.repeat_rate==3&&chords_arp_pattern(&c)==ARP_CHORD&&chords_arp_rate(&c)==3);
 /* B1-B3 change rate even with roots held, instead of Back/Reset/Latch. */
 chords_roots(1,0);int latch=c.latch,inversion=c.inversion;
 for(unsigned shifted=0;shifted<2;++shifted){
  static const int rates[2][3]={{1,3,5},{2,4,6}};
  if(shifted)assert(button(0x31,1));
  for(unsigned i=0;i<3;++i){unsigned code=0x0c+i;chords_ui_button_input(code,1);assert(chords_active());
   assert(button(code,1)&&button(code,0));
   chords_get(&c);assert(c.enabled&&c.repeat&&c.repeat_rate==rates[shifted][i]&&c.latch==latch&&c.inversion==inversion);
   svg=fopen("/dev/null","w");assert(svg);underlines=0;assert(chords_ui_paint(NULL,(void*)0x1234));fclose(svg);
   assert(underlines==1&&underline_x==(int)i*106+10);
  }
  if(shifted)assert(button(0x31,0));
 }
 assert(button(0x0b,0));chords_get(&c);assert(c.repeat&&chords_arp_pattern(&c)==ARP_CHORD);
 assert(button(0x0b,1)&&button(0x0b,0));chords_get(&c);assert(!c.repeat&&chords_arp_pattern(&c)==ARP_OFF);
 assert(button(0x0b,1));chords_get(&c);assert(c.repeat&&c.repeat_rate==6);assert(button(0x0b,0));
 e[8]=0x12;e[9]=43;assert(chords_ui_control(e));
 chords_get(&c);assert(c.repeat_rate==6&&chords_arp_rate(&c)==6&&c.arp>0); // K3 changes pattern, not the B-button division
 assert(chords_ui_reset_knob(2,0));chords_get(&c);assert(c.repeat_rate==6&&c.arp==ARP_OFF);
 assert(button(0x0b,1)&&button(0x0b,0)); /* close latched Repeat */
 assert(button(0x31,1));e[8]=0x11;e[9]=127;assert(chords_ui_control(e)&&music_performance(0,0));
 unsigned old_pattern=music_performance(0,1);chords_get(&c);assert(c.arp==(int)old_pattern);e[8]=0x12;e[9]=127;assert(chords_ui_control(e));chords_get(&c);assert(c.arp_gate==95&&music_performance(0,1)==old_pattern);
 assert(chords_ui_reset_knob(1,1)&&!music_performance(0,0));assert(chords_ui_reset_knob(2,1));chords_get(&c);assert(c.arp_gate==50&&music_performance(0,1)==old_pattern);
 assert(button(0x31,0));
 assert(button(0x0b,1));physical_ms+=500;assert(button(0x0b,0));chords_get(&c);assert(!c.repeat&&chords_active());
 chords_set(CHORD_OCTAVE,0);
 assert(button(0x36,1)&&button(0x36,0));chords_get(&c);assert(c.octave==1&&chords_active());
 assert(button(0x36,1)&&button(0x37,1));chords_get(&c);assert(!c.octave);
 assert(button(0x36,0)&&button(0x37,0));
 assert(button(0x37,1)&&button(0x36,1));chords_get(&c);assert(!c.octave);
 assert(button(0x36,0)&&button(0x37,0));
 assert(button(0x31,1));chords_ui_button_input(0x37,1);assert(button(0x37,1)&&button(0x37,0)&&history_undo==1&&chords_active());chords_ui_button_input(0x36,1);assert(button(0x36,1)&&button(0x36,0)&&history_redo==1&&chords_active());assert(button(0x31,0));
 chords_roots(0,-1);
 assert(button(0x0c,1)&&button(0x0c,0)&&!chords_active());
 F(instrument,0x1690,int)=1;chords_ui_tick(1);unsigned requests=poly_requests;
 assert(button(0x4b,1)&&button(0x4b,0)&&chords_active());
 chords_ui_tick(1);chords_get(&c);assert(!c.valid&&poly_requests==requests+1);
 F(instrument,0x1690,int)=0;chords_ui_tick(1);chords_get(&c);assert(c.valid&&poly_requests==requests+1);
 assert(button(0x0c,1)&&button(0x0c,0)&&!chords_active());
 chords_ui_tick(1);assert(chords_ui_enable(1));chords_roots(5,2);header_names=0;
 svg=fopen("/dev/null","w");assert(svg);assert(chords_ui_paint(NULL,(void*)0x1234));fclose(svg);assert(header_names==3);
 chords_roots(255,7);header_count=0;svg=fopen("/dev/null","w");assert(svg);assert(chords_ui_paint(NULL,(void*)0x1234));fclose(svg);assert(header_count==8);
 test_arp=1;chords_roots(1,0);chords_set(CHORD_ARP,ARP_UP);chords_set(CHORD_REPEAT,1);chords_set(CHORD_REPEAT_RATE,3);chords_set(CHORD_ARP_GATE,5);
 assert(chords_ui_test_arp_step()&&chords_ui_test_visual()==1&&chords_ui_test_gate_ms()<=7);
 chords_roots(5,2);test_arp=3;highlighted_notes=note_label_count=0;svg=fopen("build/chords/ui-live-preview.svg","w");assert(svg);fputs("<svg xmlns='http://www.w3.org/2000/svg' width='960' height='720' viewBox='0 0 320 240'>\n",svg);assert(chords_ui_paint(NULL,(void*)0x1234));fputs("</svg>\n",svg);fclose(svg);assert(highlighted_notes==1&&note_label_count==4);test_arp=1;chords_roots(1,0);
 chords_set(CHORD_ARP_GATE,95);assert(chords_ui_test_arp_step()&&chords_ui_test_visual()==(1u<<4)&&chords_ui_test_gate_ms()>=100);
 assert(chords_ui_test_arp_step()&&chords_ui_test_visual()==(1u<<7));
 test_arp=2;octave_labels=0;
 for(unsigned i=0;i<3;++i){assert(chords_ui_test_arp_step());svg=fopen("/dev/null","w");assert(svg);assert(chords_ui_paint(NULL,(void*)0x1234));fclose(svg);}
 assert(octave_labels==3&&!strcmp(highlighted_label,"C5"));
 test_arp=0;assert(!chords_ui_test_arp_step()&&!chords_ui_test_visual());chords_roots(0,-1);chords_close();chords_set(CHORD_ARP_GATE,50);
 puts("PASS actual Chords header: both held names, animated C/E/G highlight, stop clears visual, Gate 5/95 changes scheduler duration");
 synth_available=1;synth_keys=1;assert(chords_ui_enable(1)); /* No availability poll before entry. */
 assert(chords_active()&&chords_scope()==1);
 for(unsigned tick=0;tick<3;++tick){chords_ui_poll(0);assert(chords_active()&&chords_scope()==1);}
 unsigned before_texts=texts,before_rects=rects;svg=fopen("/dev/null","w");assert(svg);
 assert(chords_ui_paint(NULL,(void*)0x1234));fclose(svg);
 assert(texts>=before_texts+12&&rects>=before_rects+10&&synth_keys);
 mixer_pads=1;
 assert(!chords_ui_paint(NULL,NULL)&&!chords_ui_owns(0x10)&&!chords_ui_owns(0x64));
 assert(!chords_ui_button_owns(0x0e)&&!chords_ui_button_owns(0x6f)&&chords_ui_button_owns(0x4b));
 assert(!button(0x0c,1)&&!button(0x0c,0)&&chords_active());
 assert(button(0x0b,1)&&button(0x0b,0));
 assert(chords_ui_button_owns(0x0e)&&button(0x0e,1)&&button(0x0e,0));
 chords_get(&c);assert(c.repeat&&c.repeat_rate==5);
 svg=fopen("/dev/null","w");underlines=0;assert(chords_ui_repeat_paint((void*)0x1234));fclose(svg);assert(underlines==1);
 assert(button(0x0b,1)&&button(0x0b,0)&&!chords_ui_button_owns(0x0e));
 mixer_pads=0;
 assert(button(0x4b,1)&&button(0x4b,0)&&!chords_active());
 puts("PASS Synth Chords actual native painter after repeated availability polls, visible content and Chop close");
 puts("PASS production Chords UI paint bounds, controls, Back while held and asynchronous Auto Poly entry");return 0;
}
