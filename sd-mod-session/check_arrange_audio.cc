#define main previous_pattern_checks
#include "check_pattern_tools.cc"
#undef main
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
 pt_arr_clip_at(0,&c);uint64_t copy=0;assert(pt_arr_copy(c.id,c.track,5760,&copy));assert(pt_history(-1));assert(pt_arr_info(&a)&&a.clips==3);assert(pt_history(1));assert(pt_arr_info(&a)&&a.clips==4);assert(!pt_arr_resize(c.id,960));assert(!pt_arr_cut(c.id,3840,&copy));
 assert(pt_arr_track_state(c.track,1,0));assert(am_arrange_render("program",map,0,events,8,&count,&length)==1&&count==2);
 std::cout<<"PASS Arrange audio Store: atomic three-clip import, source/WAV metadata, AAR2 archive save/reload, Seq128 note rebuild/remap, overlap/path/epoch/revision rejection, copy/Undo/Redo and mute; trim/seek deferred.\n";
}
