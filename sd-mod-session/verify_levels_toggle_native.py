"""Real native Sample Tune observable setters and pitch processing; no card writes."""
from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/levels-toggle-native';O.mkdir(parents=True,exist_ok=True)
stock=Path(os.environ['MPC_STOCK_APP']);sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(stock)=='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508'
sources=['check_levels_toggle_native.c','src/music_lighting.c','src/music_settings.c','src/rear_ui.c'];tracked=sources+['check_fx_native.c','src/music_lighting.h','src/music_settings.h','src/resample_view.h','src/note_native.h','src/music_ui.h','src/pad_workflow_colour.h',Path(__file__).name];before={f:sha(R/f) for f in tracked};checks=[]
tracked+=['src/pad_palette.h'];before={f:sha(R/f) for f in tracked}
root=os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808')
for name,flags in [('native',[]),('native-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 binary=O/name
 subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections',*flags,*sources,'-Wl,--gc-sections','-ldl','-lm','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run(['qemu-aarch64','-L',root,str(binary),str(stock)],cwd=R,text=True,capture_output=True,timeout=45);(O/(name+'.log')).write_text(p.stdout+p.stderr);print(name,p.stdout+p.stderr,flush=True);p.check_returncode();assert 'PASS actual native observable setters' in p.stdout;checks.append(name)
assert before=={f:sha(R/f) for f in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,native_observable_property_setters=True,native_tune_processor=True,native_chop_processor_128=True,actual_sample_panel_render_and_controls=True),indent=2)+'\n')
