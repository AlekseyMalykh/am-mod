#include "src/program_manifest.h"
#include <cassert>
#include <cstring>
#include <memory>
#include <string>
#include <cstdio>
static std::string xpm(const std::string&layers,const std::string&type="Drum"){
 return "<?xml version='1.0'?><MPCVObject><Program type='"+type+"'><Instruments><Instrument number='1'><Layers>"+layers+"</Layers></Instrument></Instruments></Program></MPCVObject>";
}
static std::string layer(const std::string&name="Kick &amp; Snare",const std::string&number="1"){
 return "<Layer number='"+number+"'><SampleName>"+name+"</SampleName><SampleFile>Kit/Kick.wav</SampleFile></Layer>";
}
int main(){
 auto output=std::unique_ptr<program_manifest>(new program_manifest{});char error[96];
 auto read=[&](const std::string&s){return program_xpm_read(s.data(),s.size(),output.get(),error);};
 assert(read(xpm(layer())));assert(output->count==1&&output->samples[0].pad==0&&output->samples[0].layer==0);
 assert(!std::strcmp(output->samples[0].name,"Kick & Snare")&&!std::strcmp(output->samples[0].file,"Kit/Kick.wav"));
 auto previous=std::unique_ptr<program_manifest>(new program_manifest(*output));
 auto reject=[&](const std::string&s){assert(!read(s));assert(!std::memcmp(previous.get(),output.get(),sizeof(*output)));};
 reject(xpm("<AudioRoute/>"+layer()));
 reject(xpm("<AudioRoute><AudioRoute>0</AudioRoute></AudioRoute>"+layer()));
 reject(xpm(layer(),"Plugin"));reject(xpm(layer(),"Keygroup"));reject(xpm(layer("Kick","5")));
 reject(xpm(layer()+layer()));reject(xpm(""));reject(xpm(layer()).substr(0,80));
 reject("<!DOCTYPE MPCVObject [<!ENTITY a SYSTEM 'file:///etc/passwd'>]>"+xpm(layer("&a;")));
 reject("<!DOCTYPE MPCVObject [<!ENTITY a 'test'>]>"+xpm(layer("&a;")));
 reject(xpm(layer("&bad;")));reject(xpm(layer(std::string(256,'x'))));
 std::string deep;for(int i=0;i<70;++i)deep+="<a>";for(int i=0;i<70;++i)deep+="</a>";reject(xpm(deep));
 assert(read(xpm(layer("Kick","1")+layer("Snare","4"))));assert(output->count==2&&output->samples[1].layer==3);
 assert(read(xpm(layer(),"DRUM"))&&read(xpm(layer(),"drum")));
 std::string valid=xpm(layer());
 for(size_t i=0;i<valid.size();++i){std::string bad=valid;bad[i]='\0';*previous=*output;if(!read(bad))assert(!std::memcmp(previous.get(),output.get(),sizeof(*output)));}
 /* Different generations share .pgm, but never share a native decoder. */
 std::string pgm60(4608,'\0');pgm60[0]=7;std::memcpy(&pgm60[2],"KICK            ",16);
 unsigned kind=99;assert(program_legacy_read(pgm60.data(),pgm60.size(),output.get(),&kind,error));
 assert(kind==PROGRAM_LEGACY_60&&output->count==1&&!std::strcmp(output->samples[0].name,"KICK"));
 std::string pgm2000(4+17+2048,'\0');pgm2000[0]=7;pgm2000[1]=4;pgm2000[2]=1;std::memcpy(&pgm2000[4],"SNARE           ",16);
 assert(program_legacy_read(pgm2000.data(),pgm2000.size(),output.get(),&kind,error)&&kind==PROGRAM_LEGACY_2000&&output->count==1);
 std::string pgm2000v1(2+128*17+2048,'\0');pgm2000v1[0]=7;pgm2000v1[1]=1;std::memcpy(&pgm2000v1[2],"TOM             ",16);
 assert(program_legacy_read(pgm2000v1.data(),pgm2000v1.size(),output.get(),&kind,error)&&kind==PROGRAM_LEGACY_2000);
 *previous=*output;unsigned last_kind=kind;
 for(size_t n=0;n<pgm2000.size();++n){assert(!program_legacy_read(pgm2000.data(),n,output.get(),&kind,error));assert(kind==last_kind&&!std::memcmp(previous.get(),output.get(),sizeof(*output)));}
 pgm2000[2]=char(129);assert(!program_legacy_read(pgm2000.data(),pgm2000.size(),output.get(),&kind,error));
 pgm2000[2]=1;pgm2000[4]='/';assert(!program_legacy_read(pgm2000.data(),pgm2000.size(),output.get(),&kind,error));
 pgm60.resize(4607);assert(!program_legacy_read(pgm60.data(),pgm60.size(),output.get(),&kind,error));
 puts("PASS MPC60/3000 and MPC2000/XL PGM name tables: content-selected generations, trimmed names, truncation/bounds/path rejection, transactional output");
 puts("PASS Drum XPM metadata, entities, layers, type/bounds/duplicates, malformed XML, DTD rejection and transactional mutations");
}
