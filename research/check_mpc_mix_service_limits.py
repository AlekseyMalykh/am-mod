"""Root-only regression for the launcher's shell pipeline, using real cgroups."""
from pathlib import Path
import json,subprocess,tempfile,uuid,shutil
R=Path(__file__).resolve().parents[1];O=R/'out/mix1-checks'
proof=[]
with tempfile.TemporaryDirectory(prefix='am-mix-unit-',dir='/run') as tmp:
 p=Path(tmp);(p/'.am-mod-connectivity').write_text('AM_CONNECT 1\n')
 shutil.copyfile(R/'research/mpc_mix_profile.inc.sh',p/'profile.sh')
 script=p/'start.sh';script.write_text('#!/bin/sh\nset -eu\n. "$1/profile.sh"\nam_mix_profile_read "$1"\nprintf "PROFILE=%s\\n" "$mix_profile"\n')
 for limit,expected in [(2,False),(16,True)]:
  unit='am-mix-cgroup-check-'+uuid.uuid4().hex[:8]
  result=subprocess.run(['systemd-run','--quiet','--wait','--collect','--unit='+unit,'-p','TasksMax='+str(limit),'/bin/sh',str(script),tmp],capture_output=True,text=True,timeout=20)
  journal=subprocess.check_output(['journalctl','-u',unit,'--no-pager','-n','20'],text=True)
  (O/('service-tasks-'+str(limit)+'.log')).write_text(journal)
  if expected:assert result.returncode==0 and 'PROFILE=1' in journal
  else:assert result.returncode!=0 and 'Cannot fork' in journal
  proof.append(dict(tasks_max=limit,returncode=result.returncode,expected_pass=expected))
(O/'service-limits-verification.json').write_text(json.dumps(dict(passed=True,cases=proof,regression_reproduced=True),indent=2))
print('PASS real systemd TasksMax=2 reproduces Cannot fork; TasksMax=16 reads the exact saved bridge profile successfully')
