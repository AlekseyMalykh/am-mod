"""Private MIX1 candidate over verified BLOCK1. Does not install or publish."""
from pathlib import Path
import argparse
import hashlib,json,subprocess,zipfile,shutil
R=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--output',type=Path,default=R/'out/mix2-ready');parser.add_argument('--build',type=Path,default=R/'out/r32e1-mix2-final');parser.add_argument('--checks',type=Path,default=R/'out/mix2-checks');args=parser.parse_args();OUT=args.output;BUILD=args.build;CHECKS=args.checks
sha=lambda b:hashlib.sha256(b).hexdigest()
def once(text,old,new):
 assert text.count(old)==1,(old[:90],text.count(old));return text.replace(old,new)
report=json.loads((BUILD/'verification.json').read_text());assert report['passed'] and report['version'] in ('r32e1-mix1','r32e1-mix2')
for name,digest in report['sources_sha256'].items():
 compiled=(BUILD/'source/sd-mod-session'/name).read_bytes()
 assert sha(compiled)==digest,name
 assert (R/'sd-mod-session'/name).read_bytes().replace(b'\r\n',b'\n')==compiled.replace(b'\r\n',b'\n'),name
base=R/'out/block1-ready/am-mod-legacy14-block1-private.zip'
assert sha(base.read_bytes())=='060322f7b5bc729a665cea05d1444b9b20bb6596c8e20d40af10d32044605b00'
prefix='autorun/mods/AM-Mod-r32e1-Legacy14-Block1/'
with zipfile.ZipFile(base) as z:old={n[len(prefix):]:z.read(n) for n in z.namelist() if n.startswith(prefix) and not n.endswith('/')}
files=dict(old);files['phone-input.so']=(BUILD/'phone-input.so').read_bytes()
files['mpc-mix-bridge.so']=(CHECKS/'mpc-mix-bridge.so').read_bytes()
files['mpc-mix-broker']=(CHECKS/'mpc-mix-broker').read_bytes()
checks=json.loads((CHECKS/'verification.json').read_text())
network=json.loads((CHECKS/'integrated-network-verification.json').read_text())
assert checks['passed'] and network['passed'] and network['actual_arm_bridge'] and network['isolated_application_network']
usb_network=json.loads((CHECKS/'usb-network-verification.json').read_text())
assert usb_network['passed'] and usb_network['usb_ipv4'] and usb_network['dhcp_offer']
service=json.loads((CHECKS/'service-limits-verification.json').read_text());assert service['passed'] and service['regression_reproduced']
assert checks['bridge_sha256']==sha(files['mpc-mix-bridge.so'])
for name,digest in checks['sources_sha256'].items():assert sha((R/name).read_bytes())==digest,name
files['MPC-MIX-CREDITS.txt']=('MPC Mix bridge by orrpunk-art\nhttps://github.com/orrpunk-art\nPinned upstream ac855d3dde0743cb197eddc22f0e0a268211ff02\nAM Mod integration: explicit host audio/UI callbacks and USB listener broker.\nPrivate test candidate; original bridge redistribution terms remain to be clarified.\n\nVendored mpc-sample-sdk license:\n'+(R/'mpc-mix-bridge/vendor/mpc-sample-sdk/LICENSE').read_text()).encode()
files['MPC-MIX-README.ru.txt']=('MIX1 — частный кандидат AM Mod для ОС 1.4, Legacy ELF 1.3.0.12.\nВыберите USB audio: Stereo + Mix либо 18: Master + A-H.\nUSB18 автоматически отключает мост. Stereo включает MPC Mix.\nОтдельная строка MPC Mix позволяет оставить обычный USB Stereo без моста.\nИзменение применяется после перезапуска приложения.\nДля первого подключения откройте Sample на MPC и поверните MAIN VOLUME.\nОткройте MPC Mix на iPhone/iPad с USB-C и разрешите доступ к локальной сети.\nHTTP/WebSocket: 192.168.155.1:8787.\nФизическое подключение/звук iPhone/iPad ещё не проверены.\nСлужба project-store/transport на 8789 в исходный мост не входит и здесь не устанавливается.\nУдалённое открытие/закрытие Chop отключено; используйте страницу Sample на MPC.\nТекущая установка не меняет другие моды и предыдущую версию AM.\n').encode()
profile=(R/'research/mpc_mix_profile.inc.sh').read_text()
usb=old['usb-mode.sh'].decode();start=usb.index('    S=$2/Projects/.am-mod-usb-audio');end=usb.index('    if [ "$setting"',start)
usb=usb[:start]+'''    am_mix_profile_read "$2/Projects" || refuse SETTING_VALUE
    setting='AM_USBAUDIO 0'
    [ "$mix_profile" != 2 ] || setting='AM_USBAUDIO 1'
'''+usb[end:]
usb=once(usb,'case "${1:-}" in',profile+'\ncase "${1:-}" in');files['usb-mode.sh']=usb.encode()
usb=once(usb,"    if [ \"$setting\" = 'AM_USBAUDIO 0' ]; then\n        exec /bin/sh \"$0\" restore\n    fi", '''    if [ "$setting" = 'AM_USBAUDIO 0' ]; then
        /bin/sh "$0" restore || exit 1
    if [ "$mix_profile" = 1 ]; then
        # Use the firmware USB address AND DHCP server, so the peer receives
        # its own address. A manual ip addr add alone does not configure iOS.
        systemctl start --no-block systemd-networkd.service || true
        mix_wait=0
        while [ "$mix_wait" -lt 5 ]; do
            if [ -e /sys/class/net/usb0 ]; then
                networkctl reconfigure usb0 || true
                if ip -4 -o address show dev usb0 | grep -q 'inet 192\\.168\\.155\\.1/28 '; then
                    echo MPC_MIX_USB_NETWORK_READY
                    break
                fi
            fi
            mix_wait=$((mix_wait + 1))
            sleep 1
        done
        [ "$mix_wait" -lt 5 ] || echo MPC_MIX_USB_NETWORK_PENDING
    fi
        exit 0
    fi''')
