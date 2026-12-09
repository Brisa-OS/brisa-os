#!/usr/bin/env bash
# Copia as imagens Android A13 de origem (NAS) para firmwares/android/ e gera SHA256SUMS.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
TAB="$(cd "$PROJ/.." && pwd)"
A13="$TAB/2. Generic Firmware -  Por Processador/AllWinner A10 - A13 - A20/AllWinner A13"
DST="$PROJ/firmwares/android"
mkdir -p "$DST"
SRC=(
  "$A13/hero tab a13 q8 gsl 1680 ore v2.6 11-01-2013.img"
  "$A13/t730-mainboard-v6.1 a13 gtide-t730-v1.0 gls1680-rtl8188ctv-kyt-053-v2.0-7660 wifi+bt+sim+2g+2cam bigm_2.img"
  "$A13/f761k-mainboard-v3.0.0/F761K-MAINBOARD-V3.0.0 WIFI+BT+SIM+2CAM.img"
  "$A13/Allwinner A13 Generic/Allwinner_A13_Q8_v2.6_11012013.zip"
  "$A13/A13+Q88+software+0309-gsl1680..20121108-Q8-V0709.rar"
  "$A13/A13_Q8_V6.6_20130625_OCOCCI_GSL1680_ARD10_rtl8188_2cam_siv121d_by_sassylinn.rar"
  "$A13/A13_Android_for_A13_allwinner_4.0.4_21102012_[TechKnowForum.net].7z"
  "$A13/a13 ktf2227p.rar"
  "$TAB/730-Alphard-A13-touchgsl1680-7-inch-RTL8188.rar"
  "$TAB/Genesis GT-7200 SKMtek/GT7200_A702HW_A13_AAAAAAZAXXXA_RB1_V106_20120721.img"
)
for s in "${SRC[@]}"; do
  d="$DST/$(basename "$s")"
  if [ -f "$d" ] && [ "$(stat -c %s "$d")" = "$(stat -c %s "$s")" ]; then echo "já existe: $(basename "$s")"; continue; fi
  echo "copiando: $(basename "$s") ($(du -h "$s" | cut -f1))"
  cp --preserve=timestamps "$s" "$d.part" && mv "$d.part" "$d"
done
cd "$DST" && sha256sum -- * | grep -v '\.part$' > SHA256SUMS
echo "== OK"; cat SHA256SUMS
