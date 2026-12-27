/* Detached metadata reader for both modern standalone XPM and embedded XPJ
 * programs. Never deserialize the foreign project's notes or mod extension. */
#include "program_document.h"
#include <fstream>
#include <stdexcept>
#include <algorithm>
#include <dirent.h>
#include <sys/stat.h>
#include <climits>
#include <zlib.h>
namespace am_program {
namespace {
const size_t document_limit=32u*1024u*1024u;
void require(bool good,const char*error){if(!good)throw std::runtime_error(error);}
std::string content(const std::string&path){
 std::ifstream f(path,std::ios::binary);require(bool(f),"Could not open program document");
 f.seekg(0,std::ios::end);auto size=f.tellg();require(size>=0&&size<=std::streamoff(document_limit),"Program document exceeds 32 MiB");f.seekg(0);
 std::string bytes(size_t(size),'\0');require(bool(f.read(&bytes[0],bytes.size())),"Could not read program document");
 if(bytes.size()<2||static_cast<unsigned char>(bytes[0])!=31||static_cast<unsigned char>(bytes[1])!=139)return bytes;
 struct Zlib{
  void*lib=dlopen("libz.so.1",RTLD_NOW|RTLD_LOCAL);
  decltype(&inflateInit2_) init=lib?reinterpret_cast<decltype(init)>(dlsym(lib,"inflateInit2_")):nullptr;
  decltype(&inflate) decode=lib?reinterpret_cast<decltype(decode)>(dlsym(lib,"inflate")):nullptr;
  decltype(&inflateEnd) end=lib?reinterpret_cast<decltype(end)>(dlsym(lib,"inflateEnd")):nullptr;
  ~Zlib(){if(lib)dlclose(lib);}
 }z;
 require(z.init&&z.decode&&z.end,"Gzip decoder unavailable");z_stream stream{};
 require(z.init(&stream,31,ZLIB_VERSION,sizeof stream)==Z_OK,"Could not prepare gzip decoder");
 struct End{Zlib&z;z_stream&s;~End(){z.end(&s);}}end{z,stream};
 stream.next_in=reinterpret_cast<Bytef*>(&bytes[0]);stream.avail_in=bytes.size();std::string out;int status=Z_OK;
 do{char block[16384];stream.next_out=reinterpret_cast<Bytef*>(block);stream.avail_out=sizeof block;
  status=z.decode(&stream,Z_NO_FLUSH);require(status==Z_OK||status==Z_STREAM_END,"Invalid gzip program document");
  size_t count=sizeof block-stream.avail_out;require(out.size()+count<=document_limit,"Expanded program exceeds 32 MiB");out.append(block,count);
 }while(status!=Z_STREAM_END);
 require(stream.avail_in==0,"Trailing data in gzip program document");return out;
}
void validate_program(const Json&j){
 require(j.is_object()&&j.value("type",-1)==0&&j.contains("drum"),"Only Drum programs are supported");
 const auto&drum=j.at("drum");require(drum.is_object()&&drum.contains("instruments"),"Drum instruments unavailable");
 const auto&pads=drum.at("instruments");require(pads.is_array()&&!pads.empty()&&pads.size()<=128,"Program exceeds 128 pads");
 for(const auto&pad:pads){require(pad.is_object()&&pad.contains("layersv"),"Invalid drum pad");
  const auto&layers=pad.at("layersv");require(layers.is_array()&&layers.size()<=8,"Program exceeds eight layer slots per pad");
  unsigned index=0;
  for(const auto&layer:layers){require(layer.is_object(),"Invalid sample layer");
   for(const char*field:{"sampleName","sampleFile"})if(layer.contains(field))require(layer.at(field).is_string()&&layer.at(field).get_ref<const std::string&>().size()<1024,"Invalid sample reference");
   /* Native Sample projects serialize eight slots, including four spare slots.
    * Do not reject those empty slots, or silently drop audio in a higher slot. */
   if(index++>=4)require(layer.value("sampleName",std::string()).empty()&&layer.value("sampleFile",std::string()).empty(),"Sample layers 5-8 are not supported yet");
  }
 }
}
}
std::string xml_escape(const std::string&s){
 std::string out;for(unsigned char c:s){require(c>=32||c=='\t',"Invalid XML text");switch(c){case '&':out+="&amp;";break;case '<':out+="&lt;";break;case '>':out+="&gt;";break;case '"':out+="&quot;";break;case '\'':out+="&apos;";break;default:out+=char(c);}}return out;
}
std::string resolve_sample(const std::string&root,const std::string&input){
 std::string relative=input;for(char&c:relative)if(c=='\\')c='/';
 require(!relative.empty()&&relative[0]!='/'&&relative.find(':')==std::string::npos&&relative.find('\0')==std::string::npos,"Sample must be relative to its program folder");
 char canonical[PATH_MAX];require(realpath(root.c_str(),canonical),"Program data folder is missing");std::string allowed=canonical,path=allowed;
 size_t at=0;while(at<relative.size()){
  size_t end=relative.find('/',at);std::string component=relative.substr(at,end==std::string::npos?end:end-at);
  require(!component.empty()&&component!="."&&component!="..","Invalid relative sample path");
  std::string next=path+"/"+component;struct stat st;
  if(lstat(next.c_str(),&st)){
   DIR*d=opendir(path.c_str());require(d,"Sample folder is missing");std::string match;unsigned found=0;
   while(dirent*e=readdir(d))if(!strcasecmp(e->d_name,component.c_str())){match=e->d_name;++found;}
   closedir(d);require(found==1,"Missing or ambiguous sample file");next=path+"/"+match;
  }
  require(realpath(next.c_str(),canonical),"Sample path is unavailable");path=canonical;
  require(path.size()>allowed.size()&&path.compare(0,allowed.size()+1,allowed+"/")==0,"Sample leaves its program data folder");
  if(end==std::string::npos)break;
  at=end+1;
 }
 struct stat st;require(!stat(path.c_str(),&st)&&S_ISREG(st.st_mode)&&st.st_size>44,"Sample audio file is missing");return path;
}
Document Document::read(const std::string&path){
 auto bytes=content(path);size_t at=0;std::string header[5];
 for(auto&line:header){auto end=bytes.find('\n',at);require(end!=std::string::npos&&end-at<=128,"Expected an ACVS program document");line=bytes.substr(at,end-at);if(!line.empty()&&line.back()=='\r')line.pop_back();at=end+1;}
 require(header[0]=="ACVS"&&header[3]=="json","Unsupported program document encoding");
 bool project=header[2]=="SerialisableProjectData";require(project||header[2]=="SerialisableProgramData","Expected XPJ or XPM program data");
 unsigned depth=0;
 auto callback=[&](int nesting,Json::parse_event_t,const Json&){require(nesting<=64,"Program JSON nesting exceeds limit");depth=std::max(depth,unsigned(nesting));return true;};
 auto json=Json::parse(bytes.begin()+at,bytes.end(),callback);(void)depth;
 require(json.is_object()&&json.contains("data")&&json.at("data").is_object(),"Program document has no data object");
 const auto&data=json.at("data");Document doc;doc.path=path;
 auto dot=path.find_last_of('.');require(dot!=std::string::npos,"Program document needs an extension");doc.assets=path.substr(0,dot)+(project?"_[ProjectData]":"_[ProgramData]");
 auto add=[&](const Json&p){if(!p.is_object()||p.value("type",-1)!=0)return;validate_program(p);std::string name=p.value("name",std::string("Drum program"));require(name.size()<=255&&name.find('\0')==std::string::npos,"Invalid program name");doc.programs.push_back({name,p});};
 if(project){require(data.contains("tracks")&&data.at("tracks").is_array()&&data.at("tracks").size()<=256,"Invalid XPJ track list");
  for(const auto&track:data.at("tracks"))if(track.is_object()&&track.contains("program"))add(track.at("program"));
 }else add(data);
 require(!doc.programs.empty(),"Document contains no Drum programs");return doc;
}
std::vector<Sample> Document::samples(unsigned index)const{
 require(index<programs.size(),"Choose a program");std::vector<Sample> out;const auto&pads=programs[index].data.at("drum").at("instruments");
 for(unsigned p=0;p<pads.size();++p){const auto&layers=pads[p].at("layersv");for(unsigned l=0;l<layers.size();++l){const auto&layer=layers[l];auto name=layer.value("sampleName",std::string()),file=layer.value("sampleFile",std::string());
   if(name.empty()){require(file.empty(),"Sample path has no sample name");continue;}require(name.size()<256&&name.find_first_of("/\\:")==std::string::npos&&name.find('\0')==std::string::npos,"Invalid sample name");
   out.push_back({p,l,name,resolve_sample(assets,file.empty()?name+".wav":file)});
  }}
 require(!out.empty(),"Program contains no sample layers");return out;
}
}
