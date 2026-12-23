#ifndef AM_PATTERN_LIBRARY_H
#define AM_PATTERN_LIBRARY_H
#include "pattern_model.h"
#include <array>
namespace am_pattern {
/* Archive count is one byte; keep byte/event budgets independent. */
constexpr unsigned library_limit=255;
static_assert(library_limit<=255,"Pattern archive count width");
constexpr std::int64_t library_tick_limit=INT64_C(960)*128*64;
/* link>=0: legacy live Seq link+1; mask excludes separated rows.
 * keep: explicit project template, protected from automatic/bulk cleanup.
 * setup: bounded single-track AAR value archive (instrument and mix).
 * link<0: independent Pattern; mask is its persistent pad-row mute state. */
struct LibraryEntry {Pattern pattern;std::string name;bool part=false;bool keep=false;bool recorded=false;std::string setup;int link=-1;std::uint32_t colour=0;std::array<unsigned char,16>mask{};std::array<std::uint64_t,2>source_mutes{}; /* derived project state, not archive data */};
struct Library {
    Id next=1;std::uint64_t revision=1;std::vector<LibraryEntry>entries;
    Result split(std::shared_ptr<const Snapshot>,const std::vector<Id>*,SplitBy,am_midi_choice_get);
    Result window(unsigned,std::int64_t,std::int64_t,am_midi_choice_get);
    Result variation(unsigned);
    Result empty(std::int64_t,const std::vector<Route>&,am_midi_choice_get);
    Result subset(unsigned,const std::vector<unsigned char>&,bool,am_midi_choice_get,Id&);
    Result edit(unsigned,std::uint64_t,const std::vector<step_event>&,const std::vector<step_event>&,am_midi_choice_get);
    Result erase(unsigned);
};
/* Versioned, bounded value codec; no native pointers or ABI padding. */
std::string library_encode(const Library&);
Result library_decode(const std::string&,am_midi_choice_get,Library&);
}
#endif
