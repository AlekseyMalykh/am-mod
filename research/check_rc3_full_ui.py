from pathlib import Path
import subprocess,os,json,hashlib
R=Path(__file__).resolve().parents[1];O=R/'out/r34-rc3';stock=Path(os.environ['MPC_STOCK_APP']);checks={}
for fw,root in [('1.3','/home/user/mpc-rootfs-user-20260808'),('1.4','/home/user/fw14/rootfs')]:
 env={**os.environ,'AM_TEST_CATALOG_CACHE':'/tmp/am-rc3-catalog-'+fw};cmd=['qemu-aarch64','-L',root,str(O/'checks/full-ui-probe'),str(stock),str(O/'phone-input.so'),str(O/'checks/bootstrap-patches.bin'),str(O/'full-ui/test-card'),root,str(O/'checks/external-plugin-probe')]
 p=subprocess.run(cmd,cwd=R,env=env,capture_output=True,text=True,timeout=240);(O/'full-ui'/(fw+'.log')).write_text(p.stdout+p.stderr);print(fw,p.returncode,p.stdout[-1200:],p.stderr[-800:],flush=True);p.check_returncode();assert 'PASS complete production library' in p.stdout;checks[fw]=True
(O/'full-ui/verification.json').write_text(json.dumps(dict(passed=True,checks=checks,hardware_tested=False,library_sha256=hashlib.sha256((O/'phone-input.so').read_bytes()).hexdigest(),bootstrap_patch_sha256=hashlib.sha256((O/'checks/bootstrap-patches.bin').read_bytes()).hexdigest()),indent=2))
