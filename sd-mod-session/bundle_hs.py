"""Bundle the authorized, unchanged HS add-on without importing its private source."""
from pathlib import Path
import hashlib,json
from patch_launcher_addons import BLOCK

def sha(data):return hashlib.sha256(data).hexdigest()

def bundle(files,launcher,directory,proof):
 directory=Path(directory);inputs={n:(directory/n).read_bytes() for n in ('addon.so','hs-fx-ladspa.so')}
 assert proof['passed'] and proof['effect_count']==16
 for n,data in inputs.items():
  assert data[:6]==b'\x7fELF\x02\x01' and int.from_bytes(data[18:20],'little')==183,n
  assert sha(data)==proof['binaries_sha256'][n],n
 assert launcher.count(BLOCK)==1
 adapter=sha(inputs['addon.so']);dsp=sha(inputs['hs-fx-ladspa.so'])
 block=f'''# AM_FX_HS_BUNDLED v1: Henry Skillz binary bundle, distributed with permission.
# Use this module's tested version in RAM. SD files and older modules stay untouched.
if [ ! -e "$SD/AmMod/Addons/hs-fx/disabled" ] && [ ! -e "$DIR/hs.disabled" ] && [ ! -e "$DIR/hs.external" ]; then
    if [ -f "$DIR/hs-addon.so" ] && [ ! -L "$DIR/hs-addon.so" ] && [ -f "$DIR/hs-fx-ladspa.so" ] && [ ! -L "$DIR/hs-fx-ladspa.so" ]; then
        if [ "$(hash "$DIR/hs-addon.so")" = "{adapter}" ] && [ "$(hash "$DIR/hs-fx-ladspa.so")" = "{dsp}" ]; then
            if mkdir -p "$R/addons/hs-fx" && cp "$DIR/hs-addon.so" "$R/addons/hs-fx/addon.so" && cp "$DIR/hs-fx-ladspa.so" "$R/addons/hs-fx/hs-fx-ladspa.so" && chmod 444 "$R/addons/hs-fx/"*.so; then
                log "FX_ADDON_BUNDLED hs-fx {adapter}"
            else log FX_HS_BUNDLE_COPY_FAILED; fi
        else log FX_HS_BUNDLE_HASH_MISMATCH; fi
    fi
fi
'''.encode()
 files['hs-addon.so']=inputs['addon.so'];files['hs-fx-ladspa.so']=inputs['hs-fx-ladspa.so']
 files['HS-PLUGINS.txt']=(
  'Henry Skillz effects for Am MOD\n\n'
  '16 effects: Saturator, HF Exciter, Drive Sat, Bus Compressor, Pump, Para EQ, Talkbox, Channel Strip, Tube Strip, Heat, Crush, Bass Focus, Scratch, HS 25 Mod, HS 30 Delay, HS 40 Effect.\n'
  'Author: Henry Skillz / Holla Back Entertainment.\n'
  'https://github.com/Holla-Back-Entertainment/hs-mpc-plugins\n\n'
  'Bundled with author permission confirmed by the project owner on 2026-12-01.\n'
  'Built from the author source snapshot with an Am MOD LADSPA adapter. Private author source is not copied into the Am MOD repository.\n'
  'HS 40 Effect retains its author engine rate of 44100 Hz.\n'
  'The bundled version replaces an older external hs-fx only in RAM; SD files are unchanged.\n'
  'Create hs.external in this mod folder to use the external AmMod/Addons/hs-fx version instead.\n'
  'Create hs.disabled to skip the bundled version (an existing external version remains available).\n\n'
  f'addon.so SHA256 {adapter}\nhs-fx-ladspa.so SHA256 {dsp}\n').encode()
 return launcher.replace(BLOCK,BLOCK+block)
