#!/bin/sh
# Exact firmware 1.4 UAC2 profile with a matching RAM-only name factory.
# Called by the host loader only, outside the application namespace.
set -eu
PATH=/usr/sbin:/usr/bin:/sbin:/bin
export PATH
R=/run/am-mod-usb14-v1
APP=/run/mpc-clone-trial-v1/app
SCHEME=/usr/lib/az0x-usb-gadget/ac50.scheme
UNITFILE=/usr/lib/systemd/system/az0x-usb-gadget@.service
UNIT=az0x-usb-gadget@ac50.service
TX=am-mod-usb14.service
TXFILE=/run/systemd/system/am-mod-usb14.service
G=/sys/kernel/config/usb_gadget/ac50
ORIGINAL=941452e4484ff1316fcd789e3253f53abd4690fbade9aa0d6f8b39bbfe213e18
UNIT_SHA=edfed924dd60685cfc9dcdab47a3b24606f93d0d3ee33760cea22e6082422f7b
NAMES_MODULE=/run/mpc-clone-trial-v1/am_usb_names.ko
NAMES_OWNER=/run/am-mod-usb14-names.owner
NAMES_SHA=3978c0e68e76465f29598d51704804dcccd136ef518f5c0014791d4de123aa28
NAMES_SYS=/sys/module/am_usb_names14/parameters
hash() { sha256sum "$1" | cut -d ' ' -f 1; }
prop() { systemctl show "$1" -p "$2" --value; }
names_guard() {
    [ ! -L "$NAMES_OWNER" ] || return 1
    if [ -e "$NAMES_OWNER" ]; then
        [ -f "$NAMES_OWNER" ] && [ "$(stat -c '%u:%a' "$NAMES_OWNER")" = 0:400 ] || return 1
        printf '%s\n' "$NAMES_SHA" | cmp -s - "$NAMES_OWNER" || return 1
    fi
    if [ -d /sys/module/am_usb_names14 ]; then
        [ -f "$NAMES_OWNER" ] && [ "$(cat "$NAMES_SYS/profile")" = am-usb-names14-v1 ] || return 1
    fi
}
names_enable() {
    log NAMES_GUARD_BEGIN
    names_guard || return 1
    [ -s "$NAMES_MODULE" ] && [ ! -L "$NAMES_MODULE" ] && [ "$(hash "$NAMES_MODULE")" = "$NAMES_SHA" ] || return 1
    if [ ! -f "$NAMES_OWNER" ]; then
        (umask 277; set -C; printf '%s\n' "$NAMES_SHA" > "$NAMES_OWNER") || return 1
    fi
    if [ ! -d /sys/module/am_usb_names14 ]; then
        log NAMES_INSMOD_BEGIN
        insmod "$NAMES_MODULE" || return 1
    fi
    names_guard || return 1
    log NAMES_FACTORY_ENABLE_BEGIN
    printf '1\n' > "$NAMES_SYS/enabled" || return 1
    [ "$(cat "$NAMES_SYS/enabled")" = Y ] || return 1
    log NAMED_UAC2_ENABLED
}
names_restore() {
    names_guard || return 1
    if [ -d /sys/module/am_usb_names14 ]; then
        # MODULE_UNLOAD=n: the module stays inert in RAM until reboot.
        # The kernel refuses this switch while a named instance still exists.
        printf '0\n' > "$NAMES_SYS/enabled" || return 1
        [ "$(cat "$NAMES_SYS/enabled")" = N ] || return 1
    fi
}
refuse() {
    # Never leave a stale advertised mode after any explicit refusal.
    [ ! -d "$APP" ] || [ -L "$APP" ] || rm -f "$APP/usb-audio-18.active"
    echo "USB14_REFUSED: $*" >&2
    exit 1
}
log() { printf '%s %s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$*" >> "$R/events.txt"; }
mount_count() { awk -v p="$SCHEME" '$5==p {n++} END {print n+0}' /proc/self/mountinfo; }
base_guard() {
    [ "$(id -u)" = 0 ] || refuse NOT_ROOT
    [ "$(uname -m):$(uname -r)" = aarch64:6.18.59-imb-2026-10-26-rt9 ] || refuse UNVERIFIED_KERNEL
    [ ! -d /sys/module/am_usb_names ] || refuse FOREIGN_USB_MODULE
    names_guard || refuse FOREIGN_USB14_NAMES_MODULE
    [ -f "$UNITFILE" ] && [ ! -L "$UNITFILE" ] || refuse UNIT_TYPE
    [ "$(hash "$UNITFILE")" = "$UNIT_SHA" ] || refuse UNIT_HASH
    [ "$(prop "$UNIT" FragmentPath)" = "$UNITFILE" ] || refuse UNIT_FRAGMENT
    [ -z "$(prop "$UNIT" DropInPaths)" ] || refuse UNIT_OVERRIDES
    [ "$(prop "$UNIT" NeedDaemonReload)" = no ] || refuse UNIT_RELOAD_PENDING
    [ -f "$SCHEME" ] && [ ! -L "$SCHEME" ] || refuse SCHEME_TYPE
    # Byte-identical files inside an unrelated parent bind are not ownership.
    awk -v p="$SCHEME" -v u="$UNITFILE" '$5!="/" && ($5==u || index(u,$5"/")==1 || index(p,$5"/")==1) {bad=1}
        END {exit bad}' /proc/self/mountinfo || refuse FOREIGN_PARENT_MOUNT
}
original_guard() {
    [ "$(mount_count)" = 0 ] || refuse FOREIGN_SCHEME_MOUNT
    [ "$(hash "$SCHEME")" = "$ORIGINAL" ] || refuse SCHEME_HASH
}
owned_guard() {
    [ "$(mount_count)" = 1 ] || refuse OWNED_MOUNT_COUNT
    [ -f "$R/ac50.scheme" ] && [ ! -L "$R/ac50.scheme" ] || refuse RAM_SCHEME_TYPE
    [ "$(stat -Lc '%d:%i' "$SCHEME")" = "$(cat "$R/scheme-id")" ] || refuse FOREIGN_BIND_IDENTITY
    [ "$(stat -Lc '%d:%i' "$R/ac50.scheme")" = "$(cat "$R/scheme-id")" ] || refuse RAM_IDENTITY
    [ "$(hash "$SCHEME")" = "$(cat "$R/scheme-sha")" ] || refuse RAM_HASH
    # Exactly our tmpfs file bind; rw is allowed only during mount->remount.
    awk -v p="$SCHEME" '$5==p {if ($4!="/am-mod-usb14-v1/ac50.scheme") exit 1;
        for(i=7;i<=NF;i++) if($i=="-") {if($(i+1)!="tmpfs") exit 1; ok=1}}
        END {if(!ok) exit 1}' /proc/self/mountinfo || refuse RAM_BIND_ROOT
}
actual() {
    actual_value "$G/UDC" fcc00000.usb || return 1
    actual_value "$G/idVendor" 0x09e8 || return 1
    actual_value "$G/idProduct" 0x205c || return 1
    for pair in c_chmask:3 p_chmask:"$1" c_srate:44100 p_srate:44100 c_ssize:4 p_ssize:4 c_hs_bint:1 p_hs_bint:1 shared_clock:1 req_number:8 c_mute_present:0 p_mute_present:0 c_volume_present:0 p_volume_present:0; do
        actual_value "$G/functions/uac2.audio/${pair%:*}" "${pair#*:}" || return 1
    done
    for f in uac2.audio ncm.network midi.midi; do
        [ "$(readlink -f "$G/configs/c.1/$f")" = "$G/functions/$f" ] || { echo "USB14_ACTUAL_LINK: $f" >&2; return 1; }
    done
    systemctl is-active --quiet "$UNIT" || { echo USB14_ACTUAL_GADGET_INACTIVE >&2; return 1; }
    udevadm settle --timeout=5 || { echo USB14_ACTUAL_UDEV_TIMEOUT >&2; return 1; }
    cards=0
    for f in /proc/asound/card*/id; do
        [ -f "$f" ] || continue
        [ "$(cat "$f")" = UAC2Gadget ] || continue
        card=${f%/id}; card=${card##*/card}
        [ -c "/dev/snd/controlC$card" ] && [ -c "/dev/snd/pcmC${card}D0p" ] && [ -c "/dev/snd/pcmC${card}D0c" ] || { echo "USB14_ACTUAL_ALSA_NODES: card=$card" >&2; return 1; }
        cards=$((cards+1))
    done
    [ "$cards" = 1 ] || { echo "USB14_ACTUAL_ALSA_CARDS: expected=1 actual=$cards" >&2; return 1; }
}
actual_value() {
    value=$(cat "$1") || { echo "USB14_ACTUAL_READ: $1" >&2; return 1; }
    [ "$value" = "$2" ] || { echo "USB14_ACTUAL_VALUE: $1 expected=$2 actual=$value" >&2; return 1; }
}
snapshot() {
    { echo "USB14_SNAPSHOT=$1 PHASE=${phase:-none}"; date -u; uname -a;
      cat /proc/uptime /proc/asound/cards /proc/asound/pcm /proc/self/mountinfo /proc/sys/kernel/modules_disabled;
      systemctl show "$UNIT" "$TX" -p ActiveState -p SubState -p Result -p ExecMainStatus -p MainPID;
      ls -l /dev/snd;
      ls -l "$G/configs/c.1" "$G/functions";
      for f in "$NAMES_SYS/profile" "$NAMES_SYS/enabled" /proc/asound/card*/id /proc/asound/card*/pcm*/sub*/hw_params "$G/UDC" "$G/idVendor" "$G/idProduct"; do
          [ ! -f "$f" ] || { printf '%s=' "$f"; cat "$f"; };
      done;
      for f in "$G"/functions/uac2.audio/*; do [ ! -f "$f" ] || { printf '%s=' "$f"; cat "$f"; }; done;
      echo '=== USB services journal ===';
      journalctl -b -o short-monotonic -u "$TX" -u am-mod-usb14-retry.service -u "$UNIT" -n 160 --no-pager;
      echo '=== Kernel journal ==='; journalctl -b -k -o short-monotonic -n 100 --no-pager;
    } > "$R/$1.txt" 2>&1 || true
}
verify_stereo() {
    base_guard
    original_guard
    [ ! -e "$R/intent" ] && [ ! -e "$APP/usb-audio-18.active" ] || refuse STEREO_PENDING_INTENT
    [ ! -d /sys/module/am_usb_names14 ] || actual_value "$NAMES_SYS/enabled" N || refuse STEREO_NAMED_FACTORY
    case "$(prop "$TX" ActiveState)" in inactive|failed) ;; *) refuse STEREO_TRANSACTION_RUNNING ;; esac
    [ "$(prop "$TX" MainPID)" = 0 ] || refuse STEREO_TRANSACTION_PID
    [ ! -e "$AM_MIX_NETWORK" ] && [ ! -L "$AM_MIX_NETWORK" ] || refuse STEREO_MIX_NETWORK_PRESENT
    actual 3 || refuse STEREO_NOT_CONFIRMED
}
rollback() {
    rm -f "$APP/usb-audio-18.active"
    [ -f "$R/intent" ] || return 0
    log RESTORE_BEGIN
    base_guard
    if [ "$(mount_count)" != 0 ]; then
        owned_guard
        systemctl stop "$UNIT" || return 1
        umount "$SCHEME" || return 1
    fi
    original_guard
    # Restart also covers an interrupted stop or a partial failed setup.
    systemctl stop "$UNIT" || return 1
    names_restore || return 1
    systemctl start "$UNIT" || return 1
    actual 3 || return 1
    snapshot restored
    rm -f "$R/intent"
    log RESTORED_STEREO
}
unit_text() {
    cat <<EOF
[Unit]
Description=AM exact 1.4 USB18 transaction and independent rollback
[Service]
Type=oneshot
RemainAfterExit=yes
ExecStart=/bin/sh $R/helper.sh configure
ExecStop=/bin/sh $R/helper.sh rollback
ExecStopPost=/bin/sh $R/helper.sh rollback
TimeoutStartSec=30s
TimeoutStopSec=30s
KillMode=control-group
Restart=no
EOF
}
runtime_guard() {
    [ -d "$R" ] && [ ! -L "$R" ] && [ "$(readlink -f "$R")" = "$R" ] || refuse RUNTIME_TYPE
    [ "$(stat -c '%u:%a' "$R")" = 0:700 ] || refuse RUNTIME_PERMISSIONS
    [ "$(stat -f -c %T "$R")" = tmpfs ] || refuse RUNTIME_NOT_RAM
}
# Canonical atomic profile: 0 Stereo/Off, 1 Stereo/Mix, 2 USB18/Off.
am_mix_profile_read() {
    mix_profile=0
    mix_settings=${1:?Projects directory required}
    mix_file=$mix_settings/.am-mod-connectivity
    if [ -e "$mix_file" ] || [ -L "$mix_file" ]; then
        [ -f "$mix_file" ] && [ ! -L "$mix_file" ] || return 1
        [ "$(wc -c < "$mix_file")" = 13 ] || return 1
        mix_value=$(cat "$mix_file")
        case "$mix_value" in 'AM_CONNECT 0') mix_profile=0 ;; 'AM_CONNECT 1') mix_profile=1 ;; 'AM_CONNECT 2') mix_profile=2 ;; *) return 1 ;; esac
        printf '%s\n' "$mix_value" | cmp -s - "$mix_file" || return 1
    elif [ -e "$mix_settings/.am-mod-usb-audio" ] || [ -L "$mix_settings/.am-mod-usb-audio" ]; then
        mix_file=$mix_settings/.am-mod-usb-audio
        [ -f "$mix_file" ] && [ ! -L "$mix_file" ] || return 1
        [ "$(wc -c < "$mix_file")" -le 14 ] || return 1
        mix_value=$(cat "$mix_file")
        case "$mix_value" in 'AM_USBAUDIO 0') ;; 'AM_USBAUDIO 1') mix_profile=2 ;; *) return 1 ;; esac
        { printf '%s\n' "$mix_value" | cmp -s - "$mix_file"; } || { printf '%s' "$mix_value" | cmp -s - "$mix_file"; } || return 1
    fi
}

# Host-only RAM configuration. Never change the firmware network files.
AM_MIX_NETWORK=/run/systemd/network/10-am-mpcmix-usb.network
am_mix_network_text() {
    cat <<'AM_MIX_NETWORK_EOF'
[Match]
Name=usb0

[Link]
RequiredForOnline=no
ActivationPolicy=always-up

[Network]
Address=192.168.155.1/28
DHCP=no
DHCPServer=yes
IPv6AcceptRA=no
LinkLocalAddressing=no
ConfigureWithoutCarrier=yes

[DHCPServer]
EmitRouter=no
EmitTimezone=no
SendOption=19:uint8:0
AM_MIX_NETWORK_EOF
}
am_mix_network_owned() {
    [ -f "$AM_MIX_NETWORK" ] && [ ! -L "$AM_MIX_NETWORK" ] &&
    [ "$(stat -c %u "$AM_MIX_NETWORK")" = 0 ] &&
    am_mix_network_text | cmp -s - "$AM_MIX_NETWORK"
}
am_mix_network_restore() {
    if [ -e "$AM_MIX_NETWORK" ] || [ -L "$AM_MIX_NETWORK" ]; then
        am_mix_network_owned || return 1
        rm "$AM_MIX_NETWORK" || return 1
        networkctl reload || true
        networkctl reconfigure usb0 || true
        echo MPC_MIX_USB_NETWORK_RESTORED
    fi
}
am_mix_network_prepare() {
    if [ -e "$AM_MIX_NETWORK" ] || [ -L "$AM_MIX_NETWORK" ]; then
        am_mix_network_owned || return 1
    else
        mkdir -p /run/systemd/network || return 1
        mix_network_tmp=$(mktemp /run/systemd/network/.am-mpcmix-XXXXXX) || return 1
        am_mix_network_text > "$mix_network_tmp" || return 1
        chmod 644 "$mix_network_tmp" || return 1
        mv "$mix_network_tmp" "$AM_MIX_NETWORK" || return 1
    fi
    systemctl start --no-block systemd-networkd.service || true
    networkctl reload || true
    networkctl reconfigure usb0 || true
    mix_wait=0
    while [ "$mix_wait" -lt 5 ]; do
        if ip -4 -o address show dev usb0 | grep -q 'inet 192\.168\.155\.1/28 '; then
            echo MPC_MIX_USB_NETWORK_READY
            return 0
        fi
        mix_wait=$((mix_wait + 1))
        sleep 1
    done
    echo MPC_MIX_USB_NETWORK_PENDING
}

case "${1:-}" in
 prepare)
    [ "$#" = 2 ] || exit 2
    am_mix_profile_read "$2/Projects" || refuse SETTING_VALUE
    if [ "$mix_profile" != 2 ]; then exec /bin/sh "$0" prepare-requested "$2"; fi
    # Compatibility/ownership and payload failures remain fatal. Fallback is
    # reserved for an optional transaction that passed these preflight checks.
    base_guard
    [ -s "$NAMES_MODULE" ] && [ ! -L "$NAMES_MODULE" ] && [ "$(hash "$NAMES_MODULE")" = "$NAMES_SHA" ] || refuse USB14_NAMES_PAYLOAD
    if [ -e "$R/fallback-stereo" ] || [ -L "$R/fallback-stereo" ]; then
        runtime_guard
        [ -f "$R/fallback-stereo" ] && [ ! -L "$R/fallback-stereo" ] &&
        [ "$(stat -c '%u:%a' "$R/fallback-stereo")" = 0:400 ] &&
        [ "$(cat "$R/fallback-stereo")" = USB14_FALLBACK_STEREO_MIX_OFF ] || refuse FALLBACK_MARKER
        /bin/sh "$0" restore || refuse FALLBACK_RESTORE_FAILED
        verify_stereo
        log FALLBACK_STEREO_REUSED
        am_mix_network_prepare || refuse USB_NETWORK_CONFIG
        exit 0
    fi
    if [ -e "$R" ]; then
        runtime_guard
        rm -f "$R/optional-attempt"
    fi
    # A separate shell preserves errexit inside configure/prepare-requested.
    if /bin/sh "$0" prepare-requested "$2"; then
        am_mix_network_prepare || refuse USB_NETWORK_CONFIG
        exit 0
    else usb_status=$?; fi
    # No successfully armed optional transaction means no fallback authority.
    runtime_guard
    [ -f "$R/optional-attempt" ] && [ ! -L "$R/optional-attempt" ] || refuse USB18_PREFLIGHT_FAILED
    log "USB18_FAILED status=$usb_status"
    snapshot prepare-failed
    /bin/sh "$0" restore || refuse FALLBACK_RESTORE_FAILED
    verify_stereo
    (umask 277; set -C; printf 'USB14_FALLBACK_STEREO_MIX_OFF\n' > "$R/fallback-stereo") || refuse FALLBACK_MARKER_WRITE
    log FALLBACK_STEREO_MIX_OFF_CONFIRMED
    echo USB14_FALLBACK_STEREO_MIX_OFF_CONFIRMED
    am_mix_network_prepare || refuse USB_NETWORK_CONFIG
    ;;
 inspect)
    [ "$#" = 1 ] || exit 2
    base_guard
    original_guard
    actual 3 || refuse INITIAL_STEREO_PROFILE
    echo USB14_EXACT_STOCK_PROFILE_OK
    ;;
 prepare-requested)
    # Refusals before systemctl start (including malformed preferences during
    # a previous owned transaction) also request independent guarded rollback.
    trap 'code=$?; trap - EXIT; if [ "$code" -ne 0 ] && [ -f "$R/intent" ]; then /bin/sh "$0" restore || true; fi; exit "$code"' EXIT
    [ "$#" = 2 ] || exit 2
    am_mix_profile_read "$2/Projects" || refuse SETTING_VALUE
    setting='AM_USBAUDIO 0'
    [ "$mix_profile" != 2 ] || setting='AM_USBAUDIO 1'
    if [ "$setting" = 'AM_USBAUDIO 0' ]; then
        /bin/sh "$0" restore || exit 1
        if [ "$mix_profile" = 1 ]; then
            am_mix_network_prepare || refuse MPC_MIX_NETWORK_CONFIG
        fi
        exit 0
    fi
    base_guard
    [ -s "$NAMES_MODULE" ] && [ ! -L "$NAMES_MODULE" ] && [ "$(hash "$NAMES_MODULE")" = "$NAMES_SHA" ] || refuse USB14_NAMES_PAYLOAD
    # Restore a previous owned transaction before creating another one.
    if [ -e "$R" ]; then
        runtime_guard
        [ ! -f "$R/intent" ] || { /bin/sh "$0" restore; }
    fi
    original_guard
    [ "$(prop ac50.service MainPID)" = 0 ] || refuse STOCK_STILL_RUNNING
    actual 3 || refuse INITIAL_STEREO_PROFILE
    [ -d "$APP" ] && [ ! -L "$APP" ] || refuse APP_DIRECTORY
    [ ! -e "$R" ] || runtime_guard
    if [ ! -e "$R" ]; then mkdir -m 700 "$R"; fi
    runtime_guard
    if [ -e "$TXFILE" ] || [ -L "$TXFILE" ]; then
        [ -f "$TXFILE" ] && [ ! -L "$TXFILE" ] && [ "$(cat "$TXFILE")" = "$(unit_text)" ] || refuse FOREIGN_TRANSACTION_UNIT
    fi
    cp "$0" "$R/helper.next"
    chmod 500 "$R/helper.next"
    [ "$(hash "$0")" = "$(hash "$R/helper.next")" ] || refuse HELPER_COPY
    mv "$R/helper.next" "$R/helper.sh"
    unit_text > "$TXFILE"
    systemctl daemon-reload
    [ "$(prop "$TX" FragmentPath)" = "$TXFILE" ] && [ -z "$(prop "$TX" DropInPaths)" ] || refuse TRANSACTION_OVERRIDES
    # A new inactive unit may be garbage-collected between show calls.
    # reset-failed then returns "Unit ... not loaded"; only failed units need it.
    case "$(prop "$TX" ActiveState)" in
        failed) systemctl reset-failed "$TX" ;;
        inactive) ;;
        *) refuse TRANSACTION_STILL_ACTIVE ;;
    esac
    touch "$R/optional-attempt"
    systemctl start "$TX" || refuse TRANSACTION_FAILED
    [ -f "$APP/usb-audio-18.active" ] && [ -f "$R/intent" ] || refuse READY_MISSING
    ;;
 configure)
    runtime_guard
    phase=LOCK
    trap 'usb_status=$?; trap - EXIT; if [ "$usb_status" -ne 0 ]; then log "CONFIGURE_FAILED phase=$phase status=$usb_status" || true; snapshot failed; fi; exit "$usb_status"' EXIT
    exec 9>"$R/lock"
    flock -x -n 9 || refuse BUSY
    base_guard
    original_guard
    [ "$(prop ac50.service MainPID)" = 0 ] || refuse STOCK_STILL_RUNNING
    rm -f "$APP/usb-audio-18.active"
    snapshot before
    # Only this single field changes in a byte-pinned original.
    sed 's/^\([[:space:]]*p_chmask = \)3;/\1262143;/' "$SCHEME" > "$R/ac50.next"
    chmod 400 "$R/ac50.next"
    mv "$R/ac50.next" "$R/ac50.scheme"
    sed 's/^\([[:space:]]*p_chmask = \)262143;/\13;/' "$R/ac50.scheme" > "$R/roundtrip"
    [ "$(hash "$R/roundtrip")" = "$ORIGINAL" ] || refuse TRANSFORM_ROUNDTRIP
    [ "$(grep -c '^[[:space:]]*p_chmask = 262143;' "$R/ac50.scheme")" = 1 ] || refuse TRANSFORM_COUNT
    chmod 400 "$R/ac50.scheme"
    stat -Lc '%d:%i' "$R/ac50.scheme" > "$R/scheme-id"
    hash "$R/ac50.scheme" > "$R/scheme-sha"
    # Persist intent before the first operation that can disrupt USB/SSH.
    touch "$R/intent"
    log INTENT
    phase=STOP_STOCK_GADGET
    systemctl stop "$UNIT"
    # Firmware 1.4 LoadPin denies modules from RAM. Use its built-in UAC2
    # factory for USB18; channel naming must not be a prerequisite for audio.
    # If our factory is already resident, return it to stock while unbound.
    phase=STOCK_UAC2_FACTORY
    names_restore || refuse USB14_STOCK_FACTORY
    log USB18_STOCK_UAC2_CHANNEL_NAMES_UNAVAILABLE
    phase=BIND_SCHEME
    mount --bind "$R/ac50.scheme" "$SCHEME"
    owned_guard
    mount -o remount,bind,ro "$SCHEME"
    owned_guard
    awk -v p="$SCHEME" '$5==p && $6 ~ /(^|,)ro(,|$)/ {ok=1} END {exit !ok}' /proc/self/mountinfo || refuse BIND_NOT_RO
    phase=START_NAMED_GADGET
    systemctl start "$UNIT"
    phase=VERIFY_USB18
    actual 262143 || refuse ACTUAL_USB18_CONFIGURATION
    snapshot configured
    printf '1\n' > "$APP/usb-audio-18.active"
    log CONFIGURED_USB18_UNACCEPTED
    trap - EXIT
    ;;
 rollback)
    runtime_guard
    exec 9>"$R/lock"
    flock -x -n 9 || refuse BUSY
    rollback
    ;;
 restore)
    am_mix_network_restore || refuse MPC_MIX_NETWORK_OWNERSHIP
    # No transaction: do not touch the live stock gadget or unrelated mounts.
    [ -e "$R" ] || exit 0
    runtime_guard
    if [ ! -f "$R/intent" ]; then
        rm -f "$APP/usb-audio-18.active"
        # A previous owned attempt may have completed rollback already. Do
        # not let independent Stock recovery trust a stale completion alone.
        if [ -f "$R/optional-attempt" ] || [ -f "$R/fallback-stereo" ]; then verify_stereo; fi
        exit 0
    fi
    [ -f "$TXFILE" ] && [ ! -L "$TXFILE" ] && [ "$(cat "$TXFILE")" = "$(unit_text)" ] || refuse FOREIGN_TRANSACTION_UNIT
    [ "$(prop "$TX" FragmentPath)" = "$TXFILE" ] && [ -z "$(prop "$TX" DropInPaths)" ] || refuse TRANSACTION_OVERRIDES
    systemctl stop "$TX" || true
    # Inactive/failed units do not necessarily execute ExecStop again. A new
    # independent systemd invocation retries a retained interrupted intent.
    if [ -f "$R/intent" ]; then
        systemd-run --quiet --wait --collect --unit=am-mod-usb14-retry /bin/sh "$R/helper.sh" rollback || refuse RESTORE_FAILED
    fi
    [ ! -f "$R/intent" ] && [ ! -f "$APP/usb-audio-18.active" ] || refuse RESTORE_INCOMPLETE
    verify_stereo
    ;;
 *) echo 'usage: usb-mode prepare <MPC-Sample directory> | restore' >&2; exit 2 ;;
esac
