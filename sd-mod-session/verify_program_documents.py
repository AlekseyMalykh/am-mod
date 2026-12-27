from pathlib import Path
import gzip,hashlib,json,subprocess
R=Path(__file__).resolve().parent;O=R/'build/program-documents';O.mkdir(exist_ok=True)
tracked=['src/program_document.h','src/program_document.inc','src/program_manifest.cc','src/program_manifest.h','src/third_party/nlohmann/json.hpp','check_program_documents.cc',Path(__file__).name]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();before={n:sha(R/n) for n in tracked};checks=[]
program={'version':5,'type':0,'name':'A & B','drum':{'instruments':[{'layersv':[{'sampleName':'Kick & Snare','sampleFile':'kick.wav','velocityStart':17,'unknownLayerField':[1,2,3]}],'unknownPadField':'keep me'}]},'opaque':{'futureVersion':22}}
compressed=gzip.compress(b'ACVS\n1.3.0.12\nSerialisableProgramData\njson\nLinux\n'+json.dumps({'data':program}).encode(),mtime=0)
for mode,cc,flags,runner in [('host','g++',[],[]),('host-asan','g++',['-fsanitize=address,undefined','-fno-sanitize-recover=all'],[]),('arm','aarch64-linux-gnu-g++',[],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808']),('arm-ubsan','aarch64-linux-gnu-g++',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'],['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808'])]:
 directory=O/(mode+'-files');directory.mkdir(exist_ok=True)
 (directory/'Compressed.xpm').write_bytes(compressed);(directory/'Broken.xpm').write_bytes(compressed[:-3]);(directory/'Bomb.xpm').write_bytes(gzip.compress(b'0'*(33*1024*1024),mtime=0));(directory/'Trailing.xpm').write_bytes(compressed+b'x')
 binary=O/mode;subprocess.run([cc,'-std=c++11','-O1','-g','-Wall','-Wextra','-Werror',*flags,'check_program_documents.cc','src/program_manifest.cc','-ldl','-o',str(binary)],cwd=R,check=True)
 p=subprocess.run([*runner,str(binary),str(directory)],capture_output=True,text=True,timeout=60);(O/(mode+'.log')).write_text(p.stdout+p.stderr);print(mode,p.stdout,p.stderr,flush=True);p.check_returncode();checks.append(mode)
assert before=={n:sha(R/n) for n in tracked}
(O/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,sources_sha256=before,hardware_tested=False),indent=2)+'\n')
