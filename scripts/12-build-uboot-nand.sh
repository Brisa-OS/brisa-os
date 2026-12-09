#!/usr/bin/env bash
# 12-build-uboot-nand.sh — U-Boot "dbg-384-mbus200-axi3" reproduzível + (opcional) NAND.
#   NAND=1 (padrão) acrescenta o driver sunxi_nand e o comando "nand" (scrub da NAND, fase 3; boot pela
#   NAND, fase 4). NAND=0 reproduz exatamente a variante atual (para conferir).
#   BOOT=nand: U-Boot de PRODUÇÃO gravado na NAND (fase 4): sem console USB, BOOTDELAY=1 e bootcmd que lê
#   kernel (0x1000000) e DTB (0x1800000) da NAND → root=ubi0:sistema.
# Base: q8_a13_tablet_defconfig + v0 (CPU 384 MHz no boot, DCDC2 1250 mV, DRAM 384, EMR1=4) + MBUS 200 +
# console USB CDC-ACM (MUSB gadget, preboot com usbacm) + BOOTDELAY=-1 + patches 0001 (board_usb_init)
# e 0002 (divisores AXI/AHB para 1008 MHz). Saída: build/uboot-variantes/<nome>/ (+ .config salva).
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$HOME/build/ainol-a13}"
NAND="${NAND:-1}"
NOME="dbg-384-mbus200-axi3-reconstrucao"; [ "$NAND" = 1 ] && NOME="dbg-384-mbus200-axi3-nand"   # nunca o nome da variante em uso
[ "${BOOT:-}" = nand ] && { NAND=1; NOME="nand-boot-384-mbus200-axi3"; }
O="$WORK/uboot-$NOME"
export CROSS_COMPILE="${CROSS_COMPILE:-arm-linux-gnueabihf-}"
LOG="$PROJ/logs/12-build-uboot-$NOME-$(date +%Y%m%d-%H%M%S).log"
exec > >(tee "$LOG") 2>&1
echo "== U-Boot $NOME em $O"
if [ ! -d "$O/.git" ]; then
  git clone -q "$WORK/uboot-dbg" "$O"            # clone local (hardlinks), v2024.10 limpo
  for p in "$PROJ"/patches/u-boot/0001-*.patch "$PROJ"/patches/u-boot/0002-*.patch; do git -C "$O" apply "$p"; done
  # 0003: DTS do U-Boot com a NAND habilitada (só na variante NAND)
  [ "$NAND" = 1 ] && git -C "$O" apply "$PROJ"/patches/u-boot/0003-*.patch
fi
make -C "$O" q8_a13_tablet_defconfig >/dev/null
c="$O/scripts/config --file $O/.config"
$c --disable TOOLS_MKEFICAPSULE \
   --set-val SYS_CLK_FREQ 384000000 --set-val AXP_DCDC2_VOLT 1250 \
   --set-val DRAM_CLK 384 --set-val DRAM_EMR1 4 --set-val DRAM_MBUS_CLK 200 \
   --set-val BOOTDELAY -1 \
   --enable USB_MUSB_GADGET --enable USB_GADGET --enable USB_FUNCTION_ACM --enable USB_GADGET_DOWNLOAD \
   --disable USB_MUSB_HOST --enable USE_PREBOOT \
   --set-str PREBOOT "setenv stdin serial,usbacm; setenv stdout serial,vidconsole,usbacm; setenv stderr serial,vidconsole,usbacm"
if [ "$NAND" = 1 ]; then
  $c --enable MTD --enable DM_MTD --enable MTD_RAW_NAND --enable NAND_SUNXI --enable CMD_NAND \
     --enable CMD_MTD --enable CMD_MTDPARTS \
     --set-val SYS_NAND_BLOCK_SIZE 0x200000 --set-val SYS_NAND_PAGE_SIZE 0x2000 --set-val SYS_NAND_OOBSIZE 0x280
  # geometria da Hynix H27UBG8T2BTR lida pelo kernel (fase 1): bloco 2 MiB, página 8 KiB, OOB 640 B
fi
if [ "${BOOT:-}" = nand ]; then
  # kernel e DTB gravados pelo U-Boot (sem randomizador) em 0x1000000 e 0x1800000; raiz no UBI (SLC, Linux)
  # sem console USB (ACM): sem cabo, a escrita no console bloqueava e o boot só seguia ao conectar o USB
  # (28/11). FEL para desenvolvimento: o Linux apaga o SPL e reinicia (scripts/entra-fel.sh). O pulo
  # "go 0xffff0020" para o FEL da ROM TRAVA o A13 (com ou sem caches): não usar.
  $c --set-val BOOTDELAY 1 --enable USE_BOOTCOMMAND --disable USE_PREBOOT --set-str PREBOOT "" --disable USB_FUNCTION_ACM \
     --set-str BOOTCOMMAND "nand read 0x42000000 0x1000000 0x700000; nand read 0x43000000 0x1800000 0x10000; setenv bootargs console=ttyS1,115200 console=ttyGS0,115200 console=tty1 loglevel=4 fw_devlink=permissive cma=48M ubi.mtd=ubi root=ubi0:sistema rootfstype=ubifs rw rootwait; bootz 0x42000000 - 0x43000000"
fi
make -C "$O" olddefconfig >/dev/null
# entrada fechada: opção sem valor faz o build falhar em vez de ficar preso numa pergunta (28/11)
make -C "$O" -j"$(nproc)" >/dev/null < /dev/null
D="$PROJ/build/uboot-variantes/$NOME"; mkdir -p "$D"
cp "$O/spl/sunxi-spl.bin" "$O/u-boot-sunxi-with-spl.bin" "$D/"; cp "$O/.config" "$D/uboot.config"
[ -f "$O/spl/sunxi-spl-with-ecc.bin" ] && cp "$O/spl/sunxi-spl-with-ecc.bin" "$O/u-boot-dtb.img" "$D/"
grep -E "^CONFIG_(SYS_CLK_FREQ|AXP_DCDC2_VOLT|DRAM_CLK|DRAM_EMR1|DRAM_MBUS_CLK|BOOTDELAY|NAND_SUNXI|CMD_NAND|SPL_NAND_SUPPORT|USB_FUNCTION_ACM)=" "$D/uboot.config" | tr '\n' ' ' | tee "$D/params.txt"; echo
ls -l "$D"; ( cd "$D" && sha256sum *.bin > SHA256SUMS )
echo "== OK"
