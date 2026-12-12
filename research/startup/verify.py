"""Execute startup shell contracts and native/ARM diagnostics without device I/O."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
from summarize import parse

ROOT=Path(__file__).resolve().parents[2]
HERE=Path(__file__).resolve().parent
OUT=ROOT/'out/startup1-candidate'
CHECKS=OUT/'checks';CHECKS.mkdir(exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
sources=list(HERE.glob('*.py'))+list(HERE.glob('*.sh'))+[HERE/'check_metrics.c',HERE/'metrics_test.h']
sources += [HERE/'check_service_helper.c']
sources += [ROOT/'sd-mod-session'/n for n in ('src/startup_project.cc','src/startup_project.h','check_startup_project.cc')]
sources += [ROOT/'sd-mod-session'/n for n in ('src/early_drm_splash.c','src/startup_metrics.c','src/startup_metrics.h','check_early_drm.c','src/am_mod_splash.inc','src/splash_branding.h','src/branding_font_aa.h')]
hashes={p.relative_to(ROOT).as_posix():sha(p) for p in sources}
checks=[]
sample='BOOT_ID=fixture\nmono=10.25 ENTRY_BEGIN\nmono=12.25 CLONE_PROCESS_VERIFIED\nSTARTUP_METRIC mono_ns=13250000000 phase=first_live_audio_block_completed\n'
parsed=parse(sample)
assert parsed['seconds_from_entry']['CLONE_PROCESS_VERIFIED']==2
assert parsed['seconds_from_entry']['first_live_audio_block_completed']==3
assert 'ui_paint_after_project_load' in parsed['missing']
assert parse('mono=200 ENTRY_BEGIN\nBOOT_ID=older\n'+sample)['seconds_from_entry']['CLONE_PROCESS_VERIFIED']==2
try:parse('mono=44 CLONE_PROCESS_VERIFIED')
except ValueError:pass
else:raise AssertionError('Cannot turn an old process-start log into UI/audio time')
checks.append('cold-start-summary-boundaries')

def shell(label,body,ok=True):
    p=subprocess.run(['sh','-eu'],input=body,text=True,capture_output=True,timeout=30)
    (CHECKS/(label+'.log')).write_text(p.stdout+p.stderr)
    assert (p.returncode==0)==ok,(label,p.stdout,p.stderr)
    checks.append(label)

with tempfile.TemporaryDirectory(prefix='am-startup-check-') as td:
    temp=Path(td)
    data=temp/'data';data.write_bytes(b'AAAA')
    cache=temp/'cache';cache.mkdir()
    body=(HERE/'hash.sh').read_text()+f'''
startup_hash_cache='{cache}'
a=$(hash '{data}'); b=$(hash '{data}'); [ "$a" = "$b" ]
[ "$(grep -c '^FULL ' '{cache}/trace')" = 1 ]
[ "$(grep -c '^HIT ' '{cache}/trace')" = 1 ]
touch -r '{data}' '{temp}/time'
printf BBBB > '{data}'; touch -r '{temp}/time' '{data}'
c=$(hash '{data}'); [ "$a" != "$c" ]
[ "$(grep -c '^FULL ' '{cache}/trace')" = 2 ]
mv '{data}' '{temp}/old'; printf CCCC > '{data}'
d=$(hash '{data}'); [ "$d" != "$c" ]
ln -s '{data}' '{temp}/link'
if hash '{temp}/link'; then exit 9; fi
printf 'PASS cache: full input once, unchanged hit, same-size restored-mtime edit rehashed, inode replacement rehashed, symlink refused\n'
'''
    shell('hash-identity',body)
    # A new controller always starts empty, including after a prior successful run.
    shell('hash-new-session',(HERE/'hash.sh').read_text()+f"\n[ -z \"$startup_hash_cache\" ]; hash '{data}'\n")
    stock=temp/'stock';stock.write_text('fixture')
    ui=temp/'sampleboot-ui';ui.write_text('fixture');ui.chmod(0o700)
    marker=temp/'sampleboot.inplace';marker.touch()
    gate=(HERE/'stock_gate.sh').read_text().replace('/run/sampleboot/sampleboot-ui',str(ui))
    for mode in ('inactive','failed','transition','pid','no-marker','no-runtime','orphan','active','wrong-active'):
        # Restore regular marker/runtime for each case.
        marker.touch();ui.write_text('fixture');ui.chmod(0o700)
        if mode=='no-marker':marker.unlink()
        if mode=='no-runtime':ui.unlink()
        own_stock='/bin/sh' if mode=='orphan' else str(stock)
        pre=f'''
DIR='{temp}';STOCK='{own_stock}';STOCK_UNIT=ac50.service
fail() {{ echo "REFUSED $*"; exit 1; }}
log() {{ echo "$*"; }}
systemctl() {{ [ '{mode}' = active ] || [ '{mode}' = wrong-active ]; }}
prop() {{ case "$2" in MainPID) echo {'$$' if mode in ('active','wrong-active') else '19' if mode=='pid' else '0'} ;;
 ActiveState) echo {'activating' if mode=='transition' else 'failed' if mode=='failed' else 'inactive'} ;; esac; }}
'''
        if mode in ('active','wrong-active'):
            pre+='stat() { case "$*" in */proc/*/exe*) '+('command stat -Lc "%d:%i" "$STOCK"' if mode=='active' else 'echo 1:999')+' ;; *) command stat "$@" ;; esac; }\n'
        shell('gate-'+mode,pre+gate+'\necho PASS_HANDOFF\n',mode in ('inactive','failed','active'))

payload=OUT/'payload';launcher=(payload/'mod-launcher.sh').read_text()
entry=(payload/'legacy-entry.sh').read_text()
prepared=json.loads((OUT/'prepared.json').read_text())
for n,h in prepared['payload_sha256'].items():assert sha(payload/n)==h,n
assert prepared['library_sha256'] in (payload/'legacy14-preflight.sh').read_text()
assert sha(payload/'legacy14-preflight.sh') in launcher
assert sha(payload/'mod-launcher.sh') in entry
assert sha(payload/'legacy-entry.sh') in (payload/'autorun.sh').read_text()
assert 'BOOTLOADER_START_CLEAN_STOCK' not in entry and 'BOOTLOADER_STOCK_READY' not in entry
assert 'legacy14-preflight.sh' not in entry
assert launcher.count('startup_preflight "$DIR"')==1
assert 'setsid /bin/sh "$R/launcher.sh" early-watch' not in launcher
assert 'setsid "$R/boot-splash"' not in launcher
assert launcher.index('startup_preflight "$DIR"')<launcher.index('log PREFLIGHT_DONE')<launcher.index('\nearly_begin\n')
assert launcher.index('fail EXISTING_AC50_DROPINS')<launcher.index('\nearly_begin\n')
baseline=(ROOT/'out/startup-comparison/am/mod-launcher.sh').read_text()
for name,end in [('sandbox_check()', '\nusb_drive_cycle()'),('storage_host_check()', '\nsandbox_check()')]:
    # Compare named safety functions by balanced shell function boundary.
    if name not in baseline:continue
    old=baseline[baseline.index(name):];old=old[:old.index('\n}\n')+3]
    new=launcher[launcher.index(name):];new=new[:new.index('\n}\n')+3]
    assert old==new,name
checks.append('entry-and-unchanged-sandbox-contracts')

for name,cc,flags,runner in [('host','gcc',[],[]),('arm','aarch64-linux-gnu-gcc',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-gcc',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
    exe=CHECKS/('metrics-'+name);env=dict(os.environ,AM_METRICS_TEST_PATH=str(CHECKS/('metrics-'+name+'.txt')))
    subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'-Isd-mod-session/src',
        '-DAM_STARTUP_METRICS_PATH=getenv("AM_METRICS_TEST_PATH")','-include',str(HERE/'metrics_test.h'),
        str(HERE/'check_metrics.c'),'sd-mod-session/src/startup_metrics.c','-pthread',
        '-Wl,--wrap=open,--wrap=write,--wrap=malloc','-o',str(exe)],cwd=ROOT,check=True)
    p=subprocess.run([*runner,str(exe)],env=env,capture_output=True,text=True,timeout=30)
    (CHECKS/('metrics-'+name+'.log')).write_text(p.stdout+p.stderr);assert p.returncode==0,p.stderr
    checks.append('metrics-'+name)
for name,flags in [('normal',[]),('ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
    exe=CHECKS/('drm-'+name)
    subprocess.run(['aarch64-linux-gnu-gcc','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_early_drm.c','-o',str(exe)],cwd=ROOT/'sd-mod-session',check=True)
    p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(exe)],capture_output=True,text=True,timeout=30)
    (CHECKS/('drm-'+name+'.log')).write_text(p.stdout+p.stderr);assert p.returncode==0,p.stderr
    checks.append('drm-'+name)
    metric_obj=CHECKS/('project-metrics-'+name+'.o')
    subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g',*flags,'-c','src/startup_metrics.c','-o',str(metric_obj)],cwd=ROOT/'sd-mod-session',check=True)
    exe=CHECKS/('project-'+name)
    # Existing fixture supplies a runtime temporary root, whereas production's
    # macro is a string literal. Adapt only that concatenation in the fixture.
    project_source=(ROOT/'sd-mod-session/src/startup_project.cc').read_text()
    literal='STARTUP_TEMP_ROOT "/Temp-Project_[ProjectData]"'
    assert project_source.count(literal)==1
    project_source=project_source.replace(literal,'(std::string(STARTUP_TEMP_ROOT)+"/Temp-Project_[ProjectData]").c_str()')
    fixture=CHECKS/('project-fixture-'+name+'.cc')
    fixture.write_text((ROOT/'sd-mod-session/check_startup_project.cc').read_text().replace('#include "src/startup_project.cc"',project_source))
    subprocess.run(['aarch64-linux-gnu-g++','-O1','-g','-Wall','-Wextra','-Werror',*flags,
        '-Isrc','-I.',
        '-DMPC_STARTUP_METRICS=1','-DSTARTUP_TEST_PARENT="/media/am-mod-tests"',
        str(fixture),str(metric_obj),'-ldl','-o',str(exe)],cwd=ROOT/'sd-mod-session',check=True)
    p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(exe),
        '/home/user/mpc-legacy-on14-lab/share/MPC-Sample-1.3.0.12'],capture_output=True,text=True,timeout=45)
    (CHECKS/('project-'+name+'.log')).write_text(p.stdout+p.stderr);assert p.returncode==0,p.stderr
    checks.append('project-'+name)
assert hashes=={n:sha(ROOT/n) for n in hashes}
result=dict(passed=True,checks=checks,sources_sha256=hashes,prepared_sha256=sha(OUT/'prepared.json'),
            hardware_tested=False,installed=False,systemd_vm_checked=False,
            project_fixture_adapter='Runtime temporary root concatenation only; production library compiled unchanged')
(OUT/'verification.json').write_text(json.dumps(result,indent=2)+'\n')
print('PASS startup checks:',len(checks))
