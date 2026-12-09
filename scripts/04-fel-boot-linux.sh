#!/usr/bin/env bash
# Teste do Linux sem gravar nada: U-Boot + kernel + DTB + initramfs pela RAM via FEL.
# Requer placa em FEL e build/linux/ gerado por 03-build-linux.sh.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
L="${L:-$PROJ/build/linux-${VERTENTE:-leve}}"   # VERTENTE=mobile usa a imagem com Weston
ESPERA="${1:-30}"
mkdir -p "$PROJ/logs"
LOG="$PROJ/logs/04-fel-boot-linux-$(date +%Y%m%d-%H%M%S).log"
exec > >(tee "$LOG") 2>&1
for f in u-boot-sunxi-with-spl.bin zImage sun5i-a13-ainol-novo7.dtb rootfs.cpio.uboot; do
  [ -f "$L/$f" ] || { echo "falta $L/$f"; exit 1; }
done
echo "Aguardando FEL por até $ESPERA min..."
fim=$(( $(date +%s) + ESPERA*60 ))
until timeout 3 sunxi-fel version >/dev/null 2>&1; do
  [ "$(date +%s)" -ge "$fim" ] && { echo "TIMEOUT"; exit 3; }; sleep 2
done
sunxi-fel version
# EXTRA_ARGS="..." acrescenta parâmetros ao bootargs (gera boot.scr temporário)
SCR="$L/boot-fel.scr"
if [ -n "${EXTRA_ARGS:-}" ]; then
  T=$(mktemp -d); sed "s|^setenv bootargs .*|& $EXTRA_ARGS|" "$PROJ/buildroot-ext/board/ainol-novo7/boot-fel.cmd" > "$T/boot.cmd"
  "${WORK:-$HOME/build/ainol-a13}/br-out-weston/host/bin/mkimage" -A arm -O linux -T script -C none -d "$T/boot.cmd" "$T/boot.scr" >/dev/null
  SCR="$T/boot.scr"; grep bootargs "$T/boot.cmd"
fi
# RAIZ=nand: sistema no volume UBI "sistema" da NAND (fase 3b): carrega só kernel + DTB (sem initramfs)
if [ "${RAIZ:-ram}" = nand ]; then
  T=$(mktemp -d)
  "${WORK:-$HOME/build/ainol-a13}/br-out-weston/host/bin/mkimage" -A arm -O linux -T script -C none \
    -d "$PROJ/buildroot-ext/board/ainol-novo7/boot-nand-raiz.cmd" "$T/boot.scr" >/dev/null
  SCR="$T/boot.scr"; echo "Raiz na NAND (ubi0:sistema)"
fi
# Endereços batem com boot-fel.cmd; 0x43100000 = fel_scriptaddr do U-Boot sunxi
UB_BIN="$L/u-boot-sunxi-with-spl.bin"; [ "${UBOOT:-dbg}" = dbg ] && UB_BIN="$PROJ/build/uboot-variantes/dbg-384-mbus200-axi3/u-boot-sunxi-with-spl.bin"; [ -f "${UBOOT:-}" ] && UB_BIN="$UBOOT"
if [ "${RAIZ:-ram}" = nand ]; then
time sunxi-fel -v -p uboot "$UB_BIN" \
  write 0x42000000 "$L/zImage" \
  write 0x43000000 "$L/sun5i-a13-ainol-novo7.dtb" \
  write 0x43100000 "$SCR"
else
time sunxi-fel -v -p uboot "$UB_BIN" \
  write 0x42000000 "$L/zImage" \
  write 0x43000000 "$L/sun5i-a13-ainol-novo7.dtb" \
  write 0x43100000 "$SCR" \
  write 0x43300000 "$L/rootfs.cpio.uboot"
fi
echo "Carregado."
# U-Boot dbg (padrão): fica no prompt com console USB (ACM); mandamos o boot por ele e
# guardamos a saída — mais confiável que o U-Boot normal via FEL (reset intermitente em 24/11).
if [[ "${UBOOT:-dbg}" == *dbg* ]]; then   # qualquer U-Boot dbg (console ACM): manda o boot
  for i in $(seq 90); do [ -c /dev/ttyACM0 ] && break; sleep 1; done
  [ -c /dev/ttyACM0 ] || { echo "### U-Boot dbg: console ACM não apareceu em 90 s (desligar e religar)"; exit 5; }
  sleep 1
  # UBOOT_PRE="cmd1; cmd2": comandos no console do U-Boot antes do boot (ex.: "nand info; nand bad"),
  # com a saída em logs/uboot-pre-*.log (28/11, frente NAND)
  if [ -n "${UBOOT_PRE:-}" ]; then
    python3 -I "$PROJ/scripts/stream-cmd.py" /dev/ttyACM0 "$PROJ/logs/uboot-pre-$(date +%H%M%S).log" "$UBOOT_PRE; echo FIM-PRE" "FIM-PRE" "${UBOOT_PRE_TEMPO:-120}" || true
    sleep 1
  fi
  python3 -I "$PROJ/scripts/stream-cmd.py" /dev/ttyACM0 "$PROJ/logs/uboot-boot-$(date +%H%M%S).log" "source 0x43100000" "Starting kernel" 40
  echo "U-Boot: boot enviado."
  sleep 3
fi
# --- console USB do Linux (g_serial) ---
echo "Aguardando o console USB do Linux (/dev/ttyACM*, até 90 s)..."
TTY=""
for i in $(seq 90); do for t in /dev/ttyACM*; do [ -c "$t" ] && TTY=$t; done; [ -n "$TTY" ] && break; sleep 1; done
[ -n "$TTY" ] || { echo "console USB não apareceu (kernel não subiu ou g_serial não enumerou)"; exit 4; }
echo "Console: $TTY"; sleep 3
[ -n "${SEM_DIAG:-}" ] || python3 -I "$PROJ/scripts/uconsole.py" "$TTY" --prompt "# " --timeout 8 --arquivo "$PROJ/scripts/linux-diag.txt"
[ -n "${GRAVAR:-}" ] && { setsid nohup python3 -I "$PROJ/scripts/grava-console.py" "$TTY" "$GRAVAR" >/dev/null 2>&1 < /dev/null & disown; echo "gravador -> $GRAVAR"; }
