#!/usr/bin/env bash
# Recupera o log do kernel (printk) da DRAM depois de um travamento, sem serial.
# Procedimento: placa travada no Linux -> autor aperta RESET (NÃO desligar: a DRAM precisa
# manter o conteúdo) -> BROM cai em FEL -> SPL inicializa a DRAM -> lê __log_buf.
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
O="${WORK:-$HOME/build/ainol-a13}/br-out-weston"
MAP="$O/build/linux-6.12.119/System.map"
SPL="$PROJ/build/linux/sunxi-spl.bin"
ESPERA="${1:-30}"
TS=$(date +%Y%m%d-%H%M%S); OUT="$PROJ/logs/kernel-ram-$TS"
virt=$(awk '$3=="__log_buf"{print $1}' "$MAP")
shift_=$(grep '^CONFIG_LOG_BUF_SHIFT=' "$O/build/linux-6.12.119/.config" | cut -d= -f2)
phys=$(printf "0x%08x" $(( 0x$virt - 0xC0000000 + 0x40000000 ))); size=$((1<<shift_))
echo "__log_buf virt=0x$virt phys=$phys tamanho=$size"
echo "Aguardando FEL por até $ESPERA min..."
fim=$(( $(date +%s) + ESPERA*60 ))
until timeout 3 sunxi-fel version >/dev/null 2>&1; do [ "$(date +%s)" -ge "$fim" ] && { echo TIMEOUT; exit 3; }; sleep 1; done
sunxi-fel spl "$SPL" || { echo "SPL falhou"; exit 5; }
sunxi-fel read "$phys" "$size" "$OUT.bin"
# registros do printk: texto separado por bytes de controle; extrai linhas legíveis
strings -n 6 "$OUT.bin" > "$OUT.txt"
echo "== $(wc -l < "$OUT.txt") linhas recuperadas -> $OUT.txt"
tail -60 "$OUT.txt"
