from pathlib import Path
import json,shutil,hashlib,zipfile,sys,subprocess
R=Path.cwd();O=R/'out/r34-rc2';P=O/'packages-final';P.mkdir(exist_ok=True);old=Path('C:/Users/Алексей/.codex/worktrees/r32e1-starting-stepedit-fixes/am-mod/out/r34-rc1/packages');S=O/'source/sd-mod-session';sha=lambda b:hashlib.sha256(b).hexdigest()
b=json.loads((O/'build.json').read_text());rep=json.loads((O/'reproduce-build.json').read_text());assert rep['byte_identical_rebuild'] and rep['library_sha256']==b['library_sha256']
for fw in ['1.3','1.4']:assert 'PASS' in (O/'full-ui'/ (fw+'.log')).read_text()
notes='''# Am MOD r34 RC2

- Boot splash and About now show r34 RC2; each firmware gets a newly built boot helper.
- Service memory limit increased from 800 MiB to 1024 MiB. At 128 MiB remaining, an early UI guard performs normal Sequence/Arrange Stop and shows LOW MEMORY over every screen. The project remains open; B3 closes the warning for saving/editing. Play/Rec stay blocked until 192 MiB reserve returns. No automatic restart and no process termination by this guard. This does not fix a memory leak or guarantee protection against a single large allocation/system OOM.
- K parameter readouts raised 3 pixels in FX, AM Synth and external plugin editors, including Shift pages.
- Synth screen: Knob FX opens the full Mixer; Shift+Knob FX opens the Synth channel FX chain. Instrument bindings are retained.

Software checks: two byte-identical clean builds of 179 units; host ASan/UBSan and ARM UBSan memory policy/UI; Synth navigation and painter regressions; DRM ownership/error checks; actual full-library external FX/instrument UI on firmware 1.3/1.4 with footer bounds assertions. Physical hardware acceptance remains pending. RC1 remains available for rollback.

Install the ZIP matching firmware 1.3.0.12 or 1.4.0.8 Legacy using installer 1.7.2. No firmware or external plugin collection is included. Firmware 1.4 needs your own verified local Akai 1.3 application.
'''
ru='''# Am MOD r34 RC2

- Исправлена версия на загрузочной заставке: r34 RC2. Загрузочный помощник пересобирается для каждой прошивки.
- Лимит памяти увеличен с 800 до 1024 МиБ. При остатке 128 МиБ защита выполняет обычный Stop в Sequence/Arrange и показывает LOW MEMORY поверх экрана. Проект остаётся открытым, B3 закрывает окно для сохранения и редактирования. Play/Rec блокируются до восстановления запаса 192 МиБ; автоматически музыка не запускается. Сама защита не завершает процесс. Источник роста памяти пока не исправлен; единичное большое выделение или системный OOM всё ещё возможны.
- Значения нижних K-панелей подняты на 3 пикселя во встроенных эффектах, AM Synth и внешних инструментах/эффектах, включая Shift.
- На экране синта Knob FX открывает микшер; Shift+Knob FX — цепочку FX канала Synth. Назначение инструмента сохраняется.

Две чистые сборки 179 модулей побайтно совпали. Проверены host ASan/UBSan, ARM UBSan, обычный Stop и экранная защита, переходы синтов, панели K, DRM и полный интерфейс готовой библиотеки на rootfs прошивок 1.3/1.4. Аппаратная проверка впереди; RC1 сохранён для отката.

Установка: установщик 1.7.2 и ZIP для своей прошивки. Для 1.4 нужен собственный проверенный файл приложения Akai 1.3. Прошивка, проекты и коллекция внешних плагинов не распространяются.
'''
for name,text in [('RELEASE_NOTES.md',notes),('RELEASE_NOTES.ru.md',ru),('BUILD.md','# Build RC2\n\nCopy SOURCE/exact-library into CANDIDATE. Run python SOURCE/release-tools/build_r34_rc2.py --candidate CANDIDATE, then repeat with --reproduce. Requires Linux/WSL and AArch64 GCC/G++. The parent RC1 proofs are bundled; no firmware or physical card writes are performed.\n')]: (O/name).write_text(text,encoding='utf-8')
(R/'docs/RELEASE_NOTES-r34-rc2.md').write_text(notes);(R/'docs/RELEASE_NOTES-r34-rc2.ru.md').write_text(ru,encoding='utf-8')
for n in ['README.md','README.ru.md','README.es.md']:
 p=R/n;t=p.read_text();t=t.replace('r34-rc1','r34-rc2').replace('r34 RC1','r34 RC2').replace('RC1 is','RC2 is').replace('RC1 —','RC2 —');t='\n'.join(x for x in t.split('\n') if 'r34-rc2-cover.png' not in x);p.write_text(t,encoding='utf-8')
