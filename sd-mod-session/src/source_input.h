#ifndef AM_SOURCE_INPUT_H
#define AM_SOURCE_INPUT_H
/* Native Input Config source ids. Resampling must never feed its own output
 * back into the live mixer. USB's ADC pair is 2/3, analog is 0/1. */
static inline int source_input_external(int source){return source==0||source==1||(source>=5&&source<=7);}
static inline int source_input_monitor_allowed(int source,int synth_mic_muted){return source!=0||!synth_mic_muted;}
static inline const char*source_input_name(int source){return source==0?"Mic":source==1?"Rear":source>=5&&source<=7?"USB":"Resample";}
static inline unsigned source_input_choice(int source){return source==1?1:source>=5&&source<=7?2:0;}
static inline int source_input_id(unsigned choice){return choice==1?1:choice==2?5:0;}
/* UI source menu adds Synth after the three physical choices. Its value is
 * never passed to native Input Config as a physical source id. */
static inline unsigned source_input_menu_choice(int source,unsigned synth){return synth?3:source_input_choice(source);}
static inline const char*source_input_menu_name(unsigned choice){return choice==3?"Synth":source_input_name(source_input_id(choice));}
static inline void source_input_pair(int source,float*const*pcm,unsigned channels,const float**l,const float**r){
 unsigned first=source>=5&&source<=7?2:0;*l=*r=0;
 if(!pcm||!source_input_external(source)||channels<=first)return;
 *l=pcm[first];if(channels>first+1)*r=pcm[first+1];
}
#endif
