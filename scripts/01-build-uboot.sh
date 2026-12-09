#!/usr/bin/env bash
# Compila U-Boot mainline para A13 Q8 (q8_a13_tablet_defconfig).
# Build em disco local (NAS CIFS é lento e quebra symlinks); artefatos copiados para build/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$HOME/build/ainol-a13}"
UBOOT_TAG="${UBOOT_TAG:-v2024.10}"
DEFCONFIG="${DEFCONFIG:-q8_a13_tablet_defconfig}"
export CROSS_COMPILE=arm-linux-gnueabihf-
mkdir -p "$WORK" "$PROJ/build/uboot" "$PROJ/logs"
LOG="$PROJ/logs/01-build-uboot-$(date +%Y%m%d-%H%M%S).log"
exec > >(tee "$LOG") 2>&1
echo "== U-Boot $UBOOT_TAG / $DEFCONFIG em $WORK"
if [ ! -d "$WORK/u-boot/.git" ]; then
  git clone --depth 1 --branch "$UBOOT_TAG" https://source.denx.de/u-boot/u-boot.git "$WORK/u-boot"
fi
cd "$WORK/u-boot"
make "$DEFCONFIG"
# mkeficapsule exige libgnutls-dev (sudo); não é usado no sunxi
./scripts/config --disable TOOLS_MKEFICAPSULE
make olddefconfig
make -j"$(nproc)"
ls -l u-boot-sunxi-with-spl.bin spl/sunxi-spl.bin u-boot.bin
cp -v u-boot-sunxi-with-spl.bin spl/sunxi-spl.bin u-boot.bin u-boot.dtb .config "$PROJ/build/uboot/"
mv "$PROJ/build/uboot/.config" "$PROJ/build/uboot/uboot-${DEFCONFIG}.config"
( cd "$PROJ/build/uboot" && sha256sum *.bin > SHA256SUMS )
echo "== OK"
