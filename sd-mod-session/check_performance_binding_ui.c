#define _POSIX_C_SOURCE 200809L
#include <math.h>
#define MPC_CHORDS 1
#include "src/music_settings.h"
#include "src/arrange_pad_capture.h"
#define am_synth_ui_binding_probe baseline_binding_probe
#include "check_synth_binding_ui.c"
#undef am_synth_ui_binding_probe
static void release_performance(unsigned key){assert(workflow_pads_record_queue(key,99,0,0));synth_repeat_callback(NULL);}
static int physical_voice(unsigned key,unsigned pad,unsigned velocity,int down){
 return am_arrange_pad_voice(am_arrange_pad_tone(17,key==0?0:7),key,pad,velocity,down,workflow_pads_record_queue,workflow_pads_record_tuned_queue,workflow_pads_record_chopped_queue);
}
static unsigned layout_words[16];
static int layout_voice(unsigned key,unsigned pad,unsigned velocity,int down){
 return am_arrange_pad_voice(layout_words[key],key,pad,velocity,down,workflow_pads_record_queue,workflow_pads_record_tuned_queue,workflow_pads_record_chopped_queue);
}
void am_synth_ui_binding_probe(void){
 baseline_binding_probe();am_synth_archive_reset();workflow_synth_record_disarm();
 repeat_clock_test=scheduled_last=0;repeat_held_test=0;arrange_monitor=1;selected_bank=0;allow_input=1;
 char name[128];int map[128];assert(workflow_pads_record_prepare(name,sizeof name,map));
 music_set_performance(0,0,1);music_set_performance(0,1,ARP_UP);
 unsigned before=pads_ons;assert(workflow_pads_record_tuned_queue(0,17,91,67,1)&&workflow_pads_record_tuned_queue(1,17,82,60,1));workflow_synth_record_tick();assert(pads_ons==before+2&&__builtin_popcount(pads_record_keys)==2&&performance_keys.physical==3);
 repeat_clock_test=240;repeat_held_test=1;synth_repeat_callback(NULL);assert(pads_tune==0&&__builtin_popcount(pads_record_keys)==1);
 repeat_clock_test=360;synth_repeat_callback(NULL);assert(!pads_record_keys);
 repeat_clock_test=480;synth_repeat_callback(NULL);assert(pads_tune==7&&__builtin_popcount(pads_record_keys)==1);
 release_performance(0);repeat_clock_test=720;repeat_held_test=0;synth_repeat_callback(NULL);assert(pads_tune==0&&__builtin_popcount(pads_record_keys)==1);release_performance(1);assert(!pads_record_keys);
 music_set_performance(0,0,0);music_set_performance(0,2,1);struct music_sample sample={.root=0,.mode=MUSIC_DEGREES,.tonic=0,.scale=0};music_publish(&sample,0);
 chords_open();chords_close();music_set_performance(0,2,1);repeat_clock_test=scheduled_last=960;before=pads_ons;
 assert(workflow_pads_record_tuned_queue(1,17,91,62,1));synth_repeat_callback(NULL);assert(pads_ons==before+3&&__builtin_popcount(pads_record_keys)==3);
 unsigned pitches=0;for(unsigned i=0;i<16;++i)if(performance_keys.voice[i].refs){int p=performance_keys.voice[i].note.pitch;assert(p==62||p==65||p==69);++pitches;}assert(pitches==3);
 repeat_clock_test=1200;release_performance(1);assert(!pads_record_keys);
 music_set_performance(0,2,0);music_set_performance(1,2,1);am_synth_record_mode_set(AM_SYNTH_RECORD_MIDI);am_synth_keys_cfg(3,0,0,3,24,NULL);
 repeat_clock_test=scheduled_last=1440;unsigned synth_before=input_ons;assert(workflow_synth_pad_queue(2,62,88,1));synth_repeat_callback(NULL);assert(input_ons==synth_before&&__builtin_popcount(synth_arrange_keys)==3);
 pitches=0;for(unsigned i=0;i<16;++i)if(performance_keys.voice[i].refs){int p=performance_keys.voice[i].note.pitch;assert(p==62||p==65||p==69);++pitches;}assert(pitches==3);
 repeat_clock_test=1680;assert(workflow_synth_pad_queue(2,0,0,0));synth_repeat_callback(NULL);assert(!synth_record_keys);
 am_synth_record_mode_set(AM_SYNTH_RECORD_AUDIO);workflow_synth_record_tick();music_set_performance(1,2,0);music_set_performance(1,0,1);music_set_performance(1,1,ARP_DOWN);
 before=pads_ons;assert(workflow_synth_audio_pad_queue(0,60,100,1)&&workflow_synth_audio_pad_queue(1,67,100,1));synth_repeat_callback(NULL);assert(__builtin_popcount(performance_audio_keys)==2&&pads_ons==before&&performance_keys.physical==3);
 float l[128]={0},r[128]={0};am_synth_render_add(l,r,128);float energy=0;for(unsigned i=0;i<128;++i)energy+=fabsf(l[i])+fabsf(r[i]);assert(energy>0);
 repeat_held_test=1;repeat_clock_test=1920;synth_repeat_callback(NULL);assert(__builtin_popcount(performance_audio_keys)==1&&pads_ons==before);
 assert(workflow_synth_audio_pad_queue(0,0,0,0)&&workflow_synth_audio_pad_queue(1,0,0,0));synth_repeat_callback(NULL);assert(!performance_audio_keys);
 music_set_performance(1,0,0);music_set_performance(1,2,0);repeat_held_test=0;arrange_monitor=0;workflow_synth_record_stop();
 /* Enabling Arp while the original keys are held migrates their owners. */
 assert(workflow_pads_record_prepare(name,sizeof name,map));repeat_clock_test=scheduled_last=2160;
 assert(workflow_pads_record_tuned_queue(0,17,93,60,1)&&workflow_pads_record_tuned_queue(1,17,81,67,1));synth_repeat_callback(NULL);assert(!performance_keys.physical&&pads_record_keys==3);
 music_set_performance(0,0,1);repeat_held_test=0;repeat_clock_test=2400;synth_repeat_callback(NULL);assert(performance_keys.physical==3&&__builtin_popcount(pads_record_keys)==2);
 repeat_held_test=1;repeat_clock_test=2640;synth_repeat_callback(NULL);assert(__builtin_popcount(pads_record_keys)==1);
 release_performance(0);release_performance(1);assert(!pads_record_keys);music_set_performance(0,0,0);repeat_held_test=0;
 /* NR is already held when physical 16 Levels keys arrive. The UI surface
  * remains enabled under the popup; release ownership survives its closure. */
 struct am_arrange_pad_capture capture={0};music_set_performance(0,0,1);music_set_performance(0,1,ARP_UP);
 repeat_held_test=1;repeat_clock_test=scheduled_last=2880;
 assert(am_arrange_pad_capture(&capture,0,0,1,0,1,93,physical_voice));
 assert(am_arrange_pad_capture(&capture,1,0,1,0,1,81,physical_voice));synth_repeat_callback(NULL);
 assert(performance_keys.physical==3&&__builtin_popcount(pads_record_keys)==1&&pads_tune==0);
 repeat_clock_test=3120;synth_repeat_callback(NULL);assert(__builtin_popcount(pads_record_keys)==1&&pads_tune==7);
 repeat_held_test=0;synth_repeat_callback(NULL);assert(__builtin_popcount(pads_record_keys)==2&&music_performance(0,0));
 assert(am_arrange_pad_capture(&capture,0,7,0,1,0,0,physical_voice));
 assert(am_arrange_pad_capture(&capture,1,7,0,1,0,0,physical_voice));synth_repeat_callback(NULL);
 assert(!capture.owned&&!performance_keys.physical&&!pads_record_keys);music_set_performance(0,0,0);
 /* Arp is selected but gated exclusively by NR. Check all six toolbar rates. */
 static const unsigned rates[]={960,480,320,240,160,120};
 for(unsigned division=0;division<6;++division){
  int64_t origin=3840+(int64_t)division*15360;repeat_ticks_test=rates[division];repeat_held_test=0;repeat_clock_test=scheduled_last=origin;
  music_set_performance(0,0,1);music_set_performance(0,1,ARP_UP);
  assert(am_arrange_pad_capture(&capture,0,0,1,0,1,93,physical_voice));
  assert(am_arrange_pad_capture(&capture,1,0,1,0,1,81,physical_voice));synth_repeat_callback(NULL);
  assert(performance_keys.physical==3&&__builtin_popcount(pads_record_keys)==2&&!performance_keys.gate);
  unsigned direct=pads_ons;repeat_clock_test=origin+rates[division]*2;synth_repeat_callback(NULL);assert(pads_ons==direct&&__builtin_popcount(pads_record_keys)==2);
  repeat_held_test=1;synth_repeat_callback(NULL);assert(__builtin_popcount(pads_record_keys)==1&&pads_tune==0&&performance_keys.rate==rates[division]);
  repeat_clock_test+=rates[division]/2;synth_repeat_callback(NULL);assert(!pads_record_keys);
  repeat_clock_test=origin+rates[division]*3-1;synth_repeat_callback(NULL);assert(!pads_record_keys);
  ++repeat_clock_test;synth_repeat_callback(NULL);assert(__builtin_popcount(pads_record_keys)==1&&pads_tune==7);
  assert(am_arrange_pad_capture(&capture,0,0,0,1,0,0,physical_voice));synth_repeat_callback(NULL);
  repeat_clock_test+=rates[division];synth_repeat_callback(NULL);assert(performance_keys.physical==2&&__builtin_popcount(pads_record_keys)==1&&pads_tune==7);
  repeat_ticks_test=rates[(division+1)%6];++repeat_clock_test;synth_repeat_callback(NULL);assert(performance_keys.rate==repeat_ticks_test&&pads_tune==7);
  repeat_held_test=0;++repeat_clock_test;synth_repeat_callback(NULL);assert(!performance_keys.gate&&__builtin_popcount(pads_record_keys)==1&&music_performance(0,0));
  assert(am_arrange_pad_capture(&capture,1,7,0,1,0,0,physical_voice));synth_repeat_callback(NULL);assert(!capture.owned&&!pads_record_keys&&!performance_keys.physical);
  music_set_performance(0,0,0);
 }
 repeat_ticks_test=240;
 /* Synth MIDI: direct held notes until NR, then Up over the current held set. */
 am_synth_record_mode_set(AM_SYNTH_RECORD_MIDI);workflow_synth_record_tick();arrange_monitor=1;music_set_performance(1,0,1);music_set_performance(1,1,ARP_UP);
 repeat_clock_test=scheduled_last=100800;
 assert(workflow_synth_pad_queue(0,60,90,1)&&workflow_synth_pad_queue(1,67,80,1));synth_repeat_callback(NULL);
 assert(performance_keys.physical==3&&__builtin_popcount(synth_arrange_keys)==2&&!performance_keys.gate);
 repeat_held_test=1;repeat_clock_test+=240;synth_repeat_callback(NULL);assert(__builtin_popcount(synth_arrange_keys)==1);
 assert(workflow_synth_pad_queue(0,0,0,0));synth_repeat_callback(NULL);
 for(unsigned k=1;k<=4;++k){repeat_clock_test+=240;synth_repeat_callback(NULL);assert(performance_keys.physical==2&&__builtin_popcount(synth_arrange_keys)==1);for(unsigned i=0;i<16;++i)if(performance_keys.voice[i].sounding)assert(performance_keys.voice[i].note.pitch==67);}
 repeat_held_test=0;synth_repeat_callback(NULL);assert(!performance_keys.gate&&__builtin_popcount(synth_arrange_keys)==1&&music_performance(1,0));
 assert(workflow_synth_pad_queue(1,0,0,0));synth_repeat_callback(NULL);assert(!synth_record_keys&&!performance_keys.physical);
 music_set_performance(1,0,0);arrange_monitor=0;workflow_synth_record_stop();
 for(unsigned layout=MUSIC_SCALE;layout<=MUSIC_DEGREES;++layout){
  struct music_sample cfg={.root=0,.mode=layout,.tonic=0,.scale=1};music_publish(&cfg,0);
  int pitch[16];for(unsigned key=0;key<16;++key){pitch[key]=(int)key-3;music_layout_pad_pitch(music_published(),key,3,pitch+key);layout_words[key]=am_arrange_pad_tone(17,pitch[key]);}
  assert(pitch[3]!=pitch[7]);int low=pitch[3]<pitch[7]?pitch[3]:pitch[7],high=pitch[3]>pitch[7]?pitch[3]:pitch[7];
  arrange_monitor=1;allow_input=1;assert(workflow_pads_record_prepare(name,sizeof name,map));music_set_performance(0,2,0);music_set_performance(0,0,1);music_set_performance(0,1,ARP_UP);
  struct am_arrange_pad_capture keys={0};repeat_clock_test=scheduled_last=120000+(int64_t)layout*2400;repeat_held_test=0;
  assert(am_arrange_pad_capture(&keys,3,0,1,0,1,91,layout_voice)&&am_arrange_pad_capture(&keys,7,0,1,0,1,82,layout_voice));synth_repeat_callback(NULL);assert(__builtin_popcount(pads_record_keys)==2);
  repeat_held_test=1;repeat_clock_test+=240;synth_repeat_callback(NULL);assert(__builtin_popcount(pads_record_keys)==1&&pads_tune==low);
  repeat_clock_test+=240;synth_repeat_callback(NULL);assert(__builtin_popcount(pads_record_keys)==1&&pads_tune==high);
  repeat_held_test=0;synth_repeat_callback(NULL);assert(__builtin_popcount(pads_record_keys)==2);
  assert(am_arrange_pad_capture(&keys,3,7,0,1,0,0,layout_voice)&&am_arrange_pad_capture(&keys,7,7,0,1,0,0,layout_voice));synth_repeat_callback(NULL);assert(!pads_record_keys&&!performance_keys.physical&&!keys.owned);
  music_set_performance(0,0,0);arrange_monitor=0;
 }
 puts("PASS Scale and Degrees: real layout pitches enter physical capture/worker, two held Sample notes alternate only with NR, restore on NR-Up and release after bank change");
 puts("PASS NR-gated Arp: direct Sample/Synth notes without NR; current held set only while NR held; all six rates and live rate changes; NR release restores held tones with Arp still selected");
 puts("PASS physical 16 Levels: NR held before keys, Up advances, NR release restores held tones, key-ups survive surface/bank change");
 puts("PASS enabling Arp adopts already held notes, balanced native release and generated gate, no duplicate sample voices");
 puts("PASS production performance input: selected Sample plays Dm, queued Arp Up notes/velocity/releases and NR gate; Synth diatonic Dm in MIDI, audio Arp Down produces real PCM with zero sample-pad triggers; generated edges reach Arrange recording callback");
}
