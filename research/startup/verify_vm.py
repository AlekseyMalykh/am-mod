"""Real firmware systemd/cgroup lifecycle checks in the private disposable VM."""
import argparse
import hashlib
import importlib
import json
import os
from pathlib import Path
import subprocess
import sys

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
OUT=ROOT/'out/startup1-candidate'
p=argparse.ArgumentParser();p.add_argument('--lab-tools',type=Path,required=True);a=p.parse_args()
sys.path.insert(0,str(a.lab_tools));lab,_,_=importlib.import_module('qemu_lab').load_lab('1.4.0.8')
assert str(Path(lab.RUN)/'emmc.qcow2') in json.dumps(lab.qmp('query-block'))
assert str(Path(lab.RUN).parent)=='/home/user/am-startup1-vm-20261213'
helper=OUT/'checks/service-helper'
subprocess.run(['aarch64-linux-gnu-gcc','-static','-O1','-Wall','-Wextra','-Werror',str(HERE/'check_service_helper.c'),'-o',str(helper)],check=True)
remote_helper='/run/am-start1-helper-'+str(os.getpid())
upload=subprocess.run(['ssh',*lab.ssh_base(),'root@127.0.0.1',
    'test ! -e '+remote_helper+' && cat > '+remote_helper],input=helper.read_bytes(),capture_output=True,timeout=30)
assert upload.returncode==0,upload.stderr
launcher=(OUT/'payload/mod-launcher.sh').read_text()
watch=launcher[launcher.index('early_watch() {'):];watch=watch[:watch.index('\n}\n')+3]
display=(HERE/'display.sh').read_text()
script='''set -eu
PATH=/usr/sbin:/usr/bin:/sbin:/bin
R=/run/am-start1-fixture-$$
U=am-start1-fixture-$$
mkdir "$R"
trap 'systemctl stop "$U-boot-splash.service" "$U-watch.service" 2>/dev/null || true' EXIT
prop() { systemctl show "$1" -p "$2" --value; }
log() { echo "$*"; }
'''
script+='cp '+remote_helper+' "$R/boot-splash"\nrm -f '+remote_helper+'\nchmod 500 "$R/boot-splash"\n'
script+="cat > \"$R/display.sh\" <<'SH'\n"+display+"\nSH\n"
script+='''. "$R/display.sh"
cat > "$R/parent.sh" <<'SH'
set -eu
R=$1;U=$2
prop() { systemctl show "$1" -p "$2" --value; }
log() { echo "$*"; }
. "$R/display.sh"
boot_display_start
SH
systemd-run --quiet --collect --wait --unit="$U-parent" /bin/sh "$R/parent.sh" "$R" "$U"
boot_display_ready
first=$display_pid
boot_display_start
[ "$display_pid" = "$first" ]
echo PASS_SEPARATE_CGROUP_SURVIVED_PARENT
systemctl stop "$U-boot-splash.service"
boot_display_start
[ "$display_pid" != "$first" ]
echo PASS_STALE_READY_RESTARTED
systemctl stop "$U-boot-splash.service"
touch "$R/clone-verified"
if boot_display_start; then exit 31; fi
echo PASS_NO_SPLASH_OVER_RUNNING_CLONE
'''
script+="cat > \"$R/watch.sh\" <<'SH'\nset -eu\nR=$1;STOCK_UNIT=ac50.service\n"+watch+'''
boot_display_stop() { : > "$R/boot-splash-stop"; }
systemctl() { [ "$*" = '--no-block start ac50.service' ]; : > "$R/recovered"; }
early_watch
SH
cat > "$R/watch-parent.sh" <<'SH'
set -eu
R=$1;U=$2
printf '%s %s\n' "$$" "$(awk '{print $22}' /proc/$$/stat)" > "$R/early-main-id"
now=$(cut -d . -f 1 /proc/uptime);echo "$((now+15))" > "$R/early-deadline"
systemd-run --quiet --collect --unit="$U-watch" /bin/sh "$R/watch.sh" "$R"
i=0
while [ ! -s "$R/early-watch-ready" ]; do
 i=$((i+1));[ "$i" -lt 50 ];sleep 0.1
done
SH
systemd-run --quiet --collect --wait --unit="$U-watch-parent" /bin/sh "$R/watch-parent.sh" "$R" "$U"
i=0
while [ ! -f "$R/recovered" ]; do
 i=$((i+1));[ "$i" -lt 50 ];sleep 0.1
done
echo PASS_REAL_WATCHER_PARENT_DEATH_RECOVERY_REQUEST
systemctl stop "$U-watch.service" 2>/dev/null || true
echo PASS_STARTUP_VM_LIFECYCLE
'''
(OUT/'checks/systemd-vm.sh').write_text(script)
r=subprocess.run(['ssh',*lab.ssh_base(),'root@127.0.0.1','/bin/sh -s'],input=script,text=True,capture_output=True,timeout=60)
(OUT/'checks/systemd-vm.log').write_text(r.stdout+r.stderr)
print(r.stdout,r.stderr)
assert r.returncode==0
for label in ('PASS_SEPARATE_CGROUP_SURVIVED_PARENT','PASS_STALE_READY_RESTARTED','PASS_NO_SPLASH_OVER_RUNNING_CLONE','PASS_REAL_WATCHER_PARENT_DEATH_RECOVERY_REQUEST'):
    assert label in r.stdout,label
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
result=dict(passed=True,firmware='1.4.0.8',private_vm=lab.RUN,physical_device=False,
    real_drm=False,real_systemd=True,script_sha256=sha(OUT/'checks/systemd-vm.sh'),
    sources_sha256={str(p.relative_to(ROOT)):sha(p) for p in (HERE/'verify_vm.py',HERE/'check_service_helper.c',HERE/'display.sh')})
(OUT/'systemd-vm-verification.json').write_text(json.dumps(result,indent=2)+'\n')
