#ifndef AM_BLOCK_INSTRUMENTS_H
#define AM_BLOCK_INSTRUMENTS_H
#include "arrangement.h"
#include "synth_channel.h"
#include <map>
namespace am_pattern {
/* Stage 1 model. Control owner only. Store and XPJ own the complete value;
 * layout and bindings are published in one transaction.
 * Layout retains the old row fields for lossless compatibility; only sources
 * use row instrument defaults. Playback uses the block bindings below. */
struct InstrumentMix {unsigned output=0;int level=0,pan=0;InstrumentMix()=default;InstrumentMix(unsigned o,int l,int p):output(o),level(l),pan(p){}};
struct SynthInstrument {
    Id id=0;std::string name;TrackInstrument sound;InstrumentMix mix;
    unsigned mute=0,solo=0,fx_bypass=0;fx_chain_config fx{};
    bool follow_input=false; /* One current Mixer Synth for newly recorded MIDI. */
};
struct BlockInstrument {
    Id synth=0; /* Instrument identity, never a row ID or DSP slot. */
    std::string program_key;unsigned pad=0;
    InstrumentMix audio_mix; /* Preserve legacy row audio mix on migration. */
};
struct InstrumentArrangement {
    Arrangement layout;
    Id next_instrument=1;
    std::vector<SynthInstrument>instruments;
    std::map<Id,BlockInstrument>blocks; /* clip ID -> playback binding */
    std::map<Id,Id>sources; /* row ID -> Synth for the NEXT take, 0 = Pads */
    Result validate(const Library&)const;
    Result add_clip(Id,Id,std::int64_t,std::int64_t,std::int64_t,const Library&,Id&);
    Result move_clip(Id,Id,std::int64_t,const Library&);
    Result copy_clip(Id,Id,std::int64_t,const Library&,Id&);
    Result cut_clip(Id,std::int64_t,const Library&,Id&);
    Result join_clips(Id,Id,const Library&);
    Result erase_clip(Id,const Library&);
    Result erase_track(Id,const Library&);
    Result assign_clip(Id,Id,const Library&);
    Result source(Id,Id,const Library&);
    Result create_instrument(const SynthInstrument&,const Library&,Id&);
    Result copy_instrument(Id,const std::string&,const Library&,Id&);
    Result erase_instrument(Id,const Library&);
};
/* All commands and codecs preserve their output on failure or exception.
 * Migration never merges equal presets: legacy rows had independent voices. */
Result migrate_block_instruments(const Arrangement&,const Library&,InstrumentArrangement&);
/* Only actual block bindings and row input sources retain an instrument.
 * Muted/frozen MIDI retains its sound too. Control owner / private copy only. */
bool instrument_referenced(const InstrumentArrangement&,Id);
void reclaim_unused_instruments(InstrumentArrangement&);
Result prepare_block_instruments(const InstrumentArrangement&,const Library&,std::uint64_t,PreparedArrangement&);
std::string block_instruments_encode(const InstrumentArrangement&,const Library&);
Result block_instruments_decode(const std::string&,const Library&,InstrumentArrangement&);
}
#endif
