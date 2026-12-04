#include "src/arrangement.h"
#include <cassert>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <new>
#include <tuple>
using namespace am_pattern;
static int fail_after=-1;
void*operator new(std::size_t n){if(fail_after==0){fail_after=-1;throw std::bad_alloc();}if(fail_after>0)--fail_after;void*p=std::malloc(n?n:1);if(!p)throw std::bad_alloc();return p;}
void operator delete(void*p)noexcept{std::free(p);}
void*operator new(std::size_t n,const std::nothrow_t&)noexcept{try{return ::operator new(n);}catch(...){return nullptr;}}
void operator delete(void*p,const std::nothrow_t&)noexcept{::operator delete(p);}
static PatternEvent note(Id id,std::int64_t tick,std::int64_t duration,unsigned pitch){
    PatternEvent e;e.id=id;e.native.time=tick;e.native.type=3|(6u<<12);float velocity=.75f;
    std::memcpy(e.native.data,&velocity,4);std::memcpy(e.native.data+24,&duration,8);e.native.data[32]=pitch;e.native.data[34]=73;e.native.data[36]=2;return e;
}
static void add(Library&l,Id id,std::int64_t length,unsigned pad,unsigned pitch,std::vector<PatternEvent>events){
    Route route;route.program_key="program";route.pad=pad;route.source_note=pitch;route.mixer_bus=3;
    LibraryEntry entry;entry.name="pattern";assert(Pattern::restore(id,0,1,length,{route},events,nullptr,entry.pattern)==Result::ok);l.entries.push_back(entry);l.next=id+1;++l.revision;
}
static std::string music(const PreparedArrangement&song){
    std::string result;
    for(const auto&n:song.notes){const auto&t=song.targets[n.target];result+=t.program_key+":"+std::to_string(t.pad)+":"+std::to_string(n.native.time)+":";
        result.append(reinterpret_cast<const char*>(&n.native.type),4);result.append(reinterpret_cast<const char*>(n.native.data),37);
    }return result;
}
int main(){
    Library library;add(library,101,7680,0,36,{note(1,0,120,36),note(2,3840,120,36)});
    add(library,102,15360,16,52,{note(1,0,20000,52)});
    add(library,103,30720,13,60,{note(1,0,30720,60),note(2,19200,480,60)});
    std::string source=library_encode(library);Arrangement song;Id drums,sample,synth,dclip,sclip,mclip;
    assert(song.add_track("Drums",library,drums)==Result::ok&&song.add_track("Sample",library,sample)==Result::ok&&song.add_track("Synth",library,synth)==Result::ok);
    assert(song.add_clip(drums,101,0,30720,0,library,dclip)==Result::ok);
    assert(song.add_clip(sample,102,0,30720,0,library,sclip)==Result::ok);
    assert(song.add_clip(synth,103,0,30720,0,library,mclip)==Result::ok);
    PreparedArrangement original;assert(prepare_arrangement(song,library,7,original)==Result::ok&&original.notes.size()==12&&original.targets.size()==3&&original.matches(7,song,library));
    for(const auto&n:original.notes)assert(n.native.data[34]==73&&(n.native.type>>12)==6&&n.native.data[36]==2);
    {auto routed=song;TrackInstrument target;target.program_key="program";target.pad=33;
     assert(routed.track_instrument(drums,target,library)==Result::ok);
     PreparedArrangement p;assert(prepare_arrangement(routed,library,7,p)==Result::ok);
     for(const auto&n:p.notes)if(n.track==drums){assert(p.targets[n.target].pad==33&&p.targets[n.target].explicit_program&&n.source_pad==0&&n.native.data[32]==36);}else assert(!p.targets[n.target].explicit_program);
     auto encoded=arrangement_encode(routed,library);assert(encoded.compare(0,5,"AAR6 ")==0);Arrangement back;assert(arrangement_decode(encoded,library,back)==Result::ok&&arrangement_encode(back,library)==encoded);
     {Arrangement legacy=routed;for(auto&t:legacy.tracks){t.out=255;t.level=0;t.pan=0;}auto old=arrangement_encode(legacy,library);assert(old.compare(0,5,"AAR6 ")!=0);Arrangement back2;assert(arrangement_decode(old,library,back2)==Result::ok&&!back2.tracks.empty()&&back2.tracks[0].out==255);
      Arrangement mixed=routed;assert(!mixed.tracks.empty());mixed.tracks[0].out=3;mixed.tracks[0].level=-125;mixed.tracks[0].pan=-20;auto m=arrangement_encode(mixed,library);assert(m.compare(0,5,"AAR6 ")==0);Arrangement back3;
      assert(arrangement_decode(m,library,back3)==Result::ok&&back3.tracks[0].out==3&&back3.tracks[0].level==-125&&back3.tracks[0].pan==-20&&back3.tracks[0].id==mixed.tracks[0].id&&arrangement_encode(back3,library)==m);
      if(mixed.tracks.size()>=2){auto first=mixed.tracks[0].id;Arrangement moved=mixed;assert(moved.move_track(first,1,library)==Result::ok&&moved.tracks[1].id==first&&moved.tracks[1].out==3&&moved.move_track(first,99,library)==Result::invalid);}}
     for(std::size_t n=0;n<encoded.size();++n)assert(arrangement_decode(encoded.substr(0,n),library,back)!=Result::ok);
     auto rev=routed.revision;target.pad=128;assert(routed.track_instrument(drums,target,library)==Result::invalid&&routed.revision==rev);target.pad=1;target.program_key="";assert(routed.track_instrument(drums,target,library)==Result::invalid);
     target.pad=0;assert(routed.track_instrument(drums,target,library)==Result::ok);assert(arrangement_encode(routed,library).compare(0,5,"AAR6 ")==0);
     assert(library_encode(library)==source);}
    auto canonical=music(original);Id right=99;
    auto serialized=arrangement_encode(song,library);Arrangement restored;
    assert(arrangement_decode(serialized,library,restored)==Result::ok&&arrangement_encode(restored,library)==serialized);
    for(std::size_t n=0;n<serialized.size();++n){auto previous=restored.revision;assert(arrangement_decode(serialized.substr(0,n),library,restored)!=Result::ok&&restored.revision==previous);}
    auto damaged=serialized;damaged[10]=damaged[10]=='0'?'1':'0';assert(arrangement_decode(damaged,library,restored)==Result::invalid);
    assert(arrangement_decode("AAR9 future\n",library,restored)==Result::unsupported);
    assert(song.cut_clip(dclip,9600,library,right)==Result::ok&&song.clips.size()==4);
    PreparedArrangement cut;assert(prepare_arrangement(song,library,7,cut)==Result::ok&&music(cut)==canonical&&!original.matches(7,song,library));
    assert(song.join_clips(dclip,right,library)==Result::ok&&song.clips.size()==3);
    assert(song.cut_clip(sclip,6000,library,right)==Result::ok&&prepare_arrangement(song,library,7,cut)==Result::ok&&music(cut)==canonical);
    for(const auto&n:cut.notes)assert(!(n.pattern==102&&n.native.time==6000));
    assert(song.join_clips(sclip,right,library)==Result::ok);
    assert(song.cut_clip(mclip,12345,library,right)==Result::ok&&prepare_arrangement(song,library,7,cut)==Result::ok&&music(cut)==canonical);
    assert(song.join_clips(mclip,right,library)==Result::ok);
    auto revision=song.revision;auto next=song.next;right=999;
    assert(song.cut_clip(dclip,0,library,right)==Result::invalid&&right==999&&song.next==next&&song.revision==revision);
    assert(song.copy_clip(dclip,drums,0,library,right)==Result::invalid&&right==999&&song.revision==revision);
    assert(song.move_clip(sclip,drums,0,library)==Result::invalid&&song.revision==revision);
    assert(song.song_length(7680,library)==Result::invalid&&song.length==30720);
    Id extra,copy;assert(song.add_track("Variation",library,extra)==Result::ok&&song.copy_clip(dclip,extra,0,library,copy)==Result::ok);
    assert(song.clip_state(copy,true,library)==Result::ok&&prepare_arrangement(song,library,7,cut)==Result::ok&&music(cut)==canonical);
    assert(song.erase_clip(copy,library)==Result::ok);
    assert(song.track_state(drums,true,false,library)==Result::ok&&prepare_arrangement(song,library,7,cut)==Result::ok&&cut.notes.size()==4);
    assert(song.track_state(synth,false,true,library)==Result::ok&&prepare_arrangement(song,library,7,cut)==Result::ok&&cut.notes.size()==2);
    assert(song.track_state(synth,true,true,library)==Result::ok&&prepare_arrangement(song,library,7,cut)==Result::ok&&cut.notes.empty());
    assert(song.track_state(synth,false,false,library)==Result::ok&&song.track_state(drums,false,false,library)==Result::ok);
    assert(prepare_arrangement(song,library,7,cut)==Result::ok&&music(cut)==canonical);
    Library deleted=library;assert(deleted.erase(0)==Result::ok);auto prior=music(cut);
    assert(prepare_arrangement(song,deleted,7,cut)==Result::stale&&music(cut)==prior&&!cut.matches(8,song,library));
    assert(library_encode(library)==source); /* All clip operations are references. */
    Library tiny;add(tiny,1,1,0,36,{note(1,0,120,36)});Arrangement dense;Id track,block;
    assert(dense.song_length(32769,tiny)==Result::ok&&dense.add_track("Dense",tiny,track)==Result::ok&&dense.add_clip(track,1,0,32769,0,tiny,block)==Result::ok);
    assert(prepare_arrangement(dense,tiny,1,cut)==Result::limit&&music(cut)==prior);
    assert(dense.resize_clip(block,32768,tiny)==Result::ok&&prepare_arrangement(dense,tiny,1,cut)==Result::ok&&cut.notes.size()==32768);
    unsigned failures=0;bool success=false;
    for(int point=0;point<256;++point){PreparedArrangement output=original;fail_after=point;
        try{auto result=prepare_arrangement(song,library,7,output);fail_after=-1;assert(result==Result::ok&&music(output)==canonical);success=true;break;}
        catch(const std::bad_alloc&){fail_after=-1;++failures;assert(music(output)==canonical&&output.arrangement_revision==original.arrangement_revision);}
    }assert(success&&failures);
    std::cout<<"PASS arrangement: parallel 2/4/8-bar references, bounded repeated-note preparation, cut/join preserves musical stream and held gates, copy/move/overlap rejection, mute/solo, missing-pattern/project revision rejection, 32768-note limit, "<<failures<<" allocation failures preserve prepared output; Library unchanged. Native playback/UI not connected.\n";
}
