from pathlib import Path
import subprocess
import os
import hashlib
import json

R = Path(__file__).resolve().parent
O = R / "build/synth-dsp-benchmark-arm"
B = R / "build/synth-dsp-baseline"

O.mkdir(parents=True, exist_ok=True)

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

assert sha(B / "synth.c") == (
    "0a7d5b3e1269a0f629a98b888f7fbe6ac"
    "84e9cab828ec86dd6ef3c26bdf42e73"
)

assert sha(B / "synth.h") == (
    "d7318f7cd12bf7bc0292f7d00b02f5aab"
    "38bb4e10b053841fc35e83062652297"
)

flags = [
    "-std=c11",
    "-O2",
    "-Wall",
    "-Wextra",
    "-Werror",
    "-Isrc",
    "-DMPC_PAD_MIDI_RECORDING_TRIAL=1",
    "-DMPC_MULTI_INPUT_STAGE1=1",
    "-DMPC_MULTI_INPUT_STAGE2=1",
]

engines = {
    "baseline": B / "synth.c",
    "current": R / "src/synth.c",
}

report = {
    "hardware_tested": False,
    "architecture": "aarch64-qemu",
    "block_frames": 128,
    "sample_rate": 44100,
    "results": [],
}

for name, source in engines.items():
    subprocess.run([
        "aarch64-linux-gnu-gcc",
        "-mbranch-protection=standard",
        *flags,
        "check_synth_dsp_benchmark.c",
        str(source),
        "-lm",
        "-pthread",
        "-o", str(O / name),
    ], cwd=R, check=True)

for profile in range(6):
    for slots in (1, 4, 9):
        results = {}

        for name in engines:
            pcm = O / f"{name}-{profile}-{slots}.pcm"

            p = subprocess.run([
                "qemu-aarch64",
                "-L",
                os.environ.get(
                    "MPC_QEMU_SYSROOT",
                    "/home/user/mpc-rootfs-user-20260808"
                ),
                str(O / name),
                str(slots),
                str(profile),
                str(pcm),
            ], cwd=R, text=True,
               capture_output=True,
               check=True, timeout=300)

            print(name, p.stdout.strip(), flush=True)

            results[name] = {
                "sha256": sha(pcm),
                "measurement": p.stdout.strip(),
            }

        identical = (
            results["baseline"]["sha256"]
            == results["current"]["sha256"]
        )

        assert identical, (
            f"PCM mismatch: profile={profile}, slots={slots}"
        )

        report["results"].append({
            "profile": profile,
            "slots": slots,
            "pcm_identical": identical,
            **results,
        })

        print("PASS PCM identical", flush=True)

report["passed"] = True

(O / "verification.json").write_text(
    json.dumps(report, indent=2) + "\n"
)

print("PASS all 18 Synth DSP comparisons")
