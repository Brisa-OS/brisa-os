#!/usr/bin/env bash
# Carrega o U-Boot de diagnóstico (console CDC-ACM pelo USB OTG) via FEL e roda uboot-diag.txt.
# Depois, o console fica em /dev/ttyACM0: scripts/uconsole.py /dev/ttyACM0 "comando"
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
UB="$PROJ/build/uboot-variantes/dbg/u-boot-sunxi-with-spl.bin"
ESPERA="${1:-30}"
LOG="$PROJ/logs/10-uboot-dbg-$(date +%Y%m%d-%H%M%S).log"
exec > >(tee "$LOG") 2>&1
echo "Aguardando FEL por até $ESPERA min..."
fim=$(( $(date +%s) + ESPERA*60 ))
until timeout 3 sunxi-fel version >/dev/null 2>&1; do [ "$(date +%s)" -ge "$fim" ] && { echo TIMEOUT; exit 3; }; sleep 2; done
sunxi-fel version
sunxi-fel uboot "$UB"
echo "Aguardando /dev/ttyACM0 (até 60 s)..."
for i in $(seq 60); do
  for t in /dev/ttyACM*; do [ -c "$t" ] && TTY=$t; done
  [ -n "${TTY:-}" ] && break; sleep 1
done
lsusb | grep -i 1f3a
[ -n "${TTY:-}" ] || { echo "ttyACM não apareceu: U-Boot não subiu ou o gadget ACM não enumerou"; journalctl -k --no-pager --since "-2 min" | grep -i usb | tail; exit 4; }
sleep 1
python3 -I "$PROJ/scripts/uconsole.py" "$TTY" --arquivo "$PROJ/scripts/uboot-diag.txt"
