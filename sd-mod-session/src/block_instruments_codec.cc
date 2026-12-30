#include "block_instruments.h"
#include <stdexcept>
#include <cstring>
namespace am_pattern {
namespace {
constexpr std::size_t archive_limit=1048576;
std::uint32_t checksum(const std::string&s){std::uint32_t h=2166136261u;for(unsigned char c:s)h=(h^c)*16777619u;return h;}
void number(std::string&s,std::uint64_t v,unsigned n){for(unsigned i=0;i<n;++i){s+=char(v&255);v>>=8;}}
void real(std::string&s,float v){std::uint32_t bits;std::memcpy(&bits,&v,4);number(s,bits,4);}
void real(std::string&s,double v){std::uint64_t bits;std::memcpy(&bits,&v,8);number(s,bits,8);}
void string(std::string&s,const std::string&v){number(s,v.size(),4);s+=v;}
void mix(std::string&s,const InstrumentMix&m){number(s,m.output,1);number(s,m.level+1000,2);number(s,m.pan+50,1);}
struct Reader {
    const std::string&data;std::size_t at=0;explicit Reader(const std::string&v):data(v){}
    std::uint64_t number(unsigned n){if(n>data.size()-at)throw std::runtime_error("Truncated instrument archive");std::uint64_t v=0;for(unsigned i=0;i<n;++i)v|=std::uint64_t((unsigned char)data[at++])<<(8*i);return v;}
    std::string string(std::size_t max){auto n=number(4);if(n>max||n>data.size()-at)throw std::runtime_error("Invalid instrument string");auto v=data.substr(at,n);at+=n;return v;}
    float real32(){std::uint32_t bits=number(4);float v;std::memcpy(&v,&bits,4);return v;}
    double real64(){auto bits=number(8);double v;std::memcpy(&v,&bits,8);return v;}
    InstrumentMix mix(){auto o=number(1),l=number(2),p=number(1);if((o>8&&o!=255)||l<400||l>1060||p>100)throw std::runtime_error("Invalid instrument mix");return InstrumentMix(unsigned(o),int(l)-1000,int(p)-50);}
};
}
std::string block_instruments_encode(const InstrumentArrangement&s,const Library&l){
    if(s.validate(l)!=Result::ok)throw std::runtime_error("Invalid block instruments");
    std::string data;string(data,arrangement_encode(s.layout,l));number(data,s.next_instrument,8);number(data,s.instruments.size(),1);
    for(const auto&i:s.instruments){number(data,i.id,8);string(data,i.name);number(data,i.sound.output,1);for(auto p:i.sound.parameters)number(data,p,1);mix(data,i.mix);}
    number(data,s.sources.size(),1);for(const auto&r:s.sources){number(data,r.first,8);number(data,r.second,8);}
    number(data,s.blocks.size(),2);for(const auto&r:s.blocks){number(data,r.first,8);number(data,r.second.synth,8);string(data,r.second.program_key);number(data,r.second.pad,1);mix(data,r.second.audio_mix);}
    bool shared=false,direct=false;for(const auto&i:s.instruments){shared|=i.follow_input;direct|=i.direct_output;}
    bool external=false;
    bool channels=shared;for(const auto&i:s.instruments){channels|=i.mute||i.solo||i.fx_bypass||i.fx.count;for(unsigned k=0;k<i.fx.count;++k)external|=i.fx.stage[k].kind==FX_STAGE_EXTERNAL;}
    bool slots=s.synth_slots_initialized||!s.synth_outputs.empty();for(auto id:s.synth_slots)slots|=id!=0;
    if(slots){external=true;channels=true;}
    if(external)shared=true;
    if(channels){number(data,s.instruments.size(),1);for(const auto&i:s.instruments){number(data,i.id,8);number(data,i.mute,1);number(data,i.solo,1);number(data,i.fx_bypass,1);number(data,i.fx.count,1);
        for(unsigned n=0;n<i.fx.count;++n){const auto&f=i.fx.stage[n];number(data,f.kind,1);number(data,f.bypass,1);
            if(f.kind==FX_STAGE_EQ){number(data,f.eq.count,1);number(data,f.eq.bypass,1);real(data,f.eq.output_db);for(unsigned b=0;b<f.eq.count;++b){const auto&v=f.eq.band[b];real(data,v.hz);real(data,v.gain_db);real(data,v.q);number(data,v.type,1);number(data,v.enabled,1);}}
            else {number(data,f.native_id,4);for(auto p:f.parameter)real(data,p);if(f.kind==FX_STAGE_EXTERNAL)number(data,f.external_state,8);}
        }
    }}
    if(shared){number(data,s.instruments.size(),1);for(const auto&i:s.instruments){number(data,i.id,8);number(data,unsigned(i.follow_input)|(unsigned(i.direct_output)<<1),1);}}
    if(slots)for(auto id:s.synth_slots)number(data,id,8);
    if(slots){number(data,s.synth_outputs.size(),1);for(const auto&r:s.synth_outputs){number(data,r.first,8);number(data,r.second,1);}}
    number(data,checksum(data),4);if(data.size()>(archive_limit-6)/2)throw std::runtime_error("Instrument archive limit");
    const char hex[]="0123456789abcdef";std::string text=slots?"AAI7 ":external?"AAI6 ":direct?"AAI5 ":shared?"AAI4 ":channels?"AAI3 ":"AAI2 ";text.reserve(data.size()*2+6);for(unsigned char c:data){text+=hex[c>>4];text+=hex[c&15];}text+='\n';return text;
}
Result block_instruments_decode(const std::string&text,const Library&l,InstrumentArrangement&out){
    const bool slots=!text.compare(0,5,"AAI7 "),external=slots||!text.compare(0,5,"AAI6 "),direct=external||!text.compare(0,5,"AAI5 "),shared=direct||!text.compare(0,5,"AAI4 ");
    if(text.compare(0,5,"AAI1 ")&&text.compare(0,5,"AAI2 ")&&text.compare(0,5,"AAI3 ")&&!shared){Arrangement old;auto r=arrangement_decode(text,l,old);return r==Result::ok?migrate_block_instruments(old,l,out):r;}
    if(text.size()<6||text.size()>archive_limit||(text.size()-6)%2||text.back()!='\n')return Result::invalid;
    auto hex=[](unsigned char c)->int{return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;};
    try {std::string data;data.reserve((text.size()-6)/2);for(std::size_t i=5;i+1<text.size()-1;i+=2){auto a=hex(text[i]),b=hex(text[i+1]);if(a<0||b<0)return Result::invalid;data+=char(a*16+b);}
        if(data.size()<4)return Result::invalid;
        Reader tail(data);tail.at=data.size()-4;auto sum=tail.number(4);data.resize(data.size()-4);if(checksum(data)!=sum)return Result::invalid;
        Reader r(data);InstrumentArrangement s;auto layout=r.string(524288);auto result=arrangement_decode(layout,l,s.layout);if(result!=Result::ok)return result;
        s.next_instrument=r.number(8);auto count=r.number(1);if(count>8)return Result::limit;
        for(unsigned n=0;n<count;++n){SynthInstrument i;i.id=r.number(8);i.name=r.string(31);i.sound.synth=true;i.sound.output=r.number(1);for(auto&p:i.sound.parameters)p=r.number(1);i.mix=r.mix();s.instruments.push_back(i);}
        count=r.number(1);if(count>arrangement_track_limit)return Result::limit;
        for(unsigned n=0;n<count;++n){auto row=r.number(8),id=r.number(8);if(!s.sources.emplace(row,id).second)return Result::invalid;}
        count=r.number(2);if(count>arrangement_clip_limit)return Result::limit;
        for(unsigned n=0;n<count;++n){auto id=r.number(8);BlockInstrument b;b.synth=r.number(8);b.program_key=r.string(127);b.pad=r.number(1);b.audio_mix=r.mix();if(!s.blocks.emplace(id,b).second)return Result::invalid;}
        if(!text.compare(0,5,"AAI3 ")||shared){count=r.number(1);if(count!=s.instruments.size())return Result::invalid;
            for(unsigned n=0;n<count;++n){auto id=r.number(8);if(s.instruments[n].id!=id)return Result::invalid;auto&i=s.instruments[n];i.mute=r.number(1);i.solo=r.number(1);i.fx_bypass=r.number(1);i.fx.count=r.number(1);if(i.fx.count>FX_CHAIN_MAX)return Result::invalid;
                for(unsigned k=0;k<i.fx.count;++k){auto&f=i.fx.stage[k];f.kind=r.number(1);f.bypass=r.number(1);
                    if(f.kind==FX_STAGE_EQ){f.eq.count=r.number(1);f.eq.bypass=r.number(1);f.eq.output_db=r.real64();if(f.eq.count>FX_EQ_MAX_BANDS)return Result::invalid;for(unsigned b=0;b<f.eq.count;++b){auto&v=f.eq.band[b];v.hz=r.real64();v.gain_db=r.real64();v.q=r.real64();v.type=r.number(1);v.enabled=r.number(1);}}
                    else if(f.kind==FX_STAGE_NATIVE||f.kind==FX_STAGE_SIDECHAIN||(external&&f.kind==FX_STAGE_EXTERNAL)){f.native_id=r.number(4);for(auto&p:f.parameter)p=r.real32();if(f.kind==FX_STAGE_EXTERNAL)f.external_state=r.number(8);}else return Result::invalid;
                }
            }
        }
        if(shared){count=r.number(1);if(count!=s.instruments.size())return Result::invalid;for(auto&i:s.instruments){
            if(r.number(8)!=i.id)return Result::invalid;
            auto flags=r.number(1);if(flags>(direct?3u:1u))return Result::invalid;
            i.follow_input=(flags&1)!=0;i.direct_output=(flags&2)!=0;
        }}
        if(slots){s.synth_slots_initialized=true;for(auto&id:s.synth_slots)id=r.number(8);
         /* Foundation-only local AAI7 had owners but no track output table. */
         if(r.at<data.size()){count=r.number(1);if(count>arrangement_track_limit)return Result::limit;
          for(unsigned n=0;n<count;++n){auto row=r.number(8);auto slot=r.number(1);if(!s.synth_outputs.emplace(row,unsigned(slot)).second)return Result::invalid;}}
        }
        if(r.at!=data.size())return Result::invalid;
        result=s.validate(l);if(result==Result::ok)out=std::move(s);return result;
    }catch(const std::runtime_error&){return Result::invalid;}
}
}
