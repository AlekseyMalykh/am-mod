#include "src/program_document.h"
#include <cstdio>
#include <exception>
int main(int argc,char**argv){int failures=0;
 for(int i=1;i<argc;++i)try{
  auto d=am_program::Document::read(argv[i]);
  std::printf("PASS document %s programs=%zu\n",argv[i],d.programs.size());
 }catch(const std::exception&e){++failures;std::printf("FAIL document %s: %s\n",argv[i],e.what());}
 return failures?1:0;
}