for lang in ['', '.ru']:
 for stem in ['INSTALL','HARDWARE_ACCEPTANCE']:
  src=R/'docs'/f'{stem}-r34-rc1{lang}.md'
  if src.exists():(R/'docs'/f'{stem}-r34-rc2{lang}.md').write_text(src.read_text().replace('r34-rc1','r34-rc2').replace('RC1','RC2'),encoding='utf-8')
proof={'version':'r34-rc2','passed':True,'hardware_tested':False,'library_sha256':b['library_sha256'],'independent_byte_identical_rebuild':True,'clean_translation_units':179,'changes':['boot version','memory Stop and screen warning','K readout alignment','Synth Knob FX navigation'],'memory_max_bytes':1073741824,'tests':['memory host ASan/UBSan and ARM UBSan','Synth navigation 4 modes','source painter 4 modes','DRM normal/UBSan both firmwares','binary UI regression','full external FX/instrument UI and K footer bounds firmware 1.3/1.4']}
(O/'RELEASE_VERIFICATION.json').write_text(json.dumps(proof,indent=2));records=[]
for fw in ['1.3','1.4']:
 for layout in ['am-mod','sampleboot']:
  name=f'{layout}-r34-rc2_{fw}.zip';src=old/f'{layout}-r34-rc1_{fw}.zip'
  with zipfile.ZipFile(src) as z:files={n:z.read(n) for n in z.namelist() if not n.endswith('/')}
  prefix='autorun/' if layout=='am-mod' else f'autorun/mods/AM-Mod-r34-rc1_{fw}/';runtime={n[len(prefix):]:v for n,v in files.items() if n.startswith(prefix)};original=dict(runtime)
  runtime['phone-input.so']=(O/'phone-input.so').read_bytes();runtime['boot-splash']=(O/f'boot-splash-{fw}').read_bytes()
  for n,data in list(runtime.items()):
   if n.endswith('.sh'):runtime[n]=data.replace(sha(original['phone-input.so']).encode(),sha(runtime['phone-input.so']).encode()).replace(sha(original['boot-splash']).encode(),sha(runtime['boot-splash']).encode()).replace(f'r34-rc1_{fw}'.encode(),f'r34-rc2_{fw}'.encode()).replace(b'MemoryMax=800M',b'MemoryMax=1024M')
  meta=json.loads(runtime['autorun.json']);meta['value0']['scripts'][0]['message']='Am MOD r34 RC2 FW '+fw;runtime['autorun.json']=(json.dumps(meta,indent=2)+'\n').encode();runtime['sampleboot.txt']=('Am MOD r34 RC2 FW '+fw+'\n').encode();runtime['dsb-record.txt']=('Am MOD r34 RC2\nFW '+fw+'\n').encode()
  for parent,child in [('mod-launcher.sh','legacy14-preflight.sh'),('legacy-entry.sh','mod-launcher.sh'),('autorun.sh','legacy-entry.sh')]:runtime[parent]=runtime[parent].replace(sha(original[child]).encode(),sha(runtime[child]).encode())
  runtime['autorun.check']=sha(runtime['autorun.json']+runtime['autorun.sh']+b'f7bed1c9-7e90-4731-9194-c996666b4331').encode()
  common={n:v for n,v in files.items() if not n.startswith(prefix)}
  for p in (S/'src').rglob('*'):
   if p.is_file():common['SOURCE/exact-library/sd-mod-session/'+p.relative_to(S).as_posix()]=p.read_bytes()
  for n in ['check_memory_guard.c','check_mixer_view.c','check_source_control2.c','check_external_full_ui.cc']:common['SOURCE/exact-library/sd-mod-session/'+n]=(R/'sd-mod-session'/n).read_bytes()
  for n in ['build.json','reproduce-build.json','rc1-build.json','rc1-verification.json']:common['SOURCE/exact-library/'+n]=(O/n).read_bytes()
  for n in ['build_r34_rc2.py','check_r34_rc2.py']:common['SOURCE/release-tools/'+n]=(R/'research'/n).read_bytes()
  for n in ['README.md','README.ru.md','RELEASE_NOTES.md','RELEASE_NOTES.ru.md','BUILD.md','RELEASE_VERIFICATION.json']:common[n]=(O/n).read_bytes()
  for p in (O/'checks').glob('*.log'):common['CHECKS/RC2/'+p.name]=p.read_bytes()
  for p in (O/'full-ui').glob('*.log'):common['CHECKS/RC2/full-ui/'+p.name]=p.read_bytes()
  common['INSTALLER/mpc_mod_installer.py']=(R/'installer/mpc_mod_installer.py').read_bytes()
  destprefix='autorun/' if layout=='am-mod' else f'autorun/mods/AM-Mod-r34-rc2_{fw}/'
  with zipfile.ZipFile(P/name,'w',zipfile.ZIP_DEFLATED) as z:
   for n,data in runtime.items():z.writestr(destprefix+n,data)
   for n,data in common.items():z.writestr(n,data)
  with zipfile.ZipFile(P/name) as z:assert z.testzip() is None
  records.append({'file':name,'firmware':fw,'version':'r34-rc2_'+fw,'layout':layout,'sha256':sha((P/name).read_bytes()),'payload_sha256':{n:sha(v) for n,v in runtime.items()}});print('PACKAGED',name,flush=True)
