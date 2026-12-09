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
out=R/'build/fx-profile-silent-bench';out.mkdir(parents=True,exist_ok=True)
sources=['check_fx_profile_silent_bench.c','check_mixer_fx_fixture.cc','src/mixer_session.cc','src/mixer_runtime.cc','src/input_fx.cc','src/mixer_fx.cc','src/fx_native.cc','src/mixer_sources.cc','src/resample_queue.cc','src/pad_source_abi.S','src/mixer_control.c','src/phone_input.c','src/mixer_archive.cc','src/mixer_live.c','src/mixer_live_native.c','src/mixer_route_native.c','src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c','src/fx_chain.c','src/fx_own.c', 'src/compressor_dsp.c','src/fx_eq.c','src/fx_catalog.c','src/pad_eq.c','src/pad_eq_native.c','src/music_settings.c']
tracked=sources+['check_mixer_session_native.c','check_fx_metadata.h','check_mixer_live_native.c','check_mixer_route_dsp.c','check_mixer_route_native.c','check_fx_native.c','src/mixer_session.h','src/mixer_runtime.h','src/mixer_fx.h','src/fx_native.h','src/mixer_sources.h','src/resample_queue.h','src/mixer_control.h','src/mixer_live.h','src/mixer_archive.h','src/mixer_view.h','src/mixer_buses.h','src/mixer_model.h','src/mixer_meters.h','src/mixer_route_native.h','src/fx_chain.h','src/fx_catalog.h','src/fx_eq.h','src/pad_eq.h','src/pad_eq_native.h','verify_fx_profile_silent_bench.py']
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



trial='build/fx-profile-same-binary/mixer_live_native_trial.c'

assert sources.count('src/mixer_live_native.c')==1

sources=[
    trial if p=='src/mixer_live_native.c' else p
    for p in sources
]

tracked=list(dict.fromkeys([
    *tracked,
    trial,
    'src/mixer_live_native.c',
    'check_fx_profile_pcm_rng_fixed.c',
    'verify_fx_profile_pcm_rng_fixed.py'
]))

before={p:sha(R/p) for p in tracked}

checks=[]
bench_results=[]
import re,statistics

comparisons=[]
all_identical=True

report=out/'verification.json'
report.unlink(missing_ok=True)

