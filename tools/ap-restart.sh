#!/bin/bash
# Runs on the AP laptop via tools/ap-check.ps1 -Mode Restart (task of 12.12). Changes only:
#  - ~/start-ap.sh = copy of the start-ap.sh on /cdrom with one line changed: hostapd output only to the log file;
#  - symlinks in ~ to the files that script takes from its own directory ($DIR/...): nothing is copied, so the
#    hostapd.conf with the passphrase stays on /cdrom only;
#  - the running AP (hostapd started by start-ap.sh) is stopped with TERM, then started again from ~/start-ap.sh.
# Never prints a passphrase. Stops (exit 1) instead of working around anything.
set -u
SRC=$(ls -d /cdrom/*/start-ap.sh 2>/dev/null | grep -i '/wi-fi-ap/start-ap.sh$' | head -1)
echo "== source: ${SRC:-NOT FOUND}"; [ -n "$SRC" ] || exit 1
D=$(dirname "$SRC")
if grep -qiE 'wpa_passphrase|wpa_psk' "$SRC"; then echo "STOP: start-ap.sh contains a passphrase line; not copied"; exit 1; fi
OLD='hostapd -t -d "$runtime/hostapd.conf" 2>&1 | tee -a "$log"'
NEW='hostapd -t -d "$runtime/hostapd.conf" >>"$log" 2>&1'
[ "$(grep -cF "$OLD" "$SRC")" = 1 ] || { echo "STOP: the hostapd line is not found exactly once"; exit 1; }
TMP=$(mktemp ~/start-ap.sh.XXXXXX)
awk -v old="$OLD" -v new="$NEW" '{ i = index($0, old); if ($0 ~ /^[[:space:]]*hostapd -t -d / && i) print substr($0, 1, i - 1) new; else print }' "$SRC" > "$TMP"
echo "== diff (/cdrom vs ~/start-ap.sh):"; diff "$SRC" "$TMP"
[ "$(diff "$SRC" "$TMP" | grep -c '^[<>]')" = 2 ] || { echo "STOP: more than one line differs"; rm -f "$TMP"; exit 1; }
chmod 755 "$TMP"; mv -f "$TMP" ~/start-ap.sh
echo "@@COPY@@"; base64 -w0 ~/start-ap.sh; echo; echo "@@END@@"
echo "== the other files of $D, as links in ~ (install-offline.sh works in its own directory):"
for top in $(ls -A "$D"); do
    [ "$top" = start-ap.sh ] && continue
    if [ -e ~/"$top" ] && [ ! -L ~/"$top" ]; then echo "STOP: ~/$top exists and is not a link"; exit 1; fi
    ln -sfn "$D/$top" ~/"$top" && echo "  ~/$top -> $D/$top"
done
echo "== stop the running AP"
if pgrep -x hostapd > /dev/null; then sudo -n pkill -TERM -x hostapd || { echo "STOP: sudo -n refused"; exit 1; }; fi
for i in $(seq 1 20); do
    if ! pgrep -x hostapd > /dev/null && ! pgrep -x dnsmasq > /dev/null && sudo -n flock -n /run/gtk-test-ap.lock true; then break; fi
    sleep 1
done
if pgrep -x hostapd > /dev/null || pgrep -x dnsmasq > /dev/null || ! sudo -n flock -n /run/gtk-test-ap.lock true; then echo "STOP: hostapd/dnsmasq still running or the lock is held"; pgrep -a 'hostapd|dnsmasq'; exit 1; fi
echo "  stopped; leftover runtime dirs: $(ls -d /run/gtk-test-ap.*/ 2>/dev/null | wc -l)"
echo "== start ~/start-ap.sh (detached, its own output in ~/start-ap.out)"
sudo -n setsid bash ~/start-ap.sh < /dev/null > ~/start-ap.out 2>&1 &
for i in $(seq 1 30); do sleep 1; grep -q 'AP-ENABLED' <(tail -n 300 ~/ap.log) && break; done
echo "  after ${i} s: hostapd $(pgrep -x hostapd || echo NOT running), AP-ENABLED in log: $(tail -n 300 ~/ap.log | grep -c AP-ENABLED)"
echo "== ~/start-ap.out"; cat ~/start-ap.out
echo "== stdout/stderr of the new hostapd"; P=$(pgrep -o -x hostapd); [ -n "$P" ] && sudo -n ls -l /proc/$P/fd/1 /proc/$P/fd/2 | sed 's/^.*fd\//fd\//'
pgrep -x hostapd > /dev/null || { echo "STOP: hostapd did not start; see ~/start-ap.out above"; exit 1; }
