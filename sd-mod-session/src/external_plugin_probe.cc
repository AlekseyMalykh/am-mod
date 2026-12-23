#include "external_plugin_wire.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
int main(int argc,char**argv){
 if(std::getenv("LD_PRELOAD"))return 2;
 if(argc<4||argc>5||(!std::strcmp(argv[1],"vst2")?false:std::strcmp(argv[1],"clap")!=0))return 2;
 std::string error;auto p=am_external::Instance::open(argv[2],!std::strcmp(argv[1],"vst2")?am_external::Format::Vst2:am_external::Format::Clap,argc==5?argv[4]:nullptr,44100,256,error);
 if(!p){std::fprintf(stderr,"PLUGIN_PROBE %s\n",error.c_str());return 1;}
 try{auto data=am_external::encode_descriptor(p->descriptor());std::ofstream file(argv[3],std::ios::binary|std::ios::trunc);file.write((const char*)data.data(),data.size());file.close();return file?0:1;}
 catch(...){return 1;}
}
