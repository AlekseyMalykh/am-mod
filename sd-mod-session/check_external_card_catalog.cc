#include "src/external_plugin_catalog.h"
#include <cstdio>
#include <cassert>
int main(int argc,char**argv){
 assert(argc==6);am_external::CatalogOptions o;o.card_root=argv[1];o.cache_root=argv[2];o.probe={"qemu-aarch64","-L",argv[4],argv[3]};o.timeout_ms=10000;
 std::string error;auto entries=am_external::scan_catalog(o,error);unsigned good=0,bad=0;
 for(const auto&e:entries){std::printf("%s %s %s %s\n",e.available?"PASS":"FAIL",e.relative_path.c_str(),e.descriptor.name.c_str(),e.error.c_str());e.available?++good:++bad;}
 if(!error.empty())std::fprintf(stderr,"SCAN %s\n",error.c_str());
 assert(error.empty()&&!bad&&good==(unsigned)std::atoi(argv[5]));std::printf("PASS complete card catalog: %u ARM64 plugins, cached code/dependencies and read-only resources\n",good);
}
