"""Package Piano Test 5 or --version r32b; no card writes or publication."""
from pathlib import Path,PurePosixPath
import argparse,hashlib,json,re,subprocess,sys,zipfile,shutil
R=Path(__file__).resolve().parent
GIT=shutil.which("git.exe") or shutil.which("git")
VERSION="r32a-piano5"
MODULE="AM-Mod-r32a-Piano-Test5"
TITLE="Am MOD r32a Piano Test 5"
BASE_SHA="e3fb519137ea21627ace2357b6f7801a3d7650aa708f08ed74103c0672195cfb"
sha=lambda data:hashlib.sha256(data).hexdigest()

def write_zip(path,files):
 with zipfile.ZipFile(path,"w",zipfile.ZIP_DEFLATED) as z:
  for name,data in sorted(files.items()):
   part=PurePosixPath(name);assert not part.is_absolute() and ".." not in part.parts and "\\" not in name
   info=zipfile.ZipInfo(name);info.compress_type=zipfile.ZIP_DEFLATED
   info.external_attr=(0o100755 if name.endswith(".sh") or part.name in ("apply-session","stage-data","temp-workspace","boot-splash","screen-mirror","usb-files","power-read","usb-drive-screen","xdg-dbus-proxy") else 0o100644)<<16
   z.writestr(info,data)
 with zipfile.ZipFile(path) as z:assert z.testzip() is None and len(z.namelist())==len(set(z.namelist()))

