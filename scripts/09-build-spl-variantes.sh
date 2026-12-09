#!/usr/bin/env bash
# Variantes do U-Boot/SPL para isolar a causa do travamento do SPL (alimentação x DRAM).
# Todas: CPU a 384 MHz e DCDC2 = 1250 mV (menos consumo; descarta queda por bateria fraca).
#   v0: DRAM padrão Q8 (384 MHz, EMR1=4)
#   v1: DRAM 312 MHz, EMR1=4         (conservadora)
#   v2: DRAM 432 MHz, EMR1=0         (valores do Android, sys_config)
#   v3: DRAM 360 MHz, EMR1=0
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRC="${WORK:-$HOME/build/ainol-a13}/u-boot"
export CROSS_COMPILE=arm-linux-gnueabihf-
LOG="$PROJ/logs/09-build-spl-variantes-$(date +%Y%m%d-%H%M%S).log"
exec > >(tee "$LOG") 2>&1
declare -A V=(
  [v0]="DRAM_CLK=384 DRAM_EMR1=4"
  [v1]="DRAM_CLK=312 DRAM_EMR1=4"
  [v2]="DRAM_CLK=432 DRAM_EMR1=0"
  [v3]="DRAM_CLK=360 DRAM_EMR1=0"
)
for v in v0 v1 v2 v3; do
  O="$SRC/../uboot-$v"
  [ -d "$O/.git" ] || git clone -q "$SRC" "$O"   # clone local (hardlinks); build in-tree
  make -C "$O" q8_a13_tablet_defconfig >/dev/null
  cfg="$O/scripts/config --file $O/.config"
  $cfg --disable TOOLS_MKEFICAPSULE --set-val SYS_CLK_FREQ 384000000 --set-val AXP_DCDC2_VOLT 1250 --set-val BOOTDELAY 0
  for kv in ${V[$v]}; do $cfg --set-val "${kv%=*}" "${kv#*=}"; done
  make -C "$O" olddefconfig >/dev/null
  make -C "$O" -j"$(nproc)" >/dev/null
  D="$PROJ/build/uboot-variantes/$v"; mkdir -p "$D"
  cp "$O/spl/sunxi-spl.bin" "$O/u-boot-sunxi-with-spl.bin" "$D/"
  grep -E "^CONFIG_(SYS_CLK_FREQ|AXP_DCDC2_VOLT|DRAM_CLK|DRAM_EMR1|DRAM_ZQ)=" "$O/.config" | tr '\n' ' ' | tee "$D/params.txt"; echo " -> $v"
done
