"""Four pedals and three receiver voices: actual DSP, RT checks and production painter."""
from pathlib import Path
import hashlib,json,subprocess,sys
R=Path(__file__).resolve().parent
O=R/'build/pedal-radio';O.mkdir(parents=True,exist_ok=True)
core=['src/fx_own.c','src/fx_catalog.c','src/fx_chain.c','src/fx_eq.c','src/compressor_dsp.c',
      'src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c']
tracked=sorted(set(core+['check_pedal_radio.c','check_pedal_radio_view.c','check_guitar_fx.c','check_guitar_view.c',
                       'src/mixer_view.c','src/compressor_animation.c',Path(__file__).name]+
                   [p.relative_to(R).as_posix() for p in (R/'src').glob('fx*') if p.is_file()]))
digest=lambda:{n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked}
before=digest();checks=[]
profiles=[('host','gcc',[],[]),('host-asan','gcc',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),
          ('arm','aarch64-linux-gnu-gcc',['-mbranch-protection=standard'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),
          ('arm-ubsan','aarch64-linux-gnu-gcc',['-mbranch-protection=standard','-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]
if '--host-only' in sys.argv:profiles=profiles[:1]
for name,cc,flags,runner in profiles:
    for kind,test,view in [('dsp','check_pedal_radio.c',False),('old-pedals','check_guitar_fx.c',False),
                           ('view','check_pedal_radio_view.c',True),('old-view','check_guitar_view.c',True)]:
        target=O/(name+'-'+kind)
        extra=['src/mixer_view.c','src/compressor_animation.c'] if view else ['-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free']
        cmd=[cc,'-std=c11','-O2','-g','-Wall','-Wextra','-Werror',*flags,test,*core,*extra,'-lm','-pthread','-o',str(target)]
        subprocess.run(cmd,cwd=R,check=True)
        pictures=O/(name+'-'+kind+'-screens');pictures.mkdir(exist_ok=True)
        p=subprocess.run([*runner,str(target),*([str(pictures)] if view else [])],cwd=R,capture_output=True,text=True,timeout=180)
        (O/(name+'-'+kind+'.log')).write_text(p.stdout+p.stderr)
        print(name+'-'+kind+': '+p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name+'-'+kind)
        if kind=='view':
            traces=[(pictures/f'414d4f1a-{m}-0-0.trace').read_bytes() for m in range(3)]
            assert len(set(traces))==3,'receiver modes must have distinct pictures'
assert before==digest(),'sources changed during verification'
(O/('host-verification.json' if '--host-only' in sys.argv else 'verification.json')).write_text(
    json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,
                    real_dsp=True,rt_allocation_checked=True,block_partition_checked=True),indent=2)+'\n')
