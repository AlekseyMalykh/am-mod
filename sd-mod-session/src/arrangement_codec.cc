#include "arrangement.h"
#include <stdexcept>
#include <cstring>
namespace am_pattern {
namespace {
std::uint32_t sum(const std::string&s){std::uint32_t h=2166136261u;for(unsigned char c:s)h=(h^c)*16777619u;return h;}
void number(std::string&s,std::uint64_t value,unsigned count){for(unsigned i=0;i<count;++i){s+=char(value&255);value>>=8;}}
struct Reader {
    const std::string&data;std::size_t at=0;explicit Reader(const std::string&s):data(s){}
    std::uint64_t number(unsigned n){if(n>data.size()-at)throw std::runtime_error("Truncated arrangement");std::uint64_t v=0;for(unsigned i=0;i<n;++i)v|=std::uint64_t((unsigned char)data[at++])<<(8*i);return v;}
};
}
std::string arrangement_encode(const Arrangement&song,const Library&library){
    if(song.validate(library)!=Result::ok)throw std::runtime_error("Invalid arrangement references");
    bool synths=false,routing=false;for(const auto&t:song.tracks){synths|=t.instrument.synth;routing|=t.instrument.synth||!t.instrument.program_key.empty();}
    bool region_format=false;
    for(const auto &regions:song.automation_regions)region_format|=!regions.empty();
    const auto has_release=[](const std::vector<am_auto_point> &lane){
        for(const auto &point:lane)if(point.curve==AM_AUTO_RELEASE)return true;
        return false;
    };
    for(const auto &lane:song.automation)region_format|=has_release(lane);
    for(const auto &lane:song.plugin_automation)region_format|=has_release(lane.points);
    bool scoped=false;for(const auto &lane:song.plugin_automation)scoped|=lane.target.kind>=AM_AUTO_SYNTH_MIX;
    bool row_format=scoped||!song.row_order.empty()||song.automation_curve_muted;
    for(const auto &regions:song.automation_regions)
        for(const auto &region:regions)row_format|=region.muted!=0;
    region_format|=row_format;
    const bool mute_format=region_format||song.automation_muted!=0;
    const bool plugins=mute_format||!song.plugin_automation.empty();
    bool automated=plugins,has_steps=false,builtins=mute_format;
    for (const auto &lane : song.plugin_automation) builtins|=lane.target.kind!=AM_AUTO_EXTERNAL;
    for (const auto &lane : song.automation) {
        automated |= !lane.empty();
        for (const auto &point : lane) has_steps |= point.curve == AM_AUTO_STEP;
    }
    bool normalized=automated;for(const auto&c:song.clips)normalized|=c.audio_edit.normalize!=0||(!c.audio_asset.empty()&&c.audio_rate!=44100);
    bool edited=normalized;for(const auto&c:song.clips)edited|=c.audio_edit.end!=0;
    bool frozen=edited;for(const auto&c:song.clips)frozen|=c.frozen_from!=0;
    bool has_tempo=frozen||!song.tempo.empty();for(const auto&c:song.clips)has_tempo|=c.source_bpm!=0;
    bool mix=has_tempo;for(const auto&t:song.tracks)mix|=t.out!=255||t.level||t.pan;if(mix)synths=routing=true;
    std::string data;number(data,song.next,8);number(data,song.revision,8);number(data,song.length,8);number(data,song.tracks.size(),1);number(data,song.clips.size(),2);
    for(const auto&t:song.tracks){number(data,t.id,8);number(data,t.muted,1);number(data,t.solo,1);number(data,t.name.size(),1);data+=t.name;if(synths)number(data,t.instrument.synth,1);if(t.instrument.synth){number(data,t.instrument.output,1);for(auto p:t.instrument.parameters)number(data,p,1);}else if(routing){number(data,t.instrument.program_key.size(),1);data+=t.instrument.program_key;number(data,t.instrument.pad,1);}if(mix){number(data,t.out,1);number(data,std::uint64_t(t.level+1000),2);number(data,std::uint64_t(t.pan+50),1);}}
    bool audio=false;for(const auto&c:song.clips)audio|=!c.audio_asset.empty();
    bool ranged=false;for(const auto&c:song.clips)if(!c.audio_asset.empty())ranged|=c.offset||c.audio_ticks!=c.length;
    for(const auto&c:song.clips){if(audio||routing)number(data,!c.audio_asset.empty(),1);number(data,c.id,8);number(data,c.track,8);number(data,c.pattern,8);number(data,c.start,8);number(data,c.length,8);number(data,c.offset,8);number(data,c.muted,1);if(has_tempo){std::uint64_t bits;std::memcpy(&bits,&c.source_bpm,8);number(data,bits,8);}if(audio&&!c.audio_asset.empty()){number(data,c.audio_frames,8);if(ranged||routing)number(data,c.audio_ticks,8);number(data,c.audio_rate,4);number(data,c.audio_pad,1);number(data,c.audio_sources,1);number(data,c.audio_tap,1);number(data,c.audio_asset.size(),1);data+=c.audio_asset;}}
    if(frozen)for(const auto&c:song.clips){number(data,c.frozen_from,8);number(data,c.frozen_was_muted,1);}
    if(edited)for(const auto&c:song.clips){const auto&e=c.audio_edit;number(data,e.first,8);number(data,e.end,8);number(data,e.span,8);number(data,e.fade_in,4);number(data,e.fade_out,4);number(data,e.pitch+2400,2);number(data,e.gain+1000,2);number(data,e.warp,1);number(data,e.reverse,1);number(data,e.crossfade,1);number(data,e.curve,1);if(normalized)number(data,e.normalize,1);}
    if(has_tempo){number(data,song.tempo.size(),1);for(const auto&p:song.tempo){number(data,p.tick,8);std::uint64_t bits;std::memcpy(&bits,&p.bpm,8);number(data,bits,8);number(data,p.curve,1);}}
    auto write_lane=[&](const std::vector<am_auto_point> &lane) {
        number(data, lane.size(), 2);
        for (const auto &point : lane) {
            std::uint32_t bits;
            std::memcpy(&bits, &point.value, sizeof bits);
            // AARC uses bit 31 for Step. AARG also uses bit 30 for Release.
            static_assert(library_tick_limit < (UINT64_C(1) << 30), "Automation tick width");
            number(data, point.tick | (point.curve==AM_AUTO_RELEASE ? UINT64_C(1)<<30 : std::uint64_t(point.curve)<<31), 4);
            number(data, bits, 4);
        }
    };
    if (automated) for (const auto &lane : song.automation) write_lane(lane);
    if (plugins) {
        number(data,song.plugin_automation.size(),1);
        for (const auto &lane : song.plugin_automation) {
            const auto &target=lane.target;
            const auto size=std::strlen(target.label);
            if (builtins) number(data,target.kind,1);
            number(data,target.instance,8);
            number(data,target.parameter,2);
            number(data,size,1);
            data.append(target.label,size);
            write_lane(lane.points);
        }
    }
    if(mute_format)number(data,song.automation_muted,4);
    if(region_format)for(const auto &regions:song.automation_regions){
        number(data,regions.size(),1);
        for(const auto &r:regions){
            number(data,r.start,4);number(data,r.end,4);number(data,r.kind,1);
            if(row_format)number(data,r.muted,1);
            if(r.kind==AM_AUTO_REGION_LFO){
                number(data,r.shape,1);number(data,r.period,2);number(data,r.phase,1);
                number(data,r.offset,2);number(data,r.centre,1);number(data,r.depth,1);
            }
        }
    }
    if(row_format){
        number(data,song.automation_curve_muted,4);
        number(data,song.row_order.size(),1);
        for(const auto &key:song.row_order){number(data,key.track,8);number(data,key.lane,1);}
    }
    number(data,sum(data),4);const char hex[]="0123456789abcdef";std::string out=scoped?"AARI ":row_format?"AARH ":region_format?"AARG ":mute_format?"AARF ":builtins?"AARE ":plugins?"AARD ":has_steps?"AARC ":automated?"AARB ":normalized?"AARA ":edited?"AAR9 ":frozen?"AAR8 ":has_tempo?"AAR7 ":mix?"AAR6 ":synths?"AAR5 ":routing?"AAR4 ":ranged?"AAR3 ":audio?"AAR2 ":"AAR1 ";out.reserve(data.size()*2+6);
    for(unsigned char c:data){out+=hex[c>>4];out+=hex[c&15];}out+='\n';return out;
}
Result arrangement_decode(const std::string&text,const Library&library,Arrangement&out){
    bool row_format=!text.compare(0,5,"AARI ")||!text.compare(0,5,"AARH ");
    bool region_format=row_format||!text.compare(0,5,"AARG ");
    bool mute_format=region_format||!text.compare(0,5,"AARF ");
    bool builtins=mute_format||!text.compare(0,5,"AARE ");
    bool plugins=builtins||!text.compare(0,5,"AARD ");
    bool has_steps=plugins||!text.compare(0,5,"AARC ");
    bool automated=has_steps||!text.compare(0,5,"AARB ");
    bool normalized=automated||!text.compare(0,5,"AARA ");bool edited=normalized||!text.compare(0,5,"AAR9 ");bool frozen=edited||!text.compare(0,5,"AAR8 ");bool has_tempo=frozen||!text.compare(0,5,"AAR7 ");bool mix=has_tempo||!text.compare(0,5,"AAR6 ");bool synths=mix||!text.compare(0,5,"AAR5 ");bool routing=synths||!text.compare(0,5,"AAR4 ");bool ranged=routing||!text.compare(0,5,"AAR3 ");bool audio=ranged||!text.compare(0,5,"AAR2 ");
    if(!audio&&text.compare(0,5,"AAR1 "))return Result::unsupported;
    if(text.size()<6||text.size()>524288||(text.size()-6)%2||text.back()!='\n')return Result::invalid;
    auto hex=[](unsigned char c)->int{if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;return -1;};
    try{
        std::string data;data.reserve((text.size()-6)/2);
        for(std::size_t i=5;i+1<text.size()-1;i+=2){int a=hex(text[i]),b=hex(text[i+1]);if(a<0||b<0)return Result::invalid;data+=char(a*16+b);}
        if(data.size()<4)return Result::invalid;
        Reader tail(data);tail.at=data.size()-4;auto checksum=tail.number(4);data.resize(data.size()-4);if(sum(data)!=checksum)return Result::invalid;
        Reader r(data);Arrangement song;song.next=r.number(8);song.revision=r.number(8);auto length=r.number(8),tracks=r.number(1),clips=r.number(2);
        if(length>INT64_MAX||tracks>arrangement_track_limit||clips>arrangement_clip_limit)return Result::invalid;
        song.length=std::int64_t(length);
        for(unsigned i=0;i<tracks;++i){ArrangementTrack t;t.id=r.number(8);auto muted=r.number(1),solo=r.number(1),n=r.number(1);if(muted>1||solo>1||n>31)return Result::invalid;t.muted=muted;t.solo=solo;for(unsigned j=0;j<n;++j)t.name+=char(r.number(1));if(synths){auto flag=r.number(1);if(flag>1)return Result::invalid;t.instrument.synth=flag;}if(t.instrument.synth){t.instrument.output=r.number(1);for(auto&p:t.instrument.parameters)p=r.number(1);}else if(routing){auto bytes=r.number(1);if(bytes>=128)return Result::invalid;for(unsigned j=0;j<bytes;++j)t.instrument.program_key+=char(r.number(1));t.instrument.pad=r.number(1);}if(mix){auto o=r.number(1),lv=r.number(2),pn=r.number(1);if((o>8&&o!=255)||lv<400||lv>1060||pn>100)return Result::invalid;t.out=unsigned(o);t.level=int(lv)-1000;t.pan=int(pn)-50;}else t.out=255;song.tracks.push_back(t);}
        for(unsigned i=0;i<clips;++i){ArrangementClip c;auto is_audio=audio?r.number(1):0;if(is_audio>1)return Result::invalid;c.id=r.number(8);c.track=r.number(8);c.pattern=r.number(8);auto start=r.number(8),n=r.number(8),offset=r.number(8),muted=r.number(1);
            if(start>INT64_MAX||n>INT64_MAX||offset>INT64_MAX||muted>1)return Result::invalid;
            c.start=std::int64_t(start);c.length=std::int64_t(n);c.offset=std::int64_t(offset);c.muted=muted;if(has_tempo){auto bits=r.number(8);std::memcpy(&c.source_bpm,&bits,8);}if(is_audio){c.audio_frames=r.number(8);auto ticks=ranged?r.number(8):n;if(ticks>INT64_MAX)return Result::invalid;c.audio_ticks=(int64_t)ticks;c.audio_rate=r.number(4);c.audio_pad=r.number(1);c.audio_sources=r.number(1);c.audio_tap=r.number(1);auto size=r.number(1);if(!size||size>127)return Result::invalid;for(unsigned j=0;j<size;++j)c.audio_asset+=char(r.number(1));}song.clips.push_back(c);}
        if(frozen)for(auto&c:song.clips){c.frozen_from=r.number(8);auto m=r.number(1);if(m>1)return Result::invalid;c.frozen_was_muted=m;}
        if(edited)for(auto&c:song.clips){auto&e=c.audio_edit;e.first=r.number(8);e.end=r.number(8);auto span=r.number(8);if(span>INT64_MAX)return Result::invalid;e.span=(int64_t)span;e.fade_in=r.number(4);e.fade_out=r.number(4);auto pitch=r.number(2),gain=r.number(2);if(pitch>4800||gain<400||gain>1120)return Result::invalid;e.pitch=int(pitch)-2400;e.gain=int(gain)-1000;e.warp=r.number(1);e.reverse=r.number(1);e.crossfade=r.number(1);e.curve=r.number(1);if(normalized)e.normalize=r.number(1);}
        if(has_tempo){auto count=r.number(1);if(count>128)return Result::invalid;for(unsigned i=0;i<count;++i){am_arrange_tempo_point p;auto tick=r.number(8),bits=r.number(8);if(tick>INT64_MAX)return Result::invalid;p.tick=(std::int64_t)tick;std::memcpy(&p.bpm,&bits,8);p.curve=r.number(1);song.tempo.push_back(p);}}
        auto read_lane=[&](std::vector<am_auto_point> &lane) {
            const auto count = r.number(2);
            if (count > AM_AUTO_POINT_LIMIT) throw std::runtime_error("Invalid automation point count");
            lane.reserve(count);
            for (unsigned i = 0; i < count; ++i) {
                const auto encoded = r.number(4);
                const auto bits = static_cast<std::uint32_t>(r.number(4));
                const auto tick = region_format ? encoded & 0x3fffffffu : has_steps ? encoded & 0x7fffffffu : encoded;
                const auto curve = region_format && (encoded & 0x40000000u) ?
                    unsigned(AM_AUTO_RELEASE) : has_steps ? static_cast<unsigned>(encoded >> 31) : unsigned(AM_AUTO_LINEAR);
                am_auto_point point{static_cast<std::int64_t>(tick), 0, curve};
                std::memcpy(&point.value, &bits, sizeof bits);
                lane.push_back(point);
            }
        };
        if (automated) for (auto &lane : song.automation) read_lane(lane);
        if (plugins) {
            const auto count=r.number(1);
            if (count>AM_AUTO_PLUGIN_LANES) return Result::invalid;
            for (unsigned i=0;i<count;++i) {
                PluginAutomationLane lane;
                auto &target=lane.target;
                if (builtins) target.kind=r.number(1);
                target.instance=r.number(8);
                target.parameter=r.number(2);
                const auto size=r.number(1);
                if (!size||size>=sizeof target.label) return Result::invalid;
                for (unsigned j=0;j<size;++j) {
                    target.label[j]=char(r.number(1));
                    if (!target.label[j]) return Result::invalid;
                }
                read_lane(lane.points);
                song.plugin_automation.push_back(std::move(lane));
            }
        }
        if(mute_format)song.automation_muted=static_cast<std::uint32_t>(r.number(4));
        if(region_format)for(auto &regions:song.automation_regions){
            const auto count=r.number(1);
            if(count>AM_AUTO_REGION_LIMIT)return Result::invalid;
            for(unsigned i=0;i<count;++i){
                am_auto_region region{};
                region.start=r.number(4);region.end=r.number(4);region.kind=r.number(1);
                if(row_format)region.muted=r.number(1);
                if(region.kind==AM_AUTO_REGION_LFO){
                    region.shape=r.number(1);region.period=r.number(2);region.phase=r.number(1);
                    region.offset=r.number(2);region.centre=r.number(1);region.depth=r.number(1);
                }
                regions.push_back(region);
            }
        }
        if(row_format){
            song.automation_curve_muted=r.number(4);
            const auto count=r.number(1);
            if(count>AM_ARRANGE_ROW_LIMIT)return Result::invalid;
            for(unsigned i=0;i<count;++i)song.row_order.push_back({r.number(8),unsigned(r.number(1))});
        }
        if(r.at!=data.size())return Result::invalid;
        Result result=song.validate(library);if(result!=Result::ok)return result;out=std::move(song);return Result::ok;
    }catch(const std::runtime_error&){return Result::invalid;}
}
}

