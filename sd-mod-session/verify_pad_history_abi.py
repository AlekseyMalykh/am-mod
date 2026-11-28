from pathlib import Path
import subprocess,json,hashlib,os
R=Path(__file__).resolve().parent;O=R/'build/pad-history-abi';O.mkdir(exist_ok=True)
stock=Path(os.environ['MPC_STOCK_APP']);assert hashlib.sha256(stock.read_bytes()).hexdigest()=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
cpp=['check_steps_support.cc','src/step_exceptions.cc','src/step_mute.cc','src/pad_output_stream.cc','src/pad_sample_source.cc','src/pad_memory_sample.cc','src/pad_sample_pool.cc','src/pad_assignment.cc','src/pad_resample_commit.cc','src/pad_resample_history.cc']
asm=['check_chop_pcm_support.S','check_steps_support.S','src/step_abi.S','src/pad_output_abi.S','src/pad_source_abi.S','src/pad_memory_abi.S','src/pad_assignment_abi.S']
tracked=cpp+asm+['src/native_command_table.h','src/pad_resample_history.h','src/pad_resample_commit.h','check_pad_resample_history.c','check_pad_resample_commit.c',Path(__file__).name]
before={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked};checks=[]
for mode,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 objects=[]
 for s in cpp:
  obj=O/(mode+'-'+Path(s).name+'.o');objects.append(str(obj));subprocess.run(['aarch64-linux-gnu-g++','-std=c++11','-c','-O1','-g','-Wall','-Wextra','-Werror',*flags,s,'-o',str(obj)],check=True)
 binary=O/mode;subprocess.run(['aarch64-linux-gnu-gcc','-O1','-g','-Wall','-Wextra','-Werror',*flags,'-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Ibuild','check_pad_resample_history.c',*asm,*objects,'-lstdc++','-ldl','-pthread','-lm','-o',str(binary)],check=True)
 p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(binary),str(stock)],capture_output=True,text=True,timeout=60);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(mode,p.stdout[-1400:]+p.stderr[-700:],flush=True);p.check_returncode();checks.append(mode)
assert before=={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False),indent=2)+'\n')
