/* Native AC50SongSequenceController::active installs the Song engine chain
 * (1579b2c ->21234c0). AC50SongController separately follows its selected step
 * (1575a28 ->1574d50). Navigation during native Play must preserve both.
 * These RELRO slots are installed before main/audio; no live code patch. */
static void *song_navigation_skipped_source,*song_navigation_controller;
static unsigned char song_navigation_follow;
static _Atomic unsigned song_navigation_preserving;
static void song_navigation_source_active(void *source,int active){
 if(active&&song_navigation_skipped_source==source)return;
 if(active){
  song_navigation_skipped_source=source;atomic_store(&song_navigation_preserving,1);
  report("NAVIGATION native Seq retained: AC50 Song source entry suppressed");return;
 }
 if(!active&&song_navigation_skipped_source==source){
  song_navigation_skipped_source=NULL;atomic_store(&song_navigation_preserving,0);
  report("NAVIGATION native Seq retained: paired AC50 Song source exit suppressed");return;
 }
 /* This page is an Arrange view. Neither lifecycle edge may install or
  * clear a native Song chain, even when the native player is stopped. */
}
static void song_navigation_controller_active(void *controller,int active){
 if(active&&song_navigation_controller!=controller){
  song_navigation_controller=controller;song_navigation_follow=FIELD(controller,0x120,unsigned char);
  /* Keep native subscriptions/rows but do not queue CurrentSequence changes
   * from the native Song step during this visit. Restore on paired exit. */
  FIELD(controller,0x120,unsigned char)=1;
  report("NAVIGATION native Seq retained: Song step follow suppressed");
 }
 FN(0x15760f0,void(*)(void*,int))(controller,active);
 if(!active&&song_navigation_controller==controller){
  FIELD(controller,0x120,unsigned char)=song_navigation_follow;song_navigation_controller=NULL;
 }
}
static int song_navigation_install(void){
 const uintptr_t addresses[2]={0x6d8ea58,0x6d8e888};
 const uintptr_t expected[2]={0x1579a80,0x15760f0};
 const uintptr_t callbacks[2]={(uintptr_t)song_navigation_source_active,(uintptr_t)song_navigation_controller_active};
 for(unsigned i=0;i<2;++i)if(FIELD((void*)base,addresses[i],uintptr_t)!=base+expected[i])return 0;
 uintptr_t page=(base+addresses[0])&~(uintptr_t)4095;
 if(((base+addresses[1])&~(uintptr_t)4095)!=page)return 0;
 if(mprotect((void*)page,4096,PROT_READ|PROT_WRITE))return 0;
 for(unsigned i=0;i<2;++i)FIELD((void*)base,addresses[i],uintptr_t)=callbacks[i];
 if(mprotect((void*)page,4096,PROT_READ))_exit(121);
 report("NAVIGATION native AC50 Song lifecycle guard installed");return 1;
}
