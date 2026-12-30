#include "external_plugin_catalog.h"
#include "external_plugin_wire.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <elf.h>
#include <fcntl.h>
#include <fstream>
#include <limits.h>
#include <map>
#include <signal.h>
#include <spawn.h>
#include <stdexcept>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
extern char **environ;
namespace am_external {
namespace {
constexpr std::size_t file_limit=128u*1024u*1024u,cache_limit=256u*1024u*1024u;
void need(bool ok,const char*error){if(!ok)throw std::runtime_error(error);}
std::string canonical(const std::string&path){char out[PATH_MAX];need(realpath(path.c_str(),out),"Plugin folder is unavailable");return out;}
bool inside(const std::string&path,const std::string&root){return path.size()>root.size()&&path.compare(0,root.size(),root)==0&&path[root.size()]=='/';}
void safe_text(const std::string&s){need(s.size()<PATH_MAX&&s.find('\0')==std::string::npos,"Plugin path too long");for(unsigned char c:s)need(c>=32&&c!=127,"Unsupported control character in plugin path");}
void make_directory(const std::string&path){
 need(!path.empty()&&path[0]=='/',"RAM cache path must be absolute");
 for(std::size_t at=1;;){auto end=path.find('/',at);auto part=path.substr(0,end);struct stat st{};
  if(lstat(part.c_str(),&st)){need(errno==ENOENT&&mkdir(part.c_str(),0700)==0,"Cannot create plugin RAM cache");}
  else need(S_ISDIR(st.st_mode)&&!S_ISLNK(st.st_mode),"Plugin cache must not contain links");
  if(end==std::string::npos)break;
  at=end+1;
 }
}
struct Temp {
 std::string directory;
 explicit Temp(const std::string&root){std::string pattern=root+"/.probe-XXXXXX";std::vector<char>text(pattern.begin(),pattern.end());text.push_back(0);auto*p=mkdtemp(text.data());need(p,"Cannot create plugin probe workspace");directory=p;}
 ~Temp(){unlink((directory+"/result").c_str());unlink((directory+"/hash").c_str());unlink((directory+"/bundle").c_str());rmdir(directory.c_str());}
};
bool run(const std::vector<std::string>&command,const std::string&output,unsigned timeout,unsigned poll_ms=5){
 need(!command.empty()&&!command[0].empty(),"Missing plugin probe executable");
 std::vector<char*>args;for(const auto&s:command)args.push_back(const_cast<char*>(s.c_str()));args.push_back(nullptr);
 std::vector<char*>env;
 for(char**p=environ;*p;++p)if(std::strncmp(*p,"LD_PRELOAD=",11)&&std::strncmp(*p,"LD_LIBRARY_PATH=",16))env.push_back(*p);
 env.push_back(nullptr);
 posix_spawn_file_actions_t actions;need(!posix_spawn_file_actions_init(&actions),"Cannot initialize probe process");
 posix_spawn_file_actions_addopen(&actions,STDOUT_FILENO,output.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0600);
 posix_spawn_file_actions_addopen(&actions,STDERR_FILENO,"/dev/null",O_WRONLY,0);
 posix_spawnattr_t attr;posix_spawnattr_init(&attr);posix_spawnattr_setflags(&attr,POSIX_SPAWN_SETPGROUP);posix_spawnattr_setpgroup(&attr,0);
 pid_t pid=0;int result=posix_spawnp(&pid,args[0],&actions,&attr,args.data(),env.data());
 posix_spawnattr_destroy(&attr);posix_spawn_file_actions_destroy(&actions);
 if(result)return false;
 const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(timeout);
 int status=0;
 for(;;){auto waited=waitpid(pid,&status,WNOHANG);if(waited==pid)return WIFEXITED(status)&&WEXITSTATUS(status)==0;if(waited<0&&errno!=EINTR)return false;
  if(std::chrono::steady_clock::now()>=deadline){kill(-pid,SIGKILL);while(waitpid(pid,&status,0)<0&&errno==EINTR){}return false;}
  std::this_thread::sleep_for(std::chrono::milliseconds(poll_ms));
 }
}
std::string hash(const std::string&path,Temp&temp){
 need(run({"/usr/bin/sha256sum","--",path},temp.directory+"/hash",10000,1),"Cannot fingerprint plugin file");
 std::ifstream file(temp.directory+"/hash");std::string value;file>>value;
 need(value.size()==64&&value.find_first_not_of("0123456789abcdef")==std::string::npos,"Invalid plugin fingerprint");return value;
}
std::size_t checked_size(const std::string&path,std::size_t limit){
 struct stat st{};need(!lstat(path.c_str(),&st)&&S_ISREG(st.st_mode)&&st.st_size>=0&&(std::uint64_t)st.st_size<=limit,"Unsupported plugin file size/type");
 return (std::size_t)st.st_size;
}
std::vector<unsigned char>read_file(const std::string&path,std::size_t limit){
 auto size=checked_size(path,limit);
 std::ifstream file(path,std::ios::binary);need((bool)file,"Cannot read plugin file");std::vector<unsigned char>data(size);
 if(!data.empty()){file.read((char*)data.data(),data.size());need((bool)file,"Plugin file changed during scan");}return data;
}
template<class T>bool get(const std::vector<unsigned char>&b,std::uint64_t at,T&out){if(at>b.size()||sizeof(T)>b.size()-at)return false;std::memcpy(&out,b.data()+at,sizeof(T));return true;}
bool elf(const std::vector<unsigned char>&b){return b.size()>=4&&!std::memcmp(b.data(),ELFMAG,4);}
bool exported_format(const std::vector<unsigned char>&b,Format&format){
 Elf64_Ehdr header{};if(!get(b,0,header)||!elf(b)||header.e_ident[EI_CLASS]!=ELFCLASS64||header.e_ident[EI_DATA]!=ELFDATA2LSB||header.e_machine!=EM_AARCH64||header.e_type!=ET_DYN||header.e_shentsize!=sizeof(Elf64_Shdr)||header.e_shnum>4096)return false;
 bool vst=false,clap=false;
 for(unsigned i=0;i<header.e_shnum;++i){Elf64_Shdr section{};if(!get(b,header.e_shoff+(std::uint64_t)i*sizeof(section),section))return false;
  if(section.sh_type!=SHT_DYNSYM)continue;
  if(section.sh_link>=header.e_shnum||section.sh_entsize!=sizeof(Elf64_Sym)||section.sh_size/sizeof(Elf64_Sym)>1000000)return false;
  Elf64_Shdr names{};if(!get(b,header.e_shoff+(std::uint64_t)section.sh_link*sizeof(names),names)||names.sh_offset>b.size()||names.sh_size>b.size()-names.sh_offset)return false;
  for(std::uint64_t j=0;j<section.sh_size/sizeof(Elf64_Sym);++j){Elf64_Sym symbol{};if(!get(b,section.sh_offset+j*sizeof(symbol),symbol))return false;
   if(symbol.st_shndx==SHN_UNDEF||symbol.st_name>=names.sh_size||ELF64_ST_BIND(symbol.st_info)==STB_LOCAL)continue;
   const char*name=(const char*)b.data()+names.sh_offset+symbol.st_name;auto remaining=names.sh_size-symbol.st_name;
   if(!std::memchr(name,0,(std::size_t)remaining))return false;
   vst|=!std::strcmp(name,"VSTPluginMain");clap|=!std::strcmp(name,"clap_entry");
  }
 }
 if(!vst&&!clap)return false;
 format=clap?Format::Clap:Format::Vst2;return true;
}
void walk(const std::string&root,const std::string&directory,unsigned depth,std::vector<std::string>&files){
 need(depth<=12,"Plugin folder nesting exceeds limit");DIR*dir=opendir(directory.c_str());need(dir,"Cannot list plugin folder");
 std::vector<std::string>names;while(auto*entry=readdir(dir))if(std::strcmp(entry->d_name,".")&&std::strcmp(entry->d_name,".."))names.emplace_back(entry->d_name);closedir(dir);std::sort(names.begin(),names.end());
 for(const auto&name:names){auto path=directory+"/"+name;safe_text(path);struct stat st{};need(!lstat(path.c_str(),&st),"Plugin folder changed during scan");
  need(!S_ISLNK(st.st_mode),"Plugin package contains a symbolic link");
  if(S_ISDIR(st.st_mode))walk(root,path,depth+1,files);
  else if(S_ISREG(st.st_mode)){need(files.size()<8192,"Too many plugin package files");need(inside(path,root),"Plugin path escaped catalog");files.push_back(path);}
 }
}
std::string parent(const std::string&path){auto at=path.find_last_of('/');return at==0?"/":path.substr(0,at);}
std::string base(const std::string&path){return path.substr(path.find_last_of('/')+1);}
std::string resource_root(const std::string&path,const std::string&root){
 auto result=parent(path);auto name=base(result);for(char&c:name)if(c>='A'&&c<='Z')c+=32;
 if(result!=root&&(name=="vst"||name=="vst2"||name=="clap"||name=="bin"))result=parent(result);
 return result;
}
std::string cache_bundle(const std::string&path,const std::string&root,const std::string&cache,Temp&temp,std::string&fingerprint,std::size_t&budget,const std::string&binary_hash,const std::vector<unsigned char>&primary){
 auto package=resource_root(path,root);std::vector<std::string>files;walk(root,package,0,files);
 std::map<std::string,std::string>code;std::size_t bytes=0;
 std::string manifest;
 for(const auto&file:files){std::ifstream in(file,std::ios::binary);char magic[4]{};in.read(magic,4);
  if(!std::memcmp(magic,ELFMAG,4)){auto size=checked_size(file,file_limit);need(bytes<=cache_limit-size,"Plugin executable bundle exceeds RAM budget");bytes+=size;auto digest=file==path?binary_hash:hash(file,temp);code[file]=digest;manifest+=file.substr(package.size()+1)+" "+digest+"\n";}
 }
 need(code.count(path),"Plugin binary disappeared");
 {std::ofstream file(temp.directory+"/bundle",std::ios::binary);file<<manifest;need((bool)file,"Cannot fingerprint plugin bundle");}
 fingerprint=hash(temp.directory+"/bundle",temp);auto directory=cache+"/"+fingerprint;
 need(budget<=cache_limit-bytes,"Loaded plugin cache exceeds RAM budget");budget+=bytes;
 make_directory(directory);
 for(const auto&file:files){auto destination=directory+"/"+file.substr(package.size()+1);make_directory(parent(destination));struct stat existing{};bool exists=!lstat(destination.c_str(),&existing);
  if(code.count(file)){
   if(exists){need(S_ISREG(existing.st_mode)&&hash(destination,temp)==code[file],"Plugin RAM cache identity mismatch");continue;}
   std::vector<unsigned char> dependency;
   if(file!=path)dependency=read_file(file,file_limit);
   const auto&data=file==path?primary:dependency;
   need(hash(file,temp)==code[file],"Plugin changed during RAM copy");
   std::ofstream out(destination,std::ios::binary);out.write((const char*)data.data(),data.size());out.close();need((bool)out&&hash(destination,temp)==code[file],"Plugin RAM copy mismatch");chmod(destination.c_str(),0500);
  }else if(!exists)need(!symlink(file.c_str(),destination.c_str()),"Cannot link plugin resources");
  else{char target[PATH_MAX];auto n=readlink(destination.c_str(),target,sizeof(target)-1);need(S_ISLNK(existing.st_mode)&&n>=0,"Plugin resource cache identity mismatch");target[n]=0;need(file==target,"Plugin resource target changed");}
 }
 return directory+"/"+path.substr(package.size()+1);
}
}
std::vector<CatalogEntry>scan_catalog(const CatalogOptions&options,std::string&error)noexcept{
 std::vector<CatalogEntry>result;
 try{
  safe_text(options.card_root);safe_text(options.cache_root);need(options.timeout_ms&&options.timeout_ms<=60000,"Invalid plugin probe timeout");
  const auto card=canonical(options.card_root);auto root=card+"/VST2 Plugins";struct stat st{};
  if(lstat(root.c_str(),&st)){
   need(errno==ENOENT,"Cannot inspect VST2 Plugins");root=card+"/VST2-Plugins";
   if(lstat(root.c_str(),&st)){need(errno==ENOENT,"Cannot inspect legacy plugin folder");error.clear();return result;}
  }
  need(S_ISDIR(st.st_mode)&&!S_ISLNK(st.st_mode)&&canonical(root)==root,"VST2 Plugins must be a real card folder");
  make_directory(options.cache_root);auto cache=canonical(options.cache_root);need(!inside(cache,root),"RAM cache cannot be inside the plugin catalog");
  Temp temp(cache);std::vector<std::string>files;walk(root,root,0,files);std::size_t budget=0;
  for(const auto&path:files){std::ifstream header(path,std::ios::binary);char magic[4]{};header.read(magic,4);if(std::memcmp(magic,ELFMAG,4))continue;
   CatalogEntry item;item.relative_path=path.substr(root.size()+1);
   try{auto data=read_file(path,file_limit);Format format;if(!exported_format(data,format))continue;
    need(result.size()<128,"Too many plugin binaries");item.binary_sha256=hash(path,temp);
    item.cache_path=cache_bundle(path,root,cache,temp,item.bundle_sha256,budget,item.binary_sha256,data);
    std::vector<std::string>command=options.probe;command.push_back(format==Format::Vst2?"vst2":"clap");command.push_back(item.cache_path);command.push_back(temp.directory+"/result");
    unlink((temp.directory+"/result").c_str());
    need(run(command,"/dev/null",options.timeout_ms),"Plugin probe failed or timed out");
    auto packet=read_file(temp.directory+"/result",4u*1024u*1024u);need(decode_descriptor(packet.data(),packet.size(),item.descriptor),"Invalid plugin probe metadata");
    need(item.descriptor.format==format,"Plugin format changed during probe");item.available=true;
   }catch(const std::exception&e){item.error=e.what();}catch(...){item.error="Plugin probe failed";}
   auto ids=item.descriptor.factory_ids;
   result.push_back(std::move(item));
   const auto first=result.back();
   if(first.available)for(const auto&id:ids){
    if(id==first.descriptor.id)continue;
    need(result.size()<128,"Too many plugin factory instruments");
    auto other=first;other.available=false;other.error.clear();
    try{
     auto command=options.probe;command.push_back(first.descriptor.format==Format::Vst2?"vst2":"clap");command.push_back(first.cache_path);command.push_back(temp.directory+"/result");command.push_back(id);
     unlink((temp.directory+"/result").c_str());need(run(command,"/dev/null",options.timeout_ms),"Plugin factory member failed or timed out");
     auto packet=read_file(temp.directory+"/result",4u*1024u*1024u);need(decode_descriptor(packet.data(),packet.size(),other.descriptor)&&other.descriptor.id==id,"Plugin factory identity mismatch");other.available=true;
    }catch(const std::exception&e){other.error=e.what();}catch(...){other.error="Plugin factory member failed";}
    result.push_back(std::move(other));
   }
  }
  error.clear();return result;
 }catch(const std::exception&e){error=e.what();return result;}catch(...){error="Plugin catalog scan failed";return result;}
}
}
