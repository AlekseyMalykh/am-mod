from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-audio-ranges';O.mkdir(exist_ok=True)
stock=Path(os.environ['MPC_STOCK_APP']);assert hashlib.sha256(stock.read_bytes()).hexdigest()=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
cpp=['src/step_exceptions.cc','src/step_mute.cc','src/batch_copy.cc','src/batch_events.cc','check_steps_support.cc']
sources=cpp+['src/batch_copy.h','check_chop_native.c','check_batch_native.c','check_steps_support.S','check_chop_support.S','src/step_abi.S','check_chop_pcm.c','check_chop_pcm_support.S','check_chop_pipeline.c','check_chop_pipeline_support.S',Path(__file__).name]
before={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources};checks=[]
for mode,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 objects=[]
 for source in cpp:
  obj=O/(mode+'-'+Path(source).name+'.o');objects.append(str(obj));subprocess.run(['aarch64-linux-gnu-g++','-c','-std=c++11','-O1','-g','-Wall','-Wextra','-Werror','-fPIC',*flags,source,'-o',str(obj)],check=True)
 for name,support in [('native',['check_chop_support.S']),('pcm',['check_chop_pcm_support.S']),('pipeline',['check_chop_pipeline_support.S','check_chop_pcm_support.S'])]:
  target=O/(mode+'-'+name)
  subprocess.run(['aarch64-linux-gnu-gcc','-O1','-g','-Wall','-Wextra','-Werror','-DMPC_EXPERIMENTAL_CHOP_EXPORT=1','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Ibuild',*flags,'check_chop_'+name+'.c',*support,'check_steps_support.S','src/step_abi.S',*objects,'-lstdc++','-ldl','-lpthread','-lm','-o',str(target)],check=True)
  p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(target),str(stock)],capture_output=True,text=True,timeout=60);(O/(mode+'-'+name+'.log')).write_text(p.stdout+p.stderr);print(mode,name,p.stdout[-1800:]+p.stderr[-1800:],flush=True);p.check_returncode();checks.append(mode+'-'+name)
assert before=={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,native_copy_extract=True,pcm='native TrimProcessingStream over fixture PCM; allocation/pool adapters'),indent=2)+'\n')
