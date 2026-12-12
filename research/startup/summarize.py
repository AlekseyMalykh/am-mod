"""Summarize five saved cold starts; never substitute process start for UI/audio."""
import argparse
import json
from pathlib import Path
import re
import statistics

PHASES=('PREFLIGHT_DONE','EARLY_DRM_READY','COPY_HASH_VERIFIED','MOD_SESSION_PATCH_VERIFIED',
        'SANDBOX_PROBE_DONE','DATA_LAYER_READY','USB_PREPARE_DONE','CLONE_START_REQUESTED',
        'CLONE_PROCESS_VERIFIED','library_loaded','first_ui_paint_callback',
        'ui_paint_after_project_load','first_live_audio_block_completed','project_workspace_ready')

def parse(text):
    starts=[float(n) for n in re.findall(r'mono=([0-9.]+) ENTRY_BEGIN',text)]
    boot_ids=re.findall(r'BOOT_ID=([^\s]+)',text)
    if not starts:raise ValueError('Missing monotonic ENTRY_BEGIN; this is not a START1 cold-start record')
    # ENTRY is append-only across boots; CLONE_TRIAL is the latest atomic report.
    start=starts[-1];events={}
    for line in text.splitlines():
        m=re.search(r'mono_ns=(\d+) phase=([a-z_]+)',line)
        if m:stamp=int(m[1])/1e9;phase=m[2]
        else:
            m=re.search(r'mono=([0-9.]+) ([A-Z_]+)(?: |$)',line)
            if not m:continue
            stamp=float(m[1]);phase=m[2]
        if phase in PHASES and stamp>=start:events[phase]=min(events.get(phase,stamp),stamp)
    return dict(seconds_from_entry={k:round(v-start,6) for k,v in events.items()},
                missing=[p for p in PHASES if p not in events],boot_id=boot_ids[-1] if boot_ids else 'unknown')

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--condition',required=True,help='Same SD/project/USB mode and cold-start procedure')
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('run_dirs',nargs='+',type=Path);a=p.parse_args()
    runs=[]
    for folder in a.run_dirs:
        logs=folder/'Logs' if (folder/'Logs').is_dir() else folder
        text='\n'.join((logs/n).read_text(errors='replace') for n in ('MPC_MOD_ENTRY.txt','MPC_CLONE_TRIAL.txt'))
        runs.append(dict(directory=str(folder),**parse(text)))
    boot_ids=[r['boot_id'] for r in runs if r['boot_id']!='unknown']
    if len(boot_ids)!=len(set(boot_ids)):raise ValueError('Duplicate boot ID: five copies of one boot are not five cold starts')
    summary={}
    for phase in PHASES:
        values=[r['seconds_from_entry'][phase] for r in runs if phase in r['seconds_from_entry']]
        summary[phase]=dict(samples=len(values),median=statistics.median(values) if len(values)>=5 else None,
                            maximum=max(values) if len(values)>=5 else None)
    result=dict(condition=a.condition,runs=runs,summary=summary,
        note='UI painter and completed PCM callback are software boundaries; visible LCD/audio acceptance is separate.')
    a.output.write_text(json.dumps(result,indent=2,ensure_ascii=False)+'\n')
    print(a.output)
if __name__=='__main__':main()
