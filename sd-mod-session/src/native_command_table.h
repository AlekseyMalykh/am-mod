#ifndef AM_NATIVE_COMMAND_TABLE_H
#define AM_NATIVE_COMMAND_TABLE_H
#include <cstdint>
#include <cstring>
#include <typeinfo>
/* Itanium ABI: a native vptr also exposes offset-to-top at [-2] and RTTI
 * at [-1]. CommandManager's coalescer reads RTTI even when merge returns
 * false. Each adapter has a distinct tag so native derived types cannot
 * mistake our differently laid-out object for a stock command. */
template<class Tag> struct NativeCommandTable {
 std::uintptr_t words[13]{};
 void init(std::uintptr_t image){words[0]=0;words[1]=reinterpret_cast<std::uintptr_t>(&typeid(Tag));std::memcpy(words+2,reinterpret_cast<void*>(image+0x6e439a0),11*sizeof(std::uintptr_t));}
 std::uintptr_t&operator[](unsigned slot){return words[slot+2];}
 std::uintptr_t*data(){return words+2;}
};
#endif
