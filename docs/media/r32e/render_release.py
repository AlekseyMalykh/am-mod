"""Rebuild r32e galleries with the current production painter, not mockups.
Run on Windows with Python/Pillow and WSL gcc. PCM/meters are fixtures;
text uses Consolas instead of the device font. No device capture is implied.
"""
from pathlib import Path
import hashlib
import json
import subprocess
import sys
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
SRC = ROOT / 'sd-mod-session'
OUT = SRC / 'build/release-gallery-r32e'
OUT.mkdir(parents=True, exist_ok=True)
core = ['fx_own.c', 'fx_catalog.c', 'fx_chain.c', 'fx_eq.c',
        'compressor_dsp.c', 'mixer_buses.c', 'mixer_model.c', 'mixer_meters.c',
        'mixer_view.c', 'compressor_animation.c']
flags = ['-DMPC_MULTI_INPUT_STAGE1=1', '-DMPC_MULTI_INPUT_STAGE2=1',
         '-DMPC_MULTI_INPUT_STAGE3=1', '-DMPC_SYNTH_CHANNELS_TRIAL=1']
def run(*args):
    subprocess.run(args, check=True, cwd=SRC)
def linux(*args):
    run('wsl', '--cd', str(SRC), *args)
sources = [SRC / 'src' / n for n in core]
sources += [SRC / 'check_advanced_view.c', SRC / 'check_guitar_view.c', HERE / 'mixer_gallery.c', HERE / 'source_fixture.c']
sources += list((SRC / 'src').glob('*.inc')) + list((SRC / 'src').glob('*.h'))
hashes = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sources}
for name, harness in [('mixer', '../docs/media/r32e/mixer_gallery.c'),
                      ('advanced', 'check_advanced_view.c'), ('guitar', 'check_guitar_view.c')]:
    dest = OUT / name
    dest.mkdir(exist_ok=True)
    exe = 'build/release-gallery-r32e/' + name + '-view'
    linux('gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-I.', *flags,
          harness, '../docs/media/r32e/source_fixture.c', *['src/' + n for n in core], '-lm', '-pthread', '-o', exe)
    linux('./' + exe, 'build/release-gallery-r32e/' + name)
    run(sys.executable, str(ROOT / 'docs/media/mixer/render_painter.py'), str(dest), str(dest))
font = ImageFont.truetype('C:/Windows/Fonts/consola.ttf', 20)
small = ImageFont.truetype('C:/Windows/Fonts/consola.ttf', 15)
def gallery(filename, title, cards):
    cols = 2
    rows = (len(cards)+1)//2
    canvas = Image.new('RGB', (1016, 90 + rows*406 + 42), '#10141b')
    draw = ImageDraw.Draw(canvas)
    draw.text((20, 16), title, font=font, fill='white')
    draw.text((20, 48), 'Current UI painter | fixture signal | substitute font', font=small, fill='#adb8c8')
    for i, (label, path) in enumerate(cards):
        x, y = 20 + (i%2)*498, 88 + (i//2)*406
        draw.text((x, y), label, font=font, fill='#d7e5f7')
        screen = Image.open(path).resize((480, 360), Image.Resampling.NEAREST)
        canvas.paste(screen, (x, y+28))
    canvas.save(HERE / filename)
gallery('mixer-r32e.png', 'Am MOD r32e / Mixer', [
    ('Tracks A-H', OUT/'mixer/painter-overview.png'),
    ('Master selected', OUT/'mixer/painter-master.png'),
    ('Synth channel', OUT/'mixer/painter-synth.png'),
    ('Rear L / Stereo channel', OUT/'mixer/painter-rear.png')])
cards = []
for id, label in [(0x414d4f0c,'Dynamic EQ'), (0x414d4f0d,'Multiband Compressor'),
                  (0x414d4f0e,'Space Verb'), (0x414d4f0f,'De-esser')]:
    cards.append((label, OUT/f'advanced/painter-{id:08x}-0-0.png'))
for id, label in enumerate(['AM Hush','Squeeze','Lift','Copper','Gravel','Wool'], 0x414d4f10):
    cards.append((label, OUT/f'guitar/painter-{id:08x}-0-0.png'))
gallery('own-fx-r32e.png', 'Am MOD r32e / Original DSP + Guitar pedals', cards)
assert hashes == {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sources}
(HERE/'provenance.json').write_text(json.dumps({
    'description':'Production mixer_view painter; fixture PCM/meters; substitute Consolas font; not device photographs',
    'flags':flags, 'sources_sha256':hashes,
    'traces_sha256':{str(p.relative_to(OUT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in OUT.rglob('*.trace')}
}, indent=2)+'\n')
