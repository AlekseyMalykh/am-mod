"""Package diagnostic independent Arrange transport; no card writes or publication."""
from pathlib import Path
import hashlib,json,subprocess,sys,zipfile,os
R=Path(__file__).resolve().parent
ROOT=Path(os.environ["MPC_RUNTIME_ROOT"])
O=ROOT/'releases/r32e14'
VERSION='r32e14'
TITLE='Am MOD r32e14'
# Keep the existing prototype directory so a card update replaces it in place.
MODULE='AM-Mod-Rows3'
sha=lambda b:hashlib.sha256(b).hexdigest()
sys.path.insert(0,str(R.parent/'installer'))
from mpc_mod_installer import Package,AUTORUN_CHECK_SALT
sys.path.insert(0,str(R))
from package_piano_controls import write_zip,GIT
proof=json.loads((R/'build/r32e14/compile-verification.json').read_text())
assert '-DMPC_SYNTH_CHANNELS_TRIAL=1' in proof['compiler_flags']
assert proof['passed'] and '-DAM_MOD_VERSION="'+VERSION+'"' in proof['compiler_flags']
assert '-DMPC_ARRANGE_SHADOW_TRIAL=1' in proof['compiler_flags']
assert '-DMPC_ARRANGE_NATIVE_SAMPLER_TRIAL=1' in proof['compiler_flags']

assert '-DMPC_ARRANGE_PCM_TRIAL=1' in proof['compiler_flags']
assert '-DMPC_ARRANGE_INDEPENDENT_TRIAL=1' in proof['compiler_flags']
for flag in (
 'MPC_AUDIO_DSP_PROFILE',
 'MPC_USB_AUDIO',
 'MPC_MULTI_INPUT_STAGE1',
 'MPC_MULTI_INPUT_STAGE2',
 'MPC_MULTI_INPUT_STAGE3',
 'MPC_PATTERN_TOOLS_TRIAL',
 'MPC_PAD_MIDI_RECORDING_TRIAL',
 'MPC_MIXER_LIVE',
 'MPC_MIXER_ARCHIVE'
):
 assert '-D'+flag+'=1' in proof['compiler_flags'],flag
checks={'compile':proof}
names='pattern-tools arrangement-ui arrange-record-ui block-instruments arrange-audio arrange-audio-player arrangement-separate arrangement-native-material synth-tracks synth-live-native sample-record-ui native-input-isolation synth-scope synth-archive source-view2 fx-layout synth-hold piano-synth-input synth-queue synth-mixer synth-channels-live synth-solo arrange-pcm-clock source-control2 arrange-midi-take levels-toggle-native sample-record-loop mixer-session piano-roll transport-clock arrange-preflight arrange-frame-shadow arrange-shadow-integration arrange-shadow-export-complete audio-dsp-profile synth-dsp-profile usb usb-native usb-ring-diag'.split()
names += """
mixer-fx
mixer-buses
mixer-fx-policy
mixer-input
arrange-audio-clock
arrange-shadow-export
arrange-shadow-export-job
arrange-shadow-active-export
sample-record-native
sample-record-groups
resample-flow
resample-commit
resample-commit-ubsan
resample-destination
resample-fast-current
fx-slot-profile
fx-slot-export
fx-slot-export-recovery
fx-profile-capacity
fx-profile-continuity
fx-profile-same-binary
fx-profile-active-bench
fx-profile-scale-bench
fx-profile-silent-bench
fx-profile-cross-bench
""".split()


names += [
 'project-recovery',
 'advanced-fx',
 'shadow4-pcm'
]

assert len(names)==67
assert len(set(names))==67

for name in names:
 checks[name]=json.loads(
  (R/'build'/name/'verification.json').read_text()
 )

