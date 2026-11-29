#!/usr/bin/env python3
"""Adds optional FX add-on loading to an Am MOD package's mod-launcher.sh.

The launcher copies <card>/AmMod/Addons/<name>/*.so to RAM ($R/addons/<name>/) and binds that
read-only at $APP/addons, where fx_addon.c looks. Missing folder = nothing happens; nothing here
can abort the start. The script also re-pins the launcher hash in autorun.sh and re-signs
autorun.check, like package_multi_input5f.py does.

    python3 patch_launcher_addons.py IN.zip OUT.zip        (every */mod-launcher.sh in the ZIP)
    python3 -c 'import patch_launcher_addons as p; text = p.patch(text)'   (from a package script)
"""
import hashlib
import sys
import zipfile
from pathlib import Path, PurePosixPath

ANCHOR_COPY = b'[ "$(hash "$R/phone-input.so")" = "$SAVE_IO_SHA" ] || fail SAVE_IO_COPY_MISMATCH\n'
ANCHOR_BIND = b'BindReadOnlyPaths=$R/phone-input.so:$APP/phone-input.so '
MARK = b'# AM_FX_ADDONS v1'

BLOCK = b'''# AM_FX_ADDONS v1: optional private FX add-ons, not part of Am MOD.
# <card>/AmMod/Addons/<name>/addon.so (+ its other .so) -> RAM, read-only at $APP/addons.
# A noexec card mount does not matter. Never fatal; a "disabled" file skips a folder.
mkdir -p "$R/addons"
addons_src="$SD/AmMod/Addons"
if [ -d "$addons_src" ] && [ ! -L "$addons_src" ]; then
    addon_n=0
    for addon_dir in "$addons_src"/*; do
        [ -d "$addon_dir" ] && [ ! -L "$addon_dir" ] && [ -f "$addon_dir/addon.so" ] || continue
        [ -e "$addon_dir/disabled" ] && continue
        addon_name=${addon_dir##*/}
        case "$addon_name" in ''|.*|*[!A-Za-z0-9._-]*) continue ;; esac
        [ "$addon_n" -lt 8 ] || break
        mkdir "$R/addons/$addon_name" 2>/dev/null || continue
        for addon_file in "$addon_dir"/*.so; do
            [ -f "$addon_file" ] && [ ! -L "$addon_file" ] || continue
            [ "$(stat -c %s "$addon_file")" -le 8388608 ] || continue
            cp "$addon_file" "$R/addons/$addon_name/" && chmod 444 "$R/addons/$addon_name/${addon_file##*/}"
        done
        log "FX_ADDON $addon_name $(hash "$R/addons/$addon_name/addon.so" 2>/dev/null)"
        addon_n=$((addon_n+1))
    done
fi
'''


def patch(text: bytes) -> bytes:
    if MARK in text:
        return text
    assert text.count(ANCHOR_COPY) == 1, 'phone-input copy line not found once'
    assert text.count(ANCHOR_BIND) == 1, 'BindReadOnlyPaths line not found once'
    text = text.replace(ANCHOR_COPY, ANCHOR_COPY + BLOCK)
    return text.replace(ANCHOR_BIND, ANCHOR_BIND + b'$R/addons:$APP/addons ')


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def main(src: Path, dst: Path) -> None:
    here = Path(__file__).resolve().parent
    sys.path.insert(0, str(here.parent / 'installer'))
    from mpc_mod_installer import AUTORUN_CHECK_SALT  # same salt as the release packages
    with zipfile.ZipFile(src) as z:
        infos = z.infolist()
        files = {i.filename: z.read(i) for i in infos if not i.is_dir()}
    changed = 0
    for name in [n for n in files if n.endswith('/mod-launcher.sh')]:
        folder = name[:-len('mod-launcher.sh')]
        old = files[name]
        new = patch(old)
        if new == old:
            continue
        entry = files[folder + 'autorun.sh']
        assert entry.count(sha(old).encode()) == 1, folder + ': launcher hash not pinned once'
        files[name] = new
        files[folder + 'autorun.sh'] = entry.replace(sha(old).encode(), sha(new).encode())
        files[folder + 'autorun.check'] = sha(files[folder + 'autorun.json'] + files[folder + 'autorun.sh'] +
                                              AUTORUN_CHECK_SALT).encode()
        changed += 1
    assert changed, 'no launcher changed'
    with zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as z:
        for i in infos:
            if i.is_dir():
                continue
            p = PurePosixPath(i.filename)
            assert not p.is_absolute() and '..' not in p.parts
            item = zipfile.ZipInfo(i.filename, i.date_time)
            item.compress_type = zipfile.ZIP_DEFLATED
            item.external_attr = i.external_attr
            z.writestr(item, files[i.filename])
    print('patched %d launcher(s) -> %s' % (changed, dst))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(Path(sys.argv[1]), Path(sys.argv[2]))
