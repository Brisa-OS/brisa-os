#!/usr/bin/env bash
# Prepara o microSD como disco persistente do tablet (boot continua via FEL).
#   p1  64 MB  ext4 "boot"   reservada para boot futuro pelo SD (SPL vai nos 1ºs 1 MB)
#   p2 512 MB  swap  "swap"
#   p3 resto   ext4 "dados"  /root persistente + logs
# APAGA TUDO no dispositivo. Uso (como root): scripts/15-preparar-sd-dados.sh /dev/sdX
set -euo pipefail
D="${1:?uso: $0 /dev/sdX}"
[ "$(cat /sys/block/$(basename "$D")/removable)" = 1 ] || { echo "$D não é removível; abortando"; exit 1; }
lsblk -o NAME,SIZE,MODEL "$D"
read -rp "APAGAR TUDO em $D? digite SIM: " r; [ "$r" = SIM ] || exit 1
umount "${D}"?* 2>/dev/null || true
wipefs -a "$D"
sfdisk "$D" <<EOF
label: dos
start=1MiB, size=64MiB, type=83
size=512MiB, type=82
type=83
EOF
partprobe "$D" 2>/dev/null || true; sleep 2
mkfs.ext4 -F -q -L boot -O ^metadata_csum,^64bit "${D}1"
mkswap -L swap "${D}2"
mkfs.ext4 -F -q -L dados -O ^metadata_csum,^64bit "${D}3"
sync; lsblk -o NAME,SIZE,FSTYPE,LABEL "$D"
echo "== SD pronto. Pode tirar e colocar no tablet."