checks['step-preview']=json.loads((R/'build/step-preview/verification.json').read_text())
checks['step-bars']=json.loads((R/'build/step-bars/verification.json').read_text())
checks['seq-bars-metro']=json.loads((R/'build/seq-bars-metro/verification.json').read_text())
checks['step-chop-insert']=json.loads((R/'build/step-chop-insert/verification.json').read_text())
checks['steps-lcd-colour']=json.loads((R/'build/steps-lcd-colour/verification.json').read_text())
checks['transport-strip']=json.loads((R/'build/transport-strip/verification.json').read_text())
checks['arrange-wav-live']=json.loads((R/'build/arrange-wav-live/verification.json').read_text())
checks['arrange-pad-backend']=json.loads((R/'build/arrange-pad-backend/verification.json').read_text())
checks['arrange-pads-live']=json.loads((R/'build/arrange-pads-live/verification.json').read_text())
checks['arrange-program-guard']=json.loads((R/'build/arrange-program-guard/verification.json').read_text())
checks['arrange-synth-backend']=json.loads((R/'build/arrange-synth-backend/verification.json').read_text())
checks['arrange-playback-live']=json.loads((R/'build/arrange-playback-live/verification.json').read_text())
checks['arrange-tempo']=json.loads((R/'build/arrange-tempo/verification.json').read_text())
checks['arrange-playback-session']=json.loads((R/'build/arrange-playback-session/verification.json').read_text())
checks['arrange-playback-plan']=json.loads((R/'build/arrange-playback-plan/verification.json').read_text())
checks['arrange-timeline-bridge']=json.loads((R/'build/arrange-timeline-bridge/verification.json').read_text())
historical_checks={}
current_checks=[]

mandatory_current={'step-bars','seq-bars-metro','step-chop-insert','steps-lcd-colour','step-preview','transport-strip','arrange-wav-live','arrange-pad-backend','arrange-pads-live','arrange-program-guard','arrange-synth-backend','arrange-playback-live','synth-tracks','compile','pattern-tools','arrangement-ui','arrange-record-ui','arrange-audio-player','arrange-audio-clock','arrange-tempo','synth-live-native','arrange-timeline-bridge','arrange-playback-plan','arrange-playback-session'}

aliases={
 'shadow3_synth':'build/shadow4-baseline/synth.c',
 'shadow4_synth':'src/synth.c',
 'shadow3_fx':'build/shadow4-baseline/fx_advanced.inc',
 'shadow4_fx':'src/fx_advanced.inc',
 'fx_owner':'src/fx_own.c'
}

for name,p in checks.items():
 if name=='resample-flow':
  expected={
   'flow','flow-ubsan','worker',
   'worker-ubsan','native-output'
  }
  assert len(p['checks'])==5,name
  assert {x['name'] for x in p['checks']}==expected,name
  assert all(x['passed'] is True for x in p['checks']),name
 else:
  assert p['passed'] is True,name

 assert p['sources_sha256'],name

 mismatches=[]
 for f,h in p['sources_sha256'].items():
  path=R/(aliases.get(f,f) if name=='shadow4-pcm' else f)
  if not path.is_file() or sha(path.read_bytes())!=h:
   mismatches.append(f)

 if name not in mandatory_current:
  historical_checks[name]=mismatches
 else:
  assert not mismatches,(name,mismatches)
  current_checks.append(name)

assert mandatory_current.issubset(current_checks)

pcm=checks['shadow4-pcm']
assert len(pcm['synth'])==8
assert len(pcm['fx'])==2
assert all(x['pcm_identical'] is True for x in pcm['synth'])
assert all(x['pcm_and_meters_identical'] is True for x in pcm['fx'])

print('CURRENT CHECKS:',len(current_checks))
print('HISTORICAL CHECKS:',len(historical_checks))

for name,paths in historical_checks.items():
 print('HISTORICAL:',name,','.join(paths))

# Active benchmark uses the original report schema.
active=checks['fx-profile-active-bench']

assert active['pcm_bit_identical'] is True
assert active['same_binary_runtime_test'] is True
assert active['controlled_random_seed'] is True

assert len(active['checks'])==30
assert all(x['passed'] is True for x in active['checks'])

assert len(active['comparisons'])==28
assert all(x['identical'] is True for x in active['comparisons'])

rows=active['benchmark_results']
assert len(rows)==30

expected={
 (configuration,mode,repeat)
 for configuration in ('normal','ubsan')
 for mode in range(3)
 for repeat in range(5)
}

actual={
 (x['configuration'],int(x['mode']),int(x['repeat']))
 for x in rows
}

assert actual==expected

# New benchmark report schemas.
for name,count in (
 ('fx-profile-scale-bench',150),
 ('fx-profile-silent-bench',90),
 ('fx-profile-cross-bench',60)
):
 report=checks[name]
 assert report['repeats']==5,name
 assert report['pcm_bit_identical'] is True,name
 assert len(report['results'])==count,name
 assert all(x['pcm_identical'] is True
            for x in report['results']),name


