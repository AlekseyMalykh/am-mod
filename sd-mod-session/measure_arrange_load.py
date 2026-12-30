"""Linux host only. Limit contention to the child processes, leave system scheduling unchanged."""
from pathlib import Path
import os,subprocess,sys
exe=Path(sys.argv[1])
cores=sorted(os.sched_getaffinity(0))
assert len(cores)>=2
def pinned(cpu,cmd):
 return ["taskset","-c",str(cpu),*cmd]
for name,load in [("idle",[]),("other",[cores[-1]]),("same",[cores[0]]),("reserved",cores[1:12]),("parallel",cores[:12])]:
 workers=[]
 try:
  for cpu in load:
   workers.append(subprocess.Popen(pinned(cpu,["timeout","20","python3","-c","while True: pass"])))
  data=subprocess.check_output(pinned(cores[0],[str(exe),sys.argv[2] if len(sys.argv)>2 else "time"]),timeout=30)
 finally:
  for p in workers:p.terminate()
  for p in workers:p.wait()
 exe.with_suffix("."+name+".txt").write_bytes(data)
 for count in (8,256,512):
  rows=[list(map(float,line.split())) for line in data.splitlines() if int(line.split()[0])==count]
  assert len(rows)==20000
  late=[r for r in rows if r[1]>128e6/44100]
  cpu=sorted(r[2] for r in rows)
  print(name,count,"cpu median/p99/max",cpu[10000],cpu[19800],cpu[-1],"wall max",max(r[1] for r in rows),
        "late",len(late),"preempted",sum(r[3]>0 for r in late),"major faults",sum(int(r[4]) for r in late),
        "late CPU max",max((r[2] for r in late),default=0),flush=True)
