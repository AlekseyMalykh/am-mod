"""Connected spectrum contour: host ASan/UBSan and AArch64 UBSan."""
from pathlib import Path
import hashlib,json,os,subprocess
root=Path(__file__).resolve().parent
out=root/'build/spectrum-line'
out.mkdir(parents=True,exist_ok=True)
sources=['check_spectrum_trace.c','check_sample_spectrum.c','src/spectrum_trace.h',
         'src/spectrum_plot.h','src/pad_eq.c','src/music_settings.c','src/fx_eq.c',
         'src/resample_view.h',Path(__file__).name]
sha=lambda name:hashlib.sha256((root/name).read_bytes()).hexdigest()
before={name:sha(name) for name in sources}
checks=[]
for name,cc,flags,runner in [
    ('host','gcc',['-fsanitize=address,undefined'],[]),
    ('arm','aarch64-linux-gnu-gcc',['-fsanitize=undefined','-static-libubsan'],
     ['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')])]:
    for suite,files in [('trace',['check_spectrum_trace.c']),
                        ('sample',['check_sample_spectrum.c','src/pad_eq.c','src/music_settings.c','src/fx_eq.c'])]:
        target=out/(name+'-'+suite)
        subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,
            '-fno-sanitize-recover=all',*files,'-lm','-pthread','-o',str(target)],cwd=root,check=True)
        args=[str(out/('sample-'+name+'.trace'))] if suite=='sample' else []
        result=subprocess.run([*runner,str(target),*args],cwd=root,text=True,capture_output=True,timeout=30)
        (out/(target.name+'.log')).write_text(result.stdout+result.stderr)
        print(target.name+': '+result.stdout+result.stderr,end='',flush=True)
        result.check_returncode()
        checks.append(target.name)
assert before=={name:sha(name) for name in sources}
(out/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,
    sources_sha256=before,hardware_tested=False,card_written=False),indent=2)+'\n')
