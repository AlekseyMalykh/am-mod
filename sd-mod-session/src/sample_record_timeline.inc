/* Serialized audio owner only. Exact same PCM frame clock as playback.
 * The worker still owns WAV creation, fsync, completion and partial Stop. */
static void timeline_audio_commit(int good){
 const auto&s=blocks[context].timeline;
 bool waiting=rec.state.load()==SAMPLE_RECORD_WAITING;
 if(s.fault||s.rate!=rec.config.rate||s.frames>block_frames||
    (s.frames&&(!s.epoch||s.to<=s.from||!s.tempo.count||s.frame>UINT64_MAX-s.frames))){block_fail(3);return;}
 if(!s.frames){if(!waiting){if(rec.config.loop_count)rec.loop_done.store(1);else rec.stop.store(1);}return;}
 if(!good){block_fail(2);return;}
 if(rec.config.loop_count&&(!s.looping||s.to-s.from!=rec.config.loop_ticks)){block_fail(3);return;}
 if(rec.own_seen&&(rec.own_epoch!=s.epoch||rec.own_next_frame!=s.frame)){block_fail(3);return;}
 rec.own_seen=true;rec.own_epoch=s.epoch;rec.own_next_frame=s.frame+s.frames;
 uint64_t write=rec.written.load(std::memory_order_relaxed),read=rec.read.load(std::memory_order_acquire);
 unsigned n=0;
 if(waiting&&!rec.config.loop_count&&rec.config.arrange_count_in_ticks){
  long double at=0,end=0;if(!am_capture_tick(&s,0,&at)||!am_capture_tick(&s,s.frames,&end)){block_fail(3);return;}
  if(!rec.own_wait_seen){rec.own_wait_seen=true;rec.own_punch_tick=at+rec.config.arrange_count_in_ticks;}
  if(record_count_in_audio_progress)record_count_in_audio_progress(RCI_ARRANGE,at<rec.own_punch_tick?(unsigned)ceill((rec.own_punch_tick-at)/rec.config.arrange_count_in_unit):0);
  if(end<rec.own_punch_tick)return;
  unsigned lo=0,hi=s.frames;
  while(lo<hi){unsigned mid=lo+(hi-lo)/2;long double tick=0;if(!am_capture_tick(&s,mid,&tick)){block_fail(3);return;}if(tick<rec.own_punch_tick)lo=mid+1;else hi=mid;}
  n=lo;if(record_count_in_audio_progress)record_count_in_audio_progress(RCI_ARRANGE,0);
 }
 if(waiting&&rec.config.loop_count){
  if(!rec.own_wait_seen){
   uint64_t lap=am_capture_lap(&s,s.frame);
   rec.own_start_frame=rec.config.loop_wait_wrap?am_capture_boundary(&s,lap+1):s.frame;
   if(rec.config.loop_wait_wrap&&rec.config.arrange_count_in_ticks){
    long double tick=0;if(!am_capture_tick(&s,0,&tick)){block_fail(3);return;}
    rec.own_punch_tick=(long double)lap*(s.to-s.from)+tick-s.from+rec.config.arrange_count_in_ticks;
    uint64_t start_lap=(uint64_t)ceill(rec.own_punch_tick/(s.to-s.from));
    if(start_lap<lap+1)start_lap=lap+1;
    rec.own_start_frame=am_capture_boundary(&s,start_lap);
   }
   rec.own_wait_seen=true;
  }
  if(rec.config.arrange_count_in_ticks&&record_count_in_audio_progress){long double tick=0;if(!am_capture_tick(&s,0,&tick)){block_fail(3);return;}long double raw=am_capture_lap(&s,s.frame)*(long double)(s.to-s.from)+tick-s.from;record_count_in_audio_progress(RCI_ARRANGE,raw<rec.own_punch_tick?(unsigned)ceill((rec.own_punch_tick-raw)/rec.config.arrange_count_in_unit):0);}
  if(rec.own_start_frame>=s.frame+s.frames)return;
  if(rec.own_start_frame>s.frame)n=(unsigned)(rec.own_start_frame-s.frame);
 }
 for(;n<s.frames&&!rec.stop.load()&&!rec.cancel.load()&&!rec.failure.load()&&
     !(rec.config.loop_count&&rec.loop_done.load());++n){
  if(waiting){
   float peak=0;for(unsigned g=0;g<rec.count;++g)for(unsigned ch=0;ch<2;++ch)peak=std::max(peak,std::fabs(finite(rec.mix[g][ch][n])));
   if(rec.config.threshold>0&&peak<rec.config.threshold)continue;
   long double tick=0;if(!am_capture_tick(&s,n,&tick)){block_fail(3);break;}
   int64_t onset=rec.config.loop_count?0:(int64_t)llroundl(tick-s.from);
   if(!rec.config.loop_count&&onset>=s.to-s.from)onset=s.to-s.from-1;
   rec.tick.store(onset,std::memory_order_release);
   if(rec.config.loop_count)rec.own_boundary=am_capture_boundary(&s,am_capture_lap(&s,s.frame+n)+1);
   waiting=false;rec.state.store(SAMPLE_RECORD_RUNNING,std::memory_order_release);
  }
  if(write-read>=ring_size){rec.failure.store(OVERFLOW);break;}
  for(unsigned g=0;g<rec.count;++g)for(unsigned ch=0;ch<2;++ch)rec.ring[((write&(ring_size-1))*3+g)*2+ch]=finite(rec.mix[g][ch][n]);
  ++write;
  if(rec.config.loop_count&&s.frame+n+1>=rec.own_boundary){
   rec.loop_lengths[rec.loop_pass].store(rec.config.loop_ticks);
   rec.loop_boundaries[rec.loop_pass].store(write,std::memory_order_release);
   ++rec.loop_pass;rec.loop_completed.store(rec.loop_pass,std::memory_order_release);
   if(rec.loop_pass>=rec.config.loop_count)rec.loop_done.store(1);
   else rec.own_boundary=am_capture_boundary(&s,am_capture_lap(&s,s.frame+n+1)+1);
  }
  if(write>=rec.config.limit){rec.stop.store(1);if(rec.config.loop_count)rec.loop_done.store(1);}
 }
 if(write){
  long double tick=0;if(!am_capture_tick(&s,n,&tick))block_fail(3);
  else{int64_t end=(int64_t)llroundl(tick-s.from);
   if(!rec.config.loop_count){end=std::max(rec.tick.load(std::memory_order_relaxed)+1,end);end=std::min(s.to-s.from,end);}
   rec.end_tick.store(end,std::memory_order_release);}
 }
 if(s.ended){if(rec.config.loop_count)rec.loop_done.store(1);else rec.stop.store(1);}
 rec.frames.store(write,std::memory_order_release);rec.written.store(write,std::memory_order_release);
}
