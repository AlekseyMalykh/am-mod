#include "arrange_pad_native.h"
#include <cstring>
namespace am_pattern {namespace {
template<class T>T field(const void*p,unsigned o){T v;std::memcpy(&v,(const char*)p+o,sizeof v);return v;}
bool mapping(void*ctx,unsigned pad,unsigned*note){auto&v=*static_cast<ArrangePadNativeView*>(ctx);if(pad>=128||!note)return false;int n=field<int>(v.program,0x12a8+pad*4);if(n<0||n>=128||field<int>(v.program,0x14a8+unsigned(n)*4)!=int(pad))return false;*note=unsigned(n);return true;}
bool contains(void*ctx,std::uintptr_t voice){auto&v=*static_cast<ArrangePadNativeView*>(ctx);auto begin=field<std::uintptr_t>(v.program,0x2838),end=field<std::uintptr_t>(v.program,0x2840);if((begin&7)||(end&7)||end<begin||end-begin>ArrangePadBackend::capacity*8)return false;for(auto p=begin;p<end;p+=8)if(field<std::uintptr_t>((void*)p,0)==voice)return true;return false;}
bool on(void*ctx,unsigned offset,const unsigned char*command){auto&v=*static_cast<ArrangePadNativeView*>(ctx);if(offset>=v.frames)return false;
#if defined(__aarch64__)
 // Same Program virtual interface used by stock metronome21012f0, at the
 // Program's own render boundary. The source tag is stock's custom source;
 // gate/Stop use captured exact voices, NEVER Program's pitch-wide Note Off.
 auto methods=field<std::uintptr_t*>(v.program,0);
 reinterpret_cast<void(*)(void*,unsigned,unsigned,void*,const void*)>(methods[72])(v.program,offset,0x7ffffff4u,nullptr,command);return true;
#else
 (void)command;return false;
#endif
}
bool release(void*ctx,std::uintptr_t voice,unsigned offset,bool force){auto&v=*static_cast<ArrangePadNativeView*>(ctx);if(offset>=v.frames||!contains(ctx,voice))return false;
#if defined(__aarch64__)
 if(force){
  // Fade already cancels a not-yet-started voice (state6 at offset0), or
  // schedules its finish. Never issue a second Release on that dead state.
  reinterpret_cast<void(*)(void*,unsigned,unsigned,float)>(v.image+0x221af60)((void*)voice,offset,0,5.f);
 }else reinterpret_cast<void(*)(void*,unsigned)>(v.image+0x221abc0)((void*)voice,offset);
 return true;
#else
 (void)force;return false;
#endif
}
}
bool arrange_pad_native_view(ArrangePadNativeView&c,ArrangePadView&out) noexcept {
 if(!c.image||!c.program||!c.frames||c.frames>8192||field<std::uintptr_t>(c.program,0)!=c.image+0x6ec6860)return false;
 auto methods=field<std::uintptr_t*>(c.program,0);if(methods[72]!=c.image+0x28701b0)return false;
 const char*key=field<const char*>(c.program,0xdc8);if(!key||!key[0]||::strnlen(key,128)>=128)return false;
 ArrangePadView v;v.identity=reinterpret_cast<std::uintptr_t>(c.program);v.key=key;v.frames=c.frames;v.context=&c;v.mapping=mapping;v.contains=contains;v.on=on;v.release=release;out=v;return true;
}
}
