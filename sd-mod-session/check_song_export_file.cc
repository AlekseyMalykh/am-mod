#include "src/song_export_file.h"
#include <cassert>
#include <string>
#include <fstream>
int main(){
 char root[]="/tmp/Arrange-export-root-XXXXXX";assert(mkdtemp(root));std::string samples=std::string(root)+"/Samples";assert(!mkdir(samples.c_str(),0700));
 char output[4096]="untouched";assert(song_export_reserve_at(root,"Песня",output,sizeof output));std::string first=output;
 {std::ofstream f(first);f<<"previous export";assert(f.good());}
 assert(song_export_reserve_at(root,"Песня",output,sizeof output)&&first!=output&&strstr(output,"-001.wav"));std::string second=output;
 {std::ifstream f(first);std::string kept;std::getline(f,kept);assert(kept=="previous export");}
 std::string folder=samples+"/User/Export",stem=folder+"/Folder";assert(!mkdir(stem.c_str(),0700));
 assert(song_export_reserve_at(root,"Folder",output,sizeof output)&&strstr(output,"Folder-001.wav"));std::string third=output;
 const char*invalid[]={"",".","..","../escape","/absolute","back\\slash","bad:name","trailing ","trailing.","new\nline",".hidden"};
 for(const auto*name:invalid){snprintf(output,sizeof output,"untouched");assert(!song_export_reserve_at(root,name,output,sizeof output)&&!strcmp(output,"untouched"));}
 char small[4]="old";assert(!song_export_reserve_at(root,"Small",small,sizeof small)&&!strcmp(small,"old"));
 assert(!unlink(first.c_str())&&!unlink(second.c_str())&&!unlink(third.c_str())&&!rmdir(stem.c_str()));
 assert(!rmdir(folder.c_str())&&!rmdir((samples+"/User").c_str()));
 std::string target=std::string(root)+"/Other";assert(!mkdir(target.c_str(),0700));assert(!symlink(target.c_str(),(samples+"/User").c_str()));
 assert(!song_export_reserve_at(root,"Linked",output,sizeof output));assert(!unlink((samples+"/User").c_str()));
 assert(!rmdir(samples.c_str()));assert(!symlink(target.c_str(),samples.c_str()));assert(!song_export_reserve_at(root,"Linked",output,sizeof output));
 assert(!unlink(samples.c_str())&&!rmdir(target.c_str())&&!rmdir(root));
 puts("PASS export file reservation: UTF8, existing WAV/stem folder preserved with suffix, invalid/traversal/absolute names and undersized output rejected, no symlink descent; temporary owned fixtures only");
}
