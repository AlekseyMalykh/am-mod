static void clip_property(void*clip,unsigned offset){
 void*p=(char*)clip+offset;FIELD(p,8,void*)=(char*)p+8;FIELD(p,16,void*)=(char*)p+8;
}
static unsigned period_notifications;
static void native_period_notify(void*p,unsigned mode){assert(p&&!mode);++period_notifications;}
static void check_native_clip_boundaries(void){
 /* Fake Clips do not have a native UI observer registry. The period setter
  * and both cursor consumers run original ARM; notification is a boundary. */
 stub(0x27ee100,native_period_notify);
 static _Alignas(16) unsigned char c[0x800],s[0x700],player[0x200];
 FIELD(s,0x480,int)=127;
 for(unsigned i=0;i<4;++i)clip_property(c,(unsigned[]){0x290,0x308,0x380,0x3f8}[i]);
 struct native_end {int64_t tick;unsigned char valid;};
 struct native_end(*end)(void*,void*,unsigned,unsigned,unsigned)=(void*)(base+0x21345e0);
 int64_t cases[]={1,480,961,960,1920,2880,3840,4800,5760,6720,7680,8640,11520,15360,4001,16320,21120};
 unsigned quarter_cases=sizeof cases/sizeof *cases;
 for(unsigned n=0;n<quarter_cases+16;++n)for(unsigned optional=0;optional<2;++optional){
  int64_t ticks=n<quarter_cases?cases[n]:(int64_t)(n-quarter_cases+1)*480;
  int64_t bar=n<quarter_cases?3840:2880,capacity=(ticks+bar-1)/bar*bar;
  FIELD(s,0x348,int64_t)=ticks; /* old fix: exact Sequence, padded native Clip */
  FIELD(c,0x2e0,int64_t)=0;FIELD(c,0x358,int64_t)=capacity;FIELD(c,0x3d0,int64_t)=0;
  FIELD(c,0x448,int64_t)=capacity;FIELD(c,0x450,unsigned char)=(unsigned char)optional;FIELD(c,0x4c8,unsigned char)=0;
  void*ref=c;struct native_end before=end(player,&ref,0,0,11);
  assert(before.valid&&before.tick==capacity);
  if(ticks!=capacity)assert(before.tick!=FN(0x29571f0,int64_t(*)(void*))(s)); /* Sequence/Clip mismatch fixture */
  assert(arrangement_native_render_clip_length(base,s,c,ticks));
  struct native_end after=end(player,&ref,0,0,11);assert(after.valid&&after.tick==ticks);
  assert(FIELD(c,0x450,unsigned char)==optional&&(!optional||FIELD(c,0x448,int64_t)==ticks));
  /* Clip-boundary arithmetic sanity check (not complete engine playback);
   * arbitrary external placement never changes native local coordinates. */
  for(unsigned lap=0;lap<64;++lap){int64_t start=(int64_t)lap*ticks,next=start+after.tick;
   assert(next==(int64_t)(lap+1)*ticks);assert((next-1)%ticks==ticks-1&&next%ticks==0);
   struct am_arrange_transport_view v;assert(am_arrange_transport_position(ticks-1,5713,5713+ticks,100000,&v)&&v.position==5713+ticks-1);
  }
 }
 FIELD(s,0x480,int)=4;FIELD(c,0x358,int64_t)=777;assert(arrangement_native_render_clip_length(base,s,c,4800)&&FIELD(c,0x358,int64_t)==777);
 FIELD(s,0x480,int)=127;static _Alignas(16) unsigned char other[0x800],node[0x40];
 for(unsigned i=0;i<4;++i)clip_property(other,(unsigned[]){0x290,0x308,0x380,0x3f8}[i]);
 FIELD(node,8,void*)=s+0x630;FIELD(node,32,void*)=(void*)0x4560;FIELD(node,40,void*)=other;FIELD(s,0x638,void*)=node;FIELD(s,0x640,void*)=node;FIELD(s,0x648,void*)=node;FIELD(s,0x650,uint64_t)=1;
 assert(FN(0x2957ae0,void*(*)(void*,void*,int))(s,(void*)0x4560,0)==other+0x688);
 FIELD(other,0x358,int64_t)=7680;assert(arrangement_native_render_clips_length(base,s,c,4800));
 assert(FIELD(other,0x358,int64_t)==4800&&FIELD(c,0x358,int64_t)==4800);
 puts("PASS real native Clip end selector and clip normalization: 1 tick, fractional, 1..9/12/16 beats, 17/22 beats, 6/8; optional loop retained, all Track clips via native map, 64 laps, nonzero placement, ordinary sequences untouched");
}

