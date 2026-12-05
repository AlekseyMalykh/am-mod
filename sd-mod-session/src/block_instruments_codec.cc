#include "block_instruments.h"
#include <stdexcept>
namespace am_pattern {
namespace {
constexpr std::size_t archive_limit=1048576;
std::uint32_t checksum(const std::string&s){std::uint32_t h=2166136261u;for(unsigned char c:s)h=(h^c)*16777619u;return h;}
void number(std::string&s,std::uint64_t v,unsigned n){for(unsigned i=0;i<n;++i){s+=char(v&255);v>>=8;}}
void string(std::string&s,const std::string&v){number(s,v.size(),4);s+=v;}
void mix(std::string&s,const InstrumentMix&m){number(s,m.output,1);number(s,m.level+1000,2);number(s,m.pan+50,1);}
struct Reader {
    const std::string&data;std::size_t at=0;explicit Reader(const std::string&v):data(v){}
    std::uint64_t number(unsigned n){if(n>data.size()-at)throw std::runtime_error("Truncated instrument archive");std::uint64_t v=0;for(unsigned i=0;i<n;++i)v|=std::uint64_t((unsigned char)data[at++])<<(8*i);return v;}
    std::string string(std::size_t max){auto n=number(4);if(n>max||n>data.size()-at)throw std::runtime_error("Invalid instrument string");auto v=data.substr(at,n);at+=n;return v;}
    InstrumentMix mix(){auto o=number(1),l=number(2),p=number(1);if((o>8&&o!=255)||l<400||l>1060||p>100)throw std::runtime_error("Invalid instrument mix");return InstrumentMix(unsigned(o),int(l)-1000,int(p)-50);}
};
}
std::string block_instruments_encode(const InstrumentArrangement&s,const Library&l){
    if(s.validate(l)!=Result::ok)throw std::runtime_error("Invalid block instruments");
    std::string data;string(data,arrangement_encode(s.layout,l));number(data,s.next_instrument,8);number(data,s.instruments.size(),1);
    for(const auto&i:s.instruments){number(data,i.id,8);string(data,i.name);number(data,i.sound.output,1);for(auto p:i.sound.parameters)number(data,p,1);mix(data,i.mix);}
    number(data,s.sources.size(),1);for(const auto&r:s.sources){number(data,r.first,8);number(data,r.second,8);}
    number(data,s.blocks.size(),2);for(const auto&r:s.blocks){number(data,r.first,8);number(data,r.second.synth,8);string(data,r.second.program_key);number(data,r.second.pad,1);mix(data,r.second.audio_mix);}
    number(data,checksum(data),4);if(data.size()>(archive_limit-6)/2)throw std::runtime_error("Instrument archive limit");
    const char hex[]="0123456789abcdef";std::string text="AAI2 ";text.reserve(data.size()*2+6);for(unsigned char c:data){text+=hex[c>>4];text+=hex[c&15];}text+='\n';return text;
}
Result block_instruments_decode(const std::string&text,const Library&l,InstrumentArrangement&out){
    if(text.compare(0,5,"AAI1 ")&&text.compare(0,5,"AAI2 ")){Arrangement old;auto r=arrangement_decode(text,l,old);return r==Result::ok?migrate_block_instruments(old,l,out):r;}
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
        if(r.at!=data.size())return Result::invalid;
        result=s.validate(l);if(result==Result::ok)out=std::move(s);return result;
    }catch(const std::runtime_error&){return Result::invalid;}
}
}
