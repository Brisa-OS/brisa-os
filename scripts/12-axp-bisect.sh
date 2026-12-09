#!/usr/bin/env bash
# Reproduz, uma a uma, as escritas do driver de reguladores do Linux no AXP209 pelo console
# USB do U-Boot dbg, para achar a que desliga a placa. Se o console some = a placa morreu.
# Pré-requisito: placa no U-Boot dbg (scripts/10-fel-uboot-dbg.sh). Uso: 12-axp-bisect.sh [passo_inicial]
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
LOG="$PROJ/logs/12-axp-bisect-$(date +%Y%m%d-%H%M%S).log"
exec > >(tee "$LOG") 2>&1
TTY=$(ls /dev/ttyACM* 2>/dev/null | head -1); [ -n "$TTY" ] || { echo "sem /dev/ttyACM*"; exit 1; }
uc() { python3 -I "$PROJ/scripts/uconsole.py" --timeout 4 "$TTY" "$@" 2>&1; }
estado() { uc "i2c dev 0" "i2c md 0x34 0x00 2" "i2c md 0x34 0x12 1" "i2c md 0x34 0x23 6" "i2c md 0x34 0x37 1" "i2c md 0x34 0x78 6" "i2c md 0x34 0x5a 4" | grep -E "^00"; }
vivo() { sleep 3; [ -c "$TTY" ] && uc "version" | grep -q "U-Boot"; }
PASSOS=(
  "LDO3=3.3V (só tensão, desligado)|i2c mw 0x34 0x29 0x68"
  "LDO3 LIGADO (vcc-wifi / usb1_vbus)|i2c mw 0x34 0x12 0x57"
  "frequência DC-DC 1500 kHz (reg 0x37=0x0a)|i2c mw 0x34 0x37 0x0a"
  "LDO4=2.8V (LDO2 mantido em 3.0V) e LIGADO|i2c mw 0x34 0x28 0xcb; i2c mw 0x34 0x12 0x5f"
  "DCDC3=1.3V|i2c mw 0x34 0x27 0x18"
  "DCDC2=1.4V|i2c mw 0x34 0x23 0x1c"
)
INI="${1:-0}"
echo "== estado inicial"; estado
for i in "${!PASSOS[@]}"; do
  [ "$i" -lt "$INI" ] && continue
  nome="${PASSOS[$i]%%|*}"; cmd="${PASSOS[$i]#*|}"
  echo; echo "== passo $i: $nome  ->  $cmd"
  IFS=';' read -ra cs <<< "$cmd"; uc "i2c dev 0" "${cs[@]}" | grep -vE "^\s*$" | tail -3
  if vivo; then echo "   OK, placa viva"; estado; else echo "   ######## PLACA MORREU NO PASSO $i: $nome ########"; exit 10; fi
done
echo; echo "== todos os passos passaram"