base=ROOT/'releases/r32c/am-mod-r32c.zip'
assert sha(base.read_bytes())=='ad35d0d28a08225678f954e34a346fdc2926fa9db80376431748e52ab35f26cb'
with zipfile.ZipFile(base) as z:
 assert z.testzip() is None
 files={n:z.read(n) for n in z.namelist() if not n.endswith('/')}
old=dict(files)
lib=(R/'build/r32e14/phone-input.so').read_bytes()
assert sha(lib)==proof['library_sha256'] and VERSION.encode() in lib
assert sha(lib)==proof['library_sha256']
O.mkdir(parents=True,exist_ok=True)
assert not any(O.iterdir()), f"Output directory is not empty: {O}"
splash=R/'build/r32e14/boot-splash'
subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O2','-static','-Wall','-Wextra','-Werror','-DAM_MOD_VERSION="'+VERSION+'"','src/early_drm_splash.c','-o',str(splash)],cwd=R,check=True)
usb_helper=(R/'src/usb_mode.sh').read_bytes()
assert sha(usb_helper)=='a32320f47a9e642030fcff234c7d3ffa72821ef071b677c26066edfa9b247e5f'
assert b'AM_FXMODE 0' not in usb_helper
assert b'AM_USBAUDIO 1' in usb_helper
assert b'\r' not in usb_helper
subprocess.run(['sh','-n'],input=usb_helper,check=True)
launcher=files['autorun/mod-launcher.sh']
for name,data in [('phone-input.so',lib),('boot-splash',splash.read_bytes()),('usb-mode.sh',usb_helper)]:
 key='autorun/'+name;previous=sha(files[key]).encode()
 assert launcher.count(previous)==(2 if name=='boot-splash' else 1)
 launcher=launcher.replace(previous,sha(data).encode());files[key]=data
files['autorun/mod-launcher.sh']=launcher
entry=files['autorun/autorun.sh'];previous=sha(old['autorun/mod-launcher.sh']).encode()
assert entry.count(previous)==1 and entry.count(b'ENTRY_BEGIN revision=r32c')==1
entry=entry.replace(previous,sha(launcher).encode()).replace(b'ENTRY_BEGIN revision=r32c',b'ENTRY_BEGIN revision='+VERSION.encode())
files['autorun/autorun.sh']=entry
manifest=json.loads(files['autorun/autorun.json']);manifest['value0']['scripts'][0]['message']=TITLE
files['autorun/autorun.json']=(json.dumps(manifest,indent=2)+'\n').encode()
files['autorun/autorun.check']=sha(files['autorun/autorun.json']+entry+AUTORUN_CHECK_SALT).encode()
for name in ['autorun/sampleboot.txt','autorun/dsb-record.txt']:
 if name in files:
  lines=files[name].replace(b'Am MOD r32c',TITLE.encode()).replace(b'AM-Mod-r32c',MODULE.encode()).splitlines()
  lines[0]=TITLE.encode()
  if name.endswith('dsb-record.txt') and len(lines)>1:lines[1]=VERSION.encode()
  files[name]=b'\n'.join(lines)+b'\n'
for name in ['autorun/autorun.sh','autorun/mod-launcher.sh','autorun/usb-mode.sh']:
 subprocess.run(['sh','-n'],input=files[name],check=True)
for name in list(files):
 if name.startswith('SOURCE/verification/') or name.startswith('SOURCE/sd-mod-session/src/'):del files[name]
for p in (R/'src').rglob('*'):
 if p.is_file():files['SOURCE/sd-mod-session/'+p.relative_to(R).as_posix()]=p.read_bytes()
files['SOURCE/sd-mod-session/package_r32e14.py']=Path(__file__).read_bytes()
for name,p in checks.items():files['SOURCE/verification/'+name+'.json']=(json.dumps(p,indent=2)+'\n').encode()
for p in R.glob('check*'):
 if p.is_file():files['SOURCE/sd-mod-session/'+p.name]=p.read_bytes()
for p in R.glob('verify*.py'):files['SOURCE/sd-mod-session/'+p.name]=p.read_bytes()
files['SOURCE/sd-mod-session/build_mixer_r27r.py']=(R/'build_mixer_r27r.py').read_bytes()
# Replace candidate documentation and stale source metadata with the release snapshot.
for name in list(files):
 if name.startswith(('docs/','SOURCE/')) or name.startswith('README') or name.startswith('CHANGES') or name in ('CHANGELOG.md','NOTICE.md','LICENSE'):
  del files[name]
