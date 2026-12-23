"""Pinned private one-event export proof. No packaging or SD installation."""
from pathlib import Path
import hashlib,json,subprocess,zipfile
R=Path(__file__).resolve().parent;O=R/'build/resample-fast-current';O.mkdir(exist_ok=True)
stock=Path('/mnt/c/Users/Алексей/Desktop/akai mpc sample/extracted_v1.3.0/partitions/part3/usr/bin/MPC Sample')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(stock)=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
sources=['src/resample_fast_native.cc','src/resample_fast_native.h','src/resample_fast_plan.c','src/resample_fast_plan.h','src/resample_fault.c','src/resample_fault.h','check_resample_fault.c','check_resample_writer.c','src/resample_output_file.h','check_resample_output_file.cc','check_resample_output_callback.cc','src/pad_source_abi.S','src/resample_stock.cc','src/resample_stock.h','src/resample_file_probe.h','check_resample_fast_plan.c','check_resample_fast_native.c','check_resample_pad_link.c','check_resample_fast_import.c','check_resample_service_context.c','check_fx_native.c','check_resample_stock.c','check_resample_stock_callback.cc','build/phone_hooks.h','verify_resample_fast_current.py']
before={s:sha(R/s) for s in sources}
for variant,flags in [('normal',[]),('ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 common=['-O1','-g','-Wall','-Wextra','-Werror','-mbranch-protection=standard',*flags]
 def run(args):
  subprocess.run(args,cwd=R,check=True)
 def check(binary,*args):
  p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(binary),*map(str,args)],cwd=R,capture_output=True,text=True,timeout=60)
  (O/(binary.name+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,end='');p.check_returncode()
 output=O/(variant+'-output-file');run(['aarch64-linux-gnu-g++','-std=c++11',*common,'check_resample_output_file.cc','-o',str(output)]);check(output)
 writer=O/(variant+'-writer');run(['aarch64-linux-gnu-gcc',*common,'check_resample_writer.c','-ldl','-lm','-o',str(writer)]);check(writer,stock)
 obj=O/(variant+'-native.o');run(['aarch64-linux-gnu-g++','-std=c++11',*common,'-c','src/resample_fast_native.cc','-o',str(obj)])
 fault=O/(variant+'-fault');run(['aarch64-linux-gnu-gcc',*common,'check_resample_fault.c','src/resample_fault.c','-ldl','-pthread','-o',str(fault)]);check(fault)
 plan=O/(variant+'-plan');run(['aarch64-linux-gnu-gcc',*common,'check_resample_fast_plan.c','src/resample_fast_plan.c','-lm','-o',str(plan)]);check(plan)
 native=O/(variant+'-native');run(['aarch64-linux-gnu-gcc',*common,'check_resample_fast_native.c','src/pad_source_abi.S','src/resample_fast_plan.c','src/resample_fault.c',str(obj),'-lstdc++','-pthread','-ldl','-lm','-o',str(native)]);check(native,stock);check(native,stock,'existing-bridge');check(native,stock,'primary-writer');check(native,stock,'seq-trace')
 check(native,stock,'pad-link');check(native,stock,'physical-output')
 links=O/(variant+'-pad-link');run(['aarch64-linux-gnu-gcc',*common,'check_resample_pad_link.c','-ldl','-lm','-o',str(links)]);check(links,stock)
 adapter=O/(variant+'-stock.o');callback=O/(variant+'-callback.o')
 for source,dest in [('src/resample_stock.cc',adapter),('check_resample_stock_callback.cc',callback)]:
  run(['aarch64-linux-gnu-g++','-std=c++11',*common,'-DMPC_FAST_RESAMPLE=1','-c',source,'-o',str(dest)])
 output_callback=O/(variant+'-output-callback.o');run(['aarch64-linux-gnu-g++','-std=c++11',*common,'-c','check_resample_output_callback.cc','-o',str(output_callback)])
 imported=O/(variant+'-import');run(['aarch64-linux-gnu-gcc',*common,'check_resample_fast_import.c','src/resample_fault.c',str(adapter),str(callback),str(output_callback),'-lstdc++','-pthread','-ldl','-lm','-o',str(imported)]);check(imported,stock)
 service_obj=O/(variant+'-service-stock.o');run(['aarch64-linux-gnu-g++','-std=c++11',*common,'-c','src/resample_stock.cc','-o',str(service_obj)])
 service=O/(variant+'-service');run(['aarch64-linux-gnu-gcc',*common,'check_resample_service_context.c',str(service_obj),str(callback),'-lstdc++','-pthread','-ldl','-lm','-o',str(service)]);check(service,stock)

assert before=={s:sha(R/s) for s in sources}
(O/"verification.json").write_text(json.dumps(dict(passed=True,sources_sha256=before,hardware_tested=False),indent=2)+"\n")
