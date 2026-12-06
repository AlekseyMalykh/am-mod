"""Stage 1 candidate value model: no Store, app, package or device writes."""
from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent
O=R/'build/block-instruments'
O.mkdir(parents=True,exist_ok=True)
sources=['src/block_instruments.cc','src/block_instruments_codec.cc','src/arrangement.cc','src/arrangement_codec.cc','src/pattern_model.cc','src/pattern_library.cc','src/pattern_codec.cc','src/midi_event.c','check_block_instruments.cc']
tracked=sources+['src/block_instruments.h','src/arrangement.h','src/pattern_model.h','src/pattern_library.h','src/synth_values.h','src/midi_event.h','src/step_native.h','verify_block_instruments.py']
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in tracked}
tracked+=['src/synth_channel.h'];before=digest();proof=O/'verification.json';proof.unlink(missing_ok=True);checks=[]
sysroot=os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')
for name,prefix,flags,runner in [('host','',[],[]),('host-asan','',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-',[],['qemu-aarch64','-L',sysroot]),('arm-ubsan','aarch64-linux-gnu-',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L',sysroot])]:
    objects=[]
    for source in sources:
        cpp=source.endswith('.cc');obj=O/(name+'-'+Path(source).name+'.o');objects.append(str(obj))
        subprocess.run([prefix+('g++' if cpp else 'gcc'),'-std=c++11' if cpp else '-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'-c',source,'-o',str(obj)],cwd=R,check=True)
    target=O/name;subprocess.run([prefix+'g++',*flags,*objects,'-o',str(target)],cwd=R,check=True)
    result=subprocess.run([*runner,str(target)],cwd=R,text=True,capture_output=True,timeout=90)
    (O/(name+'.log')).write_text(result.stdout+result.stderr);print(name,result.stdout+result.stderr,flush=True);result.check_returncode();assert 'PASS block instruments:' in result.stdout;checks.append(name)
assert before==digest()
proof.write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,stage='1 value model candidate',store_connected=False,ui_connected=False,xpj_writer_connected=False,application_built=False,package_built=False,card_written=False,hardware_tested=False),indent=2)+'\n')
