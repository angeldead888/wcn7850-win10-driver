#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
if (( EUID != 0 )); then exec sudo bash "$DIR/start-ap.sh" "$@"; fi
if ! grep -qw 'boot=casper' /proc/cmdline && ! [[ "$(findmnt -n -o FSTYPE /)" == overlay && -d /cdrom/casper ]]; then
    echo "STOP: Ubuntu Live (Try Ubuntu) only." >&2
    exit 1
fi
bash "$DIR/install-offline.sh"
# Serialize runs, and keep all temporary config/state in RAM.
exec 9>/run/gtk-test-ap.lock
flock -n 9 || { echo "AP script already running."; exit 1; }
modprobe rtw88_8822bu
# Identify only the Archer T4U v3 family, never the built-in Wi-Fi.
candidates=()
for net in /sys/class/net/*; do
    [[ -d "$net/phy80211" ]] || continue
    dev="$(readlink -f "$net/device")"
    while [[ "$dev" == /sys/devices/* ]]; do
        if [[ -r "$dev/idVendor" && -r "$dev/idProduct" ]]; then
            vid="$(<"$dev/idVendor")"
            pid="$(<"$dev/idProduct")"
            if [[ "$vid" == 2357 && ( "$pid" == 0115 || "$pid" == 012e ) ]]; then
                candidates+=("${net##*/}")
                echo "T4U: ${net##*/}, USB link: $(cat "$dev/speed" 2>/dev/null || echo unknown) Mbps"
            fi
            break
        fi
        dev="$(dirname -- "$dev")"
    done
done
if (( ${#candidates[@]} != 1 )); then
    echo "STOP: expected exactly one recognized Archer T4U v3."
    lsusb
    iw dev
    exit 1
fi
iface="${candidates[0]}"
phy="$(basename "$(readlink -f "/sys/class/net/$iface/phy80211")")"
echo "Interface: $iface | PHY: $phy | BSSID: $(cat "/sys/class/net/$iface/address")"
echo "=== Regulatory settings before change ==="
iw reg get
if ! iw phy "$phy" info | grep -E '^[[:space:]]*\* AP$' >/dev/null; then
    echo "STOP: adapter does not advertise AP mode."
    iw phy "$phy" info
    exit 1
fi
# Do not touch any other interface.
runtime="$(mktemp -d /run/gtk-test-ap.XXXXXX)"
detached=0
cleanup() {
    if [[ -r "$runtime/dnsmasq.pid" ]]; then
        kill "$(cat "$runtime/dnsmasq.pid")" 2>/dev/null || true
    fi
    if (( detached )); then
        ip link set "$iface" down 2>/dev/null || true
        ip addr del 192.0.2.74/24 dev "$iface" 2>/dev/null || true
        iw dev "$iface" set type managed 2>/dev/null || true
        nmcli device set "$iface" managed yes 2>/dev/null || true
    fi
    rm -rf -- "$runtime"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
nmcli device set "$iface" managed no
detached=1
ip link set "$iface" down
ip -4 addr flush dev "$iface"
iw reg set RU
sleep 2
echo "=== Regulatory settings after change ==="
iw reg get
echo "=== Channels 44 and 48 (HT40+) ==="
iw phy "$phy" info | grep -E '5220 MHz|5240 MHz' || true
ip link set "$iface" up
ip addr add 192.0.2.74/24 dev "$iface"
{
    printf 'interface=%s\n' "$iface"
    cat "$DIR/hostapd.conf"
} > "$runtime/hostapd.conf"
{
    printf 'interface=%s\n' "$iface"
    printf 'leasefile-ro\n'
    cat "$DIR/dnsmasq.conf"
} > "$runtime/dnsmasq.conf"
dnsmasq --conf-file="$runtime/dnsmasq.conf" --pid-file="$runtime/dnsmasq.pid"
if [[ -n "${SUDO_USER:-}" ]]; then
    loghome="$(getent passwd "$SUDO_USER" | cut -d: -f6)"
    log="$loghome/ap.log"
    runuser -u "$SUDO_USER" -- touch "$log"
else
    log="$HOME/ap.log"
    touch "$log"
fi
printf '\n=== AP test %s; %s ===\n' "$(date -Is)" "$iface" | tee -a "$log"
echo "Log: $log | Ctrl+C stops AP."
echo "No NAT or Internet sharing. No automatic 2.4 GHz fallback."
# Foreground: leave terminal open, observe 4-way and group key handshake.
set +e
hostapd -t -d "$runtime/hostapd.conf" >>"$log" 2>&1
rc=${PIPESTATUS[0]}
set -e
if (( rc != 0 )); then
    echo "hostapd failed (code $rc). Do not switch bands; inspect the log."
    iw reg get
fi
exit "$rc"
