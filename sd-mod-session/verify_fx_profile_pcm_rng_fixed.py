"""Live native Mixer FX through automatic sessions, real DSP and clock."""
from pathlib import Path
import hashlib,json,os,resource,subprocess
R=Path(__file__).resolve().parent
runtime=Path(os.environ.get('MPC_RUNTIME_ROOT',str(R.parent))).resolve()
stock=runtime/'extracted_v1.3.0/partitions/part3/usr/bin/MPC Sample'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
expected='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
assert sha(stock)==expected
root=os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')
out=R/'build/fx-profile-pcm-rng-fixed';out.mkdir(parents=True,exist_ok=True)
sources=['check_fx_profile_pcm_rng_fixed.c','check_mixer_fx_fixture.cc','src/mixer_session.cc','src/mixer_runtime.cc','src/input_fx.cc','src/mixer_fx.cc','src/fx_native.cc','src/mixer_sources.cc','src/resample_queue.cc','src/pad_source_abi.S','src/mixer_control.c','src/phone_input.c','src/mixer_archive.cc','src/mixer_live.c','src/mixer_live_native.c','src/mixer_route_native.c','src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c','src/fx_chain.c','src/fx_own.c', 'src/compressor_dsp.c','src/fx_eq.c','src/fx_catalog.c','src/pad_eq.c','src/pad_eq_native.c','src/music_settings.c']
tracked=sources+['check_mixer_session_native.c','check_fx_metadata.h','check_mixer_live_native.c','check_mixer_route_dsp.c','check_mixer_route_native.c','check_fx_native.c','src/mixer_session.h','src/mixer_runtime.h','src/mixer_fx.h','src/fx_native.h','src/mixer_sources.h','src/resample_queue.h','src/mixer_control.h','src/mixer_live.h','src/mixer_archive.h','src/mixer_view.h','src/mixer_buses.h','src/mixer_model.h','src/mixer_meters.h','src/mixer_route_native.h','src/fx_chain.h','src/fx_catalog.h','src/fx_eq.h','src/pad_eq.h','src/pad_eq_native.h','verify_fx_profile_pcm_rng_fixed.py']
tracked += ['src/fx_layout.inc']
tracked += ['src/fx_amp_models.inc']
tracked += [
    'check_mixer_fx.c',
    'src/audio_dsp_profile.h',
    'src/audio_render_budget.h',
    'src/fx_slot_profile.h'
]
(out/'verification.json').unlink(missing_ok=True)

tracked += [
    'verify_fx_slot_profile.py',
    'src/compressor.h',
    'src/fx_own.h'
]

before={p:sha(R/p) for p in tracked}
checks=[]

for mode,flags in [
    ('normal',[]),
    ('ubsan',[
        '-fsanitize=undefined',
        '-static-libubsan',
        '-fno-sanitize-recover=all'
    ])
]:
    pair={}

    for profile in ('off','on'):
        name=mode+'-'+profile

        profile_flags=(
            ['-DMPC_AUDIO_DSP_PROFILE=1']
            if profile=='on' else []
        )

        objects=[]

        for source in sources:
            cpp=source.endswith('.cc')

            obj=out/(
                name+'-'+Path(source).stem+'.o'
            )

            objects.append(str(obj))

            subprocess.run([
                'aarch64-linux-gnu-g++'
                if cpp else 'aarch64-linux-gnu-gcc',

                '-std=c++11' if cpp else '-std=c11',
                '-O1','-g',
                '-Wall','-Wextra','-Werror',
                '-mbranch-protection=standard',
                *profile_flags,*flags,
                '-c',source,'-o',str(obj)
            ],cwd=R,check=True)

        target=out/name

        subprocess.run([
            'aarch64-linux-gnu-g++',
            *flags,*objects,
            '-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free',
            '-pthread','-ldl','-lm',
            '-o',str(target)
        ],cwd=R,check=True)

        pcm=out/(name+'.pcm')
        pcm.unlink(missing_ok=True)

        env=dict(os.environ)
        env['AM_FX_PCM_DUMP']=str(pcm)

        result=subprocess.run([
            'qemu-aarch64','-L',root,
            str(target),str(stock)
        ],cwd=R,env=env,capture_output=True,
          text=True,timeout=120,
          preexec_fn=lambda:resource.setrlimit(
              resource.RLIMIT_CORE,(0,0)))

        log=result.stdout+result.stderr

        (out/(name+'.log')).write_text(log)

        print(name,flush=True)
        print(
            result.stdout
            if result.returncode==0 else log,
            end='',flush=True
        )

        result.check_returncode()
        assert 'PASS controlled native random seed' in result.stdout
        assert 'PASS all five native RNG imports bound' in result.stdout

        assert 'PASS Mixer native FX' in result.stdout
        assert 'PASS native FX PCM capture' in result.stdout

        assert pcm.is_file()
        assert pcm.stat().st_size>0

        pair[profile]=pcm

        checks.append(dict(
            name=name,
            passed=True,
            pcm_bytes=pcm.stat().st_size,
            pcm_sha256=sha(pcm)
        ))

    off=pair['off'].read_bytes()
    on=pair['on'].read_bytes()

    assert len(off)==len(on)

    if off!=on:
        first=next(
            i for i,(a,b) in enumerate(zip(off,on))
            if a!=b
        )

        raise AssertionError(
            f"{mode}: first PCM difference at byte {first}"
        )

    print(
        f"PASS {mode}: bit-identical native PCM "
        f"bytes={len(on)} sha256={sha(pair['on'])}",
        flush=True
    )

assert before=={p:sha(R/p) for p in tracked}
assert sha(stock)==expected

(out/'verification.json').write_text(
    json.dumps(dict(
        passed=True,
        checks=checks,
        pcm_bit_identical=True,
        production_profiler_tested=True,
        real_native_fx_tested=True,
        hardware_tested=False,
        sources_sha256=before,
        firmware_sha256=expected
    ),indent=2)+'\n'
)

print("PASS native FX PCM ON/OFF comparison")
