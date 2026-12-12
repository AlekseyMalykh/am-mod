"""Transform only the pinned UI2 wrapper; no SD/device operations."""
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent

def once(text, old, new):
    assert text.count(old) == 1, old[:100]
    return text.replace(old, new)

def transform(files, helper):
    old = dict(files)
    text = files['mod-launcher.sh'].decode().replace('\r\n','\n')
    text = once(text, "hash() { sha256sum \"$1\" | cut -d ' ' -f 1; }", (HERE/'hash.sh').read_text().strip())
    begin = text.index('boot_display_stop() {')
    end = text.index('\nearly_watch() {', begin)
    text = text[:begin] + (HERE/'display.sh').read_text() + text[end:]
    begin = text.index('    systemctl is-active --quiet "$STOCK_UNIT" || fail EARLY_STOCK_NOT_ACTIVE')
    end = text.index('    [ ! -L "$DIR/boot-splash" ]', begin)
    text = text[:begin] + (HERE/'stock_gate.sh').read_text() + text[end:]
    # Keep the existing independent systemd watcher implementation; remove the
    # setsid branch whose process remained in the short-lived entry cgroup.
    begin = text.index('    if command -v setsid >/dev/null 2>&1; then')
    fallback = text.index('        cat > "/run/systemd/system/$U-early-watch.service"', begin)
    end = text.index('    touch "$R/early-stop-intent"', fallback)
    watcher = text[fallback:end]
    assert watcher.endswith('    fi\n')
    text = text[:begin] + watcher[:-len('    fi\n')] + text[end:]
    text = once(text, '    systemctl stop "$STOCK_UNIT"\n    [ "$(prop "$STOCK_UNIT" MainPID)" = 0 ] || fail EARLY_STOCK_STILL_RUNNING',
        '    [ "$menu_handoff" = 1 ] || systemctl stop "$STOCK_UNIT"\n    [ "$(prop "$STOCK_UNIT" MainPID)" = 0 ] || fail EARLY_STOCK_STILL_RUNNING')
    text = once(text, '/bin/sh "$DIR/legacy14-preflight.sh" "$DIR" || exit 1\nearly_begin',
        'mkdir "$R/hash-cache"\nstartup_hash_cache="$R/hash-cache"\n. "$DIR/legacy14-preflight.sh"\nstartup_preflight "$DIR" || exit 1\n'
        '[ "$(prop "$STOCK_UNIT" FragmentPath)" = /usr/lib/systemd/system/ac50.service ] || fail CHANGED_UNIT_SOURCE\n'
        'if [ "$relaunch" = 0 ]; then\n'
        '    [ -z "$(prop "$STOCK_UNIT" DropInPaths)" ] && [ ! -e "$DROP" ] || fail EXISTING_AC50_DROPINS\n'
        'else\n    [ "$(prop "$STOCK_UNIT" DropInPaths)" = "$DROP" ] || fail CHANGED_RELAUNCH_DROPIN\nfi\n'
        'log PREFLIGHT_DONE\nearly_begin')
    text = once(text, 'event_line="$(date -u +%Y-%m-%dT%H:%M:%SZ) $*"',
        'event_line="$(date -u +%Y-%m-%dT%H:%M:%SZ) mono=$(cut -d \' \' -f 1 /proc/uptime) $*"')
    text = once(text, '    # Losing the SD must not turn an optional log write into a fatal error.',
        '    # Startup events stay in RAM until explicit recovery checkpoints.\n'
        '    # Do not sync the whole SD for every informational phase.\n'
        '    case "${exit_mode:-main}" in main|supervise) [ -f "$R/clone-verified" ] || return 0 ;; esac\n'
        '    # Losing the SD must not turn an optional log write into a fatal error.')
    text = text.replace('"$R/app/midi-transport.txt"; do', '"$R/app/midi-transport.txt" "$R/app/startup-metrics.txt" "$R/hash-cache/trace"; do')
    text = text.replace('journalctl -b -u "$U-probe.service"', 'journalctl -o short-monotonic -b -u "$U-boot-splash.service" -u "$U-probe.service"')
    text = once(text, '    data_layer_start || fail DATA_LAYER_START_FAILED',
        '    log DATA_LAYER_BEGIN\n    data_layer_start || fail DATA_LAYER_START_FAILED\n    log DATA_LAYER_READY')
    text = once(text, '    # Configure USB only after stock stopped, before the clone opens ALSA.',
        '    log USB_PREPARE_BEGIN\n    # Configure USB only after stock stopped, before the clone opens ALSA.')
    text = once(text, '    checkpoint BEFORE_CLONE_START || fail SD_JOURNAL_CHECKPOINT_FAILED',
        '    log USB_PREPARE_DONE\n    checkpoint BEFORE_CLONE_START || fail SD_JOURNAL_CHECKPOINT_FAILED')
    text = once(text, 'systemctl start "$U-probe.service" || fail SANDBOX_PROBE_FAILED',
        'log SANDBOX_PROBE_BEGIN\nsystemctl start "$U-probe.service" || fail SANDBOX_PROBE_FAILED\nlog SANDBOX_PROBE_DONE')
    # Capture early metrics after project loading, without changing clone ownership.
    text = once(text, '            20) resource_snapshot CLONE_TICK_20 ;;',
        '            5|10) export_report ;;\n            20) resource_snapshot CLONE_TICK_20; export_report ;;')
    files['mod-launcher.sh'] = text.encode()
    entry = files['legacy-entry.sh'].decode().replace('\r\n','\n')
    begin = entry.index('[ ! -L "$DIR/legacy14-preflight.sh" ]')
    end = entry.index('\nam_entry_lock=', begin)
    entry = entry[:begin] + '# Exact preflight runs once inside the verified controller.\n' + entry[end:]
    begin = entry.index('if ! systemctl is-active --quiet ac50.service')
    end = entry.index(': # SD startup logs are flushed', begin)
    entry = entry[:begin] + '# Controller accepts the verified SampleBoot stopped-stock handoff.\n' + entry[end:]
    entry = once(entry, '"$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$*"',
        '"$(date -u +%Y-%m-%dT%H:%M:%SZ)" "mono=$(cut -d \' \' -f 1 /proc/uptime) $*"')
    files['legacy-entry.sh'] = entry.encode()
    preflight = files['legacy14-preflight.sh'].decode().replace('\r\n','\n')
    # Sourced function uses the controller's session cache. It never trusts a
    # previous process's claim that an input has been checked.
    preflight = preflight.replace('fail', 'startup_refuse')
    preflight = re.sub(r'sha256sum (.*?) \| cut -d \' \' -f 1', r'hash \1', preflight)
    files['legacy14-preflight.sh'] = ('#!/bin/sh\nstartup_preflight() {\n' + preflight[preflight.index('D=${1:'):]+ '}\n').encode()
    files['boot-splash'] = helper
    return files, old