extern int64_t check_native_sequence_loop(void*,void*,int64_t*);
extern int64_t check_native_event_mod(void*,void*,int64_t*);
static void check_native_event_period(void){
 static _Alignas(16) unsigned char c[0x900],s[0x700],pl[0x200];
 for(unsigned i=0;i<4;++i)clip_property(c,(unsigned[]){0x290,0x308,0x380,0x3f8}[i]);
 FIELD(s,0x480,int)=127;FIELD(s,0x450,unsigned char)=1;FIELD(pl,0x80,void*)=s;
 uint32_t done=0xd61f03a0;memcpy((void*)(base+0x213aa60),&done,4);
 int64_t span=13440,capacity=15360;FIELD(s,0x348,int64_t)=span;FIELD(s,0x3f8,int64_t)=span;
 FIELD(c,0x358,int64_t)=span;FIELD(c,0x718,int64_t)=capacity;
 /* The previous test entered AFTER this native EventList modulo. At
  * first local 1920 of lap 2, the stale 15360 period produces ANOTHER zero.
  * Hardware: first hits then silence/all-notes-off at +1920 every new lap. */
 int64_t pos=span+1920;check_native_event_mod((void*)(base+0x213aa44),c+0x688,&pos);
 check_native_sequence_loop((void*)(base+0x213abc0),pl,&pos);assert(pos==0&&pos!=1920);
 int64_t spans[]={1,480,961,4800,6721,9601,13440,13441,15360,4001,16320,21120};
 for(unsigned n=0;n<sizeof spans/sizeof *spans;++n){span=spans[n];
  FIELD(s,0x348,int64_t)=FIELD(s,0x3f8,int64_t)=span;
  assert(arrangement_native_render_clip_length(base,s,c,span));
  for(unsigned lap=0;lap<64;++lap)for(unsigned j=0;j<7;++j){int64_t local=(int64_t[]){0,span/4,span/2,span*3/4,span-1,span>1920?1920:0,span>8640?8640:0}[j];
   pos=(int64_t)lap*span+local;check_native_event_mod((void*)(base+0x213aa44),c+0x688,&pos);
   check_native_sequence_loop((void*)(base+0x213abc0),pl,&pos);assert(pos==local);
  }
 }
 puts("PASS original ARM EventList modulo BEFORE Sequence loop branch reproduces loopfix2 extra reset at +1920; native notifying period setter aligns both consumers for 64 laps, fractional/short/hardware spans and Continue offsets");
 assert(period_notifications>0);
}
static void check_native_sequence_boundaries(void){
 static _Alignas(16) unsigned char s[0x700],pl[0x200];
 FIELD(s,0x480,int)=127;FIELD(s,0xe8,void*)=time_list;
 FIELD(time_list,0x30,void*)=sig_node;FIELD(sig_node,0,void*)=time_list+0x30;
 for(unsigned i=0;i<3;++i)clip_property(s,(unsigned[]){0x2f8,0x350,0x3a8}[i]);
 FIELD(s,0x450,unsigned char)=1;FIELD(pl,0x80,void*)=s;
 /* Return from only the native branch under test, preserving every byte of
  * its decision/arithmetic and both original getters (not a C reimplementation). */
 uint32_t done=0xd61f03a0;memcpy((void*)(base+0x213aa70),&done,4);
 int64_t spans[]={1,480,961,960,1920,2880,3840,4800,5760,6720,6721,7680,8640,9601,11520,13441,15360,4001,16320,21120};
 for(unsigned meter=0;meter<2;++meter){
  FIELD(sig_node,0x10,int)=meter?6:4;FIELD(sig_node,0x14,int)=meter?480:960;
  int64_t bar=meter?2880:3840;
  for(unsigned n=0;n<sizeof spans/sizeof *spans;++n){int64_t span=spans[n],capacity=(span+bar-1)/bar*bar;
   FIELD(s,0x348,int64_t)=span;FIELD(s,0x3a0,int64_t)=0;FIELD(s,0x3f8,int64_t)=capacity;
   int64_t pos=span;check_native_sequence_loop((void*)(base+0x213abc0),pl,&pos);
   assert(pos==(span==capacity?0:span)); /* loopfix1: still padded despite exact total/Clip */
   assert(arrangement_native_playback_length(base,s,(int)(capacity/bar),span));
   for(unsigned lap=0;lap<64;++lap){
    pos=span-1;assert(check_native_sequence_loop((void*)(base+0x213abc0),pl,&pos)==span-1&&pos==span-1);
    pos=span;assert(check_native_sequence_loop((void*)(base+0x213abc0),pl,&pos)==0&&pos==0);
    if(span>1){pos=span+1;assert(check_native_sequence_loop((void*)(base+0x213abc0),pl,&pos)==1&&pos==1);}
   }
   assert(FIELD(s,0x450,unsigned char)==1);
  }
 }
 puts("PASS original ARM player Sequence-loop comparison and wrap branch: reproduces padded loopfix1, exact 1 tick/fractional/1..9/12/16 beats and hardware spans, 4/4 + 6/8, 64 laps; only continuation intercepted");
}
static int64_t clock_identity(void*p,int64_t tick){(void)p;return tick;}
static void native_seek_external(void){}
static unsigned seek_song_true(void*p){(void)p;return 1;}
static unsigned seek_song_count(void*p){(void)p;return 64;}
static unsigned seek_song_seq(void*p,unsigned index){(void)p;(void)index;return 127;}
static int seek_step_identity(void*p,const int*step){(void)p;return *step;}
static void check_stopped_native_seek(void){
 static _Alignas(16) unsigned char e[0x900],p[0x800],state[0x300],s[0x700],pool[16],cursor[0x40],chain[8];
 static void* sequences[128];static uintptr_t methods[10];
 FIELD(e,0x790,void*)=p;FIELD(p,0x258,void*)=state;FIELD(p,0x250,void*)=e;
 for(unsigned i=0;i<4;++i)clip_property(state,(unsigned[]){8,0x60,0xb8,0x200}[i]);
 clip_property(p,0x1f8);FIELD(p,0x130,int64_t)=0;FIELD(state,0x108,unsigned char)=1;
 stub(0x2159ab0,clock_identity); /* only tempo tick->sample conversion is identity */
 /* Real entry, range-end setter and clock modulo all execute. The function
  * used by loopfix1 does NOT seek: it shortens the running loop to target. */
 FN(0x211cb70,void(*)(void*,int64_t))(e,2881);
 assert(FIELD(p,0x248,int64_t)==2881&&FIELD(p,0x130,int64_t)==0&&FIELD(state,0xb0,int64_t)==2881);
 assert(FN(0x21494b0,int64_t(*)(void*,int64_t))(state,2881)==0);
 FN(0x211cb70,void(*)(void*,int64_t))(e,13441);
 /* Full original native position-control entry + Song resolution + 211d100
  * + 2145d80. Event iterators, UI/audio queues are external fixture boundaries. */
 methods[9]=(uintptr_t)seek_song_true;methods[4]=(uintptr_t)seek_song_count;methods[2]=(uintptr_t)seek_song_seq;
 FIELD(chain,0,void*)=methods;FIELD(e,0x418,void*)=chain;
 sequences[127]=s;FIELD(pool,0,void*)=sequences;FIELD(pool,12,unsigned)=128;FIELD(e,0x3d0,void*)=pool;
 FIELD(s,0x348,int64_t)=13441;FIELD(e,0x480,void*)=cursor;
 clip_property(e,0x340);FIELD(e,0x3a8,void*)=(void*)1;FIELD(e,0x3b0,uintptr_t)=(uintptr_t)seek_step_identity;
 for(unsigned i=0;i<7;++i)stub((uintptr_t[]){0x2142ea0,0x20f94c0,0x215c2a0,0x20f5710,0x20f95c0,0x212e850,0x20f9520}[i],native_seek_external);
 for(unsigned n=0;n<4;++n){int64_t target=(int64_t[]){961,2881,13440,1}[n];
  FIELD(p,0x130,int64_t)=1623;
  FN(0x211d3a0,void(*)(void*,int64_t))(e,target);
  assert(FIELD(p,0x130,int64_t)==target&&FIELD(p,0x140,int64_t)==target&&FIELD(e,0xb0,int64_t)==target);
  assert(FIELD(p,0x248,int64_t)==13441&&FIELD(state,0xb0,int64_t)==13441);
  assert(FN(0x21494b0,int64_t(*)(void*,int64_t))(state,13441)==0);
 }
 puts("PASS original ARM stopped Song position controls 211d3a0/211d100/2145d80: live position changes from stale 1623 to target; Loop End unchanged; original 211cb70/2149550/21494b0 reproduces loopfix1 short-cycle failure (tempo conversion + event/queue endpoints stubbed)");
}
