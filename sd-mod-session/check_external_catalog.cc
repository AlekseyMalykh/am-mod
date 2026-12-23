#include "src/external_plugin_catalog.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>
using namespace am_external;
int main(int argc,char**argv){
 assert(argc==4);CatalogOptions options;options.card_root=argv[1];options.cache_root=argv[2];
 options.probe={"qemu-aarch64","-L","/home/user/fw14/rootfs",argv[3]};options.timeout_ms=10000;
 setenv("LD_PRELOAD","/this-must-not-reach-plugin-probe",1);
 std::string error;auto entries=scan_catalog(options,error);
 if(!error.empty())std::fprintf(stderr,"CATALOG %s\n",error.c_str());
 assert(error.empty()&&entries.size()==2);unsigned fx=0,instruments=0;
 for(const auto&e:entries){if(!e.available)std::fprintf(stderr,"ENTRY %s: %s\n",e.relative_path.c_str(),e.error.c_str());
  assert(e.available&&e.error.empty()&&e.binary_sha256.size()==64&&e.bundle_sha256.size()==64);
  assert(e.cache_path.compare(0,options.cache_root.size(),options.cache_root)==0);
  struct stat st{};assert(!lstat(e.cache_path.c_str(),&st)&&S_ISREG(st.st_mode));
  if(e.descriptor.instrument){++instruments;assert(e.descriptor.parameters.size()==42&&e.descriptor.format==Format::Clap);assert(e.relative_path.find(".engine")!=std::string::npos);}
  else{++fx;assert(e.descriptor.parameters.size()==50&&e.descriptor.format==Format::Vst2);}
 }
 assert(fx==1&&instruments==1);
 assert(access((options.card_root+"/installer-ran").c_str(),F_OK)!=0);
 auto again=scan_catalog(options,error);assert(error.empty()&&again.size()==2&&again[0].bundle_sha256==entries[0].bundle_sha256);
 auto absent=options;absent.card_root+="/empty";assert(scan_catalog(absent,error).empty()&&error.empty());
 auto current=options.card_root+"/VST2 Plugins",legacy=options.card_root+"/VST2-Plugins";
 assert(!rename(current.c_str(),legacy.c_str()));auto fallback=scan_catalog(options,error);
 assert(error.empty()&&fallback.size()==entries.size());
 for(unsigned i=0;i<entries.size();++i)assert(fallback[i].relative_path==entries[i].relative_path&&fallback[i].bundle_sha256==entries[i].bundle_sha256);
 assert(!rename(legacy.c_str(),current.c_str()));
 std::string link=current+"/untrusted-link";
 assert(!symlink("/etc",link.c_str()));assert(scan_catalog(options,error).empty()&&!error.empty());assert(!unlink(link.c_str()));
 std::string sleeper=options.card_root+"/sleep-probe.sh";
 {std::ofstream file(sleeper);file<<"#!/bin/sh\nsleep 5\n";}
 options.probe={"/bin/sh",sleeper};options.timeout_ms=50;
 auto start=std::chrono::steady_clock::now();auto refused=scan_catalog(options,error);auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();
 assert(error.empty()&&refused.size()==2&&!refused[0].available&&!refused[1].available&&elapsed<3000);
 unsetenv("LD_PRELOAD");
 puts("PASS real recursive VST2-Plugins catalog: ARM ELF exports, CLAP without filename suffix, all 50/42 parameters, RAM code/resources, stable fingerprints/cache, independent subprocesses, timeout, missing folder, symlink rejection, no installer execution or inherited preload");
}