def main():
 global VERSION,MODULE,TITLE
 p=argparse.ArgumentParser();p.add_argument("--base",type=Path,required=True);p.add_argument("--output",type=Path,required=True);p.add_argument("--version",choices=(VERSION,"r32b"),default=VERSION);a=p.parse_args()
 release=a.version=="r32b"
 if release:VERSION="r32b";MODULE="AM-Mod";TITLE="Am MOD r32b"
 base_commit="f8d82610785f4a5e0423ecb208d8c6ab883e0759"
 subprocess.run([GIT,"merge-base","--is-ancestor",base_commit,"HEAD"],cwd=R,check=True)
 subprocess.run([GIT,"merge-base","--is-ancestor","r32a","HEAD"],cwd=R,check=True)
 for source in ("src/pattern_tools.cc","src/fx_addon.c","src/fx_catalog.c","src/fx_native.cc"):
  original_source=subprocess.check_output([GIT,"show","r32a:sd-mod-session/"+source],cwd=R)
  assert original_source.replace(b"\r\n",b"\n")== (R/source).read_bytes().replace(b"\r\n",b"\n"),source
 B=R/"build"/VERSION;a.output.mkdir(parents=True,exist_ok=True)
 assert sha(a.base.read_bytes())==BASE_SHA
 assert sha((B/"bootstrap/bootstrap-patches.bin").read_bytes())=="e74a195d3f1e0dde11c27f0d3f6ea2113d7c8f1a3c647dfc0a1323264b668a5c"
 proof=json.loads((B/"compile-verification.json").read_text());assert proof["passed"]
 for name,h in proof["sources_sha256"].items():assert sha((R/name).read_bytes())==h,name
 assert any(VERSION in f for f in proof["compiler_flags"])
 symbols=subprocess.check_output(["aarch64-linux-gnu-nm","-D","--defined-only",str(B/"phone-input.so")],text=True)
 assert "fx_hs_" not in symbols and "src/fx_addon.c" in proof["linked_sources"]
 assert '-DMPC_PATTERN_SOURCE_TRIAL=1' in proof['compiler_flags']
 library=(B/"phone-input.so").read_bytes();assert sha(library)==proof["library_sha256"] and VERSION.encode() in library
 checks={}
 for name in ("piano-roll","pattern-tools","arrangement-ui","arrange-record-ui","arrange-surface","synth-hold","synth-archive","sample-record","sample-record-groups","native-input-isolation","sample-record-native","sample-record-ui","sample-record-stock-switch","source-control2","source-view2","knob-reset"):
  q=json.loads((R/"build"/name/"verification.json").read_text());assert q["passed"]
  for source,h in q["sources_sha256"].items():assert sha((R/source).read_bytes())==h,(name,source)
  checks[name]=q
 sys.path.insert(0,str(R.parent/"installer"));from mpc_mod_installer import Package,AUTORUN_CHECK_SALT
 with zipfile.ZipFile(a.base) as z:
  assert z.testzip() is None
  original={n[8:]:z.read(n) for n in z.namelist() if n.startswith("autorun/") and n.count("/")==1 and not n.endswith("/")}
  assert z.read("SOURCE/sd-mod-session/build/phone_hooks.h")==(R/"build/phone_hooks.h").read_bytes()
 files=dict(original)
 splash=B/"boot-splash"
 subprocess.run(["aarch64-linux-gnu-gcc","-std=c11","-O2","-static","-Wall","-Wextra","-Werror",'-DAM_MOD_VERSION="'+VERSION+'"',"src/early_drm_splash.c","-o",str(splash)],cwd=R,check=True)
 launcher=files["mod-launcher.sh"]
 for name,data in (("phone-input.so",library),("boot-splash",splash.read_bytes())):
  old=sha(files[name]).encode();assert launcher.count(old)==(2 if name=="boot-splash" else 1),(name,launcher.count(old))
  launcher=launcher.replace(old,sha(data).encode());files[name]=data
 files["mod-launcher.sh"]=launcher
 entry=files["autorun.sh"];old=sha(original["mod-launcher.sh"]).encode();assert entry.count(old)==1
 entry=entry.replace(old,sha(launcher).encode());assert entry.count(b"ENTRY_BEGIN revision=r32a")==1
 files["autorun.sh"]=entry.replace(b"ENTRY_BEGIN revision=r32a",b"ENTRY_BEGIN revision="+VERSION.encode())
 manifest=json.loads(files["autorun.json"]);manifest["value0"]["scripts"][0]["message"]=TITLE if release else TITLE+" ("+VERSION+")"
 files["autorun.json"]=(json.dumps(manifest,indent=2)+"\n").encode()
 files["autorun.check"]=sha(files["autorun.json"]+files["autorun.sh"]+AUTORUN_CHECK_SALT).encode()
 files["sampleboot.txt"]=(TITLE+"\n").encode()
 for name in ("autorun.sh","mod-launcher.sh"):subprocess.run(["sh","-n"],input=files[name],check=True)
 readme=("# "+TITLE+" — "+VERSION+"\n\n"
  "Тестовая сборка исходников r32a (коммит f8d82610785f4a5e0423ecb208d8c6ab883e0759) с дополнительными исправлениями Piano Roll и переходов Arrange. Сохранены управление Arrange r32a, повторное использование Seq-паттернов и FX add-ons.\n\n"
  "В меню SampleBoot выбрать Am MOD r32a Piano Test 5. Seq Record в Piano Roll переключает Write: пэд добавляет ноту в позицию курсора, с velocity нажатия и длиной Grid. Note Repeat перемещает выделение с применением при отпускании; Shift+Erase копирует/вставляет, Erase удаляет. B2 + пэды выделяет строки. В Arrange добавлены панели K1–K3. Линии сетки следуют Grid K2; исправлен штатный вход из Sample в сохранённый Arrange без Stop. Исправлены возврат из Sample/Mixer, выбор секвенции после Stop и скрытое владение Recorder.\n\n"
  "Sample Record: при входе назначения очищаются; выберите пэды для всех включённых источников. Auto ждёт входной сигнал после выбора, в том числе при смене пэда; при выключенном Threshold используется порог -60 dB. K3 Auto/Button (по умолчанию Auto), B3 серая Start в Auto и запуск в Button, записываемые пэды мигают красным. Повторный записываемый пэд сохраняет только свою группу источников; остальные пэды продолжают. Следующий свободный пэд запускает дубль выбранной группы с ожиданием сигнала в Auto. Sample Record завершает и сохраняет все записи. Между дублями одной группы возможна пауза на сохранение. Уровень — K1/фейдер, выход — Shift+K1/фейдер. Mixer Synth/Input: готовая левая панель FX Chain без отдельной компоновки, правые индикаторы, K1 Balance/Pan, K2 Output, K3 Monitor; Erase+пэды 13–16 запрашивает удаление FX. Pad Bank+ручка/фейдер сбрасывает соответствующий параметр. Подробные управления и аппаратные проверки — в приложенных документах. На приборе эта версия ещё не проверена. Проекты и сэмплы остаются общими для модов; для проверки используйте копию проекта. Исходники, точная база r32a, изменения и отчёты проверок включены.\n")
 files["PIANO-TEST-README.ru.txt"]=readme.encode()
 package={"autorun/"+name:data for name,data in files.items()}
 package["README.ru.md"]=readme.encode();package["README.md"]=("# "+TITLE+" / "+VERSION+"\n\nSeparate experimental SampleBoot module. See README.ru.md and docs. Not hardware verified.\n").encode()
 if release:
  del files["PIANO-TEST-README.ru.txt"];del package["autorun/PIANO-TEST-README.ru.txt"]
  for name in ("README.md","README.ru.md","README.es.md","CHANGELOG.md","LICENSE","NOTICE.md"):
   package[name]=(R.parent/name).read_bytes()
  queue=[R.parent/name for name in ("README.md","README.ru.md","README.es.md")];seen=set()
  while queue:
   doc=queue.pop()
   for link in re.findall(r'(?:\]\(|src=")([^)"#\s]+)',doc.read_text(encoding="utf-8")):
    if "://" in link or link.startswith("mailto:"):continue
    target=(doc.parent/link).resolve()
    if not target.is_relative_to((R.parent/"docs").resolve()) or not target.is_file() or target in seen:continue
    seen.add(target);package[target.relative_to(R.parent.resolve()).as_posix()]=target.read_bytes()
    if target.suffix.lower()==".md":queue.append(target)
 for name in ("PIANO_ROLL_CONTROLS.ru.md","ARRANGE_TRANSITIONS_FIX.ru.md","SAMPLE_RECORD_START.ru.md","MIXER_SOURCE_CONTROLS.ru.md"):
  package["docs/"+name]=(R.parent/"docs"/name).read_bytes()
 for path in (R/"src").rglob("*"):
  if path.is_file():package["SOURCE/sd-mod-session/"+path.relative_to(R).as_posix()]=path.read_bytes()
 for pattern in ("*.py","check*.c","check*.cc","check*.S","check*.inc"):
  for path in R.glob(pattern):package["SOURCE/sd-mod-session/"+path.name]=path.read_bytes()
 for name in ("build/r23a/build-info.json","build/phone_hooks.h","build/pad_lighting_project.h","build/tab_screens.h"):
  package["SOURCE/sd-mod-session/"+name]=(R/name).read_bytes()
 for name in ("LICENSE","NOTICE.md"):package["SOURCE/"+name]=(R.parent/name).read_bytes()
 for name in ("mpc_mod_installer.py","test_installer.py"):
  package["SOURCE/installer/"+name]=(R.parent/"installer"/name).read_bytes()
 package["SOURCE/sd-mod-session/build_r32.sh"]=(R/"build_r32.sh").read_bytes()
 for name,data in checks.items():package["SOURCE/verification/"+name+".json"]=(json.dumps(data,indent=2)+"\n").encode()
 dirty=bool(subprocess.check_output([GIT,"status","--porcelain"],cwd=R.parent).strip())
 package["SOURCE/verification/base-r32a.json"]=(json.dumps(dict(tag="r32a",commit=base_commit,changes_from_base=True,dirty_changes=dirty,fx_addons_preserved=True,seq_pattern_reuse_preserved=True),indent=2)+"\n").encode()
 package["SOURCE/changes-from-r32a.patch"]=subprocess.check_output([GIT,"diff","--binary","r32a","--",".",":(exclude)**/build/**"],cwd=R.parent)
 package["SOURCE/verification/source-commit.txt"]=subprocess.check_output([GIT,"rev-parse","HEAD"],cwd=R)
 package["SOURCE/verification/build.json"]=(json.dumps(proof,indent=2)+"\n").encode()
 package["SOURCE/verification/bootstrap.log"]=(B/"bootstrap.log").read_bytes()
 normal=a.output/("am-mod-"+VERSION+".zip");write_zip(normal,package);assert Package.from_file(normal).revision==VERSION
 prefix="autorun/mods/"+MODULE+"/"
 nested={prefix+name[8:] if name.startswith("autorun/") else name:data for name,data in package.items()}
 # The existing installer takes the first am-mod-*.zip asset. Keep the
 # pre-nested manual layout outside that pattern so auto-download stays valid.
 isolated=a.output/(("sampleboot-"+VERSION+".zip") if release else ("am-mod-"+VERSION+"-sampleboot.zip"));write_zip(isolated,nested)
 assert all(not name.startswith("autorun/") or name.startswith(prefix) for name in nested)
 payload={name:sha(data) for name,data in files.items()}
 report=dict(passed=True,revision=VERSION,title=TITLE,module=MODULE,base_envelope="r32a",base_sha256=BASE_SHA,base_source_tag="r32a",base_source_commit=base_commit,fx_addons_preserved=True,seq_pattern_reuse_preserved=True,
  library_sha256=sha(library),payload_sha256=payload,changed_payload=[name for name in files if files[name]!=original.get(name)],
  source_hashes_verified=True,bootstrap_with_packaged_patch_bundle=True,hardware_tested=False,card_written=False,
  packages={normal.name:sha(normal.read_bytes()),isolated.name:sha(isolated.read_bytes())})
 (a.output/"package-verification.json").write_text(json.dumps(report,ensure_ascii=False,indent=2)+"\n")
 (a.output/"SHA256SUMS.txt").write_text("".join(h+"  "+n+"\n" for n,h in report["packages"].items()))
 print(json.dumps(dict(passed=True,module=MODULE,files=len(files),library_sha256=sha(library)),indent=2))

if __name__=="__main__":main()