files['usb-mode.sh']=usb.encode()
pre=old['legacy14-preflight.sh'].decode();start=pre.index('# Strict saved preference;');end=pre.index('\necho LEGACY14_PREFLIGHT_OK',start)
pre=pre[:start]+profile+'''
am_mix_profile_read "${D%%/autorun*}/MPC-Sample/Projects" || startup_refuse CONNECTIVITY_SETTING
if [ "$mix_profile" = 2 ]; then
 [ "$(uname -r)" = 6.18.59-imb-2026-10-26-rt9 ] || startup_refuse USB18_UNVERIFIED_KERNEL
fi
'''+pre[end:];pre=pre.replace(sha(old['phone-input.so']),sha(files['phone-input.so']));files['legacy14-preflight.sh']=pre.encode()
launcher=old['mod-launcher.sh'].decode()
launcher=launcher.replace(sha(old['phone-input.so']),sha(files['phone-input.so']))
launcher=launcher.replace(sha(old['usb-mode.sh']),sha(files['usb-mode.sh']))
launcher=launcher.replace(sha(old['legacy14-preflight.sh']),sha(files['legacy14-preflight.sh']))
broker_case='''  mix-broker)
    am_mix_profile_read "$(cat "$R/storage-meta/save-path")/Projects" || exit 1
    echo "MPC_MIX_PROFILE=$mix_profile"
    [ "$mix_profile" = 1 ] || exit 0
    [ ! -f "$R/app/usb-audio-18.active" ] || exit 1
    exec "$R/mpc-mix-broker" "$R/app/mpc-mix.sock"
    ;;
'''
launcher=once(launcher,'case "${1:-main}" in',profile+'\ncase "${1:-main}" in\n'+broker_case)
stage=''
for name in ('mpc-mix-bridge.so','mpc-mix-broker'):
 stage+=f'''[ "$(hash "$DIR/{name}")" = {sha(files[name])} ] || fail MPC_MIX_PAYLOAD_HASH
cp "$DIR/{name}" "$R/{name}" || fail MPC_MIX_PAYLOAD_COPY
chmod 500 "$R/{name}"
[ "$(hash "$R/{name}")" = {sha(files[name])} ] || fail MPC_MIX_RAM_HASH
'''
launcher=once(launcher,'# The kernel module is loaded only from verified RAM,',stage+'\n# The kernel module is loaded only from verified RAM,')
launcher=once(launcher,'BindReadOnlyPaths=/etc:/etc','BindReadOnlyPaths=$R/mpc-mix-bridge.so:$APP/mpc-mix-bridge.so\nBindReadOnlyPaths=/etc:/etc')
unit='''cat > "/run/systemd/system/$U-mpcmix.service" <<EOF
[Unit]
Description=AM Mod USB listener broker for MPC Mix
PartOf=$U-clone.service
Before=$U-clone.service
[Service]
Type=simple
ExecStart=/bin/sh $R/launcher.sh mix-broker
NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes
ReadWritePaths=$R/app
RestrictAddressFamilies=AF_INET AF_UNIX
MemoryMax=16M
TasksMax=16
Restart=no
KillMode=control-group
EOF
'''
launcher=once(launcher,"for mode in probe clone; do\n    {\n        echo '[Unit]'",unit+"\nfor mode in probe clone; do\n    {\n        echo '[Unit]'")
launcher=once(launcher,"        echo 'Description=MPC K-value peek RAM trial'","        echo 'Description=MPC K-value peek RAM trial'\n        if [ \"$mode\" = clone ]; then echo \"Wants=$U-mpcmix.service\"; echo \"After=$U-mpcmix.service\"; fi")
launcher=once(launcher,'    systemctl stop "$U-clone.service" || true','    systemctl stop "$U-mpcmix.service" 2>/dev/null || true\n    systemctl stop "$U-clone.service" || true')
launcher=once(launcher,'        echo MPC_CLONE_TRIAL_V1','''        echo MPC_CLONE_TRIAL_V1
        echo '--- MPC Mix broker service ---'
        systemctl show "$U-mpcmix.service" -p ActiveState -p SubState -p Result -p ExecMainStatus -p TasksMax 2>&1 || true
        journalctl -o short-monotonic -b -u "$U-mpcmix.service" -n 80 --no-pager 2>&1 || true
        echo '--- Host USB IPv4 ---'
        ip -4 address show 2>&1 || true
        systemctl show systemd-networkd.service -p ActiveState -p SubState 2>&1 || true
        journalctl -o short-monotonic -b -u systemd-networkd.service -n 25 --no-pager 2>&1 || true''')
