#include "src/music_settings.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t light(struct music_sample*s,unsigned pad,int reference){int replace=0;music_publish(s,0);uint64_t v=music_pad_light(music_published(),pad,reference,&replace);assert(replace);return (uint32_t)v;}
int main(void){
 for(int scale=0;scale<8;++scale){
  struct music_sample cfg;music_get_sample("Octave test",&cfg);
  cfg.mode=MUSIC_DEGREES;cfg.root=0;cfg.tonic=0;cfg.scale=scale;
  for(int dir=-1;dir<=1;dir+=2){
   cfg.transpose=0;uint64_t initial=music_light_snapshot(&cfg,0);
   cfg.transpose=music_octave_step(0,dir,1,scale);
   uint64_t shifted=music_light_snapshot(&cfg,0);
   for(unsigned pad=0;pad<16;++pad){
    int a,b;assert(music_layout_pad_pitch(initial,pad,6,&a));
    assert(music_layout_pad_pitch(shifted,pad,6,&b)&&b-a==dir*12);
   }
   assert(music_octave_step(cfg.transpose,0,1,scale)==0);
   assert(music_octave_step(24*dir,dir,0,scale)==24*dir);
  }
 }
 puts("PASS octave delta on 16 pads in all 8 scales, reset and range boundaries");
 /* Explicit compatibility mode; default-follow behaviour is tested in check_layout_colours. */
 assert(music_set_layout_colour(8,1));
 music_reset();struct music_sample s;music_get_sample("Bass",&s);assert(s.root==-1&&s.original_colour==4);
 assert(MUSIC_SCALE==3&&MUSIC_DEGREES==4&&music_mode_ui_index(MUSIC_MONO)==0&&music_mode_ui_index(MUSIC_PIANO)==1&&music_mode_ui_index(MUSIC_SCALE)==2);
 /* r25f: Tonic is no longer offered and shows/lights as Scale. r27q: ID 4 is the Degrees layout. */
 assert(MUSIC_LAYOUT_CHOICES==4&&music_mode_ui_index(MUSIC_TONIC)==2&&music_mode_ui_index(MUSIC_DEGREES)==3&&music_mode_from_ui_index(3)==MUSIC_DEGREES&&music_mode_from_ui_index(9)==MUSIC_DEGREES&&music_mode_from_ui_index(2)==MUSIC_SCALE&&music_mode_from_ui_index(1)==MUSIC_PIANO&&music_mode_from_ui_index(0)==MUSIC_MONO);
 /* Main degrees I, IV and V by scale ordinal; outside the scale is -1. */
 {static const unsigned masks[8]={0xab5,0x5ad,0x6ad,0x5ab,0xad5,0x6b5,0x56b,0xfff};
  static const int fourth[8]={5,5,5,5,6,5,5,5},fifth[8]={7,7,7,7,7,7,6,7};
  for(unsigned k=0;k<8;++k)for(int d=0;d<12;++d){int r=music_degree_role(masks[k],d);
   if(!(masks[k]&(1u<<d)))assert(r==-1);else if(!d)assert(r==0);else assert(r==(d==fourth[k]?1:d==fifth[k]?3:2));}
  assert(music_degree_role(0xab5,-1)==-1&&music_degree_role(0xab5,12)==-1);}
 assert(music_set_sample("Bass",MUSIC_ROOT,0)&&music_get_sample("Bass",&s));
 assert(s.root==0&&s.mode==MUSIC_SCALE);
 assert(music_set_sample("Bass",MUSIC_MODE,MUSIC_DEGREES));music_get_sample("Bass",&s);
 for(int t=-24;t<=24;++t){s.transpose=t;music_publish(&s,0);assert(music_transposition()==t);}
 s.transpose=0;assert(light(&s,0,0)==music_light_colour_rgb(4));
 {struct music_sample scale=s;scale.mode=MUSIC_SCALE;struct music_sample tonic=s;tonic.mode=MUSIC_TONIC;
  assert(music_light_snapshot(&s,0)!=music_light_snapshot(&scale,0)&&music_light_snapshot(&tonic,0)==music_light_snapshot(&scale,0));
  /* C Major, reference C on pad 0: Scale keeps every pad lit. */
  assert(light(&scale,1,0)==music_light_colour_rgb(10)&&light(&scale,2,0)==music_light_colour_rgb(1)&&light(&scale,12,0)==music_light_colour_rgb(MUSIC_DEFAULT_TONIC_COLOUR)&&music_light_colour_rgb(MUSIC_DEFAULT_TONIC_COLOUR)==music_light_colour_rgb(5));}
 /* Degrees pad layout: consecutive pads are consecutive key notes. C Major, original C on pad 0. */
 {static const int major[16]={0,2,4,5,7,9,11,12,14,16,17,19,21,23,24,26};
  music_publish(&s,0);uint64_t v=music_published();
  for(unsigned pad=0;pad<16;++pad){int pitch=99;assert(music_layout_pad_pitch(v,pad,0,&pitch)&&pitch==major[pad]);}
  int pitch=0;assert(music_layout_pad_pitch(v,0,4,&pitch)&&pitch==-7); /* four degrees below C: F */
  assert(music_layout_semitones(v,-1)==-1&&music_layout_semitones(v,-7)==-12);
  assert(light(&s,0,0)==music_light_colour_rgb(4)&&light(&s,1,0)==music_light_colour_rgb(1)&&light(&s,3,0)==music_light_colour_rgb(MUSIC_DEFAULT_FOURTH_COLOUR)&&light(&s,4,0)==music_light_colour_rgb(MUSIC_DEFAULT_FIFTH_COLOUR)&&light(&s,7,0)==music_light_colour_rgb(MUSIC_DEFAULT_TONIC_COLOUR)&&light(&s,6,0)==music_light_colour_rgb(1));
  assert(MUSIC_DEFAULT_FOURTH_COLOUR!=MUSIC_DEFAULT_FIFTH_COLOUR&&MUSIC_DEFAULT_FOURTH_COLOUR!=1&&MUSIC_DEFAULT_FIFTH_COLOUR!=1&&MUSIC_DEFAULT_FOURTH_COLOUR!=5&&MUSIC_DEFAULT_FIFTH_COLOUR!=5);
  for(unsigned pad=0;pad<16;++pad){int r=0;assert((uint32_t)music_pad_light(v,pad,0,&r)!=0&&r);} /* every pad is a lit key note */
  /* Recorded out-of-key pitch (Steps editor) stays off; C# is not in C Major. */
  int r=0;assert(music_pitch_light(v,1,&r)==0&&r);}
 /* Transpose16 moves by scale degrees in Degrees. */
 {struct music_sample t=s;t.transpose=2;music_publish(&t,0);int pitch=0;assert(music_layout_pad_pitch(music_published(),0,0,&pitch)&&pitch==4);}
 /* Original note outside the key: C# sample in C Major starts on D and is never marked. */
 {struct music_sample sharp=s;sharp.root=1;music_publish(&sharp,0);uint64_t v=music_published();int pitch=0;
  assert(music_layout_pad_pitch(v,0,0,&pitch)&&pitch==1&&music_layout_pad_pitch(v,1,0,&pitch)&&pitch==3);
  for(unsigned pad=0;pad<16;++pad){int r=0;assert((uint32_t)music_pad_light(v,pad,0,&r)!=music_light_colour_rgb(4));}}
 /* A minor local key, original C: C is III, D IV, E V, A I. */
 {struct music_sample minor=s;minor.scale=1;minor.tonic=9;
  assert(light(&minor,0,0)==music_light_colour_rgb(4)&&light(&minor,1,0)==music_light_colour_rgb(MUSIC_DEFAULT_FOURTH_COLOUR)&&light(&minor,2,0)==music_light_colour_rgb(MUSIC_DEFAULT_FIFTH_COLOUR)&&light(&minor,5,0)==music_light_colour_rgb(MUSIC_DEFAULT_TONIC_COLOUR));}
 /* Chromatic pads elsewhere: Scale without Transpose16 keeps the native pitch. */
 {struct music_sample scale=s;scale.mode=MUSIC_SCALE;music_publish(&scale,0);int pitch=0;assert(!music_layout_pad_pitch(music_published(),3,0,&pitch));
  scale.transpose=5;music_publish(&scale,0);assert(music_layout_pad_pitch(music_published(),3,1,&pitch)&&pitch==7);}
 s.mode=MUSIC_PIANO;assert(light(&s,0,0)==music_light_colour_rgb(4)&&light(&s,12,0)==0xffffff&&light(&s,1,0)==0x2030ff);
 s.transpose=2;assert(light(&s,2,4)==music_light_colour_rgb(4));
 for(int m=MUSIC_TONIC;m<=MUSIC_DEGREES;++m){s.mode=m;s.transpose=0;assert(light(&s,4,4)==music_light_colour_rgb(4));}
 s.mode=MUSIC_MONO;music_publish(&s,0);int replace=1;music_pad_light(music_published(),0,0,&replace);assert(!replace);
 s.mode=MUSIC_SCALE;s.transpose=7;music_publish(&s,12);uint64_t ordinary=music_published();
 uint64_t independent=music_light_snapshot(&s,-2);assert(music_published()==ordinary);
 for(int pitch=-120;pitch<=120;++pitch){
  uint64_t actual=music_pitch_light(independent,pitch,&replace);assert(replace);
  struct music_sample untransposed=s;untransposed.transpose=0;
  uint64_t expected=music_pitch_light(music_light_snapshot(&untransposed,-2),pitch,&replace);
  assert(actual==expected);
 }
 music_pitch_light(independent,121,&replace);assert(!replace);
 music_pad_light(independent,0,-1,&replace);assert(!replace);
 s.mode=MUSIC_DEGREES;s.original_colour=44;music_publish(&s,0);assert(!music_published());
 for(unsigned i=0;i<128;++i)assert(music_sequence_colour(i)==0&&music_set_sequence_colour(i,i%5));
 assert(!music_set_sequence_colour(128,1)&&!music_set_sequence_colour(0,MUSIC_SEQUENCE_COLOURS));
 struct music_project p,q;music_snapshot(&p);static char text[MUSIC_PAYLOAD_BYTES];int n=music_encode(&p,text,sizeof(text));assert(n>0&&!memcmp(text,"MPCS15",6));assert(music_decode(text,(size_t)n,&q));assert(q.samples[0].mode==MUSIC_DEGREES&&q.samples[0].original_colour==4);
 for(unsigned i=0;i<128;++i)assert(q.sequence_colours[i]==i%5);
 assert(!music_decode(text,(size_t)n-1,&q));text[n-2]='5';assert(!music_decode(text,(size_t)n,&q));text[n-2]='2';
 text[5]='4';assert(music_decode(text,(size_t)n-136,&q));for(unsigned i=0;i<128;++i)assert(!q.sequence_colours[i]);text[5]='5';
 for(unsigned i=0;i<128;++i)assert(music_set_sequence_colour(i,i%16));
 music_snapshot(&p);n=music_encode(&p,text,sizeof(text));assert(n>0&&!memcmp(text,"MPCS16",6)&&music_decode(text,(size_t)n,&q));
 for(unsigned i=0;i<128;++i)assert(q.sequence_colours[i]==i%16);
 text[n-2]='x';assert(!music_decode(text,(size_t)n,&q));
 assert(!music_pad_colours_used()&&music_set_pad_colour(5,3)&&music_set_pad_colour(127,12)&&!music_set_pad_colour(128,1)&&!music_set_pad_colour(1,MUSIC_SEQUENCE_COLOURS));
 music_snapshot(&p);n=music_encode(&p,text,sizeof(text));assert(n>0&&!memcmp(text,"MPCS17",6)&&music_decode(text,(size_t)n,&q));
 assert(q.pad_colours[5]==3&&q.pad_colours[127]==12&&!q.pad_colours[0]&&q.sequence_colours[1]==1&&music_pad_colour(5)==3&&music_pad_colours_used());
 assert(!music_decode(text,(size_t)n-1,&q));text[n-2]='x';assert(!music_decode(text,(size_t)n,&q));
 assert(music_set_pad_colour(5,0)&&music_set_pad_colour(127,0)&&!music_pad_colours_used());
 const char old[]="MPCS12 0 0 1\n0 3 0 0 1 10 -1 -1\n42617373\n";assert(music_decode(old,sizeof(old)-1,&q)&&q.samples[0].original_colour==4&&q.samples[0].mode==MUSIC_SCALE);
 /* V colour: separate slot, version 18 only when it differs from the default. */
 music_reset();assert(music_set_sample("Keys",MUSIC_ROOT,0)&&music_set_sample("Keys",MUSIC_MODE,MUSIC_DEGREES));
 music_snapshot(&p);n=music_encode(&p,text,sizeof(text));assert(n>0&&!memcmp(text,"MPCS15",6));
 assert(!music_set_sample("Keys",MUSIC_FIFTH_COLOUR,44)&&music_set_sample("Keys",MUSIC_FIFTH_COLOUR,6));
 music_get_sample("Keys",&s);assert(s.fifth_colour==6&&light(&s,4,0)==music_light_colour_rgb(MUSIC_DEFAULT_FIFTH_COLOUR)&&light(&s,3,0)==music_light_colour_rgb(MUSIC_DEFAULT_FOURTH_COLOUR)&&light(&s,7,0)==music_light_colour_rgb(MUSIC_DEFAULT_TONIC_COLOUR)&&light(&s,0,0)==music_light_colour_rgb(4));
 assert(music_set_sample("Keys",MUSIC_FOURTH_COLOUR,9));music_get_sample("Keys",&s);assert(light(&s,3,0)==music_light_colour_rgb(MUSIC_DEFAULT_FOURTH_COLOUR)&&light(&s,4,0)==music_light_colour_rgb(MUSIC_DEFAULT_FIFTH_COLOUR));
 {struct music_sample scale=s;scale.mode=MUSIC_SCALE;assert(light(&scale,7,0)==music_light_colour_rgb(1));} /* Scale ignores the V slot. */
 music_snapshot(&p);n=music_encode(&p,text,sizeof(text));assert(n>0&&!memcmp(text,"MPCS19",6)&&music_decode(text,(size_t)n,&q));
 assert(q.count==1&&q.samples[0].fifth_colour==6&&q.samples[0].fourth_colour==9&&q.samples[0].original_colour==4&&q.samples[0].mode==MUSIC_DEGREES);
 assert(!music_decode(text,(size_t)n-1,&q));
 {static char bad[MUSIC_PAYLOAD_BYTES];memcpy(bad,text,(size_t)n);char*f=strstr(bad," 4 6 9\n");assert(f);f[3]='9';f[4]='9';assert(!music_decode(bad,(size_t)n,&q));}
 music_reset();for(unsigned i=0;i<MUSIC_MAX_SAMPLES;++i){char name[32];snprintf(name,sizeof(name),"sample%u",i);assert(music_set_sample(name,MUSIC_MODE,MUSIC_DEGREES));}
 assert(!music_set_sample("overflow",MUSIC_ROOT,0));music_snapshot(&p);n=music_encode(&p,text,sizeof(text));assert(n>0&&music_decode(text,(size_t)n,&q)&&q.count==MUSIC_MAX_SAMPLES);
 assert(music_set_sequence_colour(0,MUSIC_SEQUENCE_COLOURS-1));
 music_snapshot(&p);n=music_encode(&p,text,sizeof text);assert(n>0&&!memcmp(text,"MPCS20",6)&&music_decode(text,(size_t)n,&q));
 assert(q.sequence_colours[0]==MUSIC_SEQUENCE_COLOURS-1);
 puts("PASS music Lights and 128 sequence colours: current palette, card-wide layout roles, legacy and wide codecs, malformed/truncated rejection and full-capacity persistence");
}
