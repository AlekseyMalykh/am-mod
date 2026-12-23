/* Real pinned factories/destructors; application services are fixtures.
 * The eight IDs come from the OOM log. Defaults/48 kHz are a controlled probe,
 * not the user's project/state or physical 44.1 kHz capture. */
#include "check_record_memory_fx.inc"
#include "src/fx_native.h"
static long memory_rss(void){
 FILE*f=fopen("/proc/self/status","r");assert(f);char line[160];long value=-1;
 while(fgets(line,sizeof line,f))if(sscanf(line,"VmRSS: %ld",&value)==1)break;
 fclose(f);return value;
}
int main(int argc,char**argv){
 assert(argc==2);setbuf(stdout,NULL);load(argv[1]);check_fx_metadata(base);mixer_fx_fixture_begin(base);
 struct fx_native_context context;assert(fx_native_application_formats(base,&context));context.bpm=120;context.numerator=context.denominator=4;
 struct fx_backend backend;fx_native_backend(&context,&backend);
 const uint32_t ids[]={0x4143564a,0x41435658,0x41435658,0x56456678,0x54456678,0x6146456e,0x41435658,0x61464153};
 void*active[8]={0};long initial=memory_rss(),peak=initial;
 for(unsigned pass=0;pass<5;++pass){
  void*next[8]={0};
  for(unsigned i=0;i<8;++i){struct fx_stage stage;assert(fx_catalog_stage(index_of_fx(ids[i]),48000,&stage));next[i]=backend.create(backend.user,ids[i],48000,stage.parameter);assert(next[i]);}
  long prepared=memory_rss();if(prepared>peak)peak=prepared;
  for(unsigned i=0;i<8;++i){if(active[i])backend.destroy(backend.user,active[i]);active[i]=next[i];}
  unsigned made,deleted,processed;mixer_fx_fixture_counts(&made,&deleted,&processed);assert(made-deleted==8);
  printf("MEMORY_FX_PROBE pass=%u live=%u initial_rss_kib=%ld prepared_rss_kib=%ld settled_rss_kib=%ld\n",pass,made-deleted,initial,prepared,memory_rss());
 }
 for(unsigned i=0;i<8;++i)backend.destroy(backend.user,active[i]);
 unsigned made,deleted,processed;mixer_fx_fixture_counts(&made,&deleted,&processed);assert(made==deleted&&made==40);
 printf("PASS native FX memory probe: 40 real prepared/deleted processors, up to 16 overlapping, final live=0; initial_rss_kib=%ld peak_rss_kib=%ld final_rss_kib=%ld; fixture services/default parameters/48kHz, physical OOM remains unproven\n",initial,peak,memory_rss());
 mixer_fx_fixture_end();return 0;
}
