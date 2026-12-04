/* One uninterrupted ring stream; the file worker seals each period independently.
 * No allocation, native model access or file I/O on the render owner. */
void loop_writer(){
 int files[SAMPLE_RECORD_LOOP_PASSES][3];for(auto&row:files)for(auto&fd:row)fd=-1;
 unsigned char empty[44]{};
 for(unsigned p=0;p<rec.config.loop_count;++p)for(unsigned g=0;g<rec.count;++g){int&fd=files[p][g];fd=open(rec.loop_paths[p][g],O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);if(fd<0||!write_all(fd,empty,44))rec.failure.store(FILE_ERROR);}
 rec.state.store(rec.failure.load()||rec.stop.load()?SAMPLE_RECORD_FINISHING:SAMPLE_RECORD_WAITING,std::memory_order_release);
 uint64_t saved=0,pass_start=0;unsigned pass=0;
 while(!rec.cancel.load()&&!rec.failure.load()){
  /* Stop blocks new capture immediately. Wait for the active audio owner
   * before sealing a partial pass; never read its mutable phase on this worker. */
  if(rec.stop.load(std::memory_order_acquire)&&!audio_owner.test_and_set(std::memory_order_acquire)){
   unsigned completed=rec.loop_completed.load(std::memory_order_acquire);
   uint64_t total=rec.written.load(std::memory_order_acquire),last=completed?rec.loop_boundaries[completed-1].load():0;
   if(total>last&&completed<rec.config.loop_count){
    int64_t ticks=rec.end_tick.load(std::memory_order_acquire);ticks=std::max<int64_t>(1,std::min<int64_t>(rec.config.loop_ticks,ticks));
    rec.loop_lengths[completed].store(ticks,std::memory_order_release);rec.loop_boundaries[completed].store(total,std::memory_order_release);rec.loop_completed.store(completed+1,std::memory_order_release);
   }
   rec.loop_done.store(1,std::memory_order_release);
   audio_owner.clear(std::memory_order_release);
  }
  uint64_t from=rec.read.load(std::memory_order_relaxed),end=rec.written.load(std::memory_order_acquire);
  unsigned complete=rec.loop_completed.load(std::memory_order_acquire);
  uint64_t boundary=pass<complete?rec.loop_boundaries[pass].load(std::memory_order_acquire):UINT64_MAX;
  if(pass<complete&&from==boundary){
   for(unsigned g=0;g<rec.count;++g){if(!header(files[pass][g],boundary-pass_start,rec.config.rate))rec.failure.store(FILE_ERROR);if(close(files[pass][g]))rec.failure.store(FILE_ERROR);files[pass][g]=-1;}
   char parent[sizeof rec.directory];std::memcpy(parent,rec.directory,sizeof parent);char*slash=std::strrchr(parent,'/');bool durable=false;
   if(slash){if(slash==parent)slash[1]=0;else *slash=0;durable=sync_directory(rec.directory)&&(pass||sync_directory(parent));}
   if(!rec.failure.load()&&durable){rec.loop_ready.store(pass+1,std::memory_order_release);pass_start=boundary;++pass;}else rec.failure.store(FILE_ERROR);
   continue;
  }
  end=std::min(end,boundary);unsigned count=(unsigned)std::min<uint64_t>(end-from,4096);
  if(!count){if(rec.loop_done.load()&&!rec.users.load(std::memory_order_acquire)&&rec.written.load(std::memory_order_acquire)==from)break;usleep(2000);continue;}
  if(pass>=rec.config.loop_count){rec.failure.store(BLOCK_ERROR);break;}
  unsigned char bytes[4096*6];
  for(unsigned g=0;g<rec.count;++g){for(unsigned n=0;n<count;++n)for(unsigned ch=0;ch<2;++ch){float value=rec.ring[(((from+n)&(ring_size-1))*3+g)*2+ch];value=std::max(-1.f,std::min(1.f,value));put(bytes+(n*2+ch)*3,(uint32_t)(int32_t)std::lrint(value*8388607.f),3);}if(!write_all(files[pass][g],bytes,count*6))rec.failure.store(FILE_ERROR);}
  saved+=count;rec.read.store(from+count,std::memory_order_release);
 }
 rec.state.store(SAMPLE_RECORD_FINISHING,std::memory_order_release);while(rec.users.load(std::memory_order_acquire))usleep(1000);
 /* Partial failed/transport-stopped material is retained as a recovery WAV,
  * never published as a full loop. Unused precreated files are removed. */
 for(unsigned p=pass;p<rec.config.loop_count;++p)for(unsigned g=0;g<rec.count;++g)if(files[p][g]>=0){uint64_t frames=p==pass?saved-pass_start:0;if(frames)header(files[p][g],frames,rec.config.rate);close(files[p][g]);if(!frames)unlink(rec.loop_paths[p][g]);}
 rec.state.store(rec.cancel.load()?SAMPLE_RECORD_IDLE:rec.failure.load()?SAMPLE_RECORD_ERROR:SAMPLE_RECORD_READY,std::memory_order_release);
}
void loop_audio_commit(int good,int playing){
 bool waiting=rec.state.load()==SAMPLE_RECORD_WAITING;
 /* 4 Dec 2026: only blocks heard while the loop plays are written; before Play there may be no song position. */
 if(playing){if(!good)block_fail(2);else if(!block_bpm)block_fail(3);else{
  /* Rows 3a device log: the tempo the UI read at arm time (selected sequence) was not the
   * Arrange playback tempo. The playhead tempo of the first played block is the loop tempo;
   * only a change during the take is an error. */
  if(!rec.loop_tempo)rec.loop_tempo=block_bpm;
  if(!std::isfinite(block_bpm)||std::fabs(block_bpm-rec.loop_tempo)>.05)block_fail(4);}}
 if(!playing&&!waiting)rec.loop_done.store(1);
 uint64_t write=rec.written.load(std::memory_order_relaxed),read=rec.read.load(std::memory_order_acquire);
 double stride=block_bpm*16/rec.config.rate;
 for(unsigned n=0;n<block_frames&&playing&&!rec.stop.load()&&!rec.failure.load()&&!rec.cancel.load()&&!rec.loop_done.load();++n){
  double phase=std::fmod(block_ppq*960+n*stride,(double)rec.config.loop_ticks);
  if(waiting){bool edge=rec.loop_phase>=0&&phase<rec.loop_phase;bool initial=!rec.config.loop_wait_wrap&&rec.loop_phase<0&&phase<stride*1.1;rec.loop_phase=phase;if(!edge&&!initial)continue;
   waiting=false;rec.tick.store(0);rec.state.store(SAMPLE_RECORD_RUNNING,std::memory_order_release);}
  if(write-read>=ring_size){rec.failure.store(OVERFLOW);break;}
  for(unsigned g=0;g<rec.count;++g)for(unsigned ch=0;ch<2;++ch)rec.ring[((write&(ring_size-1))*3+g)*2+ch]=finite(rec.mix[g][ch][n]);
  ++write;
  /* Compensate per-sample rounding: at 44.1kHz an eight-beat pass otherwise
   * ends 2.5e-8 ticks short and incorrectly waits for one more audio frame. */
  double increment=stride-rec.loop_duration_error,next_duration=rec.loop_duration+increment;
  rec.loop_duration_error=(next_duration-rec.loop_duration)-increment;rec.loop_duration=next_duration;
  if(rec.loop_duration+1e-8>=rec.config.loop_ticks){rec.loop_duration-=rec.config.loop_ticks;rec.loop_boundaries[rec.loop_pass].store(write,std::memory_order_release);++rec.loop_pass;rec.loop_completed.store(rec.loop_pass,std::memory_order_release);if(rec.stop.load()||rec.loop_pass>=rec.config.loop_count)rec.loop_done.store(1);}
  if(write>=rec.config.limit)rec.loop_done.store(1);
 }
 if(rec.failure.load())rec.loop_done.store(1);
 rec.frames.store(write,std::memory_order_release);rec.written.store(write,std::memory_order_release);rec.end_tick.store((int64_t)std::llround(rec.loop_duration),std::memory_order_release);
}
