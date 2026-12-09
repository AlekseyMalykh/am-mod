"""Real installed native audio and controller/archive acknowledgement bridge."""
from pathlib import Path
import hashlib,json,os,resource,subprocess
R=Path(__file__).resolve().parent
runtime=Path(os.environ.get('MPC_RUNTIME_ROOT',str(R.parent))).resolve()
stock=runtime/'extracted_v1.3.0/partitions/part3/usr/bin/MPC Sample'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
expected='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
assert sha(stock)==expected
root=os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')
out=R/'build/dsp-profile-overhead';out.mkdir(parents=True,exist_ok=True)
(out/'verification.json').unlink(missing_ok=True)
sources=['check_dsp_profile_overhead.c','src/mixer_session.cc','src/mixer_runtime.cc','src/mixer_fx.cc','src/fx_native.cc','src/mixer_sources.cc','src/resample_queue.cc','src/pad_source_abi.S','src/mixer_control.c','src/phone_input.c','src/mixer_archive.cc','src/mixer_live.c','src/mixer_live_native.c','src/mixer_route_native.c','src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c','src/fx_chain.c', 'src/fx_own.c', 'src/compressor_dsp.c','src/fx_eq.c','src/fx_catalog.c','src/pad_eq.c','src/pad_eq_native.c','src/music_settings.c']
tracked=sources+['check_mixer_live_native.c','check_mixer_route_dsp.c','check_mixer_route_native.c','check_fx_native.c','src/mixer_session.h','src/mixer_runtime.h','src/mixer_fx.h','src/fx_native.h','src/mixer_sources.h','src/resample_queue.h','src/mixer_control.h','src/mixer_live.h','src/mixer_archive.h','src/mixer_view.h','verify_audio_dsp_profile.py']
sources+=['src/input_fx.cc'];tracked+=['src/input_fx.cc','src/input_fx.h','src/audio_render_budget.h'];sources+=['src/arrange_frame_transport.c','src/arrange_frame_bridge.c','src/arrange_frame_shadow.c'];tracked+=sources+['check_mixer_session_native.c','src/arrange_frame_transport.h','src/arrange_frame_bridge.h','src/arrange_frame_shadow.h','src/pattern_tools.h'];tracked+=['src/mixer_stems.c','src/mixer_stems.h','src/arrange_audio_clock.h'];tracked+=['src/audio_dsp_profile.h'];before={p:sha(R/p) for p in tracked};checks=[]

tracked+=[
    'check_audio_dsp_profile.c',
    'verify_dsp_profile_overhead.py'
]

before={p:sha(R/p) for p in tracked}

import re,statistics

targets={}

for mode in ("off","on"):
    objects=[]

    flags=[
        "-DMPC_ARRANGE_SHADOW_TRIAL=1",
        "-DAM_SHADOW_ACTIVE_EXPORT_TEST=1"
    ]

    if mode=="on":
        flags+=["-DMPC_AUDIO_DSP_PROFILE=1"]

    for source in sources:
        cpp=source.endswith(".cc")

        obj=out/(mode+"-"+Path(source).stem+".o")

        objects.append(str(obj))

        subprocess.run([
            "aarch64-linux-gnu-g++" if cpp else
            "aarch64-linux-gnu-gcc",
            "-std=c++11" if cpp else "-std=c11",
            "-O1","-g",
            "-Wall","-Wextra","-Werror",
            "-mbranch-protection=standard",
            *flags,
            "-c",source,"-o",str(obj)
        ],cwd=R,check=True)

    target=out/mode

    subprocess.run([
        "aarch64-linux-gnu-g++",
        *objects,
        "-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free",
        "-pthread","-ldl","-lm",
        "-o",str(target)
    ],cwd=R,check=True)

    targets[mode]=target

results={"off":[],"on":[]}

for repeat in range(5):

    order=("off","on") if repeat%2==0 else ("on","off")

    for mode in order:
        result=subprocess.run([
            "qemu-aarch64","-L",root,
            str(targets[mode]),str(stock)
        ],cwd=R,capture_output=True,text=True,
          timeout=120)

        log=result.stdout+result.stderr

        (out/f"{mode}-{repeat}.log").write_text(log)

        result.check_returncode()

        lines=[
            line for line in result.stdout.splitlines()
            if line.startswith("PROFILE_BENCH ")
        ]

        assert len(lines)==1

        data=dict(re.findall(
            r"(\w+)=([^\s]+)",lines[0]
        ))

        results[mode].append(data)

        print(mode,repeat+1,lines[0],flush=True)

all_results=results["off"]+results["on"]

assert len({d["checksum"] for d in all_results})==1
assert len({d["frames"] for d in all_results})==1
assert len({d["rate"] for d in all_results})==1

def median(mode,key):
    return statistics.median(
        float(d[key]) for d in results[mode]
    )

off=median("off","mean_us")
on=median("on","mean_us")

delta=on-off

print("\n=== DSP PROFILER OVERHEAD ===")
print(f"OFF mean median: {off:.3f} us")
print(f"ON mean median:  {on:.3f} us")
print(f"Overhead:       {delta:+.3f} us")
print(f"Relative:       {delta/off*100:+.3f}%")

print(f"OFF p99 median: {median('off','p99_us'):.3f} us")
print(f"ON p99 median:  {median('on','p99_us'):.3f} us")

assert before=={p:sha(R/p) for p in tracked}
assert sha(stock)==expected

(out/"verification.json").write_text(
    json.dumps(dict(
        passed=True,
        checksum_match=True,
        profiler_off_mean_us=off,
        profiler_on_mean_us=on,
        overhead_us=delta,
        overhead_pct=delta/off*100,
        results=results,
        sources_sha256=before,
        hardware_tested=False,
        environment="QEMU ARM64"
    ),indent=2)+"\n"
)

print("PASS DSP profiler overhead comparison")
