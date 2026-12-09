from pathlib import Path
import hashlib
import json
import os
import re
import subprocess

R = Path(__file__).resolve().parent

out = R / "build/fx-profile-continuity"
out.mkdir(parents=True, exist_ok=True)
(out / "verification.json").unlink(missing_ok=True)

root = os.environ.get(
    "MPC_QEMU_SYSROOT",
    "/home/user/mpc-rootfs-user-20260808"
)

sources = [
    "check_fx_profile_continuity.c",
    "src/fx_chain.c",
    "src/fx_own.c",
    "src/fx_eq.c",
    "src/compressor_dsp.c"
]

tracked = sources + [
    "check_fx_continuity.c",
    "src/fx_chain.h",
    "src/fx_own.h",
    "src/compressor.h",
    "src/fx_eq.h",
    "src/fx_slot_profile.h",
    "verify_fx_profile_continuity.py"
]

def hashes():
    return {
        p: hashlib.sha256((R / p).read_bytes()).hexdigest()
        for p in tracked
    }

before = hashes()
results = []

for arch in ("host", "arm"):
    compiler = (
        "gcc" if arch == "host"
        else "aarch64-linux-gnu-gcc"
    )

    runner = (
        [] if arch == "host"
        else ["qemu-aarch64", "-L", root]
    )

    for sanitizer in ("normal", "ubsan"):
        flags = []

        if sanitizer == "ubsan":
            flags += [
                "-fsanitize=undefined",
                "-fno-sanitize-recover=all"
            ]

            if arch == "arm":
                flags += ["-static-libubsan"]

        pair = {}

        for mode in ("off", "on"):
            name = f"{arch}-{sanitizer}-{mode}"
            target = out / name

            profile = (
                ["-DMPC_AUDIO_DSP_PROFILE=1"]
                if mode == "on" else []
            )

            subprocess.run([
                compiler,
                "-std=c11",
                *sources,
                "-O1", "-g",
                "-Wall", "-Wextra", "-Werror",
                *flags,
                *profile,
                "-pthread", "-lm",
                "-o", str(target)
            ], cwd=R, check=True)

            result = subprocess.run(
                [*runner, str(target)],
                cwd=R,
                capture_output=True,
                text=True,
                timeout=30
            )

            log = result.stdout + result.stderr
            (out / f"{name}.log").write_text(log)

            print(name, flush=True)
            print(log, end="", flush=True)

            result.check_returncode()

            assert "PASS FX continuity:" in result.stdout

            rows = [
                line for line in result.stdout.splitlines()
                if line.startswith("FX_TAIL_PCM ")
            ]

            assert len(rows) == 1

            data = dict(re.findall(
                r"(\w+)=([^\s]+)", rows[0]
            ))

            if mode == "on":
                assert int(data["calls"]) > 0
                assert int(data["frames"]) > 0
                assert int(data["silent"]) > 0
            else:
                assert int(data["calls"]) == 0
                assert int(data["frames"]) == 0
                assert int(data["silent"]) == 0

            pair[mode] = data
            results.append(dict(name=name, **data))

        assert pair["off"]["hash"] == pair["on"]["hash"]

        print(
            f"PASS {arch}-{sanitizer} "
            f"PCM checksum ON/OFF identical: "
            f"{pair['on']['hash']}",
            flush=True
        )

assert before == hashes()

report = dict(
    passed=True,
    configurations=8,
    pcm_checksum_match=True,
    real_native_fx_tested=False,
    production_profiler_tested=False,
    hardware_tested=False,
    results=results,
    sources_sha256=before
)

(out / "verification.json").write_text(
    json.dumps(report, indent=2) + "\n"
)

print("PASS FX profile continuity: all 8 configurations")
