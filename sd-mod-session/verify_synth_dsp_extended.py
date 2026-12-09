from pathlib import Path
import subprocess
import hashlib
import json
import os

R = Path(__file__).resolve().parent
O = R / "build/synth-dsp-extended"
B = R / "build/synth-dsp-baseline"

O.mkdir(parents=True, exist_ok=True)

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

engines = {
    "baseline": B / "synth.c",
    "current": R / "src/synth.c",
}

assert sha(engines["baseline"]) == (
    "0a7d5b3e1269a0f629a98b888f7fbe6ac"
    "84e9cab828ec86dd6ef3c26bdf42e73"
)

tracked = [
    engines["baseline"],
    engines["current"],
    B / "synth.h",
    R / "src/synth.h",
    R / "check_synth_dsp_extended.c",
    Path(__file__).resolve(),
]

before = {
    str(p.relative_to(R)): sha(p)
    for p in tracked
}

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

sysroot = os.environ.get(
    "MPC_QEMU_SYSROOT",
    "/home/user/mpc-rootfs-user-20260808"
)

modes = [
    ("host", "gcc", [], []),
    ("arm", "aarch64-linux-gnu-gcc",
     ["-mbranch-protection=standard"],
     ["qemu-aarch64", "-L", sysroot]),
]

report = {
    "hardware_tested": False,
    "sources_sha256": before,
    "results": [],
}

for mode, cc, extra, runner in modes:
    for frames in (1, 63, 128, 129, 512):

        for name, source in engines.items():
            binary = O / f"{mode}-{name}-{frames}"

            subprocess.run([
                cc, *flags, *extra,
                f"-DFRAMES={frames}",
                "check_synth_dsp_extended.c",
                str(source),
                "-lm", "-pthread",
                "-o", str(binary),
            ], cwd=R, check=True)

        profiles = range(6,24) if frames==128 else (
            6, 7, 8, 17, 18, 23
        )

        for profile in profiles:
            hashes = {}

            for name in engines:
                binary = O / f"{mode}-{name}-{frames}"
                pcm = O / f"{mode}-{name}-{frames}-{profile}.pcm"

                p = subprocess.run([
                    *runner,
                    str(binary),
                    "1",
                    str(profile),
                    str(pcm),
                ], cwd=R, text=True,
                   capture_output=True, timeout=300)

                if p.returncode:
                    print(p.stdout, p.stderr, flush=True)

                p.check_returncode()

                hashes[name] = sha(pcm)
                pcm.unlink()

            assert hashes["baseline"] == hashes["current"], (
                f"PCM mismatch: {mode} "
                f"frames={frames} profile={profile}"
            )

            report["results"].append({
                "mode": mode,
                "frames": frames,
                "profile": profile,
                "pcm_sha256": hashes["current"],
                "pcm_identical": True,
            })

            print(
                f"PASS {mode} frames={frames} "
                f"profile={profile} PCM identical",
                flush=True
            )

assert before == {
    str(p.relative_to(R)): sha(p)
    for p in tracked
}

report["passed"] = True

(O / "verification.json").write_text(
    json.dumps(report,indent=2)+"\n"
)

print(
    f"PASS all {len(report['results'])} "
    "extended DSP comparisons"
)
