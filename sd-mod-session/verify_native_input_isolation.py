from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/native-input-isolation';O.mkdir(parents=True,exist_ok=True)
c_sources=['src/source_channel.c','src/source_mixer.c','src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c','src/fx_chain.c','src/fx_own.c','src/compressor_dsp.c','src/fx_eq.c']
tracked=c_sources+['src/rear_native.cc','check_native_input_isolation.cc','src/sample_record.cc','src/sample_record.h','src/source_channel.h','src/source_input.h',Path(__file__).name];sha=lambda f:hashlib.sha256((R/f).read_bytes()).hexdigest();tracked+=['src/arrange_capture_clock.h', 'src/arrange_tempo_prepared.h', 'src/sample_record.h', 'src/sample_record_timeline.inc', 'src/record_count_in.h']
before={f:sha(f) for f in tracked};checks=[]
for mode,cc,cpp,flags,run in [('host','gcc','g++',[],[]),('host-asan','gcc','g++',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc','aarch64-linux-gnu-g++',['-mbranch-protection=standard'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')]),('arm-ubsan','aarch64-linux-gnu-gcc','aarch64-linux-gnu-g++',['-mbranch-protection=standard','-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')])]:
 common=['-O1','-g','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-DMPC_MULTI_INPUT_STAGE1=1','-DMPC_MULTI_INPUT_STAGE2=1','-DMPC_MULTI_INPUT_STAGE3=1',*flags];objects=[]
 for source in c_sources:
  obj=O/(mode+'-'+Path(source).stem+'.o');subprocess.run([cc,'-std=c11',*common,'-c',source,'-o',str(obj)],cwd=R,check=True);objects.append(str(obj))
 binary=O/mode;directory=O/(mode+'-takes');directory.mkdir(exist_ok=True)
 subprocess.run([cpp,'-std=c++17',*common,'-DMPC_MIXER_LIVE=1','check_native_input_isolation.cc','src/sample_record.cc',*objects,'-Wl,--gc-sections','-lm','-pthread','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run([*run,str(binary),str(directory)],cwd=R,text=True,capture_output=True,timeout=45);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(mode+': '+p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before=={f:sha(f) for f in tracked};(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,production_input_callback=True,stock_monitor_fixture=True,real_wav_io=True),indent=2)+'\n')