for p in (R.parent/'docs').rglob('*'):
 if p.is_file():files[p.relative_to(R.parent).as_posix()]=p.read_bytes()
for name in ('README.md','README.ru.md','README.es.md','CHANGELOG.md','NOTICE.md','LICENSE'):
 files[name]=(R.parent/name).read_bytes()
files['README_RU.md']=files['README.ru.md']
files['CHANGES.ru.txt']=(R.parent/'docs/R32E14_STEPS_BARS_METRO.ru.md').read_bytes()
for name in ('README_RU.md','README.ru.md'):
 files[name]=files['CHANGES.ru.txt']
files['README.md']=b'# Am MOD r32e14\n\nSteps: K1 powers of two, Shift+K1 exact bars; metronome live-owner binding fixed. Seq: native Shift+K1 Bars restored, Seq Colour on Shift+K3, native metronome volume in Mod Settings Quick. Steps: stable selected LCD fill, cyclic time navigation, Stop + DATA edges, Chop insertion through Chop or 16 Levels with Write Off. Independent Arrange Play for native Pads/sequence notes, Synth and WAV, including mixed playback, Loop and Continue. WAV uses the immutable tempo timeline while preserving source speed and pitch; async IO is cancellable before clock start. No service Seq128 for that path. Pads dispatch inside fresh host Program render with exact captured voices and scoped Release All fence. Persistent Song length editor. Recording/count-in and export retain legacy backend. Freeze remains planned. Physical native sample PCM acceptance pending. Not for publication.\n'

files.pop('README.es.md',None)
files['autorun/PIANO-TEST-README.ru.txt']=files['CHANGES.ru.txt']
tracked=subprocess.check_output([GIT,'ls-files','-z'],cwd=R.parent).decode().split('\0')
for name in tracked:
 if not name or not name.startswith(('sd-mod-session/','installer/')):continue
 p=R.parent/name
 if p.is_file():files['SOURCE/'+name]=p.read_bytes()
for name,p in checks.items():files['SOURCE/verification/'+name+'.json']=(json.dumps(p,indent=2)+'\n').encode()
files['SOURCE/verification/bootstrap.log']=(R/'build/r32e14/bootstrap.log').read_bytes()
files['SOURCE/verification/phone-routes.log']=(R/'build/r32e14/phone-routes.log').read_bytes()
commit=subprocess.check_output([GIT,'rev-parse','HEAD'],cwd=R.parent).decode().strip()
dirty=bool(subprocess.check_output([GIT,'status','--porcelain'],cwd=R.parent).strip())
files['SOURCE/verification/source-changes.patch']=subprocess.check_output([GIT,'diff','--binary','HEAD'],cwd=R.parent)
files['SOURCE/sd-mod-session/package_block_instruments2.py']=(R/'package_block_instruments2.py').read_bytes()
files['SOURCE/verification/r32e5-phase-regression.json']=(R/'build/arrange-tempo/r32e5-phase-regression.json').read_bytes()
files['SOURCE/verification/r32e5-phase-regression.log']=(R/'build/arrange-tempo/r32e5-phase-regression.log').read_bytes()
files['SOURCE/verification/r32e5-arrange-independent.c']=(R/'build/r32e5-arrange-independent.c').read_bytes()
files['SOURCE/verification/verify_r32e5_phase_regression.py']=(R/'build/verify_r32e5_phase_regression.py').read_bytes()
files['SOURCE/verification/source-base-commit.txt']=(commit+'\n').encode()
files['SOURCE/verification/build.json']=(json.dumps(proof,indent=2)+'\n').encode()
# Generated public hook headers are required for rebuilding but ignored in Git.
for name in ('build/r23a/build-info.json','build/phone_hooks.h','build/pad_lighting_project.h','build/tab_screens.h'):
 files['SOURCE/sd-mod-session/'+name]=(R/name).read_bytes()
for p in (R/'src').rglob('*'):
 if p.is_file():files['SOURCE/sd-mod-session/'+p.relative_to(R).as_posix()]=p.read_bytes()
