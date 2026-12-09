from pathlib import Path
import hashlib
import json
import os
import subprocess

R=Path(__file__).resolve().parent
out=R/"build/fx-profile-capacity"

out.mkdir(parents=True,exist_ok=True)
(out/"verification.json").unlink(missing_ok=True)

tracked=[
    "check_fx_profile_capacity.c",
    "verify_fx_profile_capacity.py",
    "src/mixer_live_native.c"
]

tracked+=sorted(
    str(p.relative_to(R))
    for p in (R/"src").rglob("*.h")
)

def hashes():
    return {
        p:hashlib.sha256((R/p).read_bytes()).hexdigest()
        for p in tracked
    }

before=hashes()

root=os.environ.get(
    "MPC_QEMU_SYSROOT",
    "/home/user/mpc-rootfs-user-20260808"
)

checks=[]

for arch in ("host","arm"):
    compiler=(
        "gcc" if arch=="host"
        else "aarch64-linux-gnu-gcc"
    )

    runner=(
        [] if arch=="host"
        else ["qemu-aarch64","-L",root]
    )

    for mode in ("normal","ubsan"):
        name=f"{arch}-{mode}"
        target=out/name
        flags=[]

        if mode=="ubsan":
            flags=[
                "-fsanitize=undefined",
                "-fno-sanitize-recover=all"
            ]

            if arch=="arm":
                flags+=["-static-libubsan"]

        subprocess.run([
            compiler,
            "-std=c11",
            "-O1","-g",
            "-Wall","-Wextra","-Werror",
            "-DMPC_AUDIO_DSP_PROFILE=1",
            "-ffunction-sections",
            "-fdata-sections",
            *flags,
            "check_fx_profile_capacity.c",
            "-Wl,--gc-sections",
            "-pthread","-ldl","-lm",
            "-o",str(target)
        ],cwd=R,check=True)

        result=subprocess.run(
            [*runner,str(target)],
            cwd=R,capture_output=True,
            text=True,timeout=60
        )

        log=result.stdout+result.stderr

        (out/f"{name}.log").write_text(log)

        print(name,flush=True)
        print(log,end="",flush=True)

        result.check_returncode()

        assert "PASS FX profile capacity stress test" in result.stdout

        checks.append(dict(
            name=name,
            passed=True,
            output=result.stdout
        ))

assert before==hashes()

(out/"verification.json").write_text(
    json.dumps(dict(
        passed=True,
        capacity=128,
        real_profiler_tested=True,
        hardware_tested=False,
        full_audio_graph_tested=False,
        checks=checks,
        sources_sha256=before
    ),indent=2)+"\n"
)

print("PASS FX profile capacity: all 4 configurations")
