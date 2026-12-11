from pathlib import Path
import hashlib,json,os,subprocess
R=Path(__file__).resolve().parent;O=R/'build/sample-record-native';O.mkdir(parents=True,exist_ok=True)
stock=Path(os.environ['MPC_STOCK_APP']);sha=lambda b:hashlib.sha256(b).hexdigest();expected='b6584cba76e416e432ad202509099d34373dc2c3d6a8fb625f5678bf0193b508';assert sha(stock.read_bytes())==expected
sources=['check_sample_record_native.c','src/source_channel.c','src/source_mixer.c','src/mixer_route_native.c','src/mixer_buses.c','src/mixer_model.c','src/mixer_meters.c','src/fx_chain.c','src/fx_own.c','src/compressor_dsp.c','src/fx_eq.c','src/pad_eq.c','src/pad_eq_native.c','src/music_settings.c','src/mixer_live.c','src/mixer_live_native.c']
tracked=sources+['src/sample_record.cc','src/sample_record.h','check_source_native2.c','check_mixer_live_native.c','check_mixer_route_dsp.c','check_mixer_route_native.c','check_fx_native.c','src/source_channel.h','src/source_mixer.h',Path(__file__).name];tracked+=['src/sample_record_loop.inc'];tracked+=['src/arrange_capture_clock.h', 'src/arrange_tempo_prepared.h', 'src/sample_record.h', 'src/sample_record_timeline.inc', 'src/record_count_in.h']
before={f:sha((R/f).read_bytes()) for f in tracked};checks=[]
for mode,flags in [('normal',[]),('ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
 obj=O/(mode+'-recorder.o');subprocess.run(['aarch64-linux-gnu-g++','-std=c++17','-O1','-g','-Wall','-Wextra','-Werror',*flags,'-c','src/sample_record.cc','-o',str(obj)],cwd=R,check=True)
 binary=O/mode;directory=O/(mode+'-takes');directory.mkdir(exist_ok=True)
 subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-mbranch-protection=standard','-DMPC_MULTI_INPUT_STAGE1=1','-DMPC_MULTI_INPUT_STAGE2=1','-DMPC_MULTI_INPUT_STAGE3=1',*flags,*sources,str(obj),'-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free','-lstdc++','-pthread','-ldl','-lm','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run(['qemu-aarch64','-L',os.environ.get('MPC_QEMU_SYSROOT','/home/user/mpc-rootfs-user-20260808'),str(binary),str(stock),str(directory)],cwd=R,text=True,capture_output=True,timeout=45);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(mode+': '+p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before=={f:sha((R/f).read_bytes()) for f in tracked};(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,stock_sha256=expected,hardware_tested=False,native_services_and_oscillators_fixture=True,real_wav_io=True),indent=2)+'\n')
