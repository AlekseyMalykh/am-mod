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
