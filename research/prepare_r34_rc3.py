from pathlib import Path
import hashlib,shutil,json
R=Path(__file__).resolve().parents[1];O=R/'out/r34-rc3';S=O/'source/sd-mod-session';S.mkdir(parents=True,exist_ok=False)
source=R/'sd-mod-session';shutil.copytree(source/'src',S/'src');(S/'build').mkdir()
for p in source.iterdir():
 if p.is_file() and p.suffix in ('.py','.c','.cc','.h','.inc','.S','.json'):shutil.copy2(p,S/p.name)
for n in ['phone_hooks.h','pad_lighting_project.h','tab_screens.h']:shutil.copy2(source/'build'/n,S/'build'/n)
base=R.parent/'r34-rc2-memory-splash/out/r34-rc2';shutil.copy2(base/'build.json',O/'rc2-build.json');shutil.copy2(base/'RELEASE_VERIFICATION.json',O/'rc2-verification.json')
v=json.loads((O/'rc2-build.json').read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();snapshot={p.relative_to(S).as_posix():sha(p) for p in (S/'src').rglob('*') if p.is_file()};changes=sorted(n for n in snapshot if v['sources_sha256'].get(n)!=snapshot[n]);(O/'expected-changes.json').write_text(json.dumps(changes,indent=2));print('FROZEN',len(snapshot),'source files;',len(changes),'changed from RC2')
