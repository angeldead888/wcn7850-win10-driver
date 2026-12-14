#!/bin/bash
# Runs on the AP laptop (Ubuntu live) via tools/ap-check.ps1. Read only. Never prints a passphrase, PSK or key:
# hexdumps and *passphrase*/psk values are masked. $1: Check | Tail
IF=wlxXXXXXXXXXXXX
LOG=~/ap.log
# a root-owned file (/run/gtk-test-ap.*) is read through sudo -n: read only, no password asked
rd() { if [ -r "$1" ]; then cat "$1"; elif sudo -n true 2>/dev/null; then sudo -n cat "$1"; else echo "SUDO -n REFUSED: $1 not read" >&2; return 1; fi; }
echo "== sudo -n: $(sudo -n true 2>/dev/null && echo available || echo REFUSED)"
mask() { sed -E 's/(hexdump(_ascii)?\(len=[0-9]+\):).*/\1 [hidden]/; s/((passphrase|psk|password|pass|pw)[A-Za-z_]*[=: ]+)[^ ]+/\1***/Ig'; }
if [ "$1" = "Tail" ]; then
    STA=${2:-XX:XX:XX:XX:XX:XX}
    echo "== $(date '+%F %T %Z'), $(wc -l < $LOG) lines in $LOG; 4-way, rekey, deauth in the last 6000:"
    pgrep -a hostapd > /dev/null || echo "hostapd NOT running"
    tail -n 6000 $LOG | grep -nE "=== AP test|Configuration file|$STA|rekeying GTK|group state|GROUP|EAPOL-Key|msg [1-4]/[24]|MIC|deauth|disassoc|AP-STA|reason" | grep -v 'deauth cb\|handle_deauth_cb\|Set STA flags' | mask
    exit 0
fi
echo "== date: $(date '+%F %T %Z')"
echo "== processes"
for p in hostapd dnsmasq; do pgrep -a $p > /dev/null && pgrep -a $p | mask || echo "$p NOT running"; done
PID=$(pgrep -o hostapd)
CONF=$(tr '\0' '\n' < /proc/$PID/cmdline 2>/dev/null | grep '\.conf$' | head -1)
[ -z "$CONF" ] && CONF=$(grep -l "^interface=$IF" ~/*.conf ~/*/*.conf /tmp/*.conf /etc/hostapd/*.conf 2>/dev/null | head -1)
[ -z "$CONF" ] && CONF=$(grep -o "Configuration file: [^ ]*" $LOG | tail -1 | cut -d" " -f3)
echo "== config files for $IF:"; grep -l "^interface=$IF" ~/*.conf ~/*/*.conf /tmp/*.conf /etc/hostapd/*.conf 2>/dev/null
echo "== start scripts:"; ls -l --time-style=full-iso ~/*.sh ~/*/*.sh /tmp/*.sh 2>/dev/null
echo "== start-ap / gtk-test-ap files elsewhere:"; find /home /media /mnt /cdrom /run /tmp /opt /usr/local -maxdepth 4 \( -name 'start-ap*' -o -name '*gtk-test-ap*' \) 2>/dev/null | head
echo "== hostapd starts in $LOG:"; grep -n "Configuration file\|=== AP test" $LOG | tail -n 6
echo "== config: $CONF"
[ -n "$CONF" ] && rd "$CONF" | grep -E '^(interface|driver|ssid|hw_mode|channel|ieee80211n|ieee80211ac|ht_capab|wmm_enabled|wpa|wpa_key_mgmt|wpa_pairwise|rsn_pairwise|ieee80211w|wpa_group_rekey|wpa_ptk_rekey|wpa_gmk_rekey|country_code|auth_algs|logger_[a-z_]*)='
[ -n "$CONF" ] && echo "wpa_psk lines: $(rd "$CONF" | grep -c '^wpa_psk='), wpa_psk_file lines: $(rd "$CONF" | grep -c '^wpa_psk_file='), CR characters: $(rd "$CONF" | grep -c $'\r')"
echo "== iw dev $IF info"; iw dev $IF info
echo "== stdin/stdout/stderr of hostapd"; sudo -n ls -l /proc/$PID/fd/0 /proc/$PID/fd/1 /proc/$PID/fd/2 2>&1 | sed 's/^.*fd\//fd\//'
S=$(ls -t ~/start-ap*.sh ~/*/start-ap*.sh /tmp/start-ap*.sh /cdrom/*/start-ap*.sh /media/*/*/start-ap*.sh 2>/dev/null | head -1)
echo "== start script: $S"; [ -n "$S" ] && rd "$S" | mask
for F in "$CONF" "$S"; do
    [ -n "$F" ] && rd "$F" > /dev/null 2>&1 || { echo "wpa_passphrase in '$F': not read (no file or sudo -n refused)"; continue; }
    P=$(rd "$F" | sed -n 's/^[[:space:]]*wpa_passphrase=//p' | head -1 | tr -d '\r')
    if [ -z "$P" ]; then echo "wpa_passphrase in $F: none"; elif [ "$P" = "CHANGE_ME" ]; then echo "wpa_passphrase in $F: MATCHES"; else echo "wpa_passphrase in $F: DOES NOT MATCH"; fi
    unset P
done
echo "== $LOG"; ls -l --time-style=full-iso $LOG; echo "lines: $(wc -l < $LOG)"; head -3 $LOG | mask
echo "== 4-way / EAPOL / deauth lines (last 80)"
grep -nE 'MIC|4-?[Ww]ay|EAPOL|pairwise|handshake|deauth|disassoc|AP-STA|WPA:|GTK|rekey|IEEE 802.11: (auth|assoc)' $LOG | tail -n 80 | mask
STA=${2:-XX:XX:XX:XX:XX:XX}
echo "== $STA: 4-way and deauth (first 150 matching lines from its first appearance)"
FIRST=$(grep -n "$STA" $LOG | head -1 | cut -d: -f1)
[ -n "$FIRST" ] && tail -n +"$FIRST" $LOG | grep -nE "$STA|MIC|EAPOL|[1-4]/4|4-?[Ww]ay|PSK|deauth|disassoc|reason" | grep -v 'deauth cb\|handle_deauth_cb' | head -n 150 | mask
echo "== hostapd lines after the last start"; LAST=$(grep -n '=== AP test' $LOG | tail -1 | cut -d: -f1); tail -n +"${LAST:-1}" $LOG | grep -iE 'error|fail|could not|terminat|exit|signal|disabled|ENABLED' | head -n 20 | mask
echo "== last 5 lines of $LOG"; tail -n 5 $LOG | mask
