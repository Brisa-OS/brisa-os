#!/usr/bin/env bash
# 14-grava-boot-nand.sh — FASE 4: grava o boot autônomo na NAND (área 0–32 MiB; o UBI NÃO é tocado).
#   SPL (formato da ROM, com ECC/randomizador) em 0x0 e cópia em 0x400000; U-Boot de produção em 0x800000;
#   kernel em 0x1000000; DTB em 0x1800000. Depois o tablet liga sozinho pela NAND (root=ubi0:sistema).
# Requisitos: tablet em FEL; sistema já instalado no ubi0:sistema (13-instala-sistema-nand.sh).
# Grava pelo console USB do U-Boot "dbg" com NAND (BOOTDELAY=-1), carregado pelo FEL.
#   L=build/linux-leve (kernel/DTB)  ESPERA=minutos aguardando o FEL  CONFERE=1 só lê e compara (não grava)
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
L="${L:-$PROJ/build/linux-${VERTENTE:-leve}}"
UDBG="$PROJ/build/uboot-variantes/dbg-384-mbus200-axi3-nand/u-boot-sunxi-with-spl.bin"
PROD="$PROJ/build/uboot-variantes/nand-boot-384-mbus200-axi3"
for f in "$UDBG" "$PROD/sunxi-spl-with-ecc.bin" "$PROD/u-boot-dtb.img" "$L/zImage" "$L/sun5i-a13-ainol-novo7.dtb"; do
  [ -f "$f" ] || { echo "falta $f"; exit 1; }
done
LOG="$PROJ/logs/14-grava-boot-nand-$(date +%Y%m%d-%H%M%S).log"; exec > >(tee "$LOG") 2>&1
pag() { local n; n=$(stat -c %s "$1"); printf '0x%x' $(( (n + 8191) / 8192 * 8192 )); }   # múltiplo de 8 KiB
SPLPAG=$(( $(stat -c %s "$PROD/sunxi-spl-with-ecc.bin") / (8192 + 640) ))
# BLOCOS CHEIOS (07/12): nesta NAND MLC a ÚLTIMA página gravada de um bloco incompleto sai fraca (25–31 de 40 bits
# corrigidos logo após gravar; o U-Boot ficou ilegível em ~9 dias). Com o bloco completado por dados aleatórios a pior
# página cai para 3–6. Então cada parte é gravada preenchida até o fim dos seus blocos de 2 MiB (U-Boot, kernel, DTB)
# e o resto dos blocos do SPL recebe preenchimento com ECC normal (gravação bruta estragaria a marca de bloco ruim).
BLK=$((0x200000))
blocos() { local n; n=$(stat -c %s "$1"); printf '0x%x' $(( (n + BLK - 1) / BLK * BLK )); }
TMPB=$(mktemp -d); trap 'rm -rf "$TMPB"' EXIT
enche() { local n t; n=$(stat -c %s "$1"); t=$(( $2 )); { cat "$1"; head -c $(( t - n )) /dev/urandom; } > "$3"; }
TUB=$(blocos "$PROD/u-boot-dtb.img"); TK=$(blocos "$L/zImage"); TD=$(blocos "$L/sun5i-a13-ainol-novo7.dtb")
enche "$PROD/u-boot-dtb.img" $TUB "$TMPB/uboot.bin"; enche "$L/zImage" $TK "$TMPB/kernel.bin"
enche "$L/sun5i-a13-ainol-novo7.dtb" $TD "$TMPB/dtb.bin"
SPLB=$(( SPLPAG * 8192 )); TSPLP=$(printf '0x%x' $(( BLK - SPLB )))   # preenchimento do bloco do SPL (após as páginas dele)
head -c $(( BLK - SPLB )) /dev/urandom > "$TMPB/spl-resto.bin"
echo "SPL: $SPLPAG páginas brutas + preenchimento $TSPLP; U-Boot $TUB; kernel $TK; DTB $TD (blocos cheios)"
[ $(( TK )) -le $((0x700000)) ] || { echo "kernel (com blocos cheios) maior que 7 MiB: o bootcmd lê 0x700000"; exit 1; }
[ "$(stat -c %s "$L/zImage")" -le $((0x700000)) ] || { echo "kernel maior que 7 MiB (o bootcmd lê 0x700000)"; exit 1; }
echo "Aguardando FEL por até ${ESPERA:-10} min..."
fim=$(( $(date +%s) + ${ESPERA:-10}*60 ))
until timeout 3 sunxi-fel version >/dev/null 2>&1; do [ "$(date +%s)" -ge "$fim" ] && { echo TIMEOUT; exit 3; }; sleep 2; done
sunxi-fel -v -p uboot "$UDBG" \
  write 0x43000000 "$PROD/sunxi-spl-with-ecc.bin" \
  write 0x44000000 "$TMPB/uboot.bin" \
  write 0x45000000 "$TMPB/kernel.bin" \
  write 0x46000000 "$TMPB/dtb.bin" \
  write 0x47000000 "$TMPB/spl-resto.bin"
