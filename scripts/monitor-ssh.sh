#!/usr/bin/env bash
# Monitora o tablet pelo SSH a cada N s (uptime, carga, Wi-Fi, txpower); para ao perder contato.
PROJ="$(cd "$(dirname "$0")/.." && pwd)"; N="${1:-60}"; L="$PROJ/logs/monitor-ssh-$(date +%H%M%S).log"
echo "log: $L"
while true; do
  R=$(timeout 15 "$PROJ/scripts/ssh-tablet.sh" 'echo "$(cut -d" " -f1 /proc/uptime)s carga=$(cut -d" " -f1 /proc/loadavg) $(iw dev wlan0 link | grep -o "signal: .*") $(iw dev wlan0 info | grep -o "txpower .*")"' 2>&1)
  if [ $? -eq 0 ]; then echo "$(date +%T) ok $R" >> "$L"; else echo "$(date +%T) ### SEM RESPOSTA: $R" >> "$L"; ping -c2 -W2 "$(cat "$PROJ/logs/ip-tablet.txt")" >/dev/null 2>&1 && echo "$(date +%T)    (ping ainda responde)" >> "$L" || echo "$(date +%T)    (ping também não responde)" >> "$L"; break; fi
  sleep "$N"
done