# Author FX binaries are retained byte-for-byte from the pinned public r32c package.
files['SOURCE/verification/r32c-fx-provenance.json']=(json.dumps({n:sha(files['autorun/'+n]) for n in ('hs-addon.so','hs-fx-ladspa.so')},indent=2)+'\n').encode()
files['SOURCE/sd-mod-session/package_r32e14.py']=Path(__file__).read_bytes()
for p in R.glob('check*'):
 if p.is_file():files['SOURCE/sd-mod-session/'+p.name]=p.read_bytes()
for p in R.glob('verify*.py'):files['SOURCE/sd-mod-session/'+p.name]=p.read_bytes()

for test in ('arrange-shadow-integration',
             'arrange-shadow-export-complete',
             'audio-dsp-profile'):
 for mode in ('normal','ubsan'):
  p=R/'build'/test/(mode+'.log')
  files['SOURCE/verification/'+test+'/'+p.name]=p.read_bytes()
for test in (
 'fx-slot-profile',
 'fx-slot-export',
 'fx-slot-export-recovery',
 'fx-profile-capacity',
 'fx-profile-continuity',
 'fx-profile-same-binary',
 'fx-profile-active-bench',
 'fx-profile-scale-bench',
 'fx-profile-silent-bench',
 'fx-profile-cross-bench'
):
 logs=sorted((R/'build'/test).glob('*.log'))
 assert logs,test
 for p in logs:
  files['SOURCE/verification/'+test+'/'+p.name]=p.read_bytes()

for test in ('arrange-pad-backend','arrange-pads-live','arrange-program-guard','arrange-playback-live','arrange-synth-backend','arrangement-ui','synth-live-native'):
 for p in (R/'build'/test).glob('*.log'):
  files['SOURCE/verification/'+test+'/'+p.name]=p.read_bytes()

# Retain generated trial source used by Same Binary tests.
p=R/'build/fx-profile-same-binary/mixer_live_native_trial.c'
assert p.is_file()
files['SOURCE/sd-mod-session/'+p.relative_to(R).as_posix()]=p.read_bytes()


files['SOURCE/verification/check-freshness.json']=(
 json.dumps(dict(
  current=current_checks,
  historical=historical_checks,
  mandatory_current=sorted(mandatory_current)
 ),indent=2)+'\n'
).encode()

for name in (
 'synth.c',
 'synth-opt5.c',
 'fx_advanced.inc',
 'fx_advanced-opt2abc.inc',
 'fx_advanced-opt2abcd.inc',
 'project_recovery.c',
 'check_synth_scope.c'
):
 p=R/'build/shadow4-baseline'/name
 files['SOURCE/sd-mod-session/'+p.relative_to(R).as_posix()]=p.read_bytes()

for name in ('verification.json','arm.log'):
 files['SOURCE/verification/r32e13-metronome-reproduction/'+name]=(R/'build/seq-bars-metro/r32e13-reproduction'/name).read_bytes()
snapshot={n:sha(b) for n,b in files.items() if n.startswith('SOURCE/')}
files['SOURCE/verification/source-snapshot.json']=(json.dumps(dict(base_commit=commit,working_tree_modified=dirty,files_sha256=snapshot),indent=2)+'\n').encode()
normal=O/('am-mod-'+VERSION+'.zip');write_zip(normal,files)
assert Package.from_file(normal).revision==VERSION
payload={n[8:]:b for n,b in files.items() if n.startswith('autorun/')}
assert len(payload)==93
assert payload['usb-mode.sh']==usb_helper
assert sha(usb_helper).encode() in payload['mod-launcher.sh']
assert sha(old['autorun/usb-mode.sh']).encode() not in payload['mod-launcher.sh']
assert len(checks)==84
for name,data in payload.items():
 if name not in {'PIANO-TEST-README.ru.txt','phone-input.so','boot-splash','mod-launcher.sh','autorun.sh','autorun.json','autorun.check','sampleboot.txt','dsb-record.txt','usb-mode.sh'}:assert data==old['autorun/'+name],name
packages={normal.name:sha(normal.read_bytes())}
for suffix,prefix in [('sampleboot','autorun/mods/'+MODULE+'/'),('dsb','autorun/os/'+MODULE+'/')]:
 target=O/((suffix+'-'+VERSION+'.zip') if suffix=='sampleboot' else ('dsb-'+VERSION+'.zip'))
 write_zip(target,{prefix+n[8:] if n.startswith('autorun/') else n:b for n,b in files.items()})
 packages[target.name]=sha(target.read_bytes())
