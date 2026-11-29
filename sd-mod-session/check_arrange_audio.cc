#define main previous_pattern_checks
#include "check_pattern_tools.cc"
#undef main
 #include "src/arrange_audio_window.h"
extern "C" int am_arrange_render(const char*,const int*,int,step_event*,unsigned,unsigned*,int64_t*);
int main(){
 previous_pattern_checks();pt_reset();pt_expect_epoch(pt_epoch());
 pt_arrangement a;assert(pt_arr_info(&a));uint64_t epoch=pt_epoch(),clip=0;unsigned resolved[3];
 pt_arr_audio_take t[3]{};for(unsigned i=0;i<3;++i){t[i].track=i;t[i].pad=100+i;t[i].sources=1u<<i;t[i].tap=1;t[i].rate=44100;t[i].frames=44100;t[i].start=2880;t[i].length=1920;std::snprintf(t[i].asset,sizeof t[i].asset,"RecordInputs-test/Take-%u.wav",i);}
 assert(pt_arr_add_audio(t,3,epoch,a.revision,&clip,resolved));assert(pt_arr_info(&a)&&a.tracks==3&&a.clips==3);pt_arr_clip c;assert(pt_arr_clip_by_id(clip,&c)&&c.audio&&!c.pattern&&c.start==2880&&c.length==1920);
 int map[128];for(int i=0;i<128;++i)map[i]=127-i;step_event events[8];unsigned count=0;int64_t length=0;
 assert(am_arrange_render("program",map,0,events,8,&count,&length)==1&&count==3);for(unsigned i=0;i<count;++i)assert(events[i].time==2880&&events[i].data[32]==127-(100+i));
 pt_archive_save(nullptr,nullptr,original);assert(arrangement_written.compare(0,5,"AAR2 ")==0);auto text=written,arr=arrangement_written;Input saved(text);saved.song(arr);read(saved);pt_expect_epoch(pt_epoch());assert(pt_arr_info(&a)&&a.tracks==3&&a.clips==3);assert(am_arrange_render("program",map,0,events,8,&count,&length)==1&&count==3);
 uint64_t receipt=pt_serial();auto bad=t[0];bad.track=0;assert(!pt_arr_add_audio(&bad,1,pt_epoch(),a.revision,&clip,resolved)&&pt_serial()==receipt);bad.track=3;bad.asset[0]='/';assert(!pt_arr_add_audio(&bad,1,pt_epoch(),a.revision,&clip,resolved)&&pt_serial()==receipt);assert(!pt_arr_add_audio(t,3,pt_epoch()-1,a.revision,&clip,resolved)&&pt_serial()==receipt);assert(!pt_arr_add_audio(t,3,pt_epoch(),a.revision-1,&clip,resolved)&&pt_serial()==receipt);
 pt_arr_clip_at(0,&c);uint64_t copy=0;assert(pt_arr_copy(c.id,c.track,5760,&copy));assert(pt_history(-1));assert(pt_arr_info(&a)&&a.clips==3);assert(pt_history(1));assert(pt_arr_info(&a)&&a.clips==4);assert(pt_arr_resize(c.id,960));assert(pt_history(-1));
 assert(pt_arr_cut(c.id,3840,&copy));pt_arr_clip right;assert(pt_arr_clip_by_id(copy,&right)&&right.offset==960&&right.length==960&&right.audio_ticks==1920);
 assert(pt_arr_join(c.id,copy));assert(pt_arr_clip_by_id(c.id,&c)&&c.length==1920&&c.offset==0);
 assert(pt_arr_info(&a));assert(pt_arr_edit_audio_clip(c.id,c.track,c.start,960,480,a.revision));
 uint64_t trimmed=pt_serial();assert(!pt_arr_edit_audio_clip(c.id,c.track,c.start,1920,480,a.revision)&&pt_serial()==trimmed);
 pt_archive_save(nullptr,nullptr,original);assert(arrangement_written.compare(0,5,"AAR3 ")==0);Input trimmed_saved(written);trimmed_saved.song(arrangement_written);read(trimmed_saved);pt_expect_epoch(pt_epoch());assert(pt_arr_clip_by_id(c.id,&c)&&c.offset==480&&c.length==960&&c.audio_ticks==1920&&c.audio_frames==44100);
 arrange_audio_window windows[8];uint64_t stamp=0;int n=pt_arr_audio_windows(3360,4320,windows,8,&stamp);assert(n==3&&stamp==pt_serial());
 assert(windows[0].first==22050&&windows[0].end==33075&&windows[0].start==0&&windows[0].length==480);for(int i=0;i<n;++i)windows[i].pad=110+i;
 assert(am_arrange_render_window("program",map,3360,4320,windows,n,stamp,events,8,&count,&length)&&count==3&&length==960);for(unsigned i=0;i<count;++i)assert(events[i].time==0&&events[i].data[32]==17-i);
 uint64_t reserved[2];assert(pt_arr_audio_reserved(reserved)&&reserved[1]&(UINT64_C(1)<<(100-64)));
 unsigned saved_pad=windows[0].pad;windows[0].pad=128;int original_map=map[windows[0].source];map[windows[0].source]=-1;assert(am_arrange_render_window("program",map,3360,4320,windows,n,stamp,events,8,&count,&length)&&count==2&&length==960);map[windows[0].source]=original_map;windows[0].pad=129;assert(!am_arrange_render_window("program",map,3360,4320,windows,n,stamp,events,8,&count,&length));windows[0].pad=saved_pad;
 auto good=windows[0];windows[0].first++;assert(!am_arrange_render_window("program",map,3360,4320,windows,n,stamp,events,8,&count,&length));windows[0]=good;
 assert(!am_arrange_render_window("program",map,3360,4320,windows,n,stamp-1,events,8,&count,&length));
 assert(pt_arr_info(&a));
 assert(pt_arr_track_state(c.track,1,0));assert(pt_arr_audio_windows(3360,4320,windows,8,&stamp)==2);
 std::cout<<"PASS Arrange audio Store: atomic three-clip import, source/WAV metadata, AAR2 archive save/reload, Seq128 note rebuild/remap, overlap/path/epoch/revision rejection, copy/Undo/Redo and mute; AAR3 trim, split/join, source frame windows from cursor, mapped notes and forged/stale window rejection.\n";
}
