"""Prepare private dual-OS r33a candidates. Never publish or write a card."""
from pathlib import Path
import hashlib,json,subprocess,zipfile
R=Path(__file__).resolve().parents[1]
sha=lambda b:hashlib.sha256(b).hexdigest()
base=R/'out/export1-ready/am-mod-legacy14-export1-private.zip'
assert sha(base.read_bytes())=='68fdd8bc6e16b344f92a7f0cc3bbd3ab65f154f4e0dd924c6f32a95e4c7ff5b0'
baseproof=json.loads((R/'out/export1-ready/verification.json').read_text())
prefix='autorun/mods/'+baseproof['module']+'/'
with zipfile.ZipFile(base) as z:original={n:z.read(prefix+n) for n in baseproof['payload_sha256']}
for n,h in baseproof['payload_sha256'].items():assert sha(original[n])==h,n
# Only the previously verified 1.3 USB18 helper/module is borrowed here.
archive=Path('/mnt/c/Users/Алексей/Desktop/akai mpc sample/releases/r32e1/sampleboot-r32e1.zip')
assert sha(archive.read_bytes())=='f851d7dd2a1ef0c7e5994a6a77823ae8083d73db295f9bbab3820e579cfcc526'
with zipfile.ZipFile(archive) as z:
 roots=[n[:-len('mod-launcher.sh')] for n in z.namelist() if n.startswith('autorun/') and n.endswith('/mod-launcher.sh')];assert len(roots)==1
 usb13=z.read(roots[0]+'usb-mode.sh');module13=z.read(roots[0]+'am_usb_names.ko')
