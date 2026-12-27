#include "src/program_document.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>
#include <strings.h>
using am_program::Json;
static void write(const std::string&p,const std::string&bytes){std::ofstream f(p,std::ios::binary);f<<bytes;assert(bool(f));}
static std::string acvs(const Json&j,bool project=false){return std::string("ACVS\n1.3.0.12\n")+(project?"SerialisableProjectData":"SerialisableProgramData")+"\njson\nLinux\n"+Json({{"data",j}}).dump();}
int main(int argc,char**argv){
 assert(argc==2);std::string root=argv[1];mkdir(root.c_str(),0700);
 std::string assets=root+"/Kit_[ProgramData]";mkdir(assets.c_str(),0700);write(assets+"/KICK.WAV",std::string(64,'\0'));
 Json layer={{"sampleName","Kick & Snare"},{"sampleFile","kick.wav"},{"velocityStart",17},{"unknownLayerField",Json::array({1,2,3})}};
 Json program={{"version",5},{"type",0},{"name","A & B"},{"drum",{{"instruments",Json::array({Json{{"layersv",Json::array({layer})},{"unknownPadField","keep me"}}})}}},{"opaque",{{"futureVersion",22}}}};
 const auto original=program;write(root+"/Kit.xpm",acvs(program));
 auto doc=am_program::Document::read(root+"/Kit.xpm");assert(doc.programs.size()==1&&doc.programs[0].data==original);
 auto samples=doc.samples(0);assert(samples.size()==1&&samples[0].pad==0&&samples[0].layer==0&&samples[0].name=="Kick & Snare"&&!strcasecmp(samples[0].file.c_str(),(assets+"/KICK.WAV").c_str()));
 assert(doc.programs[0].data==original&&am_program::xml_escape(doc.programs[0].name)=="A &amp; B");
 auto bad=[&](const std::string&input){write(root+"/Bad.xpm",input);bool rejected=false;try{am_program::Document::read(root+"/Bad.xpm");}catch(...){rejected=true;}assert(rejected);};
 bad("<MPCVObject/>");bad("ACVS\n1\nSerialisableTrackData\njson\nLinux\n{\"data\":{}}");bad(acvs(Json{{"type",1}}));
 auto altered=program;altered["drum"]["instruments"][0]["layersv"]=Json::array({layer,layer,layer,layer,layer});bad(acvs(altered));
 altered=program;auto&slots=altered["drum"]["instruments"][0]["layersv"];
 while(slots.size()<8)slots.push_back(Json{{"sampleName",""},{"sampleFile",""},{"active",true},{"opaqueSpareSlot",slots.size()}});
 mkdir((root+"/Eight_[ProgramData]").c_str(),0700);write(root+"/Eight_[ProgramData]/KICK.WAV",std::string(64,'\0'));
 write(root+"/Eight.xpm",acvs(altered));auto eight=am_program::Document::read(root+"/Eight.xpm");
 assert(eight.programs[0].data==altered&&eight.samples(0).size()==1);
 slots[7]["sampleName"]="Kick";bad(acvs(altered));slots[7]["sampleName"]="";slots[7]["sampleFile"]="kick.wav";bad(acvs(altered));
 slots[7]["sampleFile"]="";slots.push_back(Json::object());bad(acvs(altered));
 altered=program;altered["drum"]["instruments"]=Json::array();bad(acvs(altered));
 altered=program;altered["name"]=std::string("a\0b",3);bad(acvs(altered));
 bool failed=false;try{doc.samples(1);}catch(...){failed=true;}assert(failed);
 for(const char*path:{"../KICK.WAV","/etc/passwd","C:\\samples\\a.wav","a//b.wav","./KICK.WAV"}){
  failed=false;try{am_program::resolve_sample(assets,path);}catch(...){failed=true;}assert(failed);
 }
 write(root+"/outside.wav",std::string(64,'\0'));std::string escape=assets+"/escape.wav";unlink(escape.c_str());assert(!symlink((root+"/outside.wav").c_str(),escape.c_str()));
 failed=false;try{am_program::resolve_sample(assets,"escape.wav");}catch(...){failed=true;}assert(failed);
 std::string project_assets=root+"/Project_[ProjectData]";mkdir(project_assets.c_str(),0700);write(project_assets+"/Kick.wav",std::string(64,'\0'));
 Json project={{"tracks",Json::array({Json{{"program",program},{"events","must not import"}},Json{{"program",Json{{"type",3}}}},Json{{"program",program}}})},{"mpcSampleModV1","must not import"},{"sequences",Json::array({1,2})}};
 write(root+"/Project.xpj",acvs(project,true));auto selected=am_program::Document::read(root+"/Project.xpj");
 assert(selected.programs.size()==2&&selected.programs[1].data==program&&!selected.programs[0].data.contains("events")&&!selected.programs[0].data.contains("mpcSampleModV1"));
 assert(selected.samples(0).size()==1);
 auto gzip=am_program::Document::read(root+"/Compressed.xpm");assert(gzip.programs.size()==1&&gzip.programs[0].data==program);
 for(const char*path:{"Broken.xpm","Bomb.xpm","Trailing.xpm"}){failed=false;try{am_program::Document::read(root+"/"+path);}catch(...){failed=true;}assert(failed);}
 puts("PASS XPJ/XPM documents: gzip/ACVS, exact opaque pad/layer fields, program-only selection, 128 pads/four layers, case-aware sample lookup, path and symlink bounds, corrupt/oversized gzip rejection");
}
