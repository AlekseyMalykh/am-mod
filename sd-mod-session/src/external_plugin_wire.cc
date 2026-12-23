#include "external_plugin_wire.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
namespace am_external {
namespace {
constexpr std::size_t limit=4u*1024u*1024u;
std::uint32_t checksum(const unsigned char*p,std::size_t n){std::uint32_t v=2166136261u;for(std::size_t i=0;i<n;++i)v=(v^p[i])*16777619u;return v;}
void integer(std::vector<unsigned char>&b,std::uint64_t v,unsigned n){for(unsigned i=0;i<n;++i){b.push_back(v&255);v>>=8;}}
void string(std::vector<unsigned char>&b,const std::string&s){if(s.size()>4096||s.find('\0')!=std::string::npos)throw std::runtime_error("Invalid plugin text");integer(b,s.size(),4);b.insert(b.end(),s.begin(),s.end());}
void real(std::vector<unsigned char>&b,double v){if(!std::isfinite(v))throw std::runtime_error("Invalid plugin number");std::uint64_t bits;std::memcpy(&bits,&v,8);integer(b,bits,8);}
struct Reader{
 const unsigned char*p;std::size_t n,at=0;
 Reader(const unsigned char*data,std::size_t size):p(data),n(size){}
 std::uint64_t integer(unsigned bytes){if(bytes>n-at)throw 0;std::uint64_t v=0;for(unsigned i=0;i<bytes;++i)v|=(std::uint64_t)p[at++]<<(8*i);return v;}
 std::string string(){auto bytes=integer(4);if(bytes>4096||bytes>n-at)throw 0;std::string s((const char*)p+at,(std::size_t)bytes);at+=(std::size_t)bytes;if(s.find('\0')!=std::string::npos)throw 0;return s;}
 double real(){auto bits=integer(8);double v;std::memcpy(&v,&bits,8);if(!std::isfinite(v))throw 0;return v;}
};
}
std::vector<unsigned char>encode_descriptor(const Descriptor&d){
 if(d.parameters.size()>4096||d.inputs>2||!d.outputs||d.outputs>2||d.id.empty()||d.name.empty())throw std::runtime_error("Invalid plugin descriptor");
 std::vector<unsigned char>b{'A','M','X','P',2};integer(b,d.format==Format::Vst2?0:1,1);
 integer(b,d.instrument,1);integer(b,d.inputs,1);integer(b,d.outputs,1);integer(b,d.latency,4);
 string(b,d.path);string(b,d.id);string(b,d.name);string(b,d.vendor);string(b,d.version);
 if(d.factory_ids.size()>1024)throw std::runtime_error("Too many CLAP factory identities");
 integer(b,d.factory_ids.size(),4);for(const auto&id:d.factory_ids)string(b,id);
 integer(b,d.parameters.size(),4);
 for(const auto&p:d.parameters){integer(b,p.id,4);string(b,p.name);string(b,p.module);real(b,p.minimum);real(b,p.maximum);real(b,p.initial);integer(b,p.stepped,1);integer(b,p.readonly,1);}
 if(b.size()>limit-4)throw std::runtime_error("Plugin descriptor too large");
 integer(b,checksum(b.data(),b.size()),4);return b;
}
bool decode_descriptor(const unsigned char*data,std::size_t size,Descriptor&out)noexcept{
 try{
  if(!data||size<13||size>limit||std::memcmp(data,"AMXP\2",5))return false;
  Reader tail(data,size);tail.at=size-4;if(tail.integer(4)!=checksum(data,size-4))return false;
  Reader r(data,size-4);r.at=5;Descriptor d;auto format=r.integer(1),instrument=r.integer(1);
  if(format>1||instrument>1)return false;
  d.format=format?Format::Clap:Format::Vst2;d.instrument=instrument;
  d.inputs=r.integer(1);d.outputs=r.integer(1);d.latency=r.integer(4);if(d.inputs>2||!d.outputs||d.outputs>2)return false;
  d.path=r.string();d.id=r.string();d.name=r.string();d.vendor=r.string();d.version=r.string();if(d.id.empty()||d.name.empty())return false;
  auto factories=r.integer(4);if(factories>1024)return false;
  for(unsigned i=0;i<factories;++i){auto id=r.string();if(id.empty()||std::find(d.factory_ids.begin(),d.factory_ids.end(),id)!=d.factory_ids.end())return false;d.factory_ids.push_back(std::move(id));}
  auto count=r.integer(4);if(count>4096)return false;d.parameters.reserve((std::size_t)count);
  for(unsigned i=0;i<count;++i){Parameter p;p.id=r.integer(4);p.name=r.string();p.module=r.string();p.minimum=r.real();p.maximum=r.real();p.initial=r.real();auto stepped=r.integer(1),readonly=r.integer(1);
   if(p.maximum<p.minimum||p.initial<p.minimum||p.initial>p.maximum||stepped>1||readonly>1)return false;
   for(const auto&old:d.parameters)if(old.id==p.id)return false;
   p.stepped=stepped;p.readonly=readonly;d.parameters.push_back(p);
  }
  if(r.at!=r.n)return false;
  out=std::move(d);return true;
 }catch(...){return false;}
}
}
