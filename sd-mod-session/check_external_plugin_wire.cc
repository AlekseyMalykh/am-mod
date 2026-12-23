#include "src/external_plugin_wire.h"
#include <cassert>
#include <cstdio>
using namespace am_external;
int main(){
 Descriptor d;d.format=Format::Clap;d.id="org.test.instrument";d.name="Instrument";d.path="/media/MPC/VST2-Plugins/Example/plugin.clap";d.instrument=true;d.outputs=2;
 for(unsigned i=0;i<50;++i){Parameter p;p.id=100+i;p.name="Parameter "+std::to_string(i);p.minimum=-2;p.maximum=7;p.initial=1;d.parameters.push_back(p);}
 auto bytes=encode_descriptor(d);Descriptor out;assert(decode_descriptor(bytes.data(),bytes.size(),out));
 assert(out.id==d.id&&out.path==d.path&&out.instrument&&out.parameters.size()==50&&out.parameters[49].id==149);
 for(std::size_t n=0;n<bytes.size();++n){out.id="preserved";assert(!decode_descriptor(bytes.data(),n,out)&&out.id=="preserved");}
 auto changed=bytes;changed[8]^=1;out.id="preserved";assert(!decode_descriptor(changed.data(),changed.size(),out)&&out.id=="preserved");
 changed=bytes;changed.push_back(0);assert(!decode_descriptor(changed.data(),changed.size(),out));
 d.parameters[1].id=d.parameters[0].id;auto duplicate=encode_descriptor(d);assert(!decode_descriptor(duplicate.data(),duplicate.size(),out));
 d.parameters[1].id=101;d.parameters[1].minimum=9;auto invalid=encode_descriptor(d);assert(!decode_descriptor(invalid.data(),invalid.size(),out));
 puts("PASS plugin probe wire: 50 parameters, identity/path, all truncations, checksum/trailing data, duplicate IDs and invalid ranges; output unchanged on rejection");
}
