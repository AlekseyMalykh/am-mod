boot_display_stop() {
    [ ! -d "$R" ] || : > "$R/boot-splash-stop"
}
boot_display_ready() {
    [ -s "$R/boot-splash-ready" ] && [ ! -L "$R/boot-splash-ready" ] || return 1
    read -r display_pid display_fb < "$R/boot-splash-ready" || return 1
    case "$display_pid" in ''|*[!0-9]*|0|1) return 1 ;; esac
    case "$display_fb" in ''|*[!0-9]*|0) return 1 ;; esac
    [ "$display_pid" = "$(prop "$U-boot-splash.service" MainPID)" ] || return 1
    [ "$(stat -Lc '%d:%i' "/proc/$display_pid/exe" 2>/dev/null)" = "$(stat -Lc '%d:%i' "$R/boot-splash")" ] || return 1
    systemctl is-active --quiet "$U-boot-splash.service"
}
boot_display_start() {
    [ ! -e "$R/boot-splash-stop" ] || return 1
    boot_display_ready && return 0
    # Never overwrite an application's scanout during a later recovery/USB cycle.
    [ ! -e "$R/clone-verified" ] || return 1
    [ "$(prop "$U-clone.service" MainPID)" = 0 ] || return 1
    systemctl stop "$U-boot-splash.service" 2>/dev/null || true
    [ ! -L "$R/boot-splash-ready" ] || return 1
    rm -f "$R/boot-splash-ready"
    systemctl reset-failed "$U-boot-splash.service" 2>/dev/null || true
    # A separate cgroup survives --wait entry completion; setsid alone does not.
    systemd-run --quiet --collect --unit="$U-boot-splash" \
        -p Type=exec -p KillMode=control-group -p RuntimeMaxSec=120s \
        -p TimeoutStopSec=2s -p MemoryMax=16M -p TasksMax=4 \
        "$R/boot-splash" --hold "$R/boot-splash-ready" "$R/boot-splash-stop" || return 1
    display_wait=0
    while [ "$display_wait" -lt 100 ]; do
        if boot_display_ready; then
            log "EARLY_DRM_READY pid=$display_pid framebuffer=$display_fb owner=systemd"
            return 0
        fi
        systemctl is-active --quiet "$U-boot-splash.service" || return 1
        sleep 0.05; display_wait=$((display_wait+1))
    done
    boot_display_stop; return 1
}
