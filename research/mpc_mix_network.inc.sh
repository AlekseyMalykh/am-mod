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
