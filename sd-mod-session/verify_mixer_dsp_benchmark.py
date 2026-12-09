from pathlib import Path
import subprocess
import hashlib
import statistics
import json
import re

R = Path(__file__).resolve().parent
B = R / "build/mixer-dsp-baseline"
O = R / "build/mixer-dsp-benchmark"

O.mkdir(parents=True, exist_ok=True)

report_path = O / "verification.json"

if report_path.exists():
    report_path.unlink()

common = [
    "check_mixer_dsp_benchmark.c",
    "src/mixer_model.c",
    "src/mixer_meters.c",
    "src/fx_own.c",
    "src/compressor_dsp.c",
    "src/fx_eq.c",
]

versions = {
    "baseline": [
        B / "mixer_buses.c",
        B / "fx_chain.c"
    ],
    "current": [
        R / "src/mixer_buses.c",
        R / "src/fx_chain.c"
    ],
}

tracked = {
    R / name for name in common
}

tracked.update(R.glob("src/*.h"))
tracked.update(B.glob("*.h"))
tracked.add(Path(__file__).resolve())

for files in versions.values():
    tracked.update(files)

def hashes():
    return {
        str(p.relative_to(R)):
            hashlib.sha256(p.read_bytes()).hexdigest()
        for p in sorted(tracked)
    }

before = hashes()

for name, sources in versions.items():

    subprocess.run([
        "gcc",
        "-std=c11",
        "-O2",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-Isrc",
        *common,
        *map(str,sources),
        "-lm",
        "-o",str(O/name)
    ],cwd=R,check=True)

results = []

for capacity in (128,512,2048,8192):
    for effects in (0,4,9):

        timings = {
            "baseline": [],
            "current": []
        }

        checksums = set()

        for repeat in range(3):

            order = (
                ("baseline","current")
                if repeat%2==0 else
                ("current","baseline")
            )

            for name in order:

                output = subprocess.check_output([
                    str(O/name),
                    str(capacity),
                    str(effects)
                ],cwd=R,text=True,timeout=180)

                print(name,output.strip(),flush=True)

                mean = re.search(
                    r"mean_us=([\d.]+)",output
                )

                checksum = re.search(
                    r"checksum=([-\d.]+)",output
                )

                assert mean and checksum

                timings[name].append(float(mean[1]))
                checksums.add(checksum[1])

        assert len(checksums)==1, "Checksum mismatch"

        a = statistics.median(timings["baseline"])
        b = statistics.median(timings["current"])

        result = {
            "capacity":capacity,
            "effects":effects,
            "baseline_us":a,
            "current_us":b,
            "reduction_pct":100*(1-b/a),
            "speedup":a/b,
            "runs":timings
        }

        results.append(result)

        print(
            f"RESULT capacity={capacity} fx={effects} "
            f"{a:.3f} -> {b:.3f} us "
            f"reduction={100*(1-b/a):.1f}% "
            f"speedup={a/b:.2f}x\n",
            flush=True
        )

assert hashes()==before

report_path.write_text(json.dumps({
    "passed":True,
    "architecture":"host",
    "hardware_tested":False,
    "sources_sha256":before,
    "results":results
},indent=2)+"\n")

print("PASS all 12 Mixer performance scenarios")
