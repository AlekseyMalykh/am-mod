from pathlib import Path
import hashlib
import json
import os
import subprocess

R = Path(__file__).resolve().parent
O = R / "build/mixer-dsp-comparison"
B = R / "build/mixer-dsp-baseline"

O.mkdir(parents=True, exist_ok=True)

report_path = O / "verification.json"

if report_path.exists():
    report_path.unlink()

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

markers = {
    "mixer_buses.c": "MIX-OPT1",
    "synth_mixer.c": "MIX-OPT2",
}

for name, marker in markers.items():
    original = B / name
    current = R / "src" / name

    assert original.exists(), original
    assert marker not in original.read_text()
    assert marker in current.read_text(), marker
    assert sha(original) != sha(current), name

    print("Verified:", name, marker, flush=True)

flags = [
    "-std=c11",
    "-O2",
    "-g",
    "-Wall",
    "-Wextra",
    "-Werror",
    "-Isrc",
]

common = [
    "src/fx_own.c",
    "src/compressor_dsp.c",
    "src/fx_eq.c",
]

suites = {
    "mixer-buses": [
        "check_mixer_buses_pcm.c",
        "src/mixer_buses.c",
        "src/mixer_model.c",
        "src/mixer_meters.c",
    ],
    "synth-mixer": [
        "check_synth_mixer_pcm.c",
        "src/synth.c",
        "src/synth_tracks.c",
        "src/synth_mixer.c",
    ],
}

sysroot = os.environ.get(
    "MPC_QEMU_SYSROOT",
    "/home/user/mpc-rootfs-user-20260808"
)

modes = [
    ("host", "gcc", [], []),
    (
        "arm",
        "aarch64-linux-gnu-gcc",
        ["-mbranch-protection=standard"],
        ["qemu-aarch64", "-L", sysroot]
    ),
]

tracked = set()

for sources in suites.values():
    tracked.update(sources)

tracked.update(common)
tracked.update([
    "src/fx_chain.c",
    Path(__file__).name
])

for p in (R / "src").glob("*.h"):
    tracked.add(str(p.relative_to(R)))

for p in B.iterdir():
    if p.is_file():
        tracked.add(str(p.relative_to(R)))

before = {
    f: sha(R / f)
    for f in sorted(tracked)
}

report = {
    "hardware_tested": False,
    "native_device_tested": False,
    "sources_sha256": before,
    "results": [],
}

for mode, cc, extra, runner in modes:
    for suite, sources in suites.items():
        results = {}

        for version in ("baseline", "current"):
            print(
                f"\n=== {mode} {suite} {version} ===",
                flush=True
            )

            selected = []

            for src in sources + ["src/fx_chain.c"] + common:
                name = Path(src).name

                if version == "baseline" and name in (
                    "mixer_buses.c",
                    "synth_mixer.c",
                    "fx_chain.c"
                ):
                    selected.append(str(B / name))
                else:
                    selected.append(src)

            extra_flags = []

            if suite == "synth-mixer":
                extra_flags = [
                    "-DMPC_MULTI_INPUT_STAGE1=1",
                    "-DMPC_MULTI_INPUT_STAGE2=1",
                    "-DMPC_PAD_MIDI_RECORDING_TRIAL=1"
                ]

            binary = O / f"{mode}-{suite}-{version}"
            pcm = O / f"{mode}-{suite}-{version}.pcm"

            subprocess.run([
                cc, *flags, *extra, *extra_flags,
                *selected, "-lm", "-pthread",
                "-o", str(binary)
            ], cwd=R, check=True)

            if pcm.exists():
                pcm.unlink()

            p = subprocess.run([
                *runner, str(binary), str(pcm)
            ], cwd=R, text=True,
               capture_output=True, timeout=180)

            (O / f"{mode}-{suite}-{version}.log").write_text(
                p.stdout + p.stderr
            )

            print(p.stdout + p.stderr, flush=True)
            p.check_returncode()

            assert pcm.stat().st_size > 0

            results[version] = {
                "sha256": sha(pcm),
                "bytes": pcm.stat().st_size,
            }

            print(
                "PCM bytes:", results[version]["bytes"],
                "SHA256:", results[version]["sha256"],
                flush=True
            )

        assert results["baseline"] == results["current"], (
            f"PCM mismatch: {mode} {suite}"
        )

        report["results"].append({
            "mode": mode,
            "suite": suite,
            "pcm_identical": True,
            **results
        })

        print(
            f"PASS {mode} {suite} PCM identical",
            flush=True
        )

assert before == {
    f: sha(R / f)
    for f in sorted(tracked)
}

report["passed"] = True

report_path.write_text(
    json.dumps(report, indent=2) + "\n"
)

print("PASS all 4 Mixer DSP PCM comparisons")