assert module13==original['am_usb_names.ko']
assert b'6.12.60-imb-2025-12-03-rt13' in module13
profile=(R/'research/mpc_mix_profile.inc.sh').read_text()
network=(R/'research/mpc_mix_network.inc.sh').read_text()
checks=json.loads((R/'out/r33a-checks/verification.json').read_text());assert checks['passed']
for n,h in checks['sources_sha256'].items():assert sha((R/n).read_bytes())==h,n
for osver in ('1.3','1.4'):
 version='r33a_'+osver;B=R/'out'/version;O=R/'out'/('ready-'+version);O.mkdir(exist_ok=True)
 build=json.loads((B/'verification.json').read_text());assert build['passed'] and build['version']==version
 files=dict(original);files['phone-input.so']=(B/'phone-input.so').read_bytes();files['boot-splash']=(B/'boot-splash').read_bytes()
 assert sha(files['phone-input.so'])==build['library_sha256'] and version.encode() in files['phone-input.so']
 for n in ('src/phone_native.c','src/song_ui.c'):assert (B/'source/sd-mod-session'/n).read_bytes()==(R/'sd-mod-session'/n).read_bytes()
 if osver=='1.3':
  usb=usb13.decode()
  assert usb.count('case "${1:-}" in')==1
  usb=usb.replace('case "${1:-}" in',profile+'\n'+network+'\ncase "${1:-}" in')
  usb=usb.replace(' restore) restore ;;',' restore) am_mix_network_restore || exit 1; restore ;;')
  start=usb.index('    [ -f "$settings/.am-mod-usb-audio" ]');end=usb.index('    [ ! -f "$R/usb-scheme-bound" ]',start)
  usb=usb[:start]+'''    am_mix_profile_read "$settings" || exit 1
    if [ "$mix_profile" != 2 ]; then
        restore || exit 1
        if [ "$mix_profile" = 1 ]; then am_mix_network_prepare || exit 1;
        else am_mix_network_restore || exit 1; fi
        exit 0
    fi
    am_mix_network_restore || exit 1
'''+usb[end:]
  files['usb-mode.sh']=usb.encode()
  pre=files['legacy14-preflight.sh'].decode().replace('LEGACY14_PREFLIGHT','HOST13_PREFLIGHT')
  pre=pre.replace('6.18.59-imb-2026-10-26-rt9','6.12.60-imb-2025-12-03-rt13')
  pre=pre.replace('473fb7260e597e61cc55d9d30595eb9d9aa1304ff1b88960e633ad19457dc91a','b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508')
  pre=pre.replace('WRONG_HOST_1_4_HASH','WRONG_HOST_1_3_HASH')
  files['legacy14-preflight.sh']=pre.encode()
  launcher=files['mod-launcher.sh'].decode()
  assert launcher.count('STOCK_SHA=473fb7260e597e61cc55d9d30595eb9d9aa1304ff1b88960e633ad19457dc91a')==1
  launcher=launcher.replace('STOCK_SHA=473fb7260e597e61cc55d9d30595eb9d9aa1304ff1b88960e633ad19457dc91a','STOCK_SHA=b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508')
  files['mod-launcher.sh']=launcher.encode()
 def propagate(parent,child):
  a=sha(original[child]).encode();b=sha(files[child]).encode()
  assert a in files[parent],(parent,child);files[parent]=files[parent].replace(a,b)
 propagate('legacy14-preflight.sh','phone-input.so')
 for child in ('phone-input.so','legacy14-preflight.sh','boot-splash','usb-mode.sh'):propagate('mod-launcher.sh',child)
 entry=files['legacy-entry.sh'].decode().replace('revision=r32e1-legacy14-usb18test3','revision='+version)
 files['legacy-entry.sh']=entry.encode();propagate('legacy-entry.sh','mod-launcher.sh')
 files['autorun.sh']=files['autorun.sh'].replace(b'am-mod-legacy14-entry',('am-mod-r33a'+osver.replace('.','')+'-entry').encode())
 files['autorun.sh']=files['autorun.sh'].replace(b'# revision=r32e1-legacy14-usb18test3',('# revision='+version+'\n# host-firmware='+('1.3.0.12' if osver=='1.3' else '1.4.0.8')+'\n# boot-handoff=stopped-stock-v1').encode())
 propagate('autorun.sh','legacy-entry.sh')
 module='AM-Mod-'+version;label='FW '+osver+' | '+version
 meta=json.loads(files['autorun.json']);meta['value0']['scripts'][0]['message']=label
 files['autorun.json']=(json.dumps(meta,indent=2)+'\n').encode();files['sampleboot.txt']=(label+'\n').encode()
 files['autorun.check']=sha(files['autorun.json']+files['autorun.sh']+b'f7bed1c9-7e90-4731-9194-c996666b4331').encode()
 for n,b in files.items():
  if n.endswith('.sh'):subprocess.run(['sh','-n'],input=b,check=True)
  (O/n).write_bytes(b)
 assert 'github.com/orrpunk-art' in (B/'source/sd-mod-session/src/music_ui.c').read_text()
 for n in ('mpc-mix-bridge.so','mpc-mix-broker'):assert files[n]==original[n]
 target=O/('am-mod-'+version+'-private.zip')
 notes=('AM Mod '+version+' — тестовый кандидат\n\n'
        +'Для ОС '+('1.3.0.12' if osver=='1.3' else '1.4.0.8')+'. Пакет для карты с SampleBoot.\n'
        +'Сохраните копию проектов. Содержимое autorun/mods/ из ZIP скопируйте на карту, сохраняя прежний мод; выберите '+label+' при загрузке.\n'
        +'Установщик Python находится в INSTALLER/mpc_mod_installer.py. Выберите локальный ZIP именно для своей ОС.\n\n'
        +'Mixdown, Stems without FX и Stems with FX — основные пункты экспорта. Sequence, MIDI song и MIDI sequence перенесены вниз, отключены и помечены Available in future releases.\n'
        +'В имени Stems добавлена видимая подпись Input (K1): переключение DATA/Pads. Убраны остатки штатного мигающего курсора у края поля при вводе с пэдов. Проверить на устройстве до публичного выпуска.\n'
        +'MPC Mix и ссылка автора моста github.com/orrpunk-art сохранены. ОС 1.4 пока использует приложение 1.3 в Legacy-окружении.\n'
        +'Экспорт переменного BPM пока недоступен. Project-store/8789 и удалённая навигация Chop не добавлены.\n\n'
        +'Не опубликовано. Аппаратная приёмка этой версии ещё впереди.\n').encode()
 with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
  for n,b in files.items():z.writestr('autorun/mods/'+module+'/'+n,b)
  z.writestr('README.ru.md',notes)
  z.writestr('INSTALLER/mpc_mod_installer.py',(R/'installer/mpc_mod_installer.py').read_bytes())
 with zipfile.ZipFile(target) as z:
  assert z.testzip() is None
  for n,b in files.items():assert sha(z.read('autorun/mods/'+module+'/'+n))==sha(b)
 proof=dict(passed=True,version=version,module=module,host_firmware=osver+'.0.12' if osver=='1.3' else '1.4.0.8',label=label,zip_sha256=sha(target.read_bytes()),library_sha256=build['library_sha256'],payload_sha256={n:sha(b) for n,b in files.items()},source_sha256=build['sources_sha256'],installer_sha256=sha((R/'installer/mpc_mod_installer.py').read_bytes()),bridge_binaries_preserved=True,about_credit_preserved=True,private_candidate=True,published=False,installed=False,hardware_tested=False,stems_cursor_hardware_acceptance_pending=True)
 (O/'verification.json').write_text(json.dumps(proof,indent=2)+'\n')
 print('PASS package',version,len(files),'payload CRC/SHA',proof['zip_sha256'],flush=True)