(P/'verification.json').write_text(json.dumps({'passed':True,'packages':records},indent=2))
for n in ['MPC-Sample-Mod-Installer.exe','mpc_mod_installer.py']:shutil.copy2(O/'installer-published'/n,P/n)
for n in ['RELEASE_VERIFICATION.json']:shutil.copy2(O/n,P/n)
for lang in ['', '.ru']:shutil.copy2(O/('RELEASE_NOTES'+lang+'.md'),P/('RELEASE_NOTES-r34-rc2'+lang+'.md'))
for n in ['boot-r34-rc2.png','synth-k-panel.png']:shutil.copy2(O/'media'/n,P/n)
(P/'SHA256SUMS').write_text(''.join(sha(p.read_bytes())+'  '+p.name+'\n' for p in sorted(P.iterdir()) if p.is_file() and p.name!='SHA256SUMS'))
with zipfile.ZipFile(P/'r34-rc2-release-kit.zip','w',zipfile.ZIP_DEFLATED) as z:
 for p in sorted(P.iterdir()):
  if p.is_file() and p.name!='r34-rc2-release-kit.zip':z.write(p,p.name)
(P/'release-kit.sha256').write_text(sha((P/'r34-rc2-release-kit.zip').read_bytes())+'  r34-rc2-release-kit.zip\n')
s=(R/'research/smoke_r34_packages.py').read_text().replace("O=R/'out/r34-rc1'","O=R/'out/r34-rc2'").replace("P=O/'packages'","P=O/'packages-final'");(R/'research/smoke_r34_rc2.py').write_text(s)
print('RC2 packages, source, licences, proofs and kit ready')
