#!/usr/bin/env bash
# Conecta o tablet ao Wi-Fi por UMA passada no console USB (PSK derivada, só na RAM do tablet)
# e depois confere o SSH. Grava o IP em logs/ip-tablet.txt.  Uso: 14-wifi-e-ssh.sh [SSID] [conexão NM do PC]
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SSID="${1:-MinhaRede}"; NM="${2:-MinhaRede 5G}"
TTY=/dev/ttyACM0; [ -c $TTY ] || { echo "sem $TTY"; exit 1; }
PSK=$(nmcli -s -g 802-11-wireless-security.psk connection show "$NM" | python3 -I -c "import sys,hashlib; p=sys.stdin.read().rstrip('\n'); print(hashlib.pbkdf2_hmac('sha1', p.encode(), sys.argv[1].encode(), 4096, 32).hex())" "$SSID")
C=$(mktemp -p "${TMPDIR:-/tmp}"); chmod 600 "$C"
cat > "$C" <<EOC
dmesg -n 1; printf 'network={\n ssid="$SSID"\n psk=$PSK\n}\n' > /tmp/wpa.conf; chmod 600 /tmp/wpa.conf; killall wpa_supplicant udhcpc 2>/dev/null; ip link set wlan0 up; iw dev wlan0 set power_save off; iw dev wlan0 set txpower fixed 1000; wpa_supplicant -B -i wlan0 -c /tmp/wpa.conf >/dev/null 2>&1; sleep 10; iw dev wlan0 set txpower fixed 1000; udhcpc -i wlan0 -n -q -t 8 >/dev/null 2>&1; echo TX=$(iw dev wlan0 info | grep txpower); echo IP=\$(ip -4 addr show wlan0 | sed -n 's/.*inet \([0-9.]*\).*/\1/p')
EOC
OUT=$(python3 -I "$PROJ/scripts/uconsole.py" --prompt "~ # " --timeout 30 $TTY --arquivo "$C" 2>&1 | tr -d '\r'); rm -f "$C"
IP=$(echo "$OUT" | sed -n 's/^IP=\([0-9.]\+\)$/\1/p' | tail -1)
[ -n "$IP" ] || { echo "sem IP"; echo "$OUT" | grep -v psk | tail -5; exit 2; }
echo "$IP" > "$PROJ/logs/ip-tablet.txt"; echo "IP do tablet: $IP"
"$PROJ/scripts/ssh-tablet.sh" "uname -a; free -m | head -2"
