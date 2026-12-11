from pathlib import Path
import hashlib,json,subprocess
R=Path(__file__).resolve().parent;O=R/'build/arrange-frame-transport';O.mkdir(exist_ok=True,parents=True)
tracked=['src/arrange_frame_transport.h','src/arrange_frame_transport.c','check_arrange_frame_transport.c','check_arrange_frame_audio.cc','src/arrange_audio_player.h','src/arrange_audio_player.cc','src/arrange_tempo_prepared.c','src/arrange_tempo_map.c','src/arrange_audio_window.h','src/sample_record.h','src/sample_record.cc','src/sample_record_loop.inc',Path(__file__).name]
tracked+=['src/arrange_audio_asset.h']
before={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked};checks=[]
for name,cc,cpp,flags,runner in [('host','gcc','g++',[],[]),('host-sanitize','gcc','g++',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-gcc','aarch64-linux-gnu-g++',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-gcc','aarch64-linux-gnu-g++',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 obj=O/(name+'-clock.o');subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'-c','src/arrange_frame_transport.c','-o',str(obj)],cwd=R,check=True)
 target=O/name;subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_arrange_frame_transport.c',str(obj),'-lm','-o',str(target)],cwd=R,check=True)
 p=subprocess.run([*runner,str(target)],cwd=R,text=True,capture_output=True,timeout=60);(O/(name+'.log')).write_text(p.stdout+p.stderr);print(name,p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name)
 target=O/(name+'-audio');directory=O/(name+'-assets');directory.mkdir(exist_ok=True)
 subprocess.run([cpp,'-std=c++17','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_arrange_frame_audio.cc','src/arrange_audio_player.cc','src/arrange_tempo_prepared.c','src/arrange_tempo_map.c','src/sample_record.cc',str(obj),'-Wl,--wrap=write,--wrap=fsync','-pthread','-lm','-o',str(target)],cwd=R,check=True)
 p=subprocess.run([*runner,str(target),str(directory)],cwd=R,text=True,capture_output=True,timeout=60);(O/(name+'-audio.log')).write_text(p.stdout+p.stderr);print(name+'-audio',p.stdout+p.stderr,flush=True);p.check_returncode();checks.append(name+'-audio')
assert before=={n:hashlib.sha256((R/n).read_bytes()).hexdigest() for n in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False,real_wav_io=True,native_sequence_linked=False,live_backend_enabled=False),indent=2)+'\n')
