    menu_handoff=0
    if systemctl is-active --quiet "$STOCK_UNIT"; then
        early_stock_pid=$(prop "$STOCK_UNIT" MainPID)
        [ "$early_stock_pid" -gt 1 ] || fail EARLY_STOCK_PID_MISSING
        [ "$(stat -Lc '%d:%i' "/proc/$early_stock_pid/exe")" = "$(stat -Lc '%d:%i' "$STOCK")" ] || fail EARLY_UNKNOWN_RUNNING_APP
    else
        # Only the explicit in-place boot-menu route accepts an already stopped
        # stock service. No activating/deactivating or orphan stock process.
        [ -f "$DIR/sampleboot.inplace" ] && [ ! -L "$DIR/sampleboot.inplace" ] || fail MENU_MARKER_MISSING
        [ -x /run/sampleboot/sampleboot-ui ] && [ ! -L /run/sampleboot/sampleboot-ui ] || fail SAMPLEBOOT_RUNTIME_MISSING
        [ "$(prop "$STOCK_UNIT" MainPID)" = 0 ] || fail MENU_STOCK_PID
        case "$(prop "$STOCK_UNIT" ActiveState)" in inactive|failed) ;; *) fail MENU_STOCK_TRANSITION ;; esac
        stock_identity=$(stat -Lc '%d:%i' "$STOCK") || fail MENU_STOCK_IDENTITY
        for stock_exe in /proc/[0-9]*/exe; do
            [ "$(stat -Lc '%d:%i' "$stock_exe" 2>/dev/null || true)" != "$stock_identity" ] || fail MENU_ORPHAN_STOCK
        done
        menu_handoff=1
        log MENU_STOCK_ALREADY_STOPPED
    fi