for mode,flags in [
    ('normal',[]),
    ('ubsan',[
        '-fsanitize=undefined',
        '-static-libubsan',
        '-fno-sanitize-recover=all'
    ])
]:
    objects=[]

    for source in sources:
        cpp=source.endswith('.cc')

        obj=out/(mode+'-'+Path(source).stem+'.o')

        objects.append(str(obj))

        subprocess.run([
            'aarch64-linux-gnu-g++'
            if cpp else 'aarch64-linux-gnu-gcc',

            '-std=c++11' if cpp else '-std=c11',
            '-O1','-g',
            '-Wall','-Wextra','-Werror',
            '-mbranch-protection=standard',
            '-DMPC_AUDIO_DSP_PROFILE=1',
            '-iquote','src',
            *flags,
            '-c',source,'-o',str(obj)
        ],cwd=R,check=True)

    target=out/mode

    subprocess.run([
        'aarch64-linux-gnu-g++',
        *flags,*objects,
        '-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free',
        '-pthread','-ldl','-lm',
        '-o',str(target)
    ],cwd=R,check=True)

    binary_hash=sha(target)

    print(
        f"BINARY {mode} sha256={binary_hash}",
        flush=True
    )


    repeats=int(os.environ.get("AM_BENCH_REPEATS","1"))
    assert 1<=repeats<=5

    for effects in (4,8,16):
        reference=None

        for repeat in range(repeats):
            order=[(repeat+i)%3 for i in range(3)]

            for profile in order:
                name=f"{mode}-fx{effects}-{profile}-{repeat}"

                pcm=out/(name+".pcm")
                pcm.unlink(missing_ok=True)

                env=dict(os.environ)
                env["AM_TEST_PROFILE_MODE"]=str(profile)
                env["AM_TEST_FX_COUNT"]=str(effects)
                env["AM_TEST_SILENT"]="1"
                env["AM_FX_PCM_DUMP"]=str(pcm)

                assert sha(target)==binary_hash

                result=subprocess.run([
                    "qemu-aarch64","-L",root,
                    str(target),str(stock)
                ],cwd=R,env=env,capture_output=True,
                  text=True,timeout=300,
                  preexec_fn=lambda:resource.setrlimit(
                      resource.RLIMIT_CORE,(0,0)))

                log=result.stdout+result.stderr

                (out/(name+".log")).write_text(log)

                if result.returncode:
                    print(log,flush=True)

                result.check_returncode()

                for marker in [
                    "PASS scalable native FX benchmark",
                    "PASS runtime profile activity verified",
                    f"BENCH_CONFIG effects={effects}"
                ]:
                    assert marker in result.stdout,marker

                lines=[
                    line for line in result.stdout.splitlines()
                    if line.startswith("ACTIVE_FX_BENCH ")
                ]

                assert len(lines)==1

                bench=dict(re.findall(
                    r"(\w+)=([^\s]+)",lines[0]
                ))

                assert int(bench["mode"])==profile
                assert int(bench["effects"])==effects
                assert int(bench["blocks"])==256
                assert int(bench["frames"])==2048
                assert int(bench["rate"])==48000

                assert int(bench["process_calls"])==(
                    256*effects*8)

                data=pcm.read_bytes()

                assert len(data)==258*16384

                if reference is None:
                    reference=data

                identical=data==reference

                all_identical=all_identical and identical

                bench.update(
                    configuration=mode,
                    repeat=repeat,
                    pcm_identical=identical,
                    pcm_sha256=sha(pcm),
                    binary_sha256=binary_hash
                )

                bench_results.append(bench)

                print(name,lines[0],flush=True)

                for line in result.stdout.splitlines():
                    if line.startswith((
                        "PROFILE_ACTIVITY",
                        "BENCH_LIFECYCLE",
                        "BENCH_SILENCE"
                    )):
                        print(line,flush=True)

                print("PCM_IDENTICAL",identical,flush=True)

print("\n=== SCALABLE FX BENCHMARK ===")

summary=[]

for mode in ("normal","ubsan"):
    for effects in (4,8,16):
        means=[]
        p99=[]

        for profile in range(3):
            rows=[
                x for x in bench_results
                if x["configuration"]==mode
                and int(x["effects"])==effects
                and int(x["mode"])==profile
            ]

            assert len(rows)==repeats

            means.append(statistics.median(
                float(x["mean_us"]) for x in rows
            ))

            p99.append(statistics.median(
                float(x["p99_us"]) for x in rows
            ))

        a,b,c=means

        row=dict(
            configuration=mode,
            effects=effects,
            mean_a_us=a,
            mean_b_us=b,
            mean_c_us=c,
            dsp_overhead_us=b-a,
            fx_overhead_us=c-b,
            total_overhead_us=c-a,
            total_overhead_pct=(c-a)/a*100,
            p99_us=p99
        )

        summary.append(row)

        print(
            f"{mode} FX={effects:2d} "
            f"A={a:.3f} B={b:.3f} C={c:.3f} "
            f"FX_OVERHEAD={c-b:+.3f} us "
            f"TOTAL={(c-a)/a*100:+.3f}%",
            flush=True
        )

assert before=={p:sha(R/p) for p in tracked}
assert sha(stock)==expected

(out/"verification.json").write_text(
    json.dumps(dict(
        passed=all_identical,
        pcm_bit_identical=all_identical,
        repeats=repeats,
        results=bench_results,
        summary=summary,
        sources_sha256=before,
        firmware_sha256=expected,
        hardware_tested=False,
        environment="QEMU ARM64"
    ),indent=2)+"\n"
)

assert all_identical,"Scalable FX PCM mismatch"

print("PASS scalable native FX benchmark comparisons")
