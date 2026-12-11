"""Shared LCD transport painter and source/selection contract under ARM/QEMU."""
from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/transport-strip';O.mkdir(parents=True,exist_ok=True)
sources=['src/arrange_transport.h','src/music_ui.c','src/music_ui.h','src/transport_strip.h','src/step_native.h','src/song_ui.h','src/music_settings.c','check_transport_strip.c','check_headers.c',Path(__file__).name]
sources+=['src/arrange_midi_take.h','src/arrange_midi_ui.inc']
digest=lambda:{s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in sources}
sources+=['src/arrange_capture_clock.h', 'src/arrange_tempo_prepared.h', 'src/sample_record.h', 'src/sample_record_timeline.inc', 'src/record_count_in.h']
before=digest();checks=[]
for name,flags in [('arm',[]),('arm-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
    target=O/name
    subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-Ibuild','-ffunction-sections','-fdata-sections',*flags,'check_transport_strip.c','src/music_settings.c','-Wl,--gc-sections','-ldl','-lm','-pthread','-o',str(target)],cwd=R,check=True)
    p=subprocess.run(['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808'),str(target),str(O/(name+'-draw.txt'))],cwd=R,text=True,capture_output=True,timeout=45)
    (O/(name+'.log')).write_text(p.stdout+p.stderr);print(p.stdout+p.stderr,flush=True);p.check_returncode();assert 'PASS transport strip:' in p.stdout;checks.append(name)
assert before==digest()
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,graphics='production common-display painter; fixture graphics and native source snapshot'),indent=2)+'\n')
