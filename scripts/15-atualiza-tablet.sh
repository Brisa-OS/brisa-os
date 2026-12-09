#!/usr/bin/env bash
# 15-atualiza-tablet.sh — atualiza o tablet (que dá boot pela NAND) com a imagem de build/linux-leve:
#   entra-fel → boot pela RAM → instala o sistema no ubi0:sistema → volta ao FEL → grava boot/kernel/DTB
#   (14, com conferência) → reset → boot pela NAND. Os dados (ubi0:dados) não são tocados.
# Cabo USB ligado e tablet na rede (SSH). Uso: scripts/15-atualiza-tablet.sh
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"; cd "$PROJ"
LOG="logs/15-atualiza-$(date +%Y%m%d-%H%M%S).log"; exec > >(tee "$LOG") 2>&1
espera_ssh() { for i in $(seq 12); do timeout 12 ./scripts/ssh-tablet.sh "$1" 2>/dev/null && return 0; sleep 10; done; return 1; }
DESDE=${DESDE:-1}   # DESDE=3: retoma com o tablet já rodando pela RAM
[ "$DESDE" -le 2 ] && {
echo "== 1/5 FEL"
if timeout 3 sunxi-fel version >/dev/null 2>&1; then echo "  já está em FEL"; else scripts/entra-fel.sh | tail -1; fi
echo "== 2/5 boot pela RAM"
# vale quando o SSH responde com a raiz na RAM (a confirmação do console do U-Boot às vezes não chega
# mesmo com o boot seguindo normal, 29/11)
na_ram() { for i in $(seq 9); do timeout 12 ./scripts/ssh-tablet.sh 'grep -q " / ubifs" /proc/mounts || echo ram' 2>/dev/null | grep -q ram && return 0; sleep 10; done; return 1; }
OK=0; for t in 1 2; do
  timeout 500 env SEM_DIAG=1 scripts/04-fel-boot-linux.sh 5 > logs/15-04.log 2>&1 || true   # o 04 sai com 1 mesmo quando dá certo
  sleep 30; na_ram && { OK=1; break; }; echo "  sem boot pela RAM ($t), repetindo"
done
[ $OK = 1 ] && echo "  raiz na RAM" || { echo "sem boot pela RAM"; exit 1; }
}
echo "== 3/5 instala o sistema na NAND"; scripts/13-instala-sistema-nand.sh | tail -2
echo "== 4/5 FEL e gravação do boot (SPL já apagado: o reboot cai no FEL)"
# apaga o SPL antes do reboot (se o tablet veio de um FEL "por acaso", o SPL ainda está lá e o reboot daria
# boot pela NAND); o 14 grava o SPL de novo
timeout 15 ./scripts/ssh-tablet.sh 'M=$(sed -n "s/^mtd\([0-9]*\):.*\"spl\"$/\1/p" /proc/mtd); [ -n "$M" ] && flash_erase -q /dev/mtd$M 0 0; sync; (sleep 1; reboot) >/dev/null 2>&1 &' >/dev/null 2>&1 || true
ESPERA=3 scripts/14-grava-boot-nand.sh | grep -E 'conferência|ATENÇÃO' | tail -1
python3 -I scripts/stream-cmd.py /dev/ttyACM0 /dev/null "reset" "resetting" 5 >/dev/null 2>&1 || true
echo "== 5/5 boot pela NAND"; sleep 60
espera_ssh 'echo "  $(grep " / " /proc/mounts | cut -d" " -f1) | $(cat /etc/estacao-instalacao)"' && echo "== OK" || { echo "== não voltou pela rede: conferir"; exit 1; }