for name in packages:
 target=O/name
 assert Package.from_file(target).revision==VERSION
 prefix='autorun/mods/'+MODULE+'/' if name.startswith('sampleboot-') else 'autorun/os/'+MODULE+'/' if name.startswith('dsb-') else 'autorun/'
 with zipfile.ZipFile(target) as z:
  assert z.testzip() is None,name
  for path,data in payload.items():assert sha(z.read(prefix+path))==sha(data),(name,path)
  for path,h in snapshot.items():assert sha(z.read(path))==h,(name,path)
  assert sha(z.read(prefix+'phone-input.so'))==proof['library_sha256'],name
report=dict(passed=True,revision=VERSION,title=TITLE,module=MODULE,base_sha256=sha(base.read_bytes()),library_sha256=sha(lib),packages=packages,payload_sha256={n:sha(b) for n,b in payload.items()},checks=list(checks),source_base_commit=commit,working_tree_modified=dirty,source_snapshot_sha256=sha(files['SOURCE/verification/source-snapshot.json']),full_preload_constructor=True,exact_package_full_vm_boot_tested=False,hardware_tested=False,card_written=False,published=False,prototype=True)

report['current_checks']=current_checks
report['historical_checks']=historical_checks
report['historical_shadow3_shadow4_pcm_identical']=True
report['native_sampler_trial']=True
report['native_sampler_observation_only']=True
report['independent_arrange_playback_enabled']=True
report['variable_tempo_export_enabled']=False
report['tempo_curve_hardware_verified']=False
report['native_sampler_hardware_verified']=False
report['historical_checks_reexecuted_for_r32e14']=False


(O/'package-verification.json').write_text(json.dumps(report,indent=2)+'\n')
(O/'SHA256SUMS.txt').write_text(''.join(h+'  '+n+'\n' for n,h in packages.items()))
print(json.dumps(dict(passed=True,files=len(payload),packages=packages),indent=2))

report['full_seq128_independence_enabled']=False
report['tempo_control_rate']='once_per_live_buffer'
report['intra_pulse_clock_mutation']=False
report['linear_crackle_hardware_verified']=False
report['live_music_owner_hook_installed']=True
report['independent_session_dispatch_enabled']='Pads/sequence notes plus Synth and WAV UI Play'
report['independent_synth_ui_play_enabled']=True
report['unsupported_sources_whole_song_legacy_fallback']=True
report['independent_pads_ui_play_enabled']=True
report['independent_wav_ui_play_enabled']=True
report['independent_stop_input_owner']=True
report['shared_strip_uses_arrange_transport']=True
report['own_frame_repaints_arrange']=True
report['physical_transport_fix_verified']=False
report['cross_screen_transport_handoff']=True
report['frozen_transport_strip']=True
report['step_stop_play_preview']=True
report['step_preview_preference']=True
report['step_preview_native_events_list']=True
report['step_editor_cursor_strip']=True
report['physical_step_preview_verified']=False
report['stop_saves_and_stops_transport']=True
report['wav_tempo_preserves_source_rate']=True
report['wav_independent_clock_hardware_verified']=False
report['native_dispatch_boundary']='live Program render with scoped voice fence'
report['retained_native_track_pointers']=False
report['physical_pad_pcm_verified']=False
report['song_length_editor']=True
report['freeze_implemented']=False
report['native_model_lifetime_verified']=False
report['native_tempo_clock_connected']=True
report['ui_getter_override_installed']=False
report['curve_hardware_verified']=False
report['repeat_play_hardware_verified']=False
(O/'package-verification.json').write_text(json.dumps(report,indent=2)+'\n')

report.update(steps_lcd_white_pulse_fixed=True,steps_time_wrap=True,events_time_wrap=True,steps_events_stop_encoder_edges=True,steps_chop_insert=True,steps_chop_insert_write_off=True)
(O/'package-verification.json').write_text(json.dumps(report,indent=2)+'\n')

report.update(seq_native_shift_k1_bars=True,seq_colour_shift_k3=True,metronome_volume_in_mod_settings=True)
(O/'package-verification.json').write_text(json.dumps(report,indent=2)+'\n')

report.update(steps_bars_power_two=True,steps_bars_fine=True,metronome_native_owner_binding=True)
(O/'package-verification.json').write_text(json.dumps(report,indent=2)+'\n')
