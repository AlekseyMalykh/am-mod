#include "arrange_sampler_native_project_routes.h"
#include <algorithm>
#include <cstring>
#include <limits>

namespace am_pattern {
namespace {
// Static evidence: ELF RELATIVE relocations at vptr-8 point to the named RTTI;
// primary vtable offset-to-top is zero. See accompanying ABI note.
constexpr std::uintptr_t project_vptr=0x6ecc648;
constexpr std::uintptr_t pool_vptr=0x6dbd208;
constexpr std::uintptr_t track_vptr=0x6ecf118;
constexpr std::uintptr_t drum_vptr=0x6ec6860;
constexpr std::uintptr_t audio_vptr=0x6ec4c80;
constexpr std::uintptr_t midi_vptr=0x6ec95f8;
constexpr std::uintptr_t accessor=0x2925db0;
const unsigned char accessor_code[]={0x5f,0x24,0x03,0xd5,0x00,0x60,0x01,0x91,0xc0,0x03,0x5f,0xd6};
static_assert(sizeof(void*)==8,"Pinned 64-bit native ABI");
bool aligned(std::uintptr_t p){return p && !(p&7u);}
bool valid(const SamplerNativeProjectRead& s){
    return s.epoch && s.lease_valid && s.lease_valid(s.lease_context,s.epoch);
}
bool bytes(const SamplerNativeProjectRead& s,std::uintptr_t p,std::size_t off,void* dst,std::size_t n){
    const auto max=std::numeric_limits<std::uintptr_t>::max();
    if(!p || !n || off>max-p || n-1>max-(p+off) || !valid(s)) return false;
    return s.read(s.read_context,p+off,dst,n) && valid(s);
}
template<class T> bool field(const SamplerNativeProjectRead& s,std::uintptr_t p,std::size_t off,T& dst){
    return bytes(s,p,off,&dst,sizeof dst);
}
bool type(const SamplerNativeProjectRead& s,std::uintptr_t p,std::uintptr_t expected){
    std::uintptr_t v=0;
    return aligned(p) && field(s,p,0,v) && v==s.image+expected;
}
bool key(const SamplerNativeProjectRead& s,std::uintptr_t program,std::string& out){
    std::uintptr_t p=0;
    if(!field(s,program,0xdc8,p)||!p) return false;
    char data[128];
    for(std::size_t i=0;i<sizeof data;++i){
        if(!field(s,p,i,data[i])) return false;
        if(!data[i]){
            if(!i) return false;
            out.assign(data,i);
            return out!=unassigned_program_key;
        }
    }
    return false;
}
}
bool arrange_sampler_prepare_native_project_routes(const SamplerNativeProjectRead& s,
    SamplerProjectRoutes& index) noexcept {
    try {
        if(!s.read || !s.image || s.image>std::numeric_limits<std::uintptr_t>::max()-track_vptr || !valid(s)) return false;
        unsigned char sig[sizeof accessor_code];
        if(!bytes(s,s.image,accessor,sig,sizeof sig) || std::memcmp(sig,accessor_code,sizeof sig)) return false;
        const auto project=reinterpret_cast<std::uintptr_t>(s.project);
        std::uintptr_t pool=0,begin=0,end=0;
        if(!type(s,project,project_vptr) || !field(s,project,0x1288,pool) || !type(s,pool,pool_vptr) ||
           !field(s,pool,0x60,begin) || !field(s,pool,0x68,end) ||
           !aligned(begin) || !aligned(end) || end<=begin || (end-begin)/8>max_routes) return false;
        std::vector<SamplerProjectRoute> entries;
        std::vector<std::uintptr_t> seen;
        entries.reserve((end-begin)/8); seen.reserve((end-begin)/8);
        for(auto at=begin;at<end;at+=8){
            std::uintptr_t track=0,program=0,v=0;
            if(!field(s,at,0,track) || !type(s,track,track_vptr) ||
               std::find(seen.begin(),seen.end(),track)!=seen.end() ||
               !field(s,track,0xbb8,program)) return false;
            seen.push_back(track);
            if(!program) continue;
            if(!aligned(program) || !field(s,program,0,v)) return false;
            if(v==s.image+audio_vptr || v==s.image+midi_vptr) continue;
            if(v!=s.image+drum_vptr) return false;
            SamplerProjectRoute entry;
            if(!key(s,program,entry.key)) return false;
            entry.track=reinterpret_cast<void*>(track);
            entry.program=reinterpret_cast<void*>(program);
            entries.push_back(std::move(entry));
        }
        // Detect changed vector metadata; NOT a substitute for a real lease.
        std::uintptr_t pool2=0,b2=0,e2=0;
        if(entries.empty() || !field(s,project,0x1288,pool2) || pool2!=pool ||
           !field(s,pool,0x60,b2) || !field(s,pool,0x68,e2) || b2!=begin || e2!=end || !valid(s)) return false;
        return index.prepare(s.epoch,entries.data(),entries.size(),s.lease_valid,s.lease_context);
    }catch(...){return false;}
}
}
