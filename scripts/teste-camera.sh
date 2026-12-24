#!/bin/bash
# teste-camera.sh (16/12/2026, docs/25-camera.md) — testa o módulo de câmera conectado, sem gravar a NAND:
#   chave de FEL no SD → reboot → kernel #7 + DTB "sonda 2" pela RAM → dmesg do gc0308 → busca ampla
#   (varre-gpio-cam.sh: pinos livres, AXP GPIOs, LDO4 em 2,8/3,3/1,8 V, i2cdetect em i2c-0/1/2) → apaga a chave → reboot.
# Autorizado pelo Alan para os testes de câmera (FEL e reinício). Uso: scripts/teste-camera.sh [rótulo-do-módulo]
set -uo pipefail
P="$(cd "$(dirname "$0")/.." && pwd)"; cd "$P"
R=${1:-modulo}; LOG=logs/teste-camera-$(date +%Y%m%d-%H%M)-$R.log
S() { timeout "${2:-60}" scripts/ssh-tablet.sh "$1"; }
espera() { for _ in $(seq 18); do S 'uname -v' 15 2>/dev/null && return 0; sleep 10; done; return 1; }
OPT=(-q -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null)
{
echo "== módulo: $R ($(date))"
espera || { echo "### tablet não responde"; exit 1; }
scp "${OPT[@]}" /usr/share/sunxi-tools/fel-sdboot.sunxi root@"$("$P/scripts/ip-tablet.sh")":/tmp/ &&
  S 'dd if=/tmp/fel-sdboot.sunxi of=/dev/mmcblk0 bs=512 seek=16 conv=fsync 2>&1 | tail -1; sync'
L=$HOME/build/ainol-a13/kexec-teste-cam RAIZ=nand scripts/04-fel-boot-linux.sh 10 2>&1 | grep -E "AWUSBFEX|Carregado|TIMEOUT|ERROR" &
FEL=$!; sleep 3
S 'sync; (sleep 2; reboot) >/dev/null 2>&1 &' 20
wait $FEL
espera || echo "### kernel de teste não respondeu"
S 'dmesg | grep -iE "gc0308|reparent"; ls /dev/video*'
scp "${OPT[@]}" docs/25-rascunhos/varre-gpio-cam.sh root@"$("$P/scripts/ip-tablet.sh")":/tmp/ &&
  S 'nohup sh /tmp/varre-gpio-cam.sh >/tmp/varre-cam.err 2>&1 &'
for _ in $(seq 60); do sleep 15; S 'grep -q "== FIM" /tmp/varre-cam.log' 20 2>/dev/null && break; done
echo "== resultado"; S 'grep -E "ACHOU|==" /tmp/varre-cam.log; grep -c "^nada" /tmp/varre-cam.log'
S 'dd if=/dev/zero of=/dev/mmcblk0 bs=512 seek=16 count=16 conv=fsync 2>&1 | tail -1; sync; (sleep 2; reboot) >/dev/null 2>&1 &'
sleep 20; espera && S 'uname -v; cat /etc/estacao-build'
} 2>&1 | tee "$LOG"
