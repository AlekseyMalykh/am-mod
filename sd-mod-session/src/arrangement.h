#ifndef AM_ARRANGEMENT_H
#define AM_ARRANGEMENT_H
#include "pattern_library.h"
#include "arrange_tempo_map.h"
#include "arrange_automation.h"
namespace am_pattern {
/* Value model on the control owner. No native pointers, transport thread,
 * audio callback or native Sequence mutations. Pattern IDs refer to Library. */
constexpr unsigned arrangement_track_limit=32,arrangement_clip_limit=512;
/* Empty program_key inherits every original pattern route. Explicit pad routing
 * changes the playback destination only; recorded note/row identity is retained. */
struct TrackInstrument {std::string program_key;unsigned pad=0;bool synth=false;unsigned output=0;std::array<unsigned char,36>parameters{};};
struct ArrangementTrack {Id id=0;std::string name;bool muted=false,solo=false;TrackInstrument instrument;
    /* Row mix for audio blocks: out 0 Master Direct, 1..8 Mixer A-H, 255 legacy route of the source pad;
     * level dB*10 (-600 = off), pan -50..50. Not part of Undo; stored as AAR6. */
    unsigned out=0;int level=0,pan=0;};
struct AudioClipEdit {
    /* end==0 means the unchanged legacy source. span is the canonical edited
     * sound in ticks; clip.offset/length select a view, so Chop shares one
     * transformation and never duplicates fades or restarts spectral phase. */
    std::uint64_t first=0,end=0;std::int64_t span=0;
    std::uint32_t fade_in=0,fade_out=0; /* output samples at 44100 Hz */
    int pitch=0,gain=0; /* cents and dB*10 */
    unsigned warp=0,reverse=0,crossfade=0,curve=0,normalize=0;
    bool operator==(const AudioClipEdit&o)const{return first==o.first&&end==o.end&&span==o.span&&fade_in==o.fade_in&&fade_out==o.fade_out&&pitch==o.pitch&&gain==o.gain&&warp==o.warp&&reverse==o.reverse&&crossfade==o.crossfade&&curve==o.curve&&normalize==o.normalize;}
    bool operator!=(const AudioClipEdit&o)const{return !(*this==o);}
};
struct ArrangementClip {
    Id id=0,track=0,pattern=0;
    std::int64_t start=0,length=0,offset=0;
    bool muted=false;
    double source_bpm=0; /* Captured sequence tempo; never a playback override. */
    /* Audio is backed by a project sample assigned to a reserved free pad.
     * asset is a stable take identity, not an absolute SD mount path. */
    std::string audio_asset;
    std::uint64_t audio_frames=0;
    std::int64_t audio_ticks=0;
    unsigned audio_rate=0,audio_pad=0,audio_sources=0,audio_tap=0;
    AudioClipEdit audio_edit;
    /* AAR8: replacement audio owns a reversible link to the muted MIDI.
     * The original clip and its instrument binding remain in the project. */
    Id frozen_from=0;
    bool frozen_was_muted=false;
};
struct PluginAutomationLane {
    am_auto_plugin_target target{};
    std::vector<am_auto_point> points;
};
struct Arrangement {
    Id next=1;std::uint64_t revision=1;
    std::int64_t length=30720; /* Eight 4/4 bars initially; all data is ticks. */
    std::vector<ArrangementTrack>tracks;std::vector<ArrangementClip>clips;
    /* Empty in legacy songs: inherit the selected sequence until explicitly set. */
    std::vector<am_arrange_tempo_point>tempo;
    std::array<std::vector<am_auto_point>, AM_AUTO_MIX_LANES> automation;
    std::vector<PluginAutomationLane> plugin_automation;
    std::uint32_t automation_muted = 0;
    std::uint32_t automation_curve_muted = 0;
    std::vector<am_arrange_row_key> row_order;
    std::array<std::vector<am_auto_region>, AM_AUTO_MIX_LANES+AM_AUTO_PLUGIN_LANES> automation_regions;
    Result validate(const Library&)const;
    Result add_track(const std::string&,const Library&,Id&);
    Result add_clip(Id,Id,std::int64_t,std::int64_t,std::int64_t,const Library&,Id&);
    Result copy_clip(Id,Id,std::int64_t,const Library&,Id&);
    Result move_clip(Id,Id,std::int64_t,const Library&);
    Result resize_clip(Id,std::int64_t,const Library&);
    Result edit_clip(Id,Id,std::int64_t,std::int64_t,const Library&);
    Result rebind_clip(Id,Id,const Library&);
    Result cut_clip(Id,std::int64_t,const Library&,Id&);
    Result join_clips(Id,Id,const Library&);
    Result erase_clip(Id,const Library&);
    Result erase_track(Id,const Library&);
    Result track_state(Id,bool,bool,const Library&);
    Result move_track(Id,unsigned,const Library&);
    Result track_instrument(Id,const TrackInstrument&,const Library&);
    Result clip_state(Id,bool,const Library&);
    Result song_length(std::int64_t,const Library&);
};
struct InstrumentTarget {std::string program_key;unsigned pad=0,source_note=0;bool explicit_program=false;Id synth_track=0;};
struct ScheduledNote {
    step_event native{};
    Id track=0,clip=0,pattern=0,event=0;
    std::uint64_t cycle=0;unsigned target=0,track_order=0,source_pad=128;
};
struct PreparedArrangement {
    std::uint64_t project_epoch=0,arrangement_revision=0,library_revision=0;
    std::int64_t length=0;
    std::vector<InstrumentTarget>targets;std::vector<ScheduledNote>notes;
    bool matches(std::uint64_t,const Arrangement&,const Library&)const;
};
/* Bounded preparation, before playback on the control owner. Emits note
 * onsets in [clip.start,clip.end); preserves gates beyond a clip boundary.
 * No sample seek/retrigger for a gate whose onset precedes the clip window.
 * Failure/exception preserves the previous prepared output. */
Result prepare_arrangement(const Arrangement&,const Library&,std::uint64_t,PreparedArrangement&);
std::string arrangement_encode(const Arrangement&,const Library&);
Result arrangement_decode(const std::string&,const Library&,Arrangement&);
}
#endif
