"""Exercise the existing native Piano Roll fixture through an Arrange clip host."""
import hashlib
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1];R=ROOT/'sd-mod-session';B=R/'build/pattern-tools';OUT=ROOT/'out/block-paste-ui'
OUT.mkdir(exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
proof=json.loads((B/'verification.json').read_text());assert proof['passed']
for n,h in proof['sources_sha256'].items():assert sha(R/n)==h,n
original=(R/'check_pattern_ui_native.c').read_text()
old='step_pattern_open(paste_clip.pattern,0,host_redraw)'
assert original.count(old)==1
fixture=original.replace(old,'step_pattern_open_clip(paste_destination,0,host_redraw,host_separated)')
fixture=fixture.replace('host_action(2);assert(roll_refresh(1)&&roll.count==4&&roll.length==12880);',
 'host_action(2);assert(roll_refresh(1)&&roll.count==4&&roll.length==12880);assert(pt_arr_clip_by_id(paste_destination,&paste_clip)&&paste_clip.length==12880&&roll_song_length==12880);')
fixture=fixture.replace('host_press(BUTTON_MINUS,1);assert(!roll.count&&roll.length==240);',
 'host_press(BUTTON_MINUS,1);assert(!roll.count&&roll.length==240);assert(pt_arr_clip_by_id(paste_destination,&paste_clip)&&paste_clip.length==240&&roll_song_length==240);')
fixture=fixture.replace('host_press(BUTTON_PLUS,1);assert(roll.count==4&&roll.length==12880);',
 'host_press(BUTTON_PLUS,1);assert(roll.count==4&&roll.length==12880);assert(pt_arr_clip_by_id(paste_destination,&paste_clip)&&paste_clip.length==12880&&roll_song_length==12880);')
closing='step_pattern_close();pt_reset();\n puts("PASS short-pattern paste UI:'
assert fixture.count(closing)==1
fixture=fixture.replace(closing,'''host_press(BUTTON_MINUS,1);assert(!roll.count&&roll.length==240);step_pattern_close();
 uint64_t blocking_clip;assert(pt_arr_add_clip(paste_clip.track,0,480,7680,&blocking_clip));
 assert(step_pattern_open_clip(paste_destination,0,host_redraw,host_separated));uint64_t paste_receipt=pt_serial();
 host_action(2);assert(pt_serial()==paste_receipt&&!roll.count&&roll.length==240&&strstr(message,"overlaps"));
 assert(pt_arr_clip_by_id(paste_destination,&paste_clip)&&paste_clip.length==240);
 puts("PASS Arrange paste overlap: entire paste refused with explicit message, notes and clip unchanged");
 step_pattern_close();pt_reset();
 puts("PASS short-pattern paste UI:''')
source=OUT/'clip-paste.c';source.write_text(fixture)
checks=[]
for mode,extra in [('ui',[]),('ui-ubsan',['-fsanitize=undefined','-static-libubsan','-fno-sanitize-recover=all'])]:
    flags=['-DMPC_PATTERN_TOOLS_TRIAL=1','-mbranch-protection=standard','-ffunction-sections','-fdata-sections',*extra]
    obj=OUT/(mode+'.o');exe=OUT/mode
    subprocess.run(['aarch64-linux-gnu-gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-I.','-Ibuild',*flags,'-c',str(source),'-o',str(obj)],cwd=R,check=True)
    names=['pattern_model.cc','pattern_library.cc','pattern_codec.cc','pattern_tools.cc','block_instruments.cc','block_instruments_codec.cc',
        'arrangement.cc','arrangement_codec.cc','arrangement_native_plan.cc','midi_event.c','piano_roll.c','arrangement_native_material.cc',
        'seq_mutes.c','check_steps_support.cc','step_exceptions.cc','step_mute.cc','check_arrangement_native_choices.cc','check_steps_support.S','step_abi.S']
    objects=[B/(mode+'-'+n+'.o') for n in names];assert all(p.is_file() for p in objects)
    subprocess.run(['aarch64-linux-gnu-g++',*extra,*map(str,objects),str(obj),'-Wl,--gc-sections','-ldl','-pthread','-lm','-o',str(exe)],check=True)
    p=subprocess.run(['qemu-aarch64','-L','/home/user/mpc-rootfs-user-20260808',str(exe),
        '/home/user/mpc-legacy-on14-lab/share/MPC-Sample-1.3.0.12',str(OUT/(mode+'-draw.txt'))],cwd=R,text=True,capture_output=True,timeout=90)
    (OUT/(mode+'.log')).write_text(p.stdout+p.stderr);assert p.returncode==0,p.stderr
    assert 'PASS short-pattern paste UI:' in p.stdout and 'PASS Arrange paste overlap:' in p.stdout;checks.append(mode)
for n,h in proof['sources_sha256'].items():assert sha(R/n)==h,n
(OUT/'verification.json').write_text(json.dumps(dict(passed=True,checks=checks,
    pattern_suite_sha256=sha(B/'verification.json'),fixture_sha256=sha(source),
    sources_sha256=proof['sources_sha256'],hardware_tested=False,
    overlap_refusal_message=True,
    adapter='Existing fixture opens destination with step_pattern_open_clip and asserts clip window + editor cursor range through paste/Undo/Redo'),indent=2)+'\n')
print('PASS Arrange clip paste UI: full native editor path grows pattern, current clip and editor range in one Undo/Redo')