launcher=once(launcher,'            40) resource_snapshot CLONE_TICK_40 ;;','            40) resource_snapshot CLONE_TICK_40; export_report ;;\n            60|120) export_report ;;')
assert 'PrivateNetwork=yes' in launcher and 'NO_PRIVATE_NETWORK' in launcher
files['mod-launcher.sh']=launcher.encode()
def propagate(parent,child):
 before=sha(old[child]).encode();after=sha(files[child]).encode()
 assert before in files[parent],(parent,child);files[parent]=files[parent].replace(before,after)
propagate('legacy-entry.sh','mod-launcher.sh');propagate('autorun.sh','legacy-entry.sh')
meta=json.loads(files['autorun.json']);meta['value0']['scripts'][0]['message']='FW 1.4 | MIX1 FIX2'
files['autorun.json']=(json.dumps(meta,indent=2)+'\n').encode();files['sampleboot.txt']=b'FW 1.4 | MIX1 FIX2\n'
files['autorun.check']=sha(files['autorun.json']+files['autorun.sh']+b'f7bed1c9-7e90-4731-9194-c996666b4331').encode()
for n,data in files.items():
 if n.endswith('.sh'):subprocess.run(['sh','-n'],input=data,check=True)
OUT.mkdir(exist_ok=True)
for n in ('mod-launcher.sh','legacy14-preflight.sh','usb-mode.sh'):(OUT/n).write_bytes(files[n])
target=OUT/'am-mod-legacy14-mix1-private.zip';module='AM-Mod-r32e1-Legacy14-Mix1'
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
 for n,data in sorted(files.items()):z.writestr('autorun/mods/'+module+'/'+n,data)
with zipfile.ZipFile(target) as z:
 assert z.testzip() is None
 for n,data in files.items():assert sha(z.read('autorun/mods/'+module+'/'+n))==sha(data)
proof=dict(passed=True,module=module,base_sha256=sha(base.read_bytes()),library_sha256=sha(files['phone-input.so']),zip_sha256=sha(target.read_bytes()),payload_sha256={n:sha(b) for n,b in files.items()},local_checks_sha256=sha((CHECKS/'verification.json').read_bytes()),network_checks_sha256=sha((CHECKS/'integrated-network-verification.json').read_bytes()),
 private_network_preserved=True,atomic_usb_profiles=True,default_bridge_off=True,bridge_requires_restart=True,broker_tasks_max=16,service_launch_regression_verified=True,hardware_tested=False,client_tested=False,installed=False,
 limitations=['No client project-store/8789 service in provided source','Native remote Chop navigation disabled; use MPC Sample page','USB18 and MPC Mix are mutually exclusive','Initial main volume event required by original bridge gain path'])
proof['usb_network_checks_sha256']=sha((CHECKS/'usb-network-verification.json').read_bytes())
(OUT/'verification.json').write_text(json.dumps(proof,indent=2)+'\n');print('PASS MIX1 package CRC/SHA',len(files),'payload files',proof['zip_sha256'])
