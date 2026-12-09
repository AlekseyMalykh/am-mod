from pathlib import Path
import hashlib,json,os,subprocess

R=Path(__file__).resolve().parent
O=R/"build/usb-ring-diag"
O.mkdir(parents=True,exist_ok=True)

(O/"verification.json").unlink(missing_ok=True)

files=[
    "check_usb_ring_diag.c",
    "verify_usb_ring_diag.py",
    "src/usb_audio.c",
    "src/usb_audio.h"
]

def hashes():
    return {
        f:hashlib.sha256((R/f).read_bytes()).hexdigest()
        for f in files
    }

before=hashes()

root=os.environ.get(
    "MPC_QEMU_SYSROOT",
    "/home/user/mpc-rootfs-user-20260808"
)

checks=[]

for mode,cc,flags,runner in [
    ("host","gcc",[],[]),
    ("host-sanitize","gcc",[
        "-fsanitize=address,undefined",
        "-fno-sanitize-recover=all"
    ],[]),
    ("arm","aarch64-linux-gnu-gcc",[
        "-mbranch-protection=standard"
    ],["qemu-aarch64","-L",root]),
    ("arm-ubsan","aarch64-linux-gnu-gcc",[
        "-mbranch-protection=standard",
        "-fsanitize=undefined",
        "-static-libubsan",
        "-fno-sanitize-recover=all"
    ],["qemu-aarch64","-L",root])
]:
    target=O/mode

    subprocess.run([
        cc,"-std=c11","-O1","-g",
        "-Wall","-Wextra","-Werror",
        *flags,
        "check_usb_ring_diag.c",
        "src/usb_audio.c",
        "-lm","-pthread",
        "-o",str(target)
    ],cwd=R,check=True)

    result=subprocess.run(
        [*runner,str(target)],
        cwd=R,
        text=True,
        capture_output=True,
        timeout=30
    )

    log=result.stdout+result.stderr

    (O/(mode+".log")).write_text(log)

    print(mode,log,flush=True)

    result.check_returncode()

    assert "PASS USB Ring diagnostics:" in result.stdout

    checks.append(mode)

assert before==hashes()

(O/"verification.json").write_text(
    json.dumps(dict(
        passed=True,
        checks=checks,
        sources_sha256=before,
        hardware_tested=False,
        card_written=False
    ),indent=2)+"\n"
)

print("PASS all USB Ring diagnostic configurations")
