#include "src/arrangement.h"
#include <cassert>
#include <cstdio>
using namespace am_pattern;
int main(){
 Library library;Arrangement song;song.next=3;song.length=15360;
 ArrangementTrack row;row.id=1;row.name="Audio";row.out=255;song.tracks.push_back(row);
 ArrangementClip clip;clip.id=2;clip.track=1;clip.length=clip.audio_ticks=3840;clip.audio_frames=44100;clip.audio_rate=44100;clip.audio_sources=1;clip.audio_asset="Take.wav";song.clips.push_back(clip);
 assert(song.validate(library)==Result::ok);auto legacy=arrangement_encode(song,library);Arrangement decoded;
 assert(arrangement_decode(legacy,library,decoded)==Result::ok&&decoded.clips[0].audio_edit==AudioClipEdit{});
 auto&e=song.clips[0].audio_edit;e.first=100;e.end=44000;e.span=7680;e.pitch=325;e.gain=-60;e.warp=1;e.reverse=1;e.fade_in=1200;e.fade_out=4200;e.crossfade=2;e.curve=1;song.clips[0].length=7680;
 assert(song.validate(library)==Result::ok);auto encoded=arrangement_encode(song,library);assert(encoded.compare(0,5,"AAR9 ")==0);
 assert(arrangement_decode(encoded,library,decoded)==Result::ok&&decoded.clips[0].audio_edit==e);
 e.normalize=1;encoded=arrangement_encode(song,library);assert(encoded.compare(0,5,"AARA ")==0);
 assert(arrangement_decode(encoded,library,decoded)==Result::ok&&decoded.clips[0].audio_edit.normalize==1);
 auto canonical=arrangement_encode(decoded,library);assert(canonical==encoded);auto revision=decoded.revision;
 uint64_t right=0;assert(decoded.cut_clip(2,1920,library,right)==Result::ok);
 assert(decoded.clips.size()==2&&decoded.clips[0].audio_edit==decoded.clips[1].audio_edit&&decoded.clips[1].offset==1920&&decoded.clips[1].length==5760);
 assert(decoded.join_clips(2,right,library)==Result::ok&&decoded.clips.size()==1&&decoded.clips[0].length==7680&&decoded.clips[0].audio_edit==e);
 assert(decoded.revision==revision+2);assert(decoded.resize_clip(2,7000,library)==Result::ok&&decoded.resize_clip(2,8000,library)==Result::invalid);
 auto before=arrangement_encode(decoded,library);assert(arrangement_decode(encoded.substr(0,encoded.size()-4),library,decoded)==Result::invalid&&arrangement_encode(decoded,library)==before);
 for(unsigned n=0;n<10;++n){auto bad=song;auto&v=bad.clips[0].audio_edit;
  switch(n){case 0:v.first=v.end;break;case 1:v.end=44101;break;case 2:v.pitch=2401;break;case 3:v.gain=-601;break;case 4:v.span=0;break;case 5:v.warp=2;break;case 6:v.reverse=2;break;case 7:v.crossfade=4;break;case 8:v.curve=3;break;default:v.normalize=2;}
  assert(bad.validate(library)==Result::invalid);
 }
 auto rate_song=song;rate_song.clips[0].audio_asset="Freeze3/Import-rate.wav";rate_song.clips[0].audio_rate=48000;rate_song.clips[0].audio_edit.normalize=0;
 auto rate_archive=arrangement_encode(rate_song,library);assert(rate_archive.compare(0,5,"AARA ")==0);assert(arrangement_decode(rate_archive,library,decoded)==Result::ok&&decoded.clips[0].audio_rate==48000);
 puts("PASS audio edit model: legacy defaults, AAR9 source bounds/pitch/warp/gain/reverse/fades/curve round-trip, Chop shares canonical transform, join restores contiguous views, extent validation and failed decode preserve data");
}
