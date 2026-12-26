from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/external-quantized-labels';O.mkdir(parents=True,exist_ok=True)
sources=['src/external_plugin.cc','src/external_plugin.h','src/third_party/nlohmann/json.hpp','check_external_label_fixture.cc','check_external_quantized_labels.cc',Path(__file__).name]
before={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources};checks=[]
for mode,cc,flags,run in [('host','g++',[],[]),('host-asan','g++',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-g++',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-g++',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 binary=O/mode
 subprocess.run([cc,'-std=c++17','-O1','-g',*flags,'check_external_quantized_labels.cc','src/external_plugin.cc','-ldl','-pthread','-o',str(binary)],cwd=R,check=True)
 for role in ['effect','synth']:
  fixture=O/(mode+'-'+role+'.so')
  subprocess.run([cc,'-std=c++17','-O1','-g','-shared','-fPIC',*(['-DLABEL_FIXTURE_SYNTH=1'] if role=='synth' else []),'check_external_label_fixture.cc','-o',str(fixture)],cwd=R,check=True)
  p=subprocess.run([*run,str(binary),str(fixture)],cwd=R,text=True,capture_output=True,timeout=30);(O/(mode+'-'+role+'.log')).write_text(p.stdout+p.stderr);print(mode,role,p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode+'-'+role)
assert before=={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False),indent=2))