for i in $(seq 90); do [ -c /dev/ttyACM0 ] && break; sleep 1; done
[ -c /dev/ttyACM0 ] || { echo "console do U-Boot não apareceu"; exit 5; }
sleep 2
if [ -n "${CONFERE:-}" ]; then
  # CONFERE=1 (07/12): NÃO grava nada; lê da NAND o SPL (bruto, as 2 cópias), U-Boot, kernel e DTB e compara com os arquivos
  # compara só o tamanho real dos arquivos (o preenchimento aleatório muda a cada execução)
  RUB=$(printf '0x%x' $(stat -c %s "$PROD/u-boot-dtb.img")); RK=$(printf '0x%x' $(stat -c %s "$L/zImage")); RD=$(printf '0x%x' $(stat -c %s "$L/sun5i-a13-ainol-novo7.dtb"))
  TSPL=$(printf '0x%x' $(stat -c %s "$PROD/sunxi-spl-with-ecc.bin"))
  C="nand read.raw 0x48000000 0 $(printf '0x%x' $SPLPAG); cmp.b 0x43000000 0x48000000 $TSPL"
  C="$C; nand read.raw 0x48000000 0x400000 $(printf '0x%x' $SPLPAG); cmp.b 0x43000000 0x48000000 $TSPL"
  C="$C; nand read 0x48000000 0x800000 $RUB; cmp.b 0x44000000 0x48000000 $RUB"
  C="$C; nand read 0x48000000 0x1000000 $RK; cmp.b 0x45000000 0x48000000 $RK"
  C="$C; nand read 0x48000000 0x1800000 $RD; cmp.b 0x46000000 0x48000000 $RD"
  python3 -I "$PROJ/scripts/stream-cmd.py" /dev/ttyACM0 "$LOG.uboot" "$C; echo FIM-CONFERE" "FIM-CONFERE" 300
  tr -d '\r' < "$LOG.uboot" | grep -vE '^\s*$' | grep -E "Total|differ|word at|byte at|read:|error|ECC|bitflip" | head -40
  exit 0
fi
C="nand erase 0 0x2000000"
C="$C; nand write.raw.noverify 0x43000000 0 $(printf '0x%x' $SPLPAG); nand write.raw.noverify 0x43000000 0x400000 $(printf '0x%x' $SPLPAG)"
C="$C; nand write 0x47000000 $(printf '0x%x' $SPLB) $TSPLP; nand write 0x47000000 $(printf '0x%x' $((0x400000 + SPLB))) $TSPLP"
C="$C; nand write 0x44000000 0x800000 $TUB; nand write 0x45000000 0x1000000 $TK; nand write 0x46000000 0x1800000 $TD"
# conferência: lê de volta U-Boot, kernel e DTB e compara com o que foi carregado
C="$C; nand read 0x48000000 0x800000 $TUB; cmp.b 0x44000000 0x48000000 $TUB"
C="$C; nand read 0x48000000 0x1000000 $TK; cmp.b 0x45000000 0x48000000 $TK"
C="$C; nand read 0x48000000 0x1800000 $TD; cmp.b 0x46000000 0x48000000 $TD"
# APAGA_CHAVE_SD=1: apaga a "chave de FEL" do microSD (setores 16-31) para o próximo boot ir pela NAND
[ -n "${APAGA_CHAVE_SD:-}" ] && C="$C; mmc dev 0; mmc erase 0x10 0x10"
python3 -I "$PROJ/scripts/stream-cmd.py" /dev/ttyACM0 "$LOG.uboot" "$C; echo FIM-GRAVACAO" "FIM-GRAVACAO" 300
tr -d '\r' < "$LOG.uboot" | grep -vE '^\s*$' | tail -25
grep -q "Total of .* were the same" "$LOG.uboot" && echo "== conferência OK (ver acima). Para dar boot pela NAND: reset" || echo "== ATENÇÃO: confira o log"
